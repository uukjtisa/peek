#include "shield/fixes.h"
#include "browser/address.h"
#include "common/text.h"
#include "vault/accounts.h"
#include <algorithm>
#include <map>

static const wchar_t* const kKinds[] = { L"hide", L"out", L"press", L"free", L"skip", L"scroll", L"time", L"set", L"deaf", L"timer", L"block", L"let" };
static bool one(const std::wstring& k, std::initializer_list<const wchar_t*> l) { return std::any_of(l.begin(), l.end(), [&](auto x) { return k == x; }); }
static bool hostly(const std::wstring& h) { if (h.empty() || h.size() > 253 || h[0] == L'.' || h.back() == L'.') return false; for (wchar_t c : h) if (!(c >= L'a' && c <= L'z') && !(c >= L'0' && c <= L'9') && c != L'.' && c != L'-' && c != L'_') return false; return true; }
static std::vector<std::wstring> cutAt(const std::wstring& s, wchar_t at) { std::vector<std::wstring> o; size_t from = 0; for (;;) { size_t p = s.find(at, from); o.push_back(trim(s.substr(from, p == std::wstring::npos ? p : p - from))); if (p == std::wstring::npos) return o; from = p + 1; } }
static std::wstring array(const std::vector<std::wstring>& v) { std::wstring o = L"["; for (auto& x : v) o += (o.size() > 1 ? L"," : L"") + jsonQuote(x); return o + L"]"; }
static bool plainValue(const std::wstring& v) { if (one(v, { L"true", L"false", L"null", L"undefined", L"''", L"[]", L"{}", L"noop", L"yes", L"no" })) return true; return !v.empty() && v.size() < 9 && std::all_of(v.begin(), v.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; }); }   // never a piece of code: a rule can only switch things, not run them

