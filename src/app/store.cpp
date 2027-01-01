#include "app/store.h"
#include "browser/address.h"
#include "common/text.h"
#include <algorithm>
static std::vector<Page> pages(const std::wstring& path) {
    std::vector<Page> r; std::string s; if (!readFile(path, s)) return r;
    for (auto& l : split(toWide(s), L'\n')) { auto f = split(l, L'\t'); if (f.size() >= 2) r.push_back({ f[0], f[1] }); }
    return r;
}
// "window  x y w h max active [main]" starts each window; its tabs follow. 0.1.0 wrote one window as "active  n".
static std::vector<SavedWindow> windows(const std::wstring& path) {
    std::vector<SavedWindow> r; std::string s; if (!readFile(path, s)) return r;
    for (auto& l : split(toWide(s), L'\n')) {
        auto f = split(l, L'\t'); if (f.size() < 2) continue;
        if (f[0] == L"active") { r.emplace_back(); r.back().active = _wtoi(f[1].c_str()); }
        else if (f[0] == L"window" && f.size() >= 7) { SavedWindow w; w.x = _wtoi(f[1].c_str()); w.y = _wtoi(f[2].c_str()); w.w = _wtoi(f[3].c_str()); w.h = _wtoi(f[4].c_str()); w.max = f[5] == L"1"; w.active = _wtoi(f[6].c_str()); w.main = f.size() > 7 && f[7] == L"main"; r.push_back(w); }
        else { if (r.empty()) r.emplace_back(); r.back().tabs.push_back({ f[0], f[1], f.size() > 2 && f[2] == L"pin", f.size() > 2 && f[2].size() > 1 && f[2][0] == L'g' ? _wtoi(f[2].c_str() + 1) : 0, f.back() == L"private" && f.size() > 2 }); auto& p = r.back().tabs.back(); for (auto& k : f) if (int n = 0, side = 0, part = 0; startsWith(k, L"split:") && swscanf_s(k.c_str(), L"split:%d:%d:%d", &n, &side, &part) == 3 && n > 0) { p.beside = n; p.right = side == 1; p.part = std::clamp(part, 200, 800) / 1000.f; } else if (startsWith(k, L"away:") && swscanf_s(k.c_str(), L"away:%d:%d", &n, &side) == 2 && n >= 0) { p.away = n; p.awayGroup = side; } }
    }
    return r;
}
static std::string lines(const std::vector<Page>& v) {
    std::wstring s; for (auto& p : v) { std::wstring t = p.title; for (auto& c : t) if (c < 32) c = L' '; s += p.url + L"\t" + t + (p.pinned ? std::wstring(L"\tpin") : p.group ? L"\tg" + std::to_wstring(p.group) : L"") + (p.beside ? L"\tsplit:" + std::to_wstring(p.beside) + (p.right ? L":1:" : L":0:") + std::to_wstring((int)(p.part * 1000 + .5f)) : L"") + (p.away >= 0 ? L"\taway:" + std::to_wstring(p.away) + L":" + std::to_wstring(p.awayGroup) : L"") + (p.priv ? L"\tprivate" : L"") + L"\n"; } return toUtf8(s);
}
Group* Store::group(int id) const { for (auto& g : groups) if (id && g->id == id) return g.get(); return nullptr; }
Group* Store::addGroup() {
    auto g = std::make_shared<Group>(); std::vector<int> used(8, 0); for (auto& o : groups) { g->id = std::max(g->id, o->id); used[((o->color % 8) + 8) % 8]++; }
    g->id++; g->color = (int)(std::min_element(used.begin(), used.end()) - used.begin()); g->open = true; groups.push_back(g); return g.get();
}
// "group  id color folded open name" starts each one; its tabs follow.
void Store::saveGroups() {
    std::wstring s; for (auto& g : groups) { std::wstring n = g->name; for (auto& c : n) if (c < 32) c = L' '; s += L"group\t" + std::to_wstring(g->id) + L"\t" + std::to_wstring(g->color) + L"\t" + (g->folded ? L"1" : L"0") + L"\t" + (g->open ? L"1" : L"0") + L"\t" + n + L"\n" + toWide(lines(g->tabs)); }
    saveLater(folder + L"\\groups.txt", toUtf8(s));
}
void Store::load(const std::wstring& dir) {
    folder = dir; recent = pages(dir + L"\\recent.txt"); session = windows(dir + L"\\session.txt");
    std::string s; if (readFile(dir + L"\\downloads.txt", s)) for (auto& l : split(toWide(s), L'\n')) if (!l.empty()) downloads.push_back(std::make_shared<Saved>(savedFrom(l)));
    if (readFile(dir + L"\\groups.txt", s)) for (auto& l : split(toWide(s), L'\n')) {
        auto f = split(l, L'\t'); if (f.size() < 2) continue;
        if (f[0] == L"group" && f.size() >= 6) { auto g = std::make_shared<Group>(); g->id = _wtoi(f[1].c_str()); g->color = _wtoi(f[2].c_str()); g->folded = f[3] == L"1"; g->open = f[4] == L"1"; g->name = f[5]; if (g->id > 0 && !group(g->id)) groups.push_back(g); }
        else if (!groups.empty()) groups.back()->tabs.push_back({ f[0], f[1], false, groups.back()->id });
    }
    if (readFile(dir + L"\\sites.txt", s)) for (auto& l : split(toWide(s), L'\n')) if (!l.empty()) origins.insert(l);
    if (readFile(dir + L"\\window.txt", s)) for (auto& l : split(toWide(s), L'\n')) { size_t e = l.find(L'='); if (e != std::wstring::npos) number[l.substr(0, e)] = _wtoi(l.c_str() + e + 1); }
}
bool Store::sawOrigin(const std::wstring& url) { auto o = originOf(url); return !o.empty() && origins.insert(o).second; }
void Store::saveOrigins() { std::wstring s; for (auto& o : origins) s += o + L"\n"; saveLater(folder + L"\\sites.txt", toUtf8(s)); }
void Store::visited(const Page& p) {
    if (p.url.empty() || p.url.size() > 4000 || startsWith(p.url, L"about:") || startsWith(p.url, L"data:") || startsWith(p.url, L"chrome-extension:") || startsWith(p.url, L"peek:")) return;
    recent.erase(std::remove_if(recent.begin(), recent.end(), [&](auto& r) { return samePage(r.url, p.url); }), recent.end());
    recent.insert(recent.begin(), p); if (recent.size() > 50) recent.resize(50);
}
static std::string windowLines(const std::vector<SavedWindow>& all) {
    std::string s; for (auto& w : all) { s += "window\t" + std::to_string(w.x) + "\t" + std::to_string(w.y) + "\t" + std::to_string(w.w) + "\t" + std::to_string(w.h) + "\t" + (w.max ? "1" : "0") + "\t" + std::to_string(w.active) + (w.main ? "\tmain" : "") + "\n" + lines(w.tabs); }
    return s;
}
void Store::saveSession(const std::vector<SavedWindow>& all) { saveLater(folder + L"\\session.txt", windowLines(all)); }
// The last five side windows that were closed, so they can still come back after a restart.
void Store::saveClosed(const std::vector<Closed>& all) { std::vector<SavedWindow> w; for (auto& c : all) if (c.window) w.push_back(*c.window); if (w.size() > 5) w.erase(w.begin(), w.end() - 5); saveLater(folder + L"\\closed.txt", windowLines(w)); }
std::vector<SavedWindow> Store::closedWindows() const { return windows(folder + L"\\closed.txt"); }
void Saved::cameFrom(const std::wstring& kind, const std::wstring& url) {
    if (url.size() > 3000 || (!startsWith(url, L"http://") && !startsWith(url, L"https://"))) return; for (wchar_t c : url) if (c < 33) return;
    if (from.size() < 6 && std::none_of(from.begin(), from.end(), [&](auto& s) { return s.url == url; })) from.push_back({ kind, url });
}
std::wstring savedLine(const Saved& d) { auto s = d.path; for (auto& f : d.from) s += L"\t" + f.kind + L"\t" + f.url; if (d.at) s += L"\tat\t" + std::to_wstring(d.at); if (d.state == 2) s += L"\tst\t2"; return s; }
Saved savedFrom(const std::wstring& line) { auto f = split(line, L'\t'); Saved d; if (f.empty()) return d; d.path = f[0]; d.state = d.path.size() > 1 && d.path[1] == L':' ? 1 : 3; for (size_t i = 1; i + 1 < f.size(); i += 2) if (f[i] == L"at") d.at = _wtoll(f[i + 1].c_str()); else if (f[i] == L"st") d.state = 2; else d.cameFrom(f[i], f[i + 1]); return d; }
void Store::saveDownloads() {
    if (downloads.size() > 6000) downloads.resize(6000);
    std::wstring s; for (auto& d : downloads) if (d->state && !d->secret && !d->path.empty()) s += savedLine(*d) + L"\n"; saveLater(folder + L"\\downloads.txt", toUtf8(s));
}
void Store::saveRecent() { saveLater(folder + L"\\recent.txt", lines(recent)); }
void Store::saveNumbers() { std::string s; for (auto& [k, v] : number) s += toUtf8(k) + "=" + std::to_string(v) + "\n"; saveLater(folder + L"\\window.txt", s); }
