#include "app/move.h"
#include "app/launch.h"
#include "common/text.h"
#include <algorithm>
#include <filesystem>
#include <sddl.h>
#include <shlobj_core.h>
#include <shellapi.h>
#include <shobjidl_core.h>
#include <tlhelp32.h>
#include <vector>
#include <winioctl.h>
#include <wrl.h>
namespace fs = std::filesystem; using Microsoft::WRL::ComPtr;

namespace {
bool junction(const std::wstring& p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_REPARSE_POINT; }
struct Point { DWORD tag; WORD size, reserved, subAt, subLen, printAt, printLen; wchar_t text[1]; };   // REPARSE_DATA_BUFFER, which only the driver kit declares
std::wstring targetOf(const std::wstring& p) {
    HANDLE h = CreateFileW(p.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr); if (h == INVALID_HANDLE_VALUE) return L"";
    std::vector<BYTE> b(MAXIMUM_REPARSE_DATA_BUFFER_SIZE); DWORD n = 0; bool ok = DeviceIoControl(h, FSCTL_GET_REPARSE_POINT, nullptr, 0, b.data(), (DWORD)b.size(), &n, nullptr); CloseHandle(h); auto* r = (Point*)b.data(); if (!ok || r->tag != IO_REPARSE_TAG_MOUNT_POINT) return L"";
    std::wstring t(r->text + r->subAt / 2, r->subLen / 2); return startsWith(t, L"\\??\\") ? t.substr(4) : t;
}
bool point(const std::wstring& from, const std::wstring& to) {
    if (!CreateDirectoryW(from.c_str(), nullptr)) return false; HANDLE h = CreateFileW(from.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr); if (h == INVALID_HANDLE_VALUE) { RemoveDirectoryW(from.c_str()); return false; }
    auto sub = L"\\??\\" + to; WORD a = (WORD)(sub.size() * 2), c = (WORD)(to.size() * 2); std::vector<BYTE> b(sizeof(Point) + a + c + 8); auto* r = (Point*)b.data(); r->tag = IO_REPARSE_TAG_MOUNT_POINT; r->subLen = a; r->printAt = a + 2; r->printLen = c; memcpy(r->text, sub.c_str(), a + 2); memcpy((BYTE*)r->text + a + 2, to.c_str(), c + 2); r->size = (WORD)(8 + a + 2 + c + 2);
    DWORD n = 0; bool ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, b.data(), r->size + 8, nullptr, 0, &n, nullptr); CloseHandle(h); if (!ok) RemoveDirectoryW(from.c_str()); return ok;
}
struct Count { unsigned long long files = 0, bytes = 0; bool operator==(const Count&) const = default; };
Count count(const std::wstring& p) { Count c; std::error_code e; for (fs::recursive_directory_iterator i(p, e), end; !e && i != end; i.increment(e)) { std::error_code x; if (i->is_regular_file(x)) { c.files++; c.bytes += i->file_size(x); } } if (e) c.files = 0; return c; }
bool copyAll(const std::wstring& from, const std::wstring& to) {   // with Windows' own progress window, which can also be cancelled
    fs::path t = to; std::error_code e; fs::create_directories(t.parent_path(), e); ComPtr<IFileOperation> op; ComPtr<IShellItem> a, b; if (FAILED(CoCreateInstance(__uuidof(FileOperation), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&op)))) return false;
    wchar_t test[4]; op->SetOperationFlags(FOF_NOCONFIRMATION | FOF_NOCONFIRMMKDIR | FOF_NOERRORUI | FOFX_EARLYFAILURE | (GetEnvironmentVariableW(L"PEEK_TEST_QUIET", test, 4) ? FOF_SILENT : 0)); if (FAILED(SHCreateItemFromParsingName(from.c_str(), nullptr, IID_PPV_ARGS(&a))) || FAILED(SHCreateItemFromParsingName(t.parent_path().c_str(), nullptr, IID_PPV_ARGS(&b)))) return false;
    BOOL stopped = FALSE; return SUCCEEDED(op->CopyItem(a.Get(), b.Get(), t.filename().c_str(), nullptr)) && SUCCEEDED(op->PerformOperations()) && SUCCEEDED(op->GetAnyOperationsAborted(&stopped)) && !stopped;
}
// File by file, so everybody can see how far it is and stop it
struct Going { CopyNow now; const CopyTell* tell; unsigned long long before = 0; ULONGLONG told = 0; bool stop = false; };
DWORD CALLBACK went(LARGE_INTEGER, LARGE_INTEGER done, LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD, HANDLE, HANDLE, LPVOID p) { auto& g = *(Going*)p; g.now.bytes = g.before + done.QuadPart; if (auto t = GetTickCount64(); t - g.told > 60) { g.told = t; if (!(*g.tell)(g.now)) g.stop = true; } return g.stop ? PROGRESS_CANCEL : PROGRESS_CONTINUE; }
std::wstring longPath(const std::wstring& p) { return startsWith(p, L"\\\\?\\") ? p : L"\\\\?\\" + p; }
bool copyTree(const std::wstring& from, const std::wstring& to, const Count& all, const CopyTell& tell) {
    Going g; g.tell = &tell; g.now.all = all.bytes; g.now.of = (int)all.files; std::error_code e; for (fs::recursive_directory_iterator i(from, e), end; !e && i != end; i.increment(e)) {
        auto rest = i->path().wstring().substr(from.size() + 1), goal = to + L"\\" + rest; std::error_code x; if (i->is_directory(x)) { if (!CreateDirectoryW(longPath(goal).c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false; continue; }
        g.now.file = rest; BOOL no = FALSE; if (!CopyFileExW(longPath(i->path().wstring()).c_str(), longPath(goal).c_str(), went, &g, &no, 0) || g.stop) return false; g.before += i->file_size(x); g.now.bytes = g.before; g.now.files++; }
    return !e && tell(g.now);
}
bool rename(const std::wstring& a, const std::wstring& b) { for (int i = 0; i < 40; i++) { if (MoveFileExW(a.c_str(), b.c_str(), 0)) return true; Sleep(250); } return false; }   // a scanner may still look at it
// Only the user, Windows and administrators may read it: folders on other drives are often open to everyone who uses the PC
bool ownFolder(const std::wstring& p) {
    HANDLE t = nullptr; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return false; BYTE b[256]; DWORD n = 0; bool ok = GetTokenInformation(t, TokenUser, b, sizeof b, &n); CloseHandle(t); LPWSTR sid = nullptr; if (!ok || !ConvertSidToStringSidW(((TOKEN_USER*)b)->User.Sid, &sid)) return false;
    auto s = L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;FA;;;" + std::wstring(sid) + L")"; LocalFree(sid); SECURITY_ATTRIBUTES a{ sizeof a }; if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(s.c_str(), SDDL_REVISION_1, &a.lpSecurityDescriptor, nullptr)) return false; std::error_code e; fs::create_directories(fs::path(p).parent_path(), e); RemoveDirectoryW(p.c_str()); ok = CreateDirectoryW(p.c_str(), &a) != 0; LocalFree(a.lpSecurityDescriptor); return ok;
}
void erase(const std::wstring& p) { if (junction(p)) return; std::error_code e; fs::remove_all(p, e); }
// The engine lets go of its files a moment after Peek ends. Until nothing holds them, copying would give a broken copy.
bool idle(const std::wstring& real) { std::vector<std::wstring> locks; std::error_code e; for (fs::recursive_directory_iterator i(real, fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) { if (i.depth() > 3) i.disable_recursion_pending(); if (i->path().filename() == L"lockfile") locks.push_back(i->path().wstring()); }
    for (auto& l : locks) { HANDLE h = CreateFileW(l.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) { if (GetLastError() == ERROR_FILE_NOT_FOUND) continue; return false; } CloseHandle(h); } return true; }
}
DataHome dataHome(const std::wstring& root) { DataHome d; d.real = root; if (junction(root)) if (auto t = targetOf(root); !t.empty()) { d.real = t; d.moved = true; d.lost = GetFileAttributesW(t.c_str()) == INVALID_FILE_ATTRIBUTES; } return d; }
std::wstring moveProblem(const std::wstring& root, const std::wstring& target) {
    auto now = dataHome(root); if (target.empty()) return now.moved ? L"" : L"It is already there."; if (target.size() < 3 || target[1] != L':' || target.size() > 120) return L"Choose a folder on a drive of this PC."; wchar_t top[] = { target[0], L':', L'\\', 0 };
    if (GetDriveTypeW(top) != DRIVE_FIXED) return L"Choose a drive that is always in this PC. Peek can't start while its folder is away."; wchar_t kind[32]{}; GetVolumeInformationW(top, nullptr, 0, nullptr, nullptr, nullptr, kind, 32); if (wcscmp(kind, L"NTFS") && wcscmp(kind, L"ReFS")) return L"That drive's format can't hold Peek's folder safely.";
    auto a = lower(target), b = lower(now.real), r = lower(root); if (a == b || startsWith(a, b + L"\\") || startsWith(b, a + L"\\") || startsWith(a, r + L"\\") || a == r) return L"It is already there."; std::error_code e; if (fs::exists(target, e) && !fs::is_empty(target, e)) return L"There is already something in " + target + L".";
    ULARGE_INTEGER free{}; if (GetDiskFreeSpaceExW(top, &free, nullptr, nullptr) && free.QuadPart < count(now.real).bytes + (500ull << 20)) return L"There isn't enough room on that drive."; return L"";
}
unsigned long long dataSize(const std::wstring& root) { return count(dataHome(root).real).bytes; }
std::wstring dataGoal(const std::wstring& root, const std::wstring& dir) { auto now = dataHome(root); if (dir.empty() || now.real.empty() || now.lost || towlower(dir[0]) == towlower(now.real[0])) return L"-"; return towlower(dir[0]) == towlower(root[0]) ? std::wstring() : dir + L"\\Data"; }
std::wstring moveNow(const std::wstring& root, const std::wstring& target, const CopyTell& tell) {
    { wchar_t w[MAX_PATH]; GetWindowsDirectoryW(w, MAX_PATH); SetCurrentDirectoryW(w); }   // whoever stands in a folder keeps it from being moved, and that may be this program
    auto now = dataHome(root); std::wstring why = moveProblem(root, target), to = target.empty() ? root + L".back" : target; bool ready = false; for (int i = 0; why.empty() && i < 80 && !(ready = idle(now.real)); i++) Sleep(250); if (why.empty() && !ready) why = L"Another program still uses Peek's folder.";
    if (why.empty() && target.empty()) erase(to);
    if (why.empty()) { auto was = count(now.real); bool stopped = false; bool whole = was.files && ownFolder(to) && (tell ? copyTree(now.real, to, was, [&](const CopyNow& n) { stopped = !tell(n); return !stopped; }) : copyAll(now.real, to)) && count(to) == was; if (!whole) { why = stopped ? L"Stopped." : L"Copying didn't finish."; erase(to); } }
    if (why.empty()) {   // the copy is whole. The old one is only renamed, so a failure here can be taken back
        auto old = root + L".old-" + std::to_wstring(GetTickCount64()); bool ok = now.moved ? RemoveDirectoryW(root.c_str()) != 0 : rename(root, old);
        if (ok) { ok = target.empty() ? MoveFileExW(to.c_str(), root.c_str(), 0) != 0 : point(root, to); if (!ok) { if (now.moved) point(root, now.real); else MoveFileExW(old.c_str(), root.c_str(), 0); } }
        if (!ok) { why = L"Windows didn't let Peek put its folder in place."; erase(to); } else writeFile(root + L"\\moved.txt", toUtf8((now.moved ? now.real : old) + L"\n" + (target.empty() ? root : to)));
    }
    return why;
}
int moveData(const std::wstring& root, const std::wstring& target, DWORD after) {
    OleInitialize(nullptr); if (after) if (HANDLE was = OpenProcess(SYNCHRONIZE, FALSE, after)) { WaitForSingleObject(was, 20000); CloseHandle(was); }
    auto why = moveNow(root, target); if (!why.empty()) writeFile(root + L"\\move-failed.txt", toUtf8(why)); openPeek(root, L"", {}, false, false, true); OleUninitialize(); return why.empty() ? 0 : 1;
}
void sweepMoved(const std::wstring& root) {
    std::string s; if (!readFile(root + L"\\moved.txt", s)) return; auto old = trim(split(toWide(s), L'\n')[0]); auto now = dataHome(root); auto l = lower(old); std::error_code e;
    // Only a copy Peek made itself: its own name beside the old place, or a folder that holds Peek's version file, and never the one in use
    if (old.size() > 6 && l != lower(root) && l != lower(now.real) && !now.lost && (startsWith(l, lower(root) + L".old-") || fs::exists(fs::path(old) / L"version.txt", e))) { erase(old); auto up = old.substr(0, old.find_last_of(L'\\')); if (lower(up.substr(up.find_last_of(L'\\') + 1)) == L"peek") RemoveDirectoryW(up.c_str()); /* only when nothing else is in it */ } DeleteFileW((root + L"\\moved.txt").c_str());
}
