#include "app/press.h"
#include <filesystem>
#include <windows.h>
#include <winioctl.h>
namespace fs = std::filesystem;

long long roomOf(const std::wstring& path) { DWORD hi = 0; DWORD lo = GetCompressedFileSizeW(path.c_str(), &hi); return lo == INVALID_FILE_SIZE && GetLastError() ? -1 : (long long)hi << 32 | lo; }
bool pressFile(const std::wstring& path, bool tight) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
    struct { WOF_EXTERNAL_INFO wof; FILE_PROVIDER_EXTERNAL_INFO_V1 file; } d{ { WOF_CURRENT_VERSION, WOF_PROVIDER_FILE }, { FILE_PROVIDER_CURRENT_VERSION, (ULONG)(tight ? FILE_PROVIDER_COMPRESSION_LZX : FILE_PROVIDER_COMPRESSION_XPRESS16K), 0 } }, was{}; DWORD n = 0;
    bool ok = DeviceIoControl(f, FSCTL_GET_EXTERNAL_BACKING, nullptr, 0, &was, sizeof was, &n, nullptr) != 0;   // already done
    if (!ok) ok = DeviceIoControl(f, FSCTL_SET_EXTERNAL_BACKING, &d, sizeof d, nullptr, 0, &n, nullptr) != 0; CloseHandle(f); return ok;   // a drive that can't (FAT, network) simply says no
}
long long pressFolder(const std::wstring& dir) {
    long long won = 0; std::error_code e; for (fs::recursive_directory_iterator i(dir, fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) {
        if (!i->is_regular_file(e)) continue; auto size = (long long)i->file_size(e); if (size < 8192) continue; auto p = i->path().wstring(); auto had = roomOf(p); if (had < 0 || had < size * 9 / 10) continue; if (pressFile(p, true)) if (auto now = roomOf(p); now >= 0 && now < had) won += had - now; }
    return won;
}
std::pair<long long, long long> folderRoom(const std::wstring& dir) {
    long long size = 0, room = 0; std::error_code e; for (fs::recursive_directory_iterator i(dir, fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) { std::error_code x; if (!i->is_regular_file(x)) continue; auto n = (long long)i->file_size(x), r = roomOf(i->path().wstring()); if (x) continue; size += n; room += r < 0 ? n : r; }
    return { size, room };
}
static bool mark(const std::wstring& path, bool folder) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, folder ? FILE_FLAG_BACKUP_SEMANTICS : 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false;   // in use just now: it stays as it is
    FILETIME a, b, c; bool times = !folder && GetFileTime(f, &a, &b, &c); USHORT how = COMPRESSION_FORMAT_DEFAULT; DWORD n = 0; bool ok = DeviceIoControl(f, FSCTL_SET_COMPRESSION, &how, sizeof how, nullptr, 0, &n, nullptr) != 0; if (times) SetFileTime(f, nullptr, &b, &c); CloseHandle(f); return ok;
}
long long packFolders(const std::vector<std::wstring>& dirs, const std::atomic<bool>& stop, std::function<void(int)> percent) {
    std::vector<std::pair<std::wstring, long long>> files; long long all = 0, at = 0, won = 0;
    for (auto& d : dirs) { if (stop) return 0; if (GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES || !mark(d, true)) continue; std::error_code e; for (fs::recursive_directory_iterator i(d, fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) { std::error_code x; auto p = i->path().wstring(); if (i->is_directory(x)) { mark(p, true); continue; } auto n = (long long)i->file_size(x); if (x || n < 8192 || (GetFileAttributesW(p.c_str()) & FILE_ATTRIBUTE_COMPRESSED)) continue; files.push_back({ p, n }); all += n; } }
    for (auto& [p, n] : files) { if (stop) break; auto had = roomOf(p); if (had >= n * 9 / 10 && mark(p, false)) if (auto now = roomOf(p); now >= 0 && now < had) won += had - now; at += n; if (percent && all) percent((int)(at * 100 / all)); }
    return won;
}
