#include "pilot/rules.h"
#include "common/text.h"
#include <algorithm>
#include <cwctype>

const AgentIn* AgentRules::find(const std::wstring& key) const { for (auto& a : in) if (a.key == key) return &a; return nullptr; }
static Lock lockOf(const Json& j) { int n = (int)j.number; return n == 1 ? Lock::Hard : n == 2 ? Lock::Off : Lock::Soft; }
AgentRules readAgentRules(const std::string& text) {
    AgentRules r; Json j; if (!Json::parse(text, j) || j.kind != Json::Object) return r;
    r.on = j[L"on"].flag; r.ask = j[L"ask"].kind != Json::Bool || j[L"ask"].flag; r.cursor = j[L"cursor"].kind != Json::Bool || j[L"cursor"].flag; r.mine = std::clamp((int)j[L"mine"].number, 0, 2); r.pill = std::clamp((int)j[L"pill"].number, 0, 2); r.wide = j[L"wide"].flag; r.left = j[L"left"].flag; if (j[L"px"].kind == Json::Number) { r.px = (int)j[L"px"].number; r.py = (int)j[L"py"].number; } r.send = lockOf(j[L"send"]); r.remove = lockOf(j[L"remove"]); r.full = j[L"full"].flag; r.read = r.full && j[L"read"].flag;
    for (auto& s : j[L"sites"].items) if (auto h = hostWord(s.text); !h.empty()) r.sites.push_back(h); for (auto& s : j[L"stopped"].items) if (!s.text.empty()) r.stopped.push_back(s.text);
    for (auto& a : j[L"in"].items) if (!a[L"key"].text.empty()) r.in.push_back({ a[L"key"].text, agentName(a[L"name"].text), agentName(a[L"program"].text), (long long)a[L"since"].number, a[L"session"].text }); return r;
}
std::string writeAgentRules(const AgentRules& r) {
    auto yes = [](bool b) { return b ? L"true" : L"false"; }; auto list = [](const std::vector<std::wstring>& v) { std::wstring s = L"["; for (auto& k : v) s += (s.size() > 1 ? L"," : L"") + jsonQuote(k); return s + L"]"; };
    std::wstring s = std::wstring(L"{\"on\":") + yes(r.on) + L",\"ask\":" + yes(r.ask) + L",\"cursor\":" + yes(r.cursor) + L",\"mine\":" + std::to_wstring(r.mine) + L",\"pill\":" + std::to_wstring(r.pill) + L",\"wide\":" + yes(r.wide) + L",\"left\":" + yes(r.left) + L",\"px\":" + std::to_wstring(r.px) + L",\"py\":" + std::to_wstring(r.py) + L",\"send\":" + std::to_wstring((int)r.send) + L",\"remove\":" + std::to_wstring((int)r.remove) + L",\"full\":" + yes(r.full) + L",\"read\":" + yes(r.read) + L",\"sites\":" + list(r.sites) + L",\"stopped\":" + list(r.stopped) + L",\"in\":[";
    for (auto& a : r.in) s += (&a == &r.in[0] ? L"" : L",") + std::wstring(L"{\"key\":") + jsonQuote(a.key) + L",\"name\":" + jsonQuote(a.name) + L",\"program\":" + jsonQuote(a.program) + L",\"since\":" + std::to_wstring(a.since) + L",\"session\":" + jsonQuote(a.session) + L"}"; return toUtf8(s + L"]}");
}
static std::wstring hostIn(const std::wstring& url) { size_t a = url.find(L"://"); if (a == std::wstring::npos) return L""; auto h = lower(url.substr(a + 3)); h = h.substr(0, h.find_first_of(L"/?#")); if (size_t at = h.rfind(L'@'); at != std::wstring::npos) h = h.substr(at + 1); if (size_t p = h.rfind(L':'); p != std::wstring::npos && h.back() != L']') h = h.substr(0, p); while (!h.empty() && h.back() == L'.') h.pop_back(); return startsWith(h, L"www.") ? h.substr(4) : h; }
std::wstring hostWord(const std::wstring& typed) { auto t = trim(typed); if (t.empty()) return L""; auto h = hostIn(t.find(L"://") == std::wstring::npos ? L"https://" + t : t); return h.empty() || h.size() > 253 || h.find_first_of(L" \t\"'<>,") != std::wstring::npos || h.find(L'.') == std::wstring::npos ? L"" : h; }
bool privateSite(const AgentRules& r, const std::wstring& url) {
    auto u = lower(url); if (startsWith(u, L"view-source:")) u = u.substr(12); if (size_t k = u.find(L".translate.goog"); k != std::wstring::npos) return !r.sites.empty();   // a copy of any site, under another name
    auto h = hostIn(u); for (auto& s : r.sites) if (h == s || (h.size() > s.size() && h.compare(h.size() - s.size() - 1, std::wstring::npos, L"." + s) == 0)) return true; return false;
}
std::wstring agentName(const std::wstring& n) { std::wstring o; for (wchar_t c : n) if (c >= 32 && c != 127 && !(c >= 0x202A && c <= 0x202E) && !(c >= 0x2066 && c <= 0x2069)) o += c; o = trim(o); if (o.size() > 32) o.resize(32); return o; }
bool sealedPage(const std::wstring& url) { auto u = lower(url); return startsWith(u, L"peek://agents") || startsWith(u, L"peek://accounts") || startsWith(u, L"peek://extras") || startsWith(u, L"peek://call") || startsWith(u, L"peek://teach") || startsWith(u, L"peek://split") || startsWith(u, L"devtools:"); }

