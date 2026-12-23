#include "browser/site_access.h"
#include <algorithm>

static bool below(const std::wstring& host, const std::wstring& site) { return host == site || (host.size() > site.size() && host.compare(host.size() - site.size(), std::wstring::npos, site) == 0 && host[host.size() - site.size() - 1] == L'.'); }
bool SiteAccess::reaches(const std::wstring& host) const { if (mode == Every) return true; if (mode == Clicked) return !now.empty() && below(host, now); for (auto& s : sites) if (below(host, s)) return true; return false; }
// One match pattern, cut down to what is allowed. "<all_urls>" and "*://*/*" become one pattern a site.
static void cut(const std::wstring& p, const SiteAccess& a, std::vector<std::wstring>& out) {
    auto put = [&](const std::wstring& s) { if (std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s); }; const bool all = p == L"<all_urls>";
    if (startsWith(p, L"file:")) { if (a.files) put(p); return; }
    size_t at = p.find(L"://"); if (!all && at == std::wstring::npos) { put(p); return; }   // a permission's name, not a pattern
    std::vector<std::wstring> sites = a.mode == SiteAccess::Clicked ? (a.now.empty() ? std::vector<std::wstring>{} : std::vector<std::wstring>{ a.now }) : a.sites;
    if (all) { if (a.files) put(a.mode == SiteAccess::Every ? L"<all_urls>" : L"file:///*"); if (a.mode == SiteAccess::Every) { if (!a.files) { put(L"http://*/*"); put(L"https://*/*"); } } else for (auto& s : sites) put(L"*://*." + s + L"/*"); return; }
    if (a.mode == SiteAccess::Every) { put(p); return; }
    size_t from = at + 3, slash = p.find(L'/', from); if (slash == std::wstring::npos) slash = p.size(); auto host = p.substr(from, slash - from), head = p.substr(0, from), path = p.substr(slash); size_t port = host.find(L':'); if (port != std::wstring::npos) { path = host.substr(port) + path; host = host.substr(0, port); } bool wild = startsWith(host, L"*."); auto bare = wild ? host.substr(2) : host;
    for (auto& s : sites) if (host == L"*") put(head + L"*." + s + path); else if (below(bare, s)) put(p); else if (wild && below(s, bare)) put(head + L"*." + s + path);
}
static void cutList(Json& list, const SiteAccess& a) { std::vector<std::wstring> out; for (auto& p : list.items) cut(p.text, a, out); list.items.clear(); for (auto& s : out) { Json j; j.kind = Json::String; j.text = s; list.items.push_back(j); } }
void limitManifest(Json& m, const SiteAccess& a) {
    if (!a.narrow()) return; for (auto k : { L"host_permissions", L"permissions" }) if (m.fields.count(k)) cutList(m.fields[k], a);
    if (a.mode != SiteAccess::Every) m.fields.erase(L"optional_host_permissions");   // or it could ask its way back
    if (auto c = m.fields.find(L"content_scripts"); c != m.fields.end()) {
        for (auto& s : c->second.items) { if (s.fields.count(L"matches")) cutList(s.fields[L"matches"], a); if (!a.files) for (auto k : { L"match_about_blank", L"match_origin_as_fallback" }) s.fields.erase(k); }
        std::erase_if(c->second.items, [](const Json& s) { return s[L"matches"].items.empty(); }); if (c->second.items.empty()) m.fields.erase(c); }
}
std::vector<std::wstring> asksFor(const Json& m) {
    std::vector<std::wstring> o; bool sites = false; auto web = [](const std::wstring& p) { return p == L"<all_urls>" || p.find(L"://") != std::wstring::npos; };
    for (auto k : { L"permissions", L"host_permissions" }) for (auto& p : m[k].items) if (web(p.text)) sites = true; else if (!p.text.empty()) o.push_back(p.text);
    for (auto& c : m[L"content_scripts"].items) if (!c[L"matches"].items.empty()) sites = true; if (sites) o.insert(o.begin(), L"sites"); return o;
}
bool goodShortcut(const std::wstring& keys) {
    bool ctrl = false, alt = false; int names = 0; for (auto& p : split(keys, L'+')) if (p == L"Ctrl") ctrl = true; else if (p == L"Alt") alt = true; else if (p == L"Shift") {} else if (p.size() == 1 && ((p[0] >= L'A' && p[0] <= L'Z') || (p[0] >= L'0' && p[0] <= L'9'))) names++; else return false; return names == 1 && (ctrl || alt);
}
