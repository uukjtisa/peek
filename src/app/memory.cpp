#include "app/memory.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/flyout.h"
#include <algorithm>
#include <commdlg.h>
#include <ctime>
#include <filesystem>
#include <shlobj.h>

static long long nowIs() { return (long long)time(nullptr); }
static const int kDays[] = { 90, 30, 365, 0, -1 };   // what "Keep history for" offers; the first is the start
static const wchar_t* yes(bool b) { return b ? L"true" : L"false"; }
void Memory::begin() { int d = s_.guest() ? -1 : kDays[std::clamp(s_.store.number[L"histdays"], 0, 4)]; past_.load(s_.guest() ? L"" : s_.data + L"\\history.txt", d, nowIs()); marks_.load(s_.data + L"\\bookmarks.json"); for (auto& w : s_.windows) w->marksChanged(); }
void Memory::flush() { past_.flush(); }
void Memory::visited(const TabRef& t) { if (t->secret || t->home || (t->win && t->win->floating())) return; bool typed = t->typed; t->typed = false; if (t->kept == t->url && !typed) { past_.retitle(t->url, t->title); return; } t->kept = t->url; past_.add(t->url, t->title, typed, nowIs()); }
void Memory::named(const TabRef& t) { if (t->secret || t->home) return; if (t->kept != t->url && !t->loading) visited(t); else if (t->kept == t->url) past_.retitle(t->url, t->title); }
Offers Memory::offers(const std::wstring& typed) const {
    std::vector<OpenTab> tabs; for (auto& w : s_.windows) if (!w->floating()) for (int i = 0; i < w->count(); i++) { auto t = w->tab(i); if (!t->url.empty() && !t->secret && !(w.get() == s_.last && t == w->current())) tabs.push_back({ t->id, t->url, t->title }); } return offersFor(typed, past_, marks_, tabs, nowIs());
}
void Memory::forget(const std::wstring& url) {
    past_.removeUrl(url); past_.flush(); auto& r = s_.store.recent; std::erase_if(r, [&](auto& p) { return plainAddress(p.url) == plainAddress(url); }); s_.saveAll(); s_.tellHome(); tell();
}
void Memory::changedMarks() { if (!marks_.save()) s_.failed("bookmarks", L"Your bookmarks couldn't be saved", L"The disk may be full. Peek tries again with the next change.", s_.data); tell(); s_.tellHome(); for (auto& w : s_.windows) { w->marksChanged(); w->refresh(); } }
bool Memory::bar() const { auto i = s_.store.number.find(L"marksbar"); return i != s_.store.number.end() && i->second == 1; }
void Memory::clearAll() { past_.removeSince(0); past_.flush(); tell(); }

void Memory::star(Window* w, const TabRef& t, POINT at) {
    if (!canMark(t->url)) { w->say(L"This page can't be bookmarked."); return; } bool fresh = !marked(t->url); int id = marks_.add(t->url, t->title, L"", nowIs()); if (fresh) changedMarks(); auto* m = marks_.byId(id); if (!m) return;
    std::vector<Row> r; Row h; h.id = -1; h.text = fresh ? L"Bookmarked. Keep it in" : L"Kept in"; r.push_back(h); auto& f = marks_.folders();
    { Row k; k.id = 1; k.icon = 0xE734; k.text = L"No folder"; k.on = m->folder.empty(); r.push_back(k); } for (int i = 0; i < (int)f.size() && i < 14; i++) { Row k; k.id = 10 + i; k.icon = 0xE8B7; k.text = f[i]; k.on = m->folder == f[i]; r.push_back(k); }
    r.push_back({}); { Row k; k.id = 2; k.icon = 0xE728; k.text = L"All bookmarks"; k.right = s_.shortcuts.label(L"bookmarks"); r.push_back(k); } { Row k; k.id = 3; k.icon = 0xE74D; k.text = L"Remove bookmark"; r.push_back(k); }
    showMenu(w->hwnd(), 77, at, true, 250, r, [this, id](int k) { auto* m = marks_.byId(id); if (!m || k < 1) return; if (k == 2) { s_.openUrl(L"peek://bookmarks/", false); return; } if (k == 3) marks_.remove(id); else m->folder = k >= 10 && k - 10 < (int)marks_.folders().size() ? marks_.folders()[k - 10] : L""; changedMarks(); });
}