// Words, not proof: a page can call its button anything. This is why the rule is also told to the agent.
Risk riskOf(const Target& t) {
    std::vector<std::wstring> w; std::wstring one; for (wchar_t c : lower(t.label.substr(0, 200)) + L" ") if (iswalnum(c) || c > 127) one += c; else if (!one.empty()) { w.push_back(one); one.clear(); } if (w.size() > 8) w.clear();
    auto any = [&](std::initializer_list<const wchar_t*> l, size_t in) { for (size_t i = 0; i < w.size() && i < in; i++) for (auto k : l) if (w[i] == k) return true; return false; }; auto pair = [&](const wchar_t* a, const wchar_t* b) { for (size_t i = 0; i + 1 < w.size(); i++) if (w[i] == a && w[i + 1] == b) return true; return false; };
    if (any({ L"delete", L"remove", L"erase", L"discard", L"deactivate", L"logout", L"signout", L"burahin", L"tanggalin" }, 2) || pair(L"sign", L"out") || pair(L"log", L"out") || pair(L"clear", L"all") || pair(L"empty", L"trash")) return Risk::Remove;
    bool link = t.tag == L"a" && !t.href.empty() && !startsWith(lower(t.href), L"javascript:") && t.href.find(L'#') == std::wstring::npos; if (link || t.search || t.login) return Risk::None;   // going somewhere, looking for something and signing in send nothing to anyone
    if (any({ L"send", L"post", L"publish", L"tweet", L"reply", L"comment", L"buy", L"pay", L"order", L"purchase", L"checkout", L"donate", L"transfer", L"submit", L"ipadala", L"bayaran", L"bilhin" }, 2) || pair(L"place", L"order") || pair(L"check", L"out") || pair(L"book", L"now")) return Risk::Send;
    return t.form ? Risk::Send : Risk::None;
}

std::vector<std::wstring> agentWords(const std::wstring& s) {
    std::vector<std::wstring> o; std::wstring w; bool in = false; wchar_t q = 0;
    for (size_t i = 0; i < s.size(); i++) { wchar_t c = s[i];
        if (c == L'\\' && i + 1 < s.size() && (s[i + 1] == L'"' || s[i + 1] == L'\'' || s[i + 1] == L'\\') && q != L'\'') { w += s[++i]; in = true; }
        else if (q) { if (c == q) q = 0; else w += c; } else if (c == L'"' || c == L'\'') { q = c; in = true; } else if (iswspace(c)) { if (in) o.push_back(w); w.clear(); in = false; } else { w += c; in = true; } }
    if (in) o.push_back(w); return o;
}
std::wstring AgentCall::rest(size_t from) const { std::wstring s; for (size_t i = from; i < words.size(); i++) s += (i > from ? L" " : L"") + words[i]; return s; }
int AgentCall::number(const wchar_t* k, int otherwise) const { auto v = get(k); return v.empty() || !iswdigit(v[0]) ? otherwise : _wtoi(v.c_str()); }
bool readAgentCall(const std::vector<std::wstring>& args, AgentCall& c, std::wstring& why) {
    static const wchar_t* const valued[] = { L"as", L"tab", L"profile", L"window", L"out", L"next", L"pages", L"scroll", L"urls", L"timeout", L"frame", L"css", L"text", L"html", L"attr", L"width", L"height", L"max", L"name", L"color", L"slow", L"group", L"folder", L"before", L"after", L"to", L"on", L"js", L"min", L"find", L"url", L"path" };
    static const wchar_t* const flags[] = { L"wake", L"ok", L"json", L"links", L"full", L"add", L"enter", L"site", L"file", L"here", L"new", L"force", L"all", L"csv", L"copy", L"double", L"right", L"idle", L"gone", L"load", L"images", L"left", L"remove", L"private", L"last", L"inputs", L"quiet", L"everywhere", L"reload" };
    for (size_t i = 0; i < args.size(); i++) { auto& a = args[i]; if (a == L"--") { for (i++; i < args.size(); i++) c.words.push_back(args[i]); break; } if (!startsWith(a, L"--") || a.size() < 3) { c.words.push_back(a); continue; }
        auto k = a.substr(2); std::wstring v; bool given = false; if (size_t e = k.find(L'='); e != std::wstring::npos) { v = k.substr(e + 1); k = k.substr(0, e); given = true; }
        if (std::find(std::begin(valued), std::end(valued), k) != std::end(valued)) { if (!given) { if (i + 1 >= args.size()) { why = L"--" + k + L" needs a value"; return false; } v = args[++i]; } c.options[k] = v; }
        else if (std::find(std::begin(flags), std::end(flags), k) != std::end(flags)) c.options[k] = L"1"; else { why = L"Unknown option --" + k + L". Put -- before words that start with two dashes"; return false; } }
    return true;
}
