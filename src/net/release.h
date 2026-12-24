// What GitHub says about the newest Peek. No Windows calls, so it can be tested.
#pragma once
#include <string>
#include <vector>

struct ReleasePart { std::wstring name, url, sha256; long long size = 0; };
struct Release { std::wstring version, page, url, sha256; long long size = 0; std::vector<ReleasePart> parts; };   // url and sha256: of peek.exe
int compareVersions(const std::wstring& a, const std::wstring& b);                 // below, at or above zero; "v" in front is fine
// False unless the answer is a finished release with a peek.exe whose fingerprint GitHub gives. Only addresses of Peek's own repository count.
bool readRelease(const std::string& json, Release& out);