// ---- their pages ----
std::wstring Memory::historyJson() const {
    auto all = past_.find(words_, before_, shown_ + 1); bool more = (int)all.size() > shown_; if (more) all.pop_back(); std::wstring j = L"{\"history\":{\"words\":" + jsonQuote(words_) + L",\"before\":" + std::to_wstring(before_) + L",\"more\":" + yes(more) + L",\"visits\":["; bool first = true;
    for (auto& v : all) { auto p = past_.places().find(v.url); j += (first ? L"[" : L",[") + std::to_wstring(v.at) + L"," + jsonQuote(v.title) + L"," + jsonQuote(v.url) + L"," + std::to_wstring(p == past_.places().end() ? 1 : p->second.count) + L"]"; first = false; }
    j += L"],\"top\":["; first = true; for (auto& p : past_.top(40, nowIs())) { j += (first ? L"[" : L",[") + std::to_wstring(p.last) + L"," + jsonQuote(p.title) + L"," + jsonQuote(p.url) + L"," + std::to_wstring(p.count) + L"]"; first = false; }
    j += L"],\"closed\":["; first = true; for (size_t i = s_.closed.size(); i-- > 0;) { auto& c = s_.closed[i]; j += (first ? L"[" : L",[") + std::to_wstring(i) + L"," + jsonQuote(c.window ? std::to_wstring(c.window->tabs.size()) + L" tabs in a window" : c.page.title) + L"," + jsonQuote(c.window ? (c.window->tabs.empty() ? L"" : c.window->tabs[0].url) : c.page.url) + L",0]"; first = false; }
    auto d = s_.store.number.find(L"histdays"); auto a = s_.store.number.find(L"histagents"); return j + L"],\"days\":" + std::to_wstring(d == s_.store.number.end() ? 0 : d->second) + L",\"guest\":" + yes(s_.guest()) + L",\"agents\":" + yes(a != s_.store.number.end() && a->second == 1) + L"}}";
}
static const std::pair<const wchar_t*, const wchar_t*> kOthers[] = { { L"Chrome", L"Google\\Chrome\\User Data" }, { L"Edge", L"Microsoft\\Edge\\User Data" }, { L"Brave", L"BraveSoftware\\Brave-Browser\\User Data" }, { L"Vivaldi", L"Vivaldi\\User Data" } };
static std::vector<std::wstring> marksOf(const std::wstring& dir) {   // the file of each of its profiles
    std::vector<std::wstring> o; wchar_t* p = nullptr; if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) return o; std::error_code e; auto root = std::filesystem::path(p) / dir; CoTaskMemFree(p);
    for (auto& d : std::filesystem::directory_iterator(root, e)) if (d.is_directory(e)) if (auto f = d.path() / L"Bookmarks"; std::filesystem::exists(f, e)) o.push_back(f.wstring()); return o;
}
std::wstring Memory::marksJson() const {
    std::wstring j = L"{\"bookmarks\":{\"folders\":["; bool first = true; for (auto& f : marks_.folders()) { j += (first ? L"" : L",") + jsonQuote(f); first = false; }
    j += L"],\"marks\":["; first = true; for (auto& m : marks_.all()) { j += (first ? L"[" : L",[") + std::to_wstring(m.id) + L"," + jsonQuote(m.title) + L"," + jsonQuote(m.url) + L"," + jsonQuote(m.folder) + L"]"; first = false; }
    static const auto found = [] { std::vector<std::wstring> o; for (auto& [n, d] : kOthers) if (!marksOf(d).empty()) o.push_back(n); return o; }(); j += L"],\"from\":["; first = true; for (auto& n : found) { j += (first ? L"" : L",") + jsonQuote(n); first = false; }
    return j + L"],\"name\":" + jsonQuote(name_) + L",\"bar\":" + yes(bar()) + L"}}";
}
std::wstring Memory::homeMarks() const { std::wstring j = L"["; bool first = true; for (auto& m : marks_.all()) { j += (first ? L"[" : L",[") + jsonQuote(m.title) + L"," + jsonQuote(m.url) + L"," + jsonQuote(m.folder) + L"]"; first = false; } return j + L"]"; }
void Memory::tell(const Tab* only) {
    std::wstring h, b; for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) { auto t = w->tab(i); if (!t->view || (only && t.get() != only)) continue; if (startsWith(t->url, L"peek://history")) { if (h.empty()) h = historyJson(); t->view->PostWebMessageAsJson(h.c_str()); } else if (startsWith(t->url, L"peek://bookmarks")) { if (b.empty()) b = marksJson(); t->view->PostWebMessageAsJson(b.c_str()); } }
}
void Memory::import(Window* w, const std::wstring& from) {
    std::vector<Mark> got; bool read = false; std::string s; for (auto& [n, d] : kOthers) if (from == n) for (auto& f : marksOf(d)) if (readFile(f, s)) { read = true; auto m = readChromeMarks(s); got.insert(got.end(), m.begin(), m.end()); }
    if (from == L"file") { wchar_t f[MAX_PATH]{}; OPENFILENAMEW o{ sizeof o }; o.hwndOwner = w->hwnd(); o.lpstrFilter = L"Bookmarks (*.html)\0*.html;*.htm\0"; o.lpstrFile = f; o.nMaxFile = MAX_PATH; o.lpstrTitle = L"Choose the exported bookmarks"; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY; if (!GetOpenFileNameW(&o)) return; read = readFile(f, s); got = readMarksPage(s); }
    int n = marks_.take(got, nowIs()); note("bookmarks", L"brought in " + std::to_wstring(n) + L" of " + std::to_wstring(got.size())); if (n) changedMarks(); w->say(!read ? L"Those bookmarks couldn't be read." : n ? std::to_wstring(n) + (n == 1 ? L" bookmark brought in." : L" bookmarks brought in.") : got.empty() ? L"There were no bookmarks in it." : L"Peek has all of those already.");
}
int Memory::bring(std::vector<Visit> v) { auto d = s_.store.number.find(L"histdays"); int days = kDays[std::clamp(d == s_.store.number.end() ? 0 : d->second, 0, 4)]; if (days > 0) { auto oldest = nowIs() - days * 86400LL; std::erase_if(v, [&](auto& k) { return k.at < oldest; }); } int n = past_.put(std::move(v)); past_.flush(); tell(); return n; }
int Memory::bringMarks(const std::vector<Mark>& m) { int n = marks_.take(m, nowIs()); if (n) changedMarks(); return n; }
// The page says "naming" once it has the name open; until then every answer carries it, because the page may still be loading
void Memory::rename(int id, const std::wstring& folder) { name_ = folder.empty() ? std::to_wstring(id) : L"/" + folder; s_.openUrl(L"peek://bookmarks/", false); tell(); }
void Memory::asked(Tab* page, const std::wstring& what, const std::wstring& id) {
    if (!page) { if (what == L"days") { int k = std::clamp(_wtoi(id.c_str()), 0, 4); past_.setDays(s_.guest() ? -1 : kDays[k], nowIs()); } return; }
    auto* w = page->win; if (!w) return; auto two = id.find(L'\n'); auto a = id.substr(0, two), b = two == std::wstring::npos ? L"" : id.substr(two + 1);
    if (what == L"naming") { name_.clear(); return; } if (what == L"page") { s_.monitor.asked(page, L"page", id); return; } if (what == L"hello") { words_.clear(); shown_ = 200; before_ = 0; tell(page); return; }
    if (what == L"find") { words_ = id.substr(0, 200); shown_ = 200; tell(page); return; } if (what == L"more") { shown_ = (std::min)(shown_ + 300, 20000); tell(page); return; }
    if (what == L"open" || what == L"open-new") { if (!worthKeeping(id)) return; if (what == L"open") for (int i = 0; i < w->count(); i++) if (w->tab(i).get() == page) { w->navigate(w->tab(i), id); return; } w->addTab(id, L"", false); return; }
    if (what == L"day") { before_ = _wtoi64(id.c_str()); shown_ = 200; tell(page); return; }
    if (what == L"open-many") {   // tabs, window, private or mark, then the addresses
        std::vector<std::wstring> all; for (auto& u : split(b, L'\n')) if (worthKeeping(u) && all.size() < 60) all.push_back(u); if (all.empty()) return;
        if (a == L"mark") { int n = 0; for (auto& u : all) if (!marks_.find(u)) { auto p = past_.places().find(u); marks_.add(u, p == past_.places().end() ? u : p->second.title, L"", nowIs()); n++; } changedMarks(); w->say(n ? std::to_wstring(n) + (n == 1 ? L" bookmark added." : L" bookmarks added.") : L"Those are bookmarked already."); return; }
        if (a == L"window") { RECT r; GetWindowRect(w->hwnd(), &r); OffsetRect(&r, 32, 32); auto* n = s_.open(&r); if (!n) return; for (size_t i = 0; i < all.size(); i++) n->addTab(all[i], L"", i == 0); n->engineReady(); return; }
        for (auto& u : all) if (a == L"private") w->addSecret(u, -1, false); else w->addTab(u, L"", false); return; }
    if (what == L"reopen") { w->reopenAt(_wtoi(id.c_str())); tell(); return; }
    if (what == L"drop") past_.removeAt(_wtoi64(a.c_str()), b); else if (what == L"drop-site") past_.removeSite(id); else if (what == L"undo") past_.undo();
    else if (what == L"drop-many") { std::set<std::pair<long long, std::wstring>> these; for (auto& l : split(id, L'\n')) if (auto t = l.find(L'\t'); t != std::wstring::npos) these.insert({ _wtoi64(l.c_str()), l.substr(t + 1) }); past_.removeMany(these); }
    else if (what == L"clear") { static const long long back[] = { 3600, 86400, 7 * 86400LL, 30 * 86400LL, 0 }; int k = std::clamp(_wtoi(id.c_str()), 0, 4); int n = past_.removeSince(back[k] ? nowIs() - back[k] : 0); if (k == 4) { s_.zooms.sites.clear(); DeleteFileW((s_.data + L"\\zoom.txt").c_str()); s_.store.recent.clear(); s_.closed.clear(); s_.saveAll(); s_.tellHome(); } w->say(n ? L"History cleared." : L"There was nothing to clear."); }
    else if (what == L"days") { int k = std::clamp(_wtoi(id.c_str()), 0, 4); s_.store.number[L"histdays"] = k; s_.store.saveNumbers(); past_.setDays(s_.guest() ? -1 : kDays[k], nowIs()); }
    else if (what == L"agents") { auto& n = s_.store.number[L"histagents"]; n = n == 1 ? 0 : 1; s_.store.saveNumbers(); }
    else if (what == L"bar") { auto& n = s_.store.number[L"marksbar"]; n = n == 1 ? 0 : 1; s_.store.saveNumbers(); changedMarks(); return; }
    else if (what == L"folder") { if (!marks_.addFolder(id)) w->say(L"There is a folder with that name."); changedMarks(); return; }
    else if (what == L"folder-name") { marks_.renameFolder(a, b); changedMarks(); return; } else if (what == L"folder-drop") { marks_.removeFolder(id, false); changedMarks(); return; }
    else if (what == L"marks-drop") { for (auto& l : split(id, L'\n')) marks_.remove(_wtoi(l.c_str())); changedMarks(); return; } else if (what == L"marks-to") { marks_.addFolder(a); for (auto& l : split(b, L'\n')) if (auto* m = marks_.byId(_wtoi(l.c_str()))) m->folder = a; changedMarks(); return; }
    else if (what == L"mark-drop") { marks_.remove(_wtoi(id.c_str())); changedMarks(); return; } else if (what == L"mark-name") { if (auto* m = marks_.byId(_wtoi(a.c_str())); m && !trim(b).empty()) m->title = trim(b).substr(0, 300); changedMarks(); return; }
    else if (what == L"mark-to") { if (auto* m = marks_.byId(_wtoi(a.c_str()))) { marks_.addFolder(b); m->folder = b; } changedMarks(); return; } else if (what == L"mark-move") { marks_.move(_wtoi(a.c_str()), _wtoi(b.c_str())); changedMarks(); return; }
    else if (what == L"import") { import(w, id); return; }
    else if (what == L"export") { wchar_t f[MAX_PATH] = L"Peek bookmarks.html"; OPENFILENAMEW o{ sizeof o }; o.hwndOwner = w->hwnd(); o.lpstrFilter = L"Bookmarks (*.html)\0*.html\0"; o.lpstrFile = f; o.nMaxFile = MAX_PATH; o.lpstrDefExt = L"html"; o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR; if (GetSaveFileNameW(&o)) w->say(writeFile(f, writeMarksPage(marks_)) ? L"Bookmarks saved." : L"The file couldn't be written."); return; }
    else return; past_.flush(); tell();
}
