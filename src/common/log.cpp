#include "common/log.h"
#include "common/text.h"
#include <windows.h>
#include <algorithm>
#include <cwctype>
#include <map>
#include <vector>

namespace {
std::wstring dir, name; HANDLE file = INVALID_HANDLE_VALUE; SRWLOCK lock = SRWLOCK_INIT; size_t written = 0; bool bad = false; std::string mine;   // mine: this run's text, so its page never waits for a disk. kMost at the most, usually a few dozen KB
constexpr size_t kMost = 6u << 20; constexpr int kRuns = 10;
const char kBye[] = "-- closed normally --";
std::wstring home() { wchar_t b[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"USERPROFILE", b, MAX_PATH); return n && n < MAX_PATH ? b : L""; }
void put(const std::string& s) { mine += s; if (file != INVALID_HANDLE_VALUE) runLater([s] { DWORD n; WriteFile(file, s.data(), (DWORD)s.size(), &n, nullptr); }); }   // behind the window, in order
}
std::wstring logFolder() { return dir; }
std::wstring logName() { return name; }
std::vector<std::wstring> logRuns() {
    std::vector<std::wstring> r; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\peek-*.log").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) { do r.push_back(f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); }
    std::sort(r.rbegin(), r.rend()); return r;
}
std::string logRead(const std::wstring& n) {
    auto all = logRuns(); std::string s; if (std::find(all.begin(), all.end(), n) == all.end()) return s;
    if (n == name) { AcquireSRWLockShared(&lock); s = mine; ReleaseSRWLockShared(&lock); return s; } readFile(dir + L"\\" + n, s); return s;
}
void logStart(const std::wstring& folder) {
    dir = folder; CreateDirectoryW(dir.c_str(), nullptr); auto old = logRuns();
    if (!old.empty()) { auto s = logRead(old[0]); bad = !s.empty() && s.find(kBye, s.size() > 40000 ? s.size() - 40000 : 0) == std::string::npos; }
    for (size_t i = kRuns - 1; i < old.size(); i++) DeleteFileW((dir + L"\\" + old[i]).c_str());
    SYSTEMTIME t; GetLocalTime(&t); wchar_t b[64]; swprintf_s(b, L"peek-%04d-%02d-%02d-%02d%02d%02d.log", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); name = b;
    file = CreateFileW((dir + L"\\" + name).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS, 0, nullptr);
}
bool logEndedBadly() { return bad; }
void logGoodbye() { logLine(Level::Info, "peek", toWide(kBye)); }
void logDeleteOld() { for (auto& n : logRuns()) if (n != name) DeleteFileW((dir + L"\\" + n).c_str()); }
void logLine(Level level, const char* area, const std::wstring& text) {
    std::wstring clean = text; for (auto& c : clean) if (c < 32) c = L' ';
    static const std::wstring me = home(); if (!me.empty()) for (size_t i; (i = lower(clean).find(lower(me))) != std::wstring::npos;) clean.replace(i, me.size(), L"%USERPROFILE%");
    SYSTEMTIME t; GetLocalTime(&t); char b[64]; sprintf_s(b, "%02d:%02d:%02d.%03d %s %-9s ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, level == Level::Fail ? "FAIL" : level == Level::Warn ? "warn" : "    ", area);
    std::string line = b + toUtf8(clean) + "\r\n";
    AcquireSRWLockExclusive(&lock);
    if (written < kMost) { written += line.size(); put(line); if (written >= kMost) put("-- this log is full; Peek goes on without it --\r\n"); }   // a crash waits for what is still on its way, see main
    ReleaseSRWLockExclusive(&lock);
}
std::wstring logUrl(const std::wstring& url) {
    std::wstring u = url.substr(0, url.find_first_of(L"?#")); std::wstring low = lower(u);
    if (startsWith(low, L"data:") || startsWith(low, L"blob:") || startsWith(low, L"javascript:")) return L"<" + low.substr(0, low.find(L':') + 1) + L">";
    size_t host = u.find(L"://"); if (host == std::wstring::npos) return L"<" + u.substr(0, 40) + L">";
    size_t slash = u.find(L'/', host + 3); std::wstring head = u.substr(0, slash), out;
    size_t at = head.rfind(L'@'); if (at != std::wstring::npos && at > host) head = head.substr(0, host + 3) + head.substr(at + 1);   // name:password@
    if (slash != std::wstring::npos) for (auto& part : split(u.substr(slash + 1), L'/')) {
        int digits = 0; for (auto c : part) digits += iswdigit(c) != 0;
        out += L"/" + (part.size() >= 20 && digits >= 3 && !startsWith(low, L"file:") ? std::wstring(L"~") : part);   // a long code is likely a key
    }
    return L"<" + head + out + L">";
}
std::wstring logMask(const std::wstring& s) {
    std::map<std::wstring, int> sites, files; std::wstring o;
    for (size_t i = 0; i < s.size();) {
        size_t end = s[i] == L'<' ? s.find(L'>', i) : std::wstring::npos;
        if (end == std::wstring::npos || s.find(L'\n', i) < end) { o += s[i++]; continue; }
        std::wstring u = s.substr(i + 1, end - i - 1); size_t h = u.find(L"://"); i = end + 1;
        if (h == std::wstring::npos) { o += L"<" + u + L">"; continue; }
        std::wstring scheme = lower(u.substr(0, h));
        if (scheme == L"file") { size_t dot = u.rfind(L'.'), sl = u.rfind(L'/'); auto& n = files[lower(u)]; if (!n) n = (int)files.size(); o += L"<file-" + std::to_wstring(n) + (dot != std::wstring::npos && dot > sl && u.size() - dot < 7 ? u.substr(dot) : L"") + L">"; }
        else if (scheme == L"http" || scheme == L"https") {
            std::wstring host = lower(u.substr(h + 3, u.find(L'/', h + 3) - h - 3)); bool local = startsWith(host, L"127.0.0.1") || startsWith(host, L"localhost");
            auto& n = sites[host]; if (!n) n = (int)sites.size(); o += L"<" + scheme + L"://" + (local ? host : L"site-" + std::to_wstring(n)) + L">";
        } else o += L"<" + u + L">";
    }
    return o;
}
int sinceLaunch() { FILETIME a, b, c, d, now; GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d); GetSystemTimePreciseAsFileTime(&now); auto n = [](FILETIME f) { return (long long)f.dwHighDateTime << 32 | f.dwLowDateTime; }; return (int)((n(now) - n(a)) / 10000); }
static std::vector<std::pair<const char*, int>> marks; static int lastMark = 0;
void step(const char* name) { int n = sinceLaunch(); if (marks.size() < 80) marks.push_back({ name, n - lastMark }); lastMark = n; }
std::wstring steps() { std::wstring o; for (auto& [n, ms] : marks) if (ms > 0) o += (o.empty() ? L"" : L", ") + std::wstring(n, n + strlen(n)) + L" " + std::to_wstring(ms); marks.clear(); return o; }
