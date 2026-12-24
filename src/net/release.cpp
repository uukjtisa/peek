#include "net/release.h"
#include "common/text.h"
#include <cwctype>

int compareVersions(const std::wstring& a, const std::wstring& b) {
    auto parts = [](std::wstring s) { if (!s.empty() && (s[0] == L'v' || s[0] == L'V')) s.erase(0, 1); return split(s, L'.'); }; auto x = parts(a), y = parts(b);
    for (size_t i = 0; i < 4; i++) { int p = i < x.size() ? _wtoi(x[i].c_str()) : 0, q = i < y.size() ? _wtoi(y[i].c_str()) : 0; if (p != q) return p < q ? -1 : 1; } return 0;
}
bool readRelease(const std::string& json, Release& o) {
    Json j; if (!Json::parse(json, j) || j[L"draft"].flag || j[L"prerelease"].flag) return false; const std::wstring home = L"https://github.com/uukjtisa/peek/releases/";
    std::wstring v = j[L"tag_name"].text; if (!v.empty() && v[0] == L'v') v.erase(0, 1); if (v.empty() || v.size() > 20) return false; for (wchar_t c : v) if (!iswdigit(c) && c != L'.') return false;
    o.version = v; o.page = j[L"html_url"].text; if (!startsWith(o.page, home)) return false;
    for (auto& a : j[L"assets"].items) if (a[L"name"].text == L"peek.exe") {
        o.url = a[L"browser_download_url"].text; o.size = (long long)a[L"size"].number; auto d = a[L"digest"].text; if (!startsWith(d, L"sha256:") || d.size() != 71 || !startsWith(o.url, home) || o.size < 100000 || o.size > 200000000) return false;
        o.sha256 = lower(d.substr(7)); o.parts.clear();
        for (auto& p : j[L"parts"].items) {   // one that can't be trusted is left out, and never holds back the browser itself
            ReleasePart k{ p[L"name"].text, p[L"url"].text, L"", (long long)p[L"size"].number }; auto f = p[L"digest"].text; if (k.name.empty() || k.name.size() > 30 || k.name.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz") != std::wstring::npos || !startsWith(f, L"sha256:") || f.size() != 71 || f.find_first_not_of(L"0123456789abcdef", 7) != std::wstring::npos || !startsWith(k.url, home) || k.size < 20 || k.size > 200000000) continue;
            k.sha256 = f.substr(7); o.parts.push_back(std::move(k)); }
        return true; }
    return false;
}
