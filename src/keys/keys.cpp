#include "keys/keys.h"
#include "common/text.h"
#include <algorithm>
#include <cwctype>

static const std::pair<unsigned, const wchar_t*> kNames[] = { { 0x08, L"Backspace" }, { 0x09, L"Tab" }, { 0x0D, L"Enter" }, { 0x1B, L"Esc" }, { 0x20, L"Space" }, { 0x21, L"PgUp" }, { 0x22, L"PgDn" }, { 0x23, L"End" }, { 0x24, L"Home" }, { 0x25, L"Left" }, { 0x26, L"Up" }, { 0x27, L"Right" }, { 0x28, L"Down" }, { 0x2D, L"Ins" }, { 0x2E, L"Del" },
    { 0xBB, L"+" }, { 0xBD, L"-" }, { 0xBC, L"," }, { 0xBE, L"." }, { 0xBA, L";" }, { 0xBF, L"/" }, { 0xC0, L"`" }, { 0xDB, L"[" }, { 0xDC, L"\\" }, { 0xDD, L"]" }, { 0xDE, L"'" } };
static std::wstring keyName(unsigned vk) {
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return std::wstring(1, (wchar_t)vk); if (vk >= 0x70 && vk <= 0x87) return L"F" + std::to_wstring(vk - 0x6F); if (vk >= 0x60 && vk <= 0x69) return L"Num " + std::to_wstring(vk - 0x60);
    for (auto& [k, n] : kNames) if (k == vk) return n; return L"";
}
std::wstring comboText(const Combo& c) { auto n = keyName(c.vk); return n.empty() ? n : (c.ctrl ? L"Ctrl+" : L"") + std::wstring(c.alt ? L"Alt+" : L"") + (c.shift ? L"Shift+" : L"") + n; }
Combo comboOf(const std::wstring& text) {
    Combo c; std::wstring s = trim(text); for (bool more = true; more;) { more = false; for (auto& [p, on] : std::initializer_list<std::pair<std::wstring, bool*>>{ { L"ctrl+", &c.ctrl }, { L"alt+", &c.alt }, { L"shift+", &c.shift } }) if (s.size() > p.size() && lower(s.substr(0, p.size())) == p) { *on = true; s = s.substr(p.size()); more = true; } }
    auto l = lower(s); for (unsigned v = 8; v < 0xE0; v++) if (auto n = keyName(v); !n.empty() && lower(n) == l) { c.vk = v; return c; } return {};
}
std::wstring comboTaken(const Combo& c) {
    if (!c) return L"typing"; const bool f = c.vk >= 0x70 && c.vk <= 0x87; if (!c.ctrl && !c.alt && !f) return L"typing"; if (c.vk == 0x1B) return L"closing things";
    if (c.ctrl && !c.alt && !c.shift) switch (c.vk) { case 'C': case 0x2D: return L"copying"; case 'V': return L"pasting"; case 'X': return L"cutting"; case 'A': return L"selecting everything"; case 'Z': return L"undoing"; case 'Y': return L"redoing"; case 0x08: case 0x2E: return L"deleting a word"; case 0x25: case 0x27: return L"moving by a word"; }
    if (c.ctrl && !c.alt && c.shift && (c.vk == 0x25 || c.vk == 0x27)) return L"selecting a word"; if (c.alt && !c.ctrl && !c.shift) switch (c.vk) { case 0x73: return L"closing the window"; case 0x20: return L"the window's menu"; } if (c.alt && (c.vk == 0x09 || c.vk == 0x0D)) return c.vk == 0x09 ? L"switching programs" : L"opening in a new tab";
    return L"";
}
const std::vector<Act>& acts() {
    static const wchar_t *T = L"Tabs", *R = L"Getting around", *P = L"This page", *W = L"Windows", *S = L"Private tabs", *O = L"Peek\u2019s pages";
    static const std::vector<Act> all = {
        { L"newtab", T, L"New tab", 0xE710, L"Ctrl+T" }, { L"close", T, L"Close this tab", 0xE711, L"Ctrl+W|Ctrl+F4" }, { L"reopen", T, L"Bring back the last closed tab", 0xE7A7, L"Ctrl+Shift+T" }, { L"next", T, L"Next tab", 0xE72A, L"Ctrl+Tab|Ctrl+PgDn" }, { L"previous", T, L"Previous tab", 0xE72B, L"Ctrl+Shift+Tab|Ctrl+PgUp" }, { L"last", T, L"Last tab", 0xE893, L"Ctrl+9" },
        { L"split", T, L"Split this tab", 0xE89F, L"Ctrl+Shift+S" }, { L"pin", T, L"Pin or unpin this tab", 0xE718, L"" }, { L"mute", T, L"Mute this tab", 0xE74F, L"" }, { L"copytab", T, L"Copy this tab", 0xE8C8, L"" },
        { L"back", R, L"Back", 0xE72B, L"Alt+Left", true }, { L"forward", R, L"Forward", 0xE72A, L"Alt+Right", true }, { L"reload", R, L"Load again", 0xE72C, L"F5|Ctrl+R", true }, { L"address", R, L"Type an address", 0xE721, L"Ctrl+L|Alt+D" }, { L"openfile", R, L"Open a file", 0xE8E5, L"Ctrl+O" },
        { L"find", P, L"Find on the page", 0xE721, L"Ctrl+F", true }, { L"bookmark", P, L"Bookmark it", 0xE734, L"Ctrl+D" }, { L"print", P, L"Print", 0xE749, L"Ctrl+P", true }, { L"larger", P, L"Larger", 0xE8A3, L"Ctrl++", true }, { L"smaller", P, L"Smaller", 0xE71F, L"Ctrl+-", true }, { L"normal", P, L"Normal size", 0xE9A6, L"Ctrl+0", true }, { L"edit", P, L"Edit this file", 0xE70F, L"Ctrl+E" },
        { L"copyaddress", P, L"Copy the address", 0xE71B, L"" }, { L"hide", P, L"Hide something on this page", 0xED1A, L"" }, { L"catch", P, L"Catch a bad click", 0xE7C9, L"" }, { L"lens", P, L"Search part of the page", 0xE721, L"Ctrl+Shift+L" }, { L"tools", P, L"Developer tools", 0xE943, L"F12|Ctrl+Shift+I" },
        { L"window", W, L"New window", 0xE78B, L"Ctrl+N" }, { L"full", W, L"Full screen", 0xE740, L"F11" }, { L"top", W, L"Stay on top", 0xE840, L"F7" }, { L"phone", W, L"Phone size", 0xE8EA, L"F8" }, { L"bar", W, L"Hide the bar", 0xE73F, L"F9" },
        { L"private", S, L"New private tab", 0xE727, L"Ctrl+Shift+N" }, { L"privateclose", S, L"Close all private tabs and forget them", 0xE74D, L"Ctrl+Shift+Backspace" }, { L"privatelock", S, L"Lock private tabs now", 0xE72E, L"" }, { L"privateshot", S, L"Hide private tabs from screenshots", 0xE722, L"" },
        { L"settings", O, L"Settings", 0xE713, L"Ctrl+," }, { L"history", O, L"History", 0xE81C, L"Ctrl+H" }, { L"bookmarks", O, L"Bookmarks", 0xE728, L"Ctrl+Shift+B|Ctrl+Shift+O" }, { L"downloads", O, L"Downloads", 0xE896, L"Ctrl+J" }, { L"accounts", O, L"Accounts", 0xE77B, L"Ctrl+Shift+Del" }, { L"shortcuts", O, L"Shortcuts", 0xE92E, L"" }, { L"shield", O, L"Shield", 0xEA18, L"" },
        { L"monitoring", O, L"Monitoring", 0xE9D9, L"" }, { L"extensions", O, L"Extensions", 0xEA86, L"" }, { L"log", O, L"Log", 0xE9F9, L"" }, { L"agents", O, L"Agents", 0xE99A, L"" }, { L"games", O, L"Games", 0xE7FC, L"" }, { L"extras", O, L"Extras", 0xE772, L"" } };
    return all;
}
const Act* actOf(const std::wstring& id) { for (auto& a : acts()) if (id == a.id) return &a; return nullptr; }
static std::vector<Combo> first(const Act& a) { std::vector<Combo> k; for (auto& s : split(a.keys, L'|')) if (auto c = comboOf(s)) k.push_back(c); return k; }
static int ownId(const std::wstring& id) { return startsWith(id, L"own") ? _wtoi(id.c_str() + 3) : 0; }
static std::wstring ownName(int id) { return L"own" + std::to_wstring(id); }

