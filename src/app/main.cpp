// Peek starts twice: the command returns at once, and a detached copy of it owns the window.
#include "app/headless.h"
#include "app/command_line.h"
#include "app/launch.h"
#include "app/move.h"
#include "app/setup.h"
#include "app/start_window.h"
#include "app/version.h"
#include "app/shared.h"
#include "app/window.h"
#include "common/log.h"
#include "common/text.h"
#include <new>
#include <atomic>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>

// Peek itself crashed: one line with where, as an offset into the exe. No memory dump, which could hold a password.
static LONG WINAPI crashed(EXCEPTION_POINTERS* e) {
    auto base = (ULONG_PTR)GetModuleHandleW(nullptr); wchar_t b[160]; swprintf_s(b, L"Peek crashed: %08lX at peek.exe+%llX, called from", e->ExceptionRecord->ExceptionCode, (unsigned long long)((ULONG_PTR)e->ExceptionRecord->ExceptionAddress - base)); std::wstring s = b;
    void* up[32]; USHORT n = CaptureStackBackTrace(0, 32, up, nullptr); for (USHORT i = 0; i < n; i++) { swprintf_s(b, L" +%llX", (unsigned long long)((ULONG_PTR)up[i] - base)); s += b; }
    logLine(Level::Fail, "peek", s); savesDone(2000); return EXCEPTION_CONTINUE_SEARCH;
}
static void print(const std::wstring& s) {
    HANDLE o = GetStdHandle(STD_OUTPUT_HANDLE); DWORD n;
    if (!o || o == INVALID_HANDLE_VALUE) { if (!AttachConsole(ATTACH_PARENT_PROCESS)) { MessageBoxW(nullptr, s.c_str(), L"Peek", 0); return; } o = GetStdHandle(STD_OUTPUT_HANDLE); }
    if (!WriteConsoleW(o, s.c_str(), (DWORD)s.size(), &n, nullptr)) { auto u = toUtf8(s); WriteFile(o, u.data(), (DWORD)u.size(), &n, nullptr); }
}
static bool send(HWND h, const CommandLine& c) {
    std::wstring m; if (c.phone) m += L"phone\n"; if (c.reload) m += L"reload\n"; if (!c.addExtension.empty()) m += L"ext " + c.addExtension + L"\n"; for (auto& u : c.open) m += L"open " + u + L"\n";
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid); AllowSetForegroundWindow(pid); COPYDATASTRUCT d{ kOpenMessage, (DWORD)m.size() * 2, m.data() }; DWORD_PTR r = 0;
    return SendMessageTimeoutW(h, WM_COPYDATA, 0, (LPARAM)&d, SMTO_ABORTIFHUNG, 8000, &r) && r;
}

