// Peek starts twice: the command returns at once, and a detached copy of it owns the window.
#include "app/command_line.h"
#include "app/version.h"
#include "app/shared.h"
#include "app/window.h"
#include "common/log.h"
#include "common/text.h"
#include <shellapi.h>
#include <shlobj.h>

// Peek itself crashed: one line with where, as an offset into the exe. No memory dump, which could hold a password.
static LONG WINAPI crashed(EXCEPTION_POINTERS* e) {
    auto base = (ULONG_PTR)GetModuleHandleW(nullptr); wchar_t b[160]; swprintf_s(b, L"Peek crashed: %08lX at peek.exe+%llX, called from", e->ExceptionRecord->ExceptionCode, (unsigned long long)((ULONG_PTR)e->ExceptionRecord->ExceptionAddress - base)); std::wstring s = b;
    void* up[12]; USHORT n = CaptureStackBackTrace(0, 12, up, nullptr); for (USHORT i = 0; i < n; i++) { swprintf_s(b, L" +%llX", (unsigned long long)((ULONG_PTR)up[i] - base)); s += b; }
    logLine(Level::Fail, "peek", s); return EXCEPTION_CONTINUE_SEARCH;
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
static std::wstring quoted(std::wstring s) { std::wstring o; for (auto ch : s) if (ch == L'"') o += L"%22"; else o += ch; if (!o.empty() && o.back() == L'\\') o += L'\\'; return L" \"" + o + L"\""; }

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    int n = 0; LPWSTR* v = CommandLineToArgvW(GetCommandLineW(), &n); std::vector<std::wstring> args(v + 1, v + n); LocalFree(v);
    wchar_t cwd[4096]; if (!GetCurrentDirectoryW(4096, cwd)) cwd[0] = 0;
    CommandLine c = parseCommandLine(args, cwd);
    if (!c.error.empty()) { print(c.missing ? c.error + L"\n" : c.error + L"\n\n" + kUsage); return c.missing ? 3 : 2; }
    if (c.help) { print(kUsage); return 0; } if (c.version) { print(L"Peek " PEEK_VERSION L"\n"); return 0; }
    std::wstring data = c.data; if (data.empty()) { wchar_t* p = nullptr; SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p); data = std::wstring(p ? p : L".") + L"\\Peek"; CoTaskMemFree(p); }
    SHCreateDirectoryExW(nullptr, data.c_str(), nullptr);
    unsigned hash = 2166136261u; for (wchar_t ch : lower(data)) hash = (hash ^ ch) * 16777619u; std::wstring cls = L"Peek." + std::to_wstring(hash);

    if (c.after) if (HANDLE was = OpenProcess(SYNCHRONIZE, FALSE, c.after)) { WaitForSingleObject(was, 10000); CloseHandle(was); }   // a restart for an update
    if (HWND h = FindWindowW(cls.c_str(), nullptr)) if (send(h, c)) return 0;
    if (!c.host) {
        wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH); std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --host --data" + quoted(data); if (c.phone) cmd += L" --phone"; if (!c.addExtension.empty()) cmd += L" --add-extension" + quoted(c.addExtension); cmd += L" --"; for (auto& u : c.open) cmd += quoted(u);
        STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{}; DWORD flags = DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP;
        if (!CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, flags | CREATE_BREAKAWAY_FROM_JOB, nullptr, data.c_str(), &si, &pi) && !CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, flags, nullptr, data.c_str(), &si, &pi)) return 1;
        AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread);
        // 0 means the window is really up. A copy that exits early may have handed over to another one.
        for (int i = 0; i < 1000 && !FindWindowW(cls.c_str(), nullptr); i++) if (WaitForSingleObject(pi.hProcess, 10) != WAIT_TIMEOUT) break;
        CloseHandle(pi.hProcess); return FindWindowW(cls.c_str(), nullptr) ? 0 : 1;
    }
    HANDLE one = CreateMutexW(nullptr, TRUE, (L"Local\\" + cls).c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS) {   // two launches at once, or the last Peek is still closing
        for (int i = 0; i < 80; i++) { if (HWND h = FindWindowW(cls.c_str(), nullptr)) if (send(h, c)) return 0; if (WaitForSingleObject(one, 100) != WAIT_TIMEOUT) goto own; }
        return 1;
    }
own:
    SetUnhandledExceptionFilter(crashed);
    OleInitialize(nullptr); int code = 0;
    {
        Shared peek{ .drag = TabDrag(peek) }; if (!peek.begin(cls, data, c.open, c.phone, c.addExtension)) return 1;
        MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) if (!peek.translate(m)) { TranslateMessage(&m); DispatchMessageW(&m); }
        code = (int)m.wParam;
    }
    ReleaseMutex(one);
    TerminateProcess(GetCurrentProcess(), code);   // everything is saved and closed; skip the slow library teardown
    return code;
}
