#include "app/store.h"
#include "browser/address.h"
#include "common/text.h"
#include <algorithm>
static std::vector<Page> pages(const std::wstring& path) {
    std::vector<Page> r; std::string s; if (!readFile(path, s)) return r;
    for (auto& l : split(toWide(s), L'\n')) { auto f = split(l, L'\t'); if (f.size() >= 2) r.push_back({ f[0], f[1] }); }
    return r;
}
// "window  x y w h max active" starts each window; its tabs follow. 0.1.0 wrote one window as "active  n".
static std::vector<SavedWindow> windows(const std::wstring& path) {
    std::vector<SavedWindow> r; std::string s; if (!readFile(path, s)) return r;
    for (auto& l : split(toWide(s), L'\n')) {
        auto f = split(l, L'\t'); if (f.size() < 2) continue;
        if (f[0] == L"active") { r.emplace_back(); r.back().active = _wtoi(f[1].c_str()); }
        else if (f[0] == L"window" && f.size() >= 7) { SavedWindow w; w.x = _wtoi(f[1].c_str()); w.y = _wtoi(f[2].c_str()); w.w = _wtoi(f[3].c_str()); w.h = _wtoi(f[4].c_str()); w.max = f[5] == L"1"; w.active = _wtoi(f[6].c_str()); r.push_back(w); }
        else { if (r.empty()) r.emplace_back(); r.back().tabs.push_back({ f[0], f[1], f.size() > 2 && f[2] == L"pin" }); }
    }
    return r;
}
static std::string lines(const std::vector<Page>& v) {
    std::wstring s; for (auto& p : v) { std::wstring t = p.title; for (auto& c : t) if (c < 32) c = L' '; s += p.url + L"\t" + t + (p.pinned ? L"\tpin" : L"") + L"\n"; } return toUtf8(s);
}
void Store::load(const std::wstring& dir) {
    folder = dir; recent = pages(dir + L"\\recent.txt"); session = windows(dir + L"\\session.txt");
    std::string s; if (readFile(dir + L"\\downloads.txt", s)) for (auto& l : split(toWide(s), L'\n')) if (!l.empty()) downloads.push_back(std::make_shared<Saved>(Saved{ l, 1 }));
    if (readFile(dir + L"\\sites.txt", s)) for (auto& l : split(toWide(s), L'\n')) if (!l.empty()) origins.insert(l);
    if (readFile(dir + L"\\window.txt", s)) for (auto& l : split(toWide(s), L'\n')) { size_t e = l.find(L'='); if (e != std::wstring::npos) number[l.substr(0, e)] = _wtoi(l.c_str() + e + 1); }
}
bool Store::sawOrigin(const std::wstring& url) { auto o = originOf(url); return !o.empty() && origins.insert(o).second; }
void Store::saveOrigins() { std::wstring s; for (auto& o : origins) s += o + L"\n"; writeFile(folder + L"\\sites.txt", toUtf8(s)); }
void Store::visited(const Page& p) {
    if (p.url.empty() || p.url.size() > 4000 || startsWith(p.url, L"about:") || startsWith(p.url, L"data:") || startsWith(p.url, L"chrome-extension:") || startsWith(p.url, L"peek:")) return;
    recent.erase(std::remove_if(recent.begin(), recent.end(), [&](auto& r) { return samePage(r.url, p.url); }), recent.end());
    recent.insert(recent.begin(), p); if (recent.size() > 50) recent.resize(50);
}
void Store::saveSession(const std::vector<SavedWindow>& all) {
    std::string s; for (auto& w : all) { s += "window\t" + std::to_string(w.x) + "\t" + std::to_string(w.y) + "\t" + std::to_string(w.w) + "\t" + std::to_string(w.h) + "\t" + (w.max ? "1" : "0") + "\t" + std::to_string(w.active) + "\n" + lines(w.tabs); }
    writeFile(folder + L"\\session.txt", s);
}
void Store::saveDownloads() {
    if (downloads.size() > 100) downloads.resize(100);
    std::wstring s; for (auto& d : downloads) if (d->state == 1) s += d->path + L"\n"; writeFile(folder + L"\\downloads.txt", toUtf8(s));
}
void Store::saveRecent() { writeFile(folder + L"\\recent.txt", lines(recent)); }
void Store::saveNumbers() { std::string s; for (auto& [k, v] : number) s += toUtf8(k) + "=" + std::to_string(v) + "\n"; writeFile(folder + L"\\window.txt", s); }