// Windows can refuse memory for a moment, while it makes its page file larger for some other hungry program. Asking again is enough then; giving up at once would end Peek with every tab in it.
static void* spareRoom = nullptr; static std::atomic<ULONGLONG> refusedFrom = 0, refusedLast = 0;
static void noRoom() {
    const ULONGLONG now = GetTickCount64(); if (now - refusedLast > 5000) refusedFrom = now; refusedLast = now; thread_local bool saying = false;
    if (void* r = InterlockedExchangePointer(&spareRoom, nullptr)) { VirtualFree(r, 0, MEM_RELEASE); if (!saying) { saying = true; MEMORYSTATUSEX m{ sizeof m }; GlobalMemoryStatusEx(&m); wchar_t t[160]; swprintf_s(t, L"Windows has no memory left to give (%llu of %llu MB promised), waiting for some", (m.ullTotalPageFile - m.ullAvailPageFile) >> 20, m.ullTotalPageFile >> 20); logLine(Level::Warn, "memory", t); saying = false; } }   // a little that was put aside, so there is room to write this down
    if (now - refusedFrom > 6000) throw std::bad_alloc(); Sleep(40);
}
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    int n = 0; LPWSTR* v = CommandLineToArgvW(GetCommandLineW(), &n); std::vector<std::wstring> args(v + 1, v + n); LocalFree(v);
    wchar_t cwd[4096]; if (!GetCurrentDirectoryW(4096, cwd)) cwd[0] = 0; if (!args.empty() && args[0] == L"--end") return runEnd(args);
    if (auto to = handOver(); !to.empty()) {   // Peek moved and this copy was left behind, still called by programs that know the old place: the real one answers
        std::wstring cmd = L"\"" + to + L"\" " + PathGetArgsW(GetCommandLineW()); STARTUPINFOW si{ sizeof si }; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE); si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE); si.hStdError = GetStdHandle(STD_ERROR_HANDLE); PROCESS_INFORMATION pi{};
        HANDLE job = CreateJobObjectW(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION k{}; k.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_SILENT_BREAKAWAY_OK; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &k, sizeof k);   // a command that is stopped here stops there too; what it started lives on
        if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) { bool host = std::find(args.begin(), args.end(), L"--host") != args.end(); if (!host) AssignProcessToJobObject(job, pi.hProcess); AllowSetForegroundWindow(pi.dwProcessId); ResumeThread(pi.hThread); DWORD code = 0; if (!host) { WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &code); } return (int)code; } }
    if (!args.empty() && startsWith(args[0], L"--headless")) return args[0] == L"--headless-host" ? headlessHost({ args.begin() + 1, args.end() }) : runHeadless(args);
    if (!args.empty() && args[0] == L"agent") return runAgentClient({ args.begin() + 1, args.end() }, defaultRoot(), cwd); if (args.size() > 2 && args[0] == L"--data" && args[2] == L"agent") return runAgentClient({ args.begin() + 3, args.end() }, parseCommandLine({ L"--data", args[1] }, cwd).data, cwd);
    {   // Peek is its own setup: asked for by a word, or opened by itself from where it was downloaded
        std::wstring at = defaultRoot(); for (size_t i = 0; i + 1 < args.size(); i++) if (args[i] == L"--root" || (args[0] == L"--wire" && args[i] == L"--data")) at = parseCommandLine({ L"--data", args[i + 1] }, cwd).data;
        if (args.size() > 1 && args[0] == L"--wire") return wirePeek(at, split(args[1], L',')); if (isSetup(args)) return runSetup(at, args, SetupCase::Off, cwd);
        if (args.empty() || args[0] == L"--root") { wchar_t e[MAX_PATH]; GetModuleFileNameW(nullptr, e, MAX_PATH); if (auto k = setupCase(true, e, PEEK_VERSION, installedNow(), usedHere(at)); k != SetupCase::Off) { if (int r = runSetup(at, args, k, cwd); r != -1) return r; } if (!args.empty()) args = { L"--data", at }; } }
    CommandLine c = parseCommandLine(args, cwd);
    if (!c.error.empty()) { print(c.missing ? c.error + L"\n" : c.error + L"\n\n" + kUsage); return c.missing ? 3 : 2; }
    if (c.help) { print(kUsage); return 0; } if (c.version) { print(L"Peek " PEEK_VERSION L"\n"); return 0; }
    std::wstring root = c.data.empty() ? defaultRoot() : c.data; SHCreateDirectoryExW(nullptr, root.c_str(), nullptr);
    if (!c.move.empty()) return moveData(root, c.move == L"back" ? L"" : c.move, c.after);
    if (auto at = dataHome(root); at.lost) { MessageBoxW(nullptr, (L"Peek's folder is in " + at.real + L", and that drive isn't there now.\n\nConnect it, then open Peek again.").c_str(), L"Peek", MB_ICONWARNING | MB_SETFOREGROUND); return 1; }
    if (c.after && !c.forgetGuest && c.forgetRoom.empty()) if (HANDLE was = OpenProcess(SYNCHRONIZE, FALSE, c.after)) { WaitForSingleObject(was, 10000); CloseHandle(was); }   // a restart for an update
    if (c.forgetGuest) return forgetGuest(root, c.after); if (!c.forgetRoom.empty()) return forgetFolder(root, c.forgetRoom, c.after);
    if (c.seed) { OleInitialize(nullptr); int r = makeSeed(root); TerminateProcess(GetCurrentProcess(), r); }

    // Whose Peek? A profile's shortcut says it. Otherwise the one in use, or the start window asks.
    auto people = loadProfiles(root); std::wstring id = c.profile; if (!id.empty() && id != kGuest && !people.find(id)) id.clear();   // a shortcut to a profile that was deleted
    if (id.empty() && !c.start) id = whereTo(people, !c.open.empty() || !c.addExtension.empty(), lastProfile(root), [&](auto& k) { return hubOf(root, k) != nullptr; });
    if (id.empty() && !c.addExtension.empty()) id = people.find(lastProfile(root)) ? lastProfile(root) : kMain;
    bool start = id.empty(); std::wstring data = start ? root : profileFolder(root, id), cls = start ? startClass(root) : hubClass(data), lock = start ? L"" : lockClass(root, id); SHCreateDirectoryExW(nullptr, (id == kGuest ? root : data).c_str(), nullptr);
    if (HWND h = FindWindowW(cls.c_str(), nullptr)) if (send(h, c)) return 0;
    if (HWND h = start ? nullptr : FindWindowW(lock.c_str(), nullptr)) return send(h, c) ? 0 : 1;
    if (!c.host) {
        std::wstring exe(MAX_PATH, 0); exe.resize(GetModuleFileNameW(nullptr, exe.data(), MAX_PATH)); std::wstring cmd = L"\"" + exe + L"\" --host --data" + quoted(root) + (start ? L" --start" : L" --profile " + id); if (c.phone) cmd += L" --phone"; if (c.behind) cmd += L" --behind"; if (c.reload) cmd += L" --reload"; if (!c.addExtension.empty()) cmd += L" --add-extension" + quoted(c.addExtension); cmd += L" --"; for (auto& u : c.open) cmd += quoted(u);
        wchar_t away[MAX_PATH]; GetWindowsDirectoryW(away, MAX_PATH);   // never the data folder: a folder somebody stands in can't be moved, and what Peek opens stands where Peek does
        STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{}; DWORD flags = DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP;
        if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, flags | CREATE_BREAKAWAY_FROM_JOB, nullptr, away, &si, &pi) && !CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, flags, nullptr, away, &si, &pi)) return 1;
        AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread);
        // 0 means a window is really up: Peek, or the one that asks something first. A copy that exits early may have handed over to another one.
        auto up = [&] { return FindWindowW(cls.c_str(), nullptr) || (!start && FindWindowW(lock.c_str(), nullptr)); };
        for (int i = 0; i < 1000 && !up(); i++) if (WaitForSingleObject(pi.hProcess, 10) != WAIT_TIMEOUT) break;
        CloseHandle(pi.hProcess); return up() ? 0 : 1;
    }
    early.came = sinceLaunch(); HANDLE one = CreateMutexW(nullptr, TRUE, (L"Local\\" + cls).c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS) {   // two launches at once, or the last Peek is still closing
        for (int i = 0; i < 80; i++) { if (HWND h = FindWindowW(cls.c_str(), nullptr)) if (send(h, c)) return 0; if (WaitForSingleObject(one, 100) != WAIT_TIMEOUT) goto own; }
        return 1;
    }
