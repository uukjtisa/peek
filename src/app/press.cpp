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
