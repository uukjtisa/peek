#include "app/holders.h"
#include "common/text.h"
#include <algorithm>
#include <filesystem>
#include <restartmanager.h>
#include <set>
#include <shellapi.h>
#include <tlhelp32.h>
#include <winternl.h>
#include <winver.h>
#pragma comment(lib, "rstrtmgr.lib")
#pragma comment(lib, "ntdll.lib")
namespace fs = std::filesystem;

static ULONGLONG bornAt(HANDLE p) { FILETIME a{}, b, c, d; return p && GetProcessTimes(p, &a, &b, &c, &d) ? (ULONGLONG)a.dwHighDateTime << 32 | a.dwLowDateTime : 0; }
static bool lives(DWORD pid, ULONGLONG born) { HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid); if (!p) return GetLastError() == ERROR_ACCESS_DENIED; bool on = WaitForSingleObject(p, 0) == WAIT_TIMEOUT && (!born || bornAt(p) == born); CloseHandle(p); return on; }
static std::wstring fileOf(DWORD pid) { std::wstring f; if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { wchar_t b[1024]; DWORD n = 1024; if (QueryFullProcessImageNameW(p, 0, b, &n)) f = b; CloseHandle(p); } return f; }
static std::wstring nameOf(const std::wstring& file) {   // what the program calls itself
    DWORD z = GetFileVersionInfoSizeW(file.c_str(), nullptr); std::vector<BYTE> b(z); struct Lang { WORD l, c; }* t = nullptr; UINT n = 0; auto plain = file.substr(file.find_last_of(L'\\') + 1);
    if (z && GetFileVersionInfoW(file.c_str(), 0, z, b.data()) && VerQueryValueW(b.data(), L"\\VarFileInfo\\Translation", (void**)&t, &n) && n >= sizeof(Lang)) { wchar_t k[80]; swprintf_s(k, L"\\StringFileInfo\\%04x%04x\\FileDescription", t->l, t->c); wchar_t* s = nullptr; if (VerQueryValueW(b.data(), k, (void**)&s, &n) && s && *s) return s; } return plain;
}
// Windows' own: ending one of these would take the desktop, the login or the PC down with it.
static bool partOfWindows(DWORD pid, const std::wstring& file) {
    static const std::set<std::wstring> own = { L"explorer.exe", L"csrss.exe", L"winlogon.exe", L"wininit.exe", L"services.exe", L"lsass.exe", L"smss.exe", L"svchost.exe", L"dwm.exe", L"fontdrvhost.exe", L"sihost.exe", L"system", L"registry", L"msmpeng.exe", L"searchindexer.exe" };
    if (pid <= 4 || own.count(lower(file.substr(file.find_last_of(L'\\') + 1)))) return true; BOOL c = FALSE; if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { IsProcessCritical(p, &c); CloseHandle(p); } return c;
}
// The folder a program works in, from its own memory. Empty when Windows doesn't let us look.
static std::wstring standsIn(DWORD pid) {
    HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid); if (!p) return L""; PROCESS_BASIC_INFORMATION b{}; std::wstring o; BYTE* params = nullptr; UNICODE_STRING s{}; SIZE_T n;
    if (NtQueryInformationProcess(p, ProcessBasicInformation, &b, sizeof b, nullptr) >= 0 && b.PebBaseAddress && ReadProcessMemory(p, (BYTE*)b.PebBaseAddress + 0x20, &params, sizeof params, &n) && params && ReadProcessMemory(p, params + 0x38, &s, sizeof s, &n) && s.Length && s.Length < 2048) { o.resize(s.Length / 2); if (!ReadProcessMemory(p, s.Buffer, o.data(), s.Length, &n)) o.clear(); }
    CloseHandle(p); while (o.size() > 3 && o.back() == L'\\') o.pop_back(); return o;
}
std::vector<Holder> holdersOf(const std::wstring& folder) {
    std::vector<Holder> o; const DWORD me = GetCurrentProcessId(); auto root = lower(folder); auto inside = [&](const std::wstring& p) { auto l = lower(p); return l == root || startsWith(l, root + L"\\"); };
    auto add = [&](DWORD pid, const wchar_t* why) { if (pid == me || std::any_of(o.begin(), o.end(), [&](auto& h) { return h.pid == pid; })) return; Holder h; h.pid = pid; h.why = why; auto f = fileOf(pid); h.name = f.empty() ? L"A program without a name" : nameOf(f); if (lower(f).find(L"msedgewebview2.exe") != std::wstring::npos) h.name = L"Peek\u2019s page engine"; if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { h.born = bornAt(p); CloseHandle(p); } h.windows = partOfWindows(pid, f); if (HANDLE p = OpenProcess(PROCESS_TERMINATE, FALSE, pid)) CloseHandle(p); else h.admin = GetLastError() == ERROR_ACCESS_DENIED; o.push_back(std::move(h)); };
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e{ sizeof e }; if (s != INVALID_HANDLE_VALUE) { for (BOOL ok = Process32FirstW(s, &e); ok; ok = Process32NextW(s, &e)) if (auto d = standsIn(e.th32ProcessID); !d.empty() && inside(d)) add(e.th32ProcessID, L"works in this folder"); CloseHandle(s); }
    std::vector<std::wstring> files; std::error_code x; for (fs::recursive_directory_iterator i(folder, fs::directory_options::skip_permission_denied, x), end; !x && i != end; i.increment(x)) { std::error_code y; if (i->is_regular_file(y)) files.push_back(i->path().wstring()); }
    for (size_t from = 0; from < files.size(); from += 4000) { DWORD k = 0; wchar_t key[CCH_RM_SESSION_KEY + 1]{}; if (RmStartSession(&k, 0, key)) break; std::vector<LPCWSTR> p; for (size_t i = from; i < files.size() && i < from + 4000; i++) p.push_back(files[i].c_str());
        if (!RmRegisterResources(k, (UINT)p.size(), p.data(), 0, nullptr, 0, nullptr)) { UINT need = 0, n = 0; DWORD why = 0; std::vector<RM_PROCESS_INFO> all; DWORD r = RmGetList(k, &need, &n, nullptr, &why); for (int t = 0; t < 4 && r == ERROR_MORE_DATA; t++) { all.resize(need + 4); n = (UINT)all.size(); r = RmGetList(k, &need, &n, all.data(), &why); } if (!r) for (UINT i = 0; i < n && i < all.size(); i++) add(all[i].Process.dwProcessId, L"has files in it open"); } RmEndSession(k); }
    return o;
}
bool endHolder(Holder& h, bool force) {
    auto file = fileOf(h.pid); if (h.windows || partOfWindows(h.pid, file) || h.pid == GetCurrentProcessId()) return false; if (!lives(h.pid, h.born)) return true;
    struct Look { DWORD pid; int n; } look{ h.pid, 0 }; EnumWindows([](HWND w, LPARAM l) -> BOOL { auto& k = *(Look*)l; DWORD p = 0; GetWindowThreadProcessId(w, &p); if (p == k.pid && IsWindowVisible(w) && !GetWindow(w, GW_OWNER)) { k.n++; PostMessageW(w, WM_CLOSE, 0, 0); } return TRUE; }, (LPARAM)&look);
    HANDLE p = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, h.pid); if (!p) { h.admin = GetLastError() == ERROR_ACCESS_DENIED; return !lives(h.pid, h.born); } if (h.born && bornAt(p) != h.born) { CloseHandle(p); return true; }   // the number belongs to somebody else by now
    bool gone = look.n && WaitForSingleObject(p, force ? 1500 : 4000) == WAIT_OBJECT_0; if (!gone && (force || !look.n)) { TerminateProcess(p, 1); gone = WaitForSingleObject(p, 3000) == WAIT_OBJECT_0; } CloseHandle(p); h.asked = !gone; return gone;
}
bool endAsAdmin(HWND owner, std::vector<Holder>& all, bool force) {
    std::wstring args = L"--end"; for (auto& h : all) args += L" " + std::to_wstring(h.pid) + L":" + std::to_wstring(h.born); if (force) args += L" --force"; wchar_t e[MAX_PATH]; GetModuleFileNameW(nullptr, e, MAX_PATH); SHELLEXECUTEINFOW i{ sizeof i }; i.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC; i.hwnd = owner; i.lpVerb = L"runas"; i.lpFile = e; i.lpParameters = args.c_str(); i.nShow = SW_HIDE;
    if (!ShellExecuteExW(&i) || !i.hProcess) return false; WaitForSingleObject(i.hProcess, 30000); CloseHandle(i.hProcess); for (auto& h : all) h.asked = lives(h.pid, h.born); return true;
}
int runEnd(const std::vector<std::wstring>& args) {
    bool force = std::find(args.begin(), args.end(), L"--force") != args.end(); int left = 0; for (size_t i = 1; i < args.size() && i < 60; i++) { auto c = args[i].find(L':'); if (c == std::wstring::npos) continue; Holder h; h.pid = wcstoul(args[i].c_str(), nullptr, 10); h.born = wcstoull(args[i].c_str() + c + 1, nullptr, 10); if (h.pid && h.born && !endHolder(h, force)) left++; } return left;
}
