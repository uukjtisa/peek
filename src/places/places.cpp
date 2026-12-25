#include "places/places.h"
#include "browser/address.h"
#include "common/text.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <set>

static std::wstring oneLine(std::wstring s, size_t most) { for (auto& c : s) if (c < 32) c = L' '; if (s.size() > most) s.resize(most); return trim(s); }
bool worthKeeping(const std::wstring& u) { return u.size() < 4000 && (startsWith(u, L"http://") || startsWith(u, L"https://") || startsWith(u, L"file:")); }
std::wstring plainAddress(const std::wstring& url) {
    std::wstring s = url; for (auto p : { L"https://", L"http://" }) if (startsWith(s, p)) s = s.substr(wcslen(p)); if (startsWith(s, L"www.")) s = s.substr(4); if (!s.empty() && s.back() == L'/') s.pop_back(); return s;
}
static std::wstring hostOnly(const std::wstring& url) { auto p = plainAddress(url); return startsWith(url, L"http") ? lower(p.substr(0, p.find_first_of(L"/?#:"))) : L""; }
static std::wstring hostPort(const std::wstring& url) { auto p = plainAddress(url); return startsWith(url, L"http") ? lower(p.substr(0, p.find_first_of(L"/?#"))) : L""; }

// ---- history: one line a visit, added at the end of the file. time, 1 when the address was typed, address, title ----
void History::count(const Visit& v) { auto& p = places_[v.url]; p.url = v.url; p.count++; if (v.typed) p.typed++; if (v.at >= p.last) { p.last = v.at; if (!v.title.empty()) p.title = v.title; } }
void History::recount() { places_.clear(); for (auto& v : all_) count(v); rewrite_ = true; }
void History::load(const std::wstring& file, int days, long long now) {
    file_ = file; days_ = days; all_.clear(); places_.clear(); written_ = 0; rewrite_ = false; std::string s; if (!readFile(file, s)) return;
    long long oldest = days > 0 ? now - days * 86400LL : days < 0 ? LLONG_MAX : 0; size_t at = 0;
    while (at < s.size()) {
        size_t end = s.find('\n', at); if (end == std::string::npos) break;   // a last line without its end was cut off by a crash
        size_t a = s.find('\t', at), b = a < end ? s.find('\t', a + 1) : end, c = b < end ? s.find('\t', b + 1) : end;
        if (c < end) { Visit v{ _strtoi64(s.c_str() + at, nullptr, 10), toWide(s.substr(b + 1, c - b - 1)), toWide(s.substr(c + 1, end - c - 1)), s[a + 1] == '1' };
            if (v.at < oldest || !worthKeeping(v.url)) rewrite_ = true; else { count(v); all_.push_back(std::move(v)); } }
        at = end + 1;
    }
    written_ = all_.size();
}
static std::string lineOf(const Visit& v) { return std::to_string(v.at) + (v.typed ? "\t1\t" : "\t0\t") + toUtf8(v.url) + "\t" + toUtf8(v.title) + "\n"; }
void History::add(const std::wstring& url, const std::wstring& title, bool typed, long long now) {
    if (days_ < 0 || !worthKeeping(url)) return; auto t = oneLine(title, 300);
    if (!all_.empty() && all_.back().url == url && now >= all_.back().at && now - all_.back().at < 60) { retitle(url, t); if (typed && !all_.back().typed) { all_.back().typed = true; places_[url].typed++; if (written_ >= all_.size()) rewrite_ = true; } return; }   // a reload is not another visit
    all_.push_back({ now, url, t, typed }); count(all_.back());
}
void History::retitle(const std::wstring& url, const std::wstring& title) {
    auto t = oneLine(title, 300); auto p = places_.find(url); if (t.empty() || p == places_.end() || p->second.title == t) return; p->second.title = t;
    for (size_t i = all_.size(); i-- > 0 && i + 200 > all_.size();) if (all_[i].url == url) { all_[i].title = t; if (i < written_) rewrite_ = true; break; }
}
void History::setDays(int days, long long now) { days_ = days; if (days < 0) { all_.clear(); recount(); return; } if (days > 0) { long long oldest = now - days * 86400LL; size_t n = all_.size(); std::erase_if(all_, [&](auto& v) { return v.at < oldest; }); if (all_.size() != n) recount(); } }
int History::cut(const std::function<bool(const Visit&)>& bad) { gone_.clear(); auto at = std::stable_partition(all_.begin(), all_.end(), [&](auto& v) { return !bad(v); }); gone_.assign(std::make_move_iterator(at), std::make_move_iterator(all_.end())); all_.erase(at, all_.end()); if (!gone_.empty()) recount(); return (int)gone_.size(); }
int History::removeAt(long long at, const std::wstring& url) { return cut([&](auto& v) { return v.at == at && v.url == url; }); }
int History::removeMany(const std::set<std::pair<long long, std::wstring>>& these) { return cut([&](auto& v) { return these.count({ v.at, v.url }) > 0; }); }
int History::undo() { auto back = std::move(gone_); gone_.clear(); return put(std::move(back)); }
// Visits from elsewhere, in any order. One that is here already isn't added twice.
int History::put(std::vector<Visit> more) {
    if (days_ < 0 || more.empty()) return 0; auto early = [](const Visit& a, const Visit& b) { return a.at != b.at ? a.at < b.at : a.url < b.url; }; size_t had = all_.size();
    for (auto& v : more) if (worthKeeping(v.url)) { v.title = oneLine(v.title, 300); all_.push_back(std::move(v)); } std::stable_sort(all_.begin(), all_.end(), early);
    all_.erase(std::unique(all_.begin(), all_.end(), [](auto& a, auto& b) { return a.at == b.at && a.url == b.url; }), all_.end()); recount(); return (int)(all_.size() - (std::min)(had, all_.size()));
}
int History::removeUrl(const std::wstring& url) { auto a = plainAddress(url); return cut([&](auto& v) { return v.url == url || plainAddress(v.url) == a; }); }
int History::removeSite(const std::wstring& host) { auto h = lower(host); return cut([&](auto& v) { return hostOnly(v.url) == h; }); }
int History::removeSince(long long from) { int n = cut([&](auto& v) { return v.at >= from; }); gone_.clear(); return n; }   // "Clear" means gone: nothing of it stays in memory
void History::flush() {
    if (file_.empty()) return;
    if (rewrite_) { std::string o; for (auto& v : all_) o += lineOf(v); if (writeFile(file_, o)) { rewrite_ = false; written_ = all_.size(); } return; }
    if (written_ >= all_.size()) return; std::string o; for (size_t i = written_; i < all_.size(); i++) o += lineOf(all_[i]);
    HANDLE f = CreateFileW(file_.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (f == INVALID_HANDLE_VALUE) return; DWORD w = 0; if (WriteFile(f, o.data(), (DWORD)o.size(), &w, nullptr) && w == o.size()) written_ = all_.size(); else rewrite_ = true; CloseHandle(f);
}
static std::vector<std::wstring> wordsOf(const std::wstring& s) { std::vector<std::wstring> o; for (auto& w : split(lower(trim(s)), L' ')) if (!w.empty()) o.push_back(w); return o; }
static bool holds(const std::wstring& low, const std::vector<std::wstring>& words) { for (auto& w : words) if (low.find(w) == std::wstring::npos) return false; return true; }
std::vector<Visit> History::find(const std::wstring& words, long long before, int most) const {
    auto w = wordsOf(words); std::vector<Visit> o; for (size_t i = all_.size(); i-- > 0 && (int)o.size() < most;) { auto& v = all_[i]; if (before && v.at >= before) continue; if (w.empty() || holds(lower(v.title + L" " + v.url), w)) o.push_back(v); } return o;
}
// How much a page is used: visits count, a typed address counts more, and all of it fades in about a month.
static double worth(const Place& p, long long now) { return (p.count + p.typed * 3.0) * std::exp(-(double)(std::max)(0LL, now - p.last) / (30 * 86400.0)); }
std::vector<Place> History::top(int most, long long now) const {
    std::vector<Place> o; for (auto& [u, p] : places_) o.push_back(p); std::sort(o.begin(), o.end(), [&](auto& a, auto& b) { return worth(a, now) > worth(b, now); }); if ((int)o.size() > most) o.resize(most); return o;
}

// ---- bookmarks ----
static bool sameAddress(const std::wstring& a, const std::wstring& b) { return a == b || (plainAddress(a) == plainAddress(b) && startsWith(a, L"http") && startsWith(b, L"http")); }
void Bookmarks::load(const std::wstring& file) {
    file_ = file; all_.clear(); folders_.clear(); next_ = 1; std::string s; Json j; if (!readFile(file, s) || !Json::parse(s, j)) return;
    for (auto& f : j[L"folders"].items) if (!f.text.empty()) folders_.push_back(f.text);
    for (auto& m : j[L"marks"].items) { Mark k{ next_++, m[L"url"].text, m[L"title"].text, m[L"folder"].text, (long long)m[L"at"].number, m[L"off"].flag }; if (k.url.empty()) continue; if (!k.folder.empty()) addFolder(k.folder); all_.push_back(std::move(k)); }
}
bool Bookmarks::save() const {
    std::wstring o = L"{\"folders\":["; for (auto& f : folders_) o += (&f == &folders_[0] ? L"" : L",") + jsonQuote(f); o += L"],\"marks\":["; bool first = true;
    for (auto& m : all_) { o += (first ? L"\n{" : L",\n{"); first = false; o += L"\"url\":" + jsonQuote(m.url) + L",\"title\":" + jsonQuote(m.title) + L",\"folder\":" + jsonQuote(m.folder) + L",\"at\":" + std::to_wstring(m.at) + (m.off ? L",\"off\":true}" : L"}"); } return writeFile(file_, toUtf8(o + L"]}"));
}
Mark* Bookmarks::find(const std::wstring& url) { for (auto& m : all_) if (sameAddress(m.url, url)) return &m; return nullptr; }
Mark* Bookmarks::byId(int id) { for (auto& m : all_) if (m.id == id) return &m; return nullptr; }
int Bookmarks::add(const std::wstring& url, const std::wstring& title, const std::wstring& folder, long long now) { if (auto* m = find(url)) return m->id; addFolder(folder); auto t = oneLine(title, 300); all_.push_back({ next_, url, t.empty() ? plainAddress(url) : t, oneLine(folder, 60), now }); return next_++; }
void Bookmarks::remove(int id) { std::erase_if(all_, [&](auto& m) { return m.id == id; }); }
void Bookmarks::move(int id, int before) { auto i = std::find_if(all_.begin(), all_.end(), [&](auto& m) { return m.id == id; }); if (i == all_.end() || id == before) return; Mark m = *i; all_.erase(i); all_.insert(std::find_if(all_.begin(), all_.end(), [&](auto& k) { return k.id == before; }), std::move(m)); }
bool Bookmarks::addFolder(const std::wstring& name) { auto n = oneLine(name, 60); if (n.empty()) return false; for (auto& f : folders_) if (lower(f) == lower(n)) return false; folders_.push_back(n); return true; }
void Bookmarks::renameFolder(const std::wstring& from, const std::wstring& to) { auto n = oneLine(to, 60); if (n.empty() || n == from) return; bool there = false; for (auto& f : folders_) if (f != from && lower(f) == lower(n)) { there = true; n = f; } for (auto& m : all_) if (m.folder == from) m.folder = n; if (there) std::erase(folders_, from); else for (auto& f : folders_) if (f == from) f = n; }
void Bookmarks::removeFolder(const std::wstring& name, bool withMarks) { std::erase(folders_, name); if (withMarks) std::erase_if(all_, [&](auto& m) { return m.folder == name; }); else for (auto& m : all_) if (m.folder == name) m.folder.clear(); }
int Bookmarks::take(const std::vector<Mark>& others, long long now) {
    std::set<std::wstring> have; for (auto& m : all_) have.insert(plainAddress(m.url)); int n = 0;
    for (auto& m : others) { if (!worthKeeping(m.url) || !have.insert(plainAddress(m.url)).second) continue; addFolder(m.folder); std::wstring f = oneLine(m.folder, 60); for (auto& k : folders_) if (lower(k) == lower(f)) f = k; auto t = oneLine(m.title, 300); all_.push_back({ next_++, m.url, t.empty() ? plainAddress(m.url) : t, f, m.at ? m.at : now }); n++; } return n;
}
static void chromeFolder(const Json& f, const std::wstring& name, std::vector<Mark>& o, int deep) {
    if (deep > 40) return; for (auto& c : f[L"children"].items) if (c[L"type"].text == L"url") { long long t = _wtoi64(c[L"date_added"].text.c_str()); o.push_back({ 0, c[L"url"].text, c[L"name"].text, name, t > 11644473600000000LL ? t / 1000000 - 11644473600LL : 0 }); } else if (c[L"type"].text == L"folder") chromeFolder(c, c[L"name"].text, o, deep + 1);
}
std::vector<Mark> readChromeMarks(const std::string& json) { std::vector<Mark> o; Json j; if (Json::parse(json, j)) for (auto r : { L"bookmark_bar", L"other", L"synced" }) chromeFolder(j[L"roots"][r], L"", o, 0); return o; }
static std::wstring plainText(const std::wstring& s) {
    std::wstring o; for (size_t i = 0; i < s.size(); i++) { if (s[i] == L'<') { i = s.find(L'>', i); if (i == std::wstring::npos) break; continue; } if (s[i] == L'&') { size_t e = s.find(L';', i); if (e != std::wstring::npos && e - i < 9) { auto n = s.substr(i + 1, e - i - 1); wchar_t c = n == L"amp" ? L'&' : n == L"lt" ? L'<' : n == L"gt" ? L'>' : n == L"quot" ? L'"' : n[0] == L'#' ? (wchar_t)(n.size() > 1 && (n[1] | 32) == L'x' ? wcstol(n.c_str() + 2, nullptr, 16) : _wtoi(n.c_str() + 1)) : 0; if (c) { o += c; i = e; continue; } } } o += s[i]; } return trim(o);
}
std::vector<Mark> readMarksPage(const std::string& html) {
    std::vector<Mark> o; auto s = toWide(html), l = lower(s); std::vector<std::wstring> in; std::wstring next; size_t i = 0;
    while ((i = l.find(L'<', i)) != std::wstring::npos) {
        size_t e = l.find(L'>', i); if (e == std::wstring::npos) break; auto tag = l.substr(i + 1, e - i - 1);
        if (startsWith(tag, L"h3")) { size_t z = l.find(L"</h3>", e); if (z == std::wstring::npos) break; next = tag.find(L"personal_toolbar_folder") != std::wstring::npos ? L"" : plainText(s.substr(e + 1, z - e - 1)); i = z; }
        else if (tag == L"dl" || startsWith(tag, L"dl ")) { in.push_back(next); next = in.back(); } else if (tag == L"/dl") { if (!in.empty()) in.pop_back(); next = in.empty() ? L"" : in.back(); }
        else if (startsWith(tag, L"a ")) { size_t h = tag.find(L"href=\""), z = l.find(L"</a>", e); if (z == std::wstring::npos) break; if (h != std::wstring::npos) { h += i + 7; size_t q = s.find(L'"', h); if (q != std::wstring::npos && q < e) o.push_back({ 0, plainText(s.substr(h, q - h)), plainText(s.substr(e + 1, z - e - 1)), in.empty() ? L"" : in.back(), 0 }); } i = z; }
        i++;
    } return o;
}
std::string writeMarksPage(const Bookmarks& b) {
    auto safe = [](const std::wstring& s) { std::wstring o; for (wchar_t c : s) o += c == L'&' ? L"&amp;" : c == L'<' ? L"&lt;" : c == L'>' ? L"&gt;" : c == L'"' ? L"&quot;" : std::wstring(1, c); return o; }; std::wstring o = L"<!DOCTYPE NETSCAPE-Bookmark-file-1>\n<META HTTP-EQUIV=\"Content-Type\" CONTENT=\"text/html; charset=UTF-8\">\n<TITLE>Bookmarks</TITLE>\n<H1>Bookmarks</H1>\n<DL><p>\n";
    auto put = [&](const std::wstring& f) { for (auto& m : b.all()) if (m.folder == f) o += L"<DT><A HREF=\"" + safe(m.url) + L"\" ADD_DATE=\"" + std::to_wstring(m.at) + L"\">" + safe(m.title) + L"</A>\n"; }; for (auto& f : b.folders()) { o += L"<DT><H3>" + safe(f) + L"</H3>\n<DL><p>\n"; put(f); o += L"</DL><p>\n"; } put(L""); return toUtf8(o + L"</DL><p>\n");
}

// ---- the address box ----
Offers offersFor(const std::wstring& typed, const History& h, const Bookmarks& b, const std::vector<OpenTab>& tabs, long long now, int most) {
    Offers out; auto t = lower(trim(typed)); if (t.empty()) return out; auto words = wordsOf(t); auto bare = lower(plainAddress(t)); if (bare.empty()) return out; bool oneWord = words.size() == 1;
    struct Hit { double score; Offer o; }; std::vector<Hit> hits;
    // Best when the address starts with it, then a word of the title, then anywhere
    auto how = [&](const std::wstring& url, const std::wstring& title) -> double {
        auto a = lower(plainAddress(url)), n = lower(title); if (oneWord && startsWith(a, bare)) return 100; if (!holds(n + L" " + a, words)) return 0;
        double s = 0; for (auto& w : words) { size_t i = n.find(w); s += i == 0 || (i != std::wstring::npos && !iswalnum(n[i - 1])) ? 30 : i != std::wstring::npos ? 12 : 8; } return s / words.size(); };
    for (auto& [u, p] : h.places()) if (double s = how(u, p.title); s > 0) hits.push_back({ s + 12 * std::log1p(worth(p, now)), { Offer::Page, u, p.title.empty() ? plainAddress(u) : p.title, L"" } });
    for (auto& m : b.all()) if (double s = how(m.url, m.title + (m.folder.empty() ? L"" : L" " + m.folder)); s > 0) hits.push_back({ s + 28, { Offer::Marked, m.url, m.title, m.folder } });
    for (auto& k : tabs) if (double s = how(k.url, k.title); s > 0) hits.push_back({ s + 24, { Offer::Tab, k.url, k.title, L"", k.id } });
    std::stable_sort(hits.begin(), hits.end(), [](auto& x, auto& y) { return x.score > y.score; });
    // The most used address that starts with it is filled in. The site itself comes before a page deep inside it
    if (oneWord) { std::map<std::wstring, double> sites; for (auto& [u, p] : h.places()) { auto a = plainAddress(u); auto host = hostPort(u); if (!host.empty() && startsWith(host, bare)) sites[host] += worth(p, now); else if (startsWith(lower(a), bare) && a.size() > bare.size() && p.count > 1 && bare.find(L'/') != std::wstring::npos) sites[a] += worth(p, now); }
        for (auto& m : b.all()) if (auto host = hostPort(m.url); !host.empty() && startsWith(host, bare)) sites[host] += 2; double best = 0.6; for (auto& [a, w] : sites) if (w > best && a.size() > bare.size()) { best = w; out.fill = a.substr(bare.size()); } }
    std::set<std::wstring> seen; for (auto& x : hits) { if ((int)out.list.size() >= most) break; if (seen.insert(plainAddress(x.o.url)).second) out.list.push_back(std::move(x.o)); }
    return out;
}
