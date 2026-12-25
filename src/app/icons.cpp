#include "app/icons.h"
#include "browser/address.h"
#include "common/text.h"
#include <algorithm>

std::wstring Icons::file(const std::wstring& url) const {
    std::wstring o = originOf(url); if (o.empty() || folder_.empty()) return L"";
    unsigned long long h = 1469598103934665603ull; for (wchar_t c : o) h = (h ^ c) * 1099511628211ull; wchar_t b[24]; swprintf_s(b, L"%016llx.png", h); return folder_ + L"\\" + b;
}
void Icons::open(const std::wstring& folder) {
    folder_ = folder; CreateDirectoryW(folder.c_str(), nullptr); std::vector<std::pair<ULONGLONG, std::wstring>> all; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((folder + L"\\*.png").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) { do all.push_back({ (ULONGLONG)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime, f.cFileName }); while (FindNextFileW(h, &f)); FindClose(h); }
    if (all.size() > 400) { std::sort(all.begin(), all.end()); for (size_t i = 0; i < all.size() - 300; i++) DeleteFileW((folder + L"\\" + all[i].second).c_str()); }
}
// Peek's own pages, and files on this PC, have theirs inside the program: the number of a resource, or 0.
static int built(const std::wstring& url) {
    if (startsWith(url, L"peek://")) { auto n = url.substr(7); n = n.substr(0, n.find_first_of(L"/?#")); int i = 60; for (auto p : { L"home", L"shield", L"settings", L"accounts", L"monitoring", L"extensions", L"downloads", L"log", L"about", L"agents" }) { if (n == p) return i; i++; } return n == L"history" ? 85 : n == L"bookmarks" ? 86 : n == L"split" ? 60 : n == L"games" ? 89 : n == L"extras" || n == L"ambient" ? 101 : n == L"shortcuts" || n == L"run" ? 114 : n == L"import" || n == L"welcome" ? 60 : 0; }
    if (!startsWith(lower(url), L"file:")) return 0; auto k = viewKind(url), p = lower(url.substr(0, url.find_first_of(L"?#"))); auto ends = [&](const std::wstring& e) { return p.size() > e.size() && p.compare(p.size() - e.size(), e.size(), e) == 0; };
    if (k == L"comic") k = L"book"; if (ends(L".pdf")) k = L"pdf"; if (k == L"text") for (auto e : { L".json", L".xml", L".yaml", L".yml", L".toml", L".csv" }) if (ends(e)) k = L"data";
    int i = 70; for (auto n : { L"web", L"pdf", L"picture", L"video", L"sound", L"text", L"data", L"markdown", L"book" }) { if (k == n) return i; i++; } return 0;
}
static std::string inside(int id) { HRSRC f = id ? FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA) : nullptr; return f ? std::string((const char*)LockResource(LoadResource(nullptr, f)), SizeofResource(nullptr, f)) : ""; }
Picture Icons::of(const std::wstring& url) {
    if (int id = built(url)) { auto key = L"#" + std::to_wstring(id); if (auto k = known_.find(key); k != known_.end()) return k->second; auto s = inside(id); return known_[key] = loadPicture(std::vector<BYTE>(s.begin(), s.end())); }
    auto f = file(url); if (f.empty()) return nullptr; if (auto k = known_.find(f); k != known_.end()) return k->second;
    std::string s; Picture p; if (!readFile(f, s)) for (auto w : { L"www.", L"m." }) { auto at = url.find(L"://"); if (at == std::wstring::npos) break; auto n = std::wstring(w); auto other = url.compare(at + 3, n.size(), n) == 0 ? url.substr(0, at + 3) + url.substr(at + 3 + n.size()) : url.substr(0, at + 3) + n + url.substr(at + 3); if (readFile(file(other), s)) break; }   // the same site, seen under its other name
    if (!s.empty() && s.size() < 1 << 20) p = loadPicture(std::vector<BYTE>(s.begin(), s.end())); size_[f] = s.size(); return known_[f] = p;
}
void Icons::keep(const std::wstring& url, const std::vector<BYTE>& png) {
    auto f = file(url); if (f.empty() || png.empty() || png.size() > 256 * 1024) return; Picture p = loadPicture(png); if (!p) return;
    bool same = known_.count(f) && known_[f] && size_[f] == png.size(); known_[f] = p; size_[f] = png.size(); if (!same) writeFile(f, std::string(png.begin(), png.end()));
}
std::string Icons::png(const std::wstring& url) const { if (int id = built(url)) return inside(id); std::string s; auto f = file(url); if (!f.empty()) readFile(f, s); return s; }
std::wstring Icons::shortcutIcon(const std::wstring& url) const {
    auto s = png(url); if (s.size() < 33 || s.size() > 1 << 20 || s.compare(1, 3, "PNG")) return L""; auto f = file(url); f = f.substr(0, f.size() - 3) + L"ico";
    unsigned n = (unsigned)s.size(); std::string h("\0\0\1\0\1\0", 6); h += s[19]; h += s[23]; h += std::string("\0\0\1\0\x20\0", 6);   // one picture; its size sits in the PNG's own header
    for (int i = 0; i < 4; i++) h += (char)(n >> 8 * i & 255); h += std::string("\x16\0\0\0", 4); return writeFile(f, h + s) ? f : L"";
}