// What a network rule may say after the $: which kinds of file, and whose.
static bool options(const std::wstring& text, std::wstring& condition, std::wstring& why) {
    static const std::map<std::wstring, const wchar_t*> kind = { { L"script", L"script" }, { L"image", L"image" }, { L"stylesheet", L"stylesheet" }, { L"css", L"stylesheet" }, { L"xhr", L"xmlhttprequest" }, { L"xmlhttprequest", L"xmlhttprequest" }, { L"frame", L"sub_frame" }, { L"subdocument", L"sub_frame" }, { L"media", L"media" }, { L"font", L"font" }, { L"websocket", L"websocket" }, { L"ping", L"ping" }, { L"object", L"object" }, { L"other", L"other" }, { L"document", L"main_frame" }, { L"doc", L"main_frame" } };
    std::vector<std::wstring> types, off, in, out; std::wstring more; if (!text.empty()) for (auto o : cutAt(text, L',')) {
        bool no = !o.empty() && o[0] == L'~'; if (no) o = o.substr(1); if (auto k = kind.find(o); k != kind.end()) { (no ? off : types).push_back(k->second); continue; }
        if (o == L"third-party" || o == L"3p" || o == L"first-party" || o == L"1p") { more = (o == L"third-party" || o == L"3p") != no ? L",\"domainType\":\"thirdParty\"" : L",\"domainType\":\"firstParty\""; continue; } if (o == L"important" || o == L"all") continue;
        if (startsWith(o, L"domain=") || startsWith(o, L"from=")) { for (auto d : cutAt(o.substr(o.find(L'=') + 1), L'|')) { bool n = !d.empty() && d[0] == L'~'; if (n) d = d.substr(1); if (!hostly(d)) { why = L"Not a site: " + d; return false; } (n ? out : in).push_back(d); } continue; }
        why = L"Peek can't do the option \u201c" + o + L"\u201d"; return false; }
    if (types.empty()) for (auto t : { L"sub_frame", L"script", L"image", L"stylesheet", L"font", L"media", L"websocket", L"xmlhttprequest", L"ping", L"object", L"other" }) if (std::find(off.begin(), off.end(), t) == off.end()) types.push_back(t);   // the page itself only when it is asked for
    condition = L",\"resourceTypes\":" + array(types) + more + (in.empty() ? L"" : L",\"initiatorDomains\":" + array(in)) + (out.empty() ? L"" : L",\"excludedInitiatorDomains\":" + array(out)); return true;
}
bool goodFix(const Fix& f, std::wstring* why) {
    auto no = [&](const wchar_t* w) { if (why) *why = w; return false; }; if (std::none_of(std::begin(kKinds), std::end(kKinds), [&](auto k) { return f.kind == k; })) return no(L"There is no such thing to teach"); bool net = f.kind == L"block" || f.kind == L"let";
    if (!f.site.empty() ? !hostly(f.site) : !net) return no(L"It needs a site"); if (f.what.size() > 1500 || f.value.size() > 500) return no(L"That is too long"); for (wchar_t c : f.what + f.value) if (c < 32) return no(L"It has to be one line");
    if (one(f.kind, { L"hide", L"out", L"press", L"set", L"timer", L"block", L"let" }) && f.what.empty()) return no(L"Say what");
    if (one(f.kind, { L"hide", L"out", L"press" })) { if (f.what.find_first_of(L"{}") != std::wstring::npos || one(f.what, { L"*", L"html", L"body", L":root" })) return no(L"That would take the whole page"); }
    if (f.kind == L"set") { if (!plainValue(f.value)) return no(L"The value may be true, false, null, undefined, a number, '', [], {} or noop"); for (wchar_t c : f.what) if (!iswalnum(c) && c != L'.' && c != L'_' && c != L'$') return no(L"The name is like  player.showAds"); }
    if (net) { std::wstring c, w; for (wchar_t k : f.what) if (k > 126 || k == L' ') return no(L"An address has no spaces or special letters"); if (!options(f.value, c, w)) { if (why) *why = w; return false; } if (!hostly(f.what)) { size_t n = std::count_if(f.what.begin(), f.what.end(), [](wchar_t k) { return iswalnum(k); }); if (n < 4 || f.what[0] == L'/' && f.what.back() == L'/' || startsWith(f.what, L"||*")) return no(L"That would match too much"); } }
    return true;
}
bool sameFix(const Fix& a, const Fix& b) { return a.kind == b.kind && a.site == b.site && a.what == b.what && a.value == b.value; }
bool fixFor(const Fix& f, const std::wstring& host) { auto under = [&](const std::wstring& s) { return !s.empty() && (host == s || (host.size() > s.size() && host.compare(host.size() - s.size() - 1, std::wstring::npos, L"." + s) == 0)); }; return under(f.site) || std::any_of(f.in.begin(), f.in.end(), under); }
std::wstring sayFix(const Fix& f) {
    auto n = f.name.empty() ? f.what.size() > 60 ? f.what.substr(0, 59) + L"\u2026" : f.what : f.name; auto k = f.kind;
    if (k == L"hide") return n + L" hidden"; if (k == L"out") return n + L" removed"; if (k == L"press") return n + L" pressed by itself"; if (k == L"free") return L"The player is kept free"; if (k == L"skip") return L"\u201cSkip\u201d is pressed by itself"; if (k == L"scroll") return L"The page can scroll"; if (k == L"time") return L"No waiting";
    if (k == L"set") return f.what + L" is always " + f.value; if (k == L"deaf") return f.what.empty() ? L"Scripts don't hear clicks on the page" : n + L" doesn't hear your clicks"; if (k == L"timer") return L"Timers with \u201c" + n + L"\u201d stopped"; return n + (k == L"let" ? L" let through" : L" blocked") + (f.site.empty() ? L" everywhere" : L" here");
}
bool readRule(const std::wstring& line, const std::wstring& site, std::vector<Fix>& out, std::wstring& why) {
    auto s = trim(line); if (s.empty() || s[0] == L'!') { why = L"Write a rule first"; return false; } auto add = [&](Fix f) { if (!goodFix(f, &why)) return false; out.push_back(std::move(f)); return true; };
    if (s.find(L"#@#") != std::wstring::npos || s.find(L"##^") != std::wstring::npos || s.find(L"#$#") != std::wstring::npos || s.find(L"#?#") != std::wstring::npos) { why = L"Peek can't do that kind of rule"; return false; }
    if (size_t p = s.find(L"##"); p != std::wstring::npos) {
        auto what = trim(s.substr(p + 2)); std::vector<std::wstring> on; if (p) for (auto& h : cutAt(lower(s.substr(0, p)), L',')) { if (!hostly(h)) { why = L"Not a site: " + h; return false; } on.push_back(h); } if (on.empty()) on.push_back(site);
        for (auto& h : on) { Fix f; f.site = h;
            if (startsWith(what, L"+js(") && what.back() == L')') {
                auto a = cutAt(what.substr(4, what.size() - 5), L','); auto n = a[0]; if (n.size() > 3 && n.compare(n.size() - 3, 3, L".js") == 0) n.resize(n.size() - 3); auto arg = [&](size_t i) { return i < a.size() ? a[i] : std::wstring(); }; auto text = [](std::wstring t) { return t.size() > 1 && t[0] == L'/' ? std::wstring() : t; };
                if (one(n, { L"set", L"set-constant" })) { f.kind = L"set"; f.what = arg(1); f.value = arg(2); if (f.value == L"noopFunc") f.value = L"noop"; if (f.value == L"emptyArr") f.value = L"[]"; if (f.value == L"emptyObj") f.value = L"{}"; }
                else if (one(n, { L"aeld", L"addEventListener-defuser", L"prevent-addEventListener" })) { f.kind = L"deaf"; f.what = text(arg(2)); }
                else if (one(n, { L"nostif", L"nosiif", L"no-setTimeout-if", L"no-setInterval-if", L"prevent-setTimeout", L"prevent-setInterval" })) { f.kind = L"timer"; f.what = text(arg(1)); }
                else if (one(n, { L"nano-stb", L"nano-sib", L"adjust-setTimeout", L"adjust-setInterval" })) f.kind = L"time";
                else { why = L"Peek doesn't know the script \u201c" + n + L"\u201d. It knows set, aeld, nostif, nosiif, nano-stb and nano-sib"; return false; } }
            else { if (what.find(L":has-text(") != std::wstring::npos || what.find(L":upward(") != std::wstring::npos || what.find(L":remove(") != std::wstring::npos || what.find(L":style(") != std::wstring::npos || what.find(L":matches-") != std::wstring::npos || what.find(L":xpath(") != std::wstring::npos) { why = L"Only plain CSS selectors work here"; return false; } f.kind = L"hide"; f.what = what; }
            if (!add(f)) return false; } return true; }
    Fix f; f.kind = L"block"; if (startsWith(s, L"@@")) { f.kind = L"let"; s = s.substr(2); } if (size_t d = s.rfind(L'$'); d != std::wstring::npos && d + 1 < s.size() && s[d + 1] != L'/') { f.value = s.substr(d + 1); s = s.substr(0, d); }
    if (startsWith(s, L"||") && s.size() > 3 && s.back() == L'^' && hostly(lower(s.substr(2, s.size() - 3)))) s = lower(s.substr(2, s.size() - 3)); f.what = s; f.name = s; return add(f);   // as in every list, a rule without a site is for all of them
}
std::wstring writeFixes(const std::vector<Fix>& l) {
    std::wstring o = L"["; for (auto& f : l) if (!f.tab) o += (o.size() > 1 ? L"," : L"") + std::wstring(L"{\"kind\":") + jsonQuote(f.kind) + L",\"site\":" + jsonQuote(f.site) + L",\"what\":" + jsonQuote(f.what) + (f.value.empty() ? L"" : L",\"value\":" + jsonQuote(f.value)) + (f.in.empty() ? L"" : L",\"in\":" + array(f.in)) + (f.by.empty() ? L"" : L",\"by\":" + jsonQuote(f.by)) + (f.name.empty() ? L"" : L",\"name\":" + jsonQuote(f.name)) + L",\"at\":" + std::to_wstring(f.at) + L"}"; return o + L"]";
}
std::vector<Fix> readFixes(const Json& j) {
    std::vector<Fix> o; for (auto& v : j.items) { Fix f; f.kind = v[L"kind"].text; f.site = v[L"site"].text; f.what = v[L"what"].text; f.value = v[L"value"].text; f.by = v[L"by"].text.substr(0, 60); f.name = v[L"name"].text.substr(0, 90); f.at = (long long)v[L"at"].number; for (auto& h : v[L"in"].items) if (hostly(h.text)) f.in.push_back(h.text); if (goodFix(f) && o.size() < 2000 && std::none_of(o.begin(), o.end(), [&](auto& k) { return sameFix(k, f); })) o.push_back(std::move(f)); } return o;
}
std::vector<std::wstring> fixRules(const std::vector<Fix>& l) {
    std::vector<std::wstring> o; for (auto& f : l) { if (f.kind != L"block" && f.kind != L"let") continue; std::wstring c, why; if (!options(f.value, c, why)) continue; auto here = f.in; if (!f.site.empty()) here.insert(here.begin(), f.site); else here.clear();
        if (!here.empty() && c.find(L"\"initiatorDomains\"") == std::wstring::npos) c += L",\"initiatorDomains\":" + array(here);
        o.push_back((f.tab > 0 ? L"\"peekTab\":" + std::to_wstring(f.tab) + L"," : std::wstring()) + L"\"priority\":" + std::wstring(f.kind == L"let" ? L"3000001" : L"3000000") + L",\"action\":{\"type\":\"" + (f.kind == L"let" ? L"allow" : L"block") + L"\"},\"condition\":{" + (hostly(f.what) ? L"\"requestDomains\":" + array({ f.what }) : L"\"urlFilter\":" + jsonQuote(f.what)) + c + L"}"); } return o;   // above every list: the user's own word counts most
}
// An address pattern as the lists write it: || starts at a server's name, | is an end, * anything, ^ whatever can't be part of a name.
static bool fits(const wchar_t* p, const wchar_t* u) {
    const wchar_t *star = nullptr, *from = nullptr;   // only the last * is ever tried again, so no pattern can take long
    for (;;) {
        if (*p == L'*') { while (*p == L'*') p++; star = p; from = u; }
        if (!*p) return true; bool ok = *p == L'|' && !p[1] ? !*u : *p == L'^' ? !*u || (!iswalnum(*u) && !wcschr(L"_-.%", *u)) : *u && *p == *u;
        if (ok) { if (*p == L'|' && !p[1]) return true; p++; if (*u) u++; continue; }
        if (!star || !*from) return false; p = star; u = ++from;
    }
}
static bool fitsUrl(std::wstring p, const std::wstring& url) {
    p = lower(p); auto u = lower(url); size_t host = u.find(L"://"), end; host = host == std::wstring::npos ? 0 : host + 3; end = u.find_first_of(L"/?#", host); if (end == std::wstring::npos) end = u.size();
    if (startsWith(p, L"||")) { for (size_t i = host; i < end; i++) if ((i == host || u[i - 1] == L'.') && fits(p.c_str() + 2, u.c_str() + i)) return true; return false; }
    if (p[0] == L'|') return fits(p.c_str() + 1, u.c_str()); for (size_t i = 0; i <= u.size(); i++) if (fits(p.c_str(), u.c_str() + i)) return true; return false;
}
int fixSays(const Fix& f, const std::wstring& url, const std::wstring& type, const std::wstring& page) {   // reads the very rule the engine gets, so both always agree
    auto rule = fixRules({ f }); Json j; if (rule.empty() || !Json::parse(toUtf8(L"{" + rule[0] + L"}"), j)) return 0; const Json& c = j[L"condition"]; auto to = lower(hostOf(url)), from = lower(hostOf(page));
    auto under = [](const std::wstring& h, const Json& l) { return std::any_of(l.items.begin(), l.items.end(), [&](auto& x) { auto& s = x.text; return h == s || (h.size() > s.size() && h[h.size() - s.size() - 1] == L'.' && h.compare(h.size() - s.size(), s.size(), s) == 0); }); };
    auto& types = c[L"resourceTypes"].items; if (std::none_of(types.begin(), types.end(), [&](auto& t) { return t.text == type; })) return 0;
    if (auto& d = c[L"initiatorDomains"]; !d.items.empty() && !under(from, d)) return 0; if (under(from, c[L"excludedInitiatorDomains"])) return 0;
    if (auto& d = c[L"domainType"].text; !d.empty() && (d == L"thirdParty") == sameOwner(url, page)) return 0;
    if (auto& d = c[L"requestDomains"]; !d.items.empty() ? !under(to, d) : !fitsUrl(c[L"urlFilter"].text, url)) return 0; return f.kind == L"let" ? -1 : 1;
}
std::wstring fixWords(const std::vector<Fix>& l) {
    std::wstring o = L"["; for (auto& f : l) { if (f.kind == L"block" || f.kind == L"let" || (f.kind == L"hide" && !f.tab)) continue; auto on = f.in; on.insert(on.begin(), f.site); o += (o.size() > 1 ? L"," : L"") + std::wstring(L"[") + array(on) + L"," + jsonQuote(f.kind) + L"," + jsonQuote(f.what) + L"," + jsonQuote(f.value) + L"]"; } return o + L"]";
}