own:
    early.waited = sinceLaunch() - early.came;
    SetUnhandledExceptionFilter(crashed); spareRoom = VirtualAlloc(nullptr, 4 << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); std::set_new_handler(noRoom);
    OleInitialize(nullptr); int code = 0;
    if (start) { code = runStartWindow(root, c.open, c.phone, c.reload); TerminateProcess(GetCurrentProcess(), code); }
    if (id == kGuest) { if (!startGuest(root)) { MessageBoxW(nullptr, L"The last guest window is still closing. Try again in a moment.", L"Peek", MB_ICONINFORMATION); return 1; } }
    else { plantSeed(root, data); if (auto* p = people.find(id); p->lock && !unlockProfile(root, *p, c.open)) return 0; }
    {
        Shared peek{ .drag = TabDrag(peek) }; peek.root = root; peek.me = id; peek.people = std::move(people); if (!peek.begin(cls, data, c.open, c.phone, c.addExtension, c.behind)) return 1;
        MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) if (!peek.translate(m)) { TranslateMessage(&m); DispatchMessageW(&m); }
        code = (int)m.wParam;
    }
    if (early.closing) note("times", L"gone " + std::to_wstring(GetTickCount64() - early.closing) + L" ms after its last window");
    ReleaseMutex(one);
    savesDone(8000); TerminateProcess(GetCurrentProcess(), code);   // everything is saved and closed; skip the slow library teardown
    return code;
}