std::vector<Combo> Keys::of(const std::wstring& id) const {
    if (int n = ownId(id)) { auto* o = own(n); return o ? o->keys : std::vector<Combo>{}; } if (auto k = changed_.find(id); k != changed_.end()) return k->second; auto* a = actOf(id); return a ? first(*a) : std::vector<Combo>{};
}
std::wstring Keys::holder(const Combo& c) const {
    if (!c) return L""; for (auto& o : own_) if (std::find(o.keys.begin(), o.keys.end(), c) != o.keys.end()) return ownName(o.id); for (auto& a : acts()) for (auto& k : of(a.id)) if (k == c) return a.id; return L"";
}
bool Keys::wasEngines(const Combo& c) const { for (auto& a : acts()) if (a.engine) for (auto& k : first(a)) if (k == c) return true; return false; }
bool Keys::changed(const std::wstring& id) const { auto k = changed_.find(id); return k != changed_.end(); }
void Keys::set(const std::wstring& id, std::vector<Combo> k) {
    if (int n = ownId(id)) { for (auto& o : own_) if (o.id == n) o.keys = std::move(k); return; } auto* a = actOf(id); if (!a) return; if (k == first(*a)) changed_.erase(id); else changed_[id] = std::move(k);
}
void Keys::give(const std::wstring& id, size_t i, const Combo& c) {
    if (!c || (!actOf(id) && !own(ownId(id)))) return; auto mine = of(id); const bool had = i < mine.size(); const Combo old = had ? mine[i] : Combo{}; auto h = holder(c);
    if (h == id) { if (had) std::erase(mine, old); if (std::find(mine.begin(), mine.end(), c) == mine.end()) mine.push_back(c); return set(id, mine); }
    if (!h.empty()) { auto k = of(h); auto at = std::find(k.begin(), k.end(), c); if (had) *at = old; else k.erase(at); set(h, k); }
    if (had) mine[i] = c; else mine.push_back(c); set(id, mine);
}
void Keys::drop(const std::wstring& id, size_t i) { auto k = of(id); if (i < k.size()) { k.erase(k.begin() + i); set(id, k); } }
void Keys::back(const std::wstring& id) { auto* a = actOf(id); if (!a) return; for (auto& c : first(*a)) if (auto h = holder(c); !h.empty() && h != id) { auto k = of(h); std::erase(k, c); set(h, k); } changed_.erase(id); }
void Keys::backAll() { changed_.clear(); for (auto& o : own_) std::erase_if(o.keys, [&](auto& c) { for (auto& a : acts()) for (auto& k : first(a)) if (k == c) return true; return false; }); }
int Keys::put(Own o) {
    if (o.keys.size() > 4) o.keys.resize(4); std::erase_if(o.keys, [](auto& c) { return !comboTaken(c).empty(); }); if (o.keys.empty()) o.everywhere = false; if (o.kind == L"search") o.keys.clear(), o.everywhere = false;
    o.word = lower(trim(o.word)); std::erase_if(o.word, [](wchar_t c) { return iswspace(c) || c < 32; }); if (o.word.size() > 30) o.word.resize(30); if (!o.word.empty()) for (auto& k : own_) if (k.id != o.id && k.word == o.word) k.word.clear();
    for (auto& c : o.keys) if (auto h = holder(c); !h.empty() && h != ownName(o.id)) { auto k = of(h); std::erase(k, c); set(h, k); }
    for (auto& k : own_) if (o.id && k.id == o.id) { k = std::move(o); return k.id; } o.id = next_++; own_.push_back(std::move(o)); return own_.back().id;
}
void Keys::remove(int id) { std::erase_if(own_, [&](auto& o) { return o.id == id; }); }
const Own* Keys::own(int id) const { for (auto& o : own_) if (id && o.id == id) return &o; return nullptr; }
const Own* Keys::byWord(const std::wstring& typed, std::wstring& rest) const {
    auto s = trim(typed); auto cut = s.find(L' '); auto w = lower(s.substr(0, cut)); rest = cut == std::wstring::npos ? L"" : trim(s.substr(cut)); if (w.empty()) return nullptr;
    for (auto& o : own_) if (o.word == w && (o.kind == L"search" || rest.empty())) return &o; return nullptr;
}
bool Keys::read(const std::string& text) {
    Json j; if (!Json::parse(text, j) || j.kind != Json::Object) return false; changed_.clear(); own_.clear(); next_ = 1;
    auto combos = [](const Json& l) { std::vector<Combo> k; for (auto& s : l.items) if (auto c = comboOf(s.text); c && comboTaken(c).empty() && std::find(k.begin(), k.end(), c) == k.end() && k.size() < 6) k.push_back(c); return k; };
    for (auto& [id, l] : j[L"keys"].fields) if (actOf(id) && l.kind == Json::Array) set(id, combos(l));
    for (auto& e : j[L"own"].items) {
        Own o; o.id = (int)e[L"id"].number; o.name = e[L"name"].text.substr(0, 80); o.kind = e[L"kind"].text; o.a = e[L"a"].text.substr(0, 8000); o.how = e[L"how"].text; o.word = e[L"word"].text; o.everywhere = e[L"everywhere"].flag; o.home = e[L"home"].flag; o.keys = combos(e[L"keys"]);
        for (auto& s : e[L"steps"].items) if (o.steps.size() < 20) o.steps.push_back({ s[L"kind"].text, s[L"a"].text.substr(0, 8000), s[L"how"].text }); if (o.id < 1 || own(o.id) || own_.size() > 200) continue; bool ok = false; for (auto k : { L"site", L"group", L"search", L"act", L"text", L"steps" }) ok |= o.kind == k; if (!ok) continue; next_ = (std::max)(next_, o.id + 1); own_.push_back(std::move(o)); }
    return true;
}
std::string Keys::text() const {
    auto combos = [](const std::vector<Combo>& k) { std::wstring o = L"["; for (auto& c : k) o += (o.size() > 1 ? L"," : L"") + jsonQuote(comboText(c)); return o + L"]"; }; std::wstring o = L"{\"keys\":{"; bool first = true;
    for (auto& [id, k] : changed_) { o += (first ? L"" : L",") + jsonQuote(id) + L":" + combos(k); first = false; } o += L"},\"own\":["; first = true;
    for (auto& e : own_) { o += (first ? L"" : L",") + std::wstring(L"{\"id\":") + std::to_wstring(e.id) + L",\"name\":" + jsonQuote(e.name) + L",\"kind\":" + jsonQuote(e.kind) + L",\"a\":" + jsonQuote(e.a) + L",\"how\":" + jsonQuote(e.how) + L",\"word\":" + jsonQuote(e.word) + L",\"keys\":" + combos(e.keys) + L",\"everywhere\":" + (e.everywhere ? L"true" : L"false") + L",\"home\":" + (e.home ? L"true" : L"false") + L",\"steps\":["; first = false;
        bool one = true; for (auto& s : e.steps) { o += (one ? L"" : L",") + std::wstring(L"{\"kind\":") + jsonQuote(s.kind) + L",\"a\":" + jsonQuote(s.a) + L",\"how\":" + jsonQuote(s.how) + L"}"; one = false; } o += L"]}"; }
    return toUtf8(o + L"]}");
}
std::wstring searchTemplate(const std::wstring& url) {
    if (url.find(L"%s") != std::wstring::npos) return url; auto hash = url.find(L'#'); auto base = url.substr(0, hash); auto q = base.find(L'?'); if (q == std::wstring::npos) return L""; auto parts = split(base.substr(q + 1), L'&'); int best = -1, rank = 99;
    static const wchar_t* const known[] = { L"q", L"query", L"search_query", L"search", L"keyword", L"keywords", L"k", L"s", L"text", L"term", L"wd", L"p", L"w" };
    for (int i = 0; i < (int)parts.size(); i++) { auto e = parts[i].find(L'='); if (e == std::wstring::npos || e + 1 >= parts[i].size()) continue; auto n = lower(parts[i].substr(0, e)); for (int k = 0; k < (int)std::size(known); k++) if (n == known[k] && k < rank) { rank = k; best = i; } }
    if (best < 0) { int one = 0; for (int i = 0; i < (int)parts.size(); i++) if (parts[i].find(L'=') != std::wstring::npos) { one++; best = i; } if (one != 1) return L""; }
    parts[best] = parts[best].substr(0, parts[best].find(L'=') + 1) + L"%s"; std::wstring o = base.substr(0, q + 1); for (size_t i = 0; i < parts.size(); i++) o += (i ? L"&" : L"") + parts[i]; return o;
}
std::wstring fillWords(const std::wstring& address, const std::wstring& words) {
    std::wstring w; for (unsigned char c : toUtf8(words)) { if (isalnum(c) || strchr("-_.~", c)) w += (wchar_t)c; else { wchar_t h[4]; swprintf_s(h, L"%%%02X", c); w += h; } } auto o = address; if (auto at = o.find(L"%s"); at != std::wstring::npos) o.replace(at, 2, w); return o;
}
std::wstring fillText(const std::wstring& text, const std::wstring& date, const std::wstring& time, const std::wstring& clip) {
    std::wstring o; for (size_t i = 0; i < text.size();) { bool hit = false; for (auto& [k, v] : std::initializer_list<std::pair<std::wstring, const std::wstring*>>{ { L"{date}", &date }, { L"{time}", &time }, { L"{clipboard}", &clip } }) if (text.compare(i, k.size(), k) == 0) { o += *v; i += k.size(); hit = true; break; } if (!hit) o += text[i++]; } return o;
}
