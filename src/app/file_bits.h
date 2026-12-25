// The parts of a file's name, and its time as text (a number that long doesn't fit in a page's own numbers).
#pragma once
#include <windows.h>
#include <wincrypt.h>
#include <windows.h>
#include <string>
namespace files {
inline std::wstring nameOf(const std::wstring& p) { return p.substr(p.find_last_of(L'\\') + 1); }
inline std::wstring folderOf(const std::wstring& p) { auto i = p.find_last_of(L'\\'); auto d = i == std::wstring::npos ? L"" : p.substr(0, i); return d.size() == 2 && d[1] == L':' ? d + L"\\" : d; }
inline std::wstring inFolder(const std::wstring& dir, const std::wstring& name) { return dir + (!dir.empty() && dir.back() == L'\\' ? L"" : L"\\") + name; }
inline std::wstring stem(const std::wstring& n) { auto i = n.find_last_of(L'.'); return i == std::wstring::npos ? n : n.substr(0, i); }
inline bool there(const std::wstring& p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
inline std::wstring stamp(const std::wstring& path, unsigned long long* size = nullptr) { WIN32_FILE_ATTRIBUTE_DATA d; if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &d)) return L"0"; if (size) *size = (unsigned long long)d.nFileSizeHigh << 32 | d.nFileSizeLow; return std::to_wstring((unsigned long long)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime); }
inline std::string bytes(const std::wstring& in) { DWORD n = 0; if (!CryptStringToBinaryW(in.c_str(), (DWORD)in.size(), CRYPT_STRING_BASE64, nullptr, &n, nullptr, nullptr)) return ""; std::string o(n, 0); CryptStringToBinaryW(in.c_str(), (DWORD)in.size(), CRYPT_STRING_BASE64, (BYTE*)o.data(), &n, nullptr, nullptr); o.resize(n); return o; }   // from base64
}
