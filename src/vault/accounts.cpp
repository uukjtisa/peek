#include "vault/accounts.h"
#include "browser/address.h"
#include "common/text.h"
#include "vault/crypto.h"
#include <algorithm>
#include <ctime>
#include <cwctype>
#include <map>

std::wstring siteOf(const std::wstring& url) {
    std::wstring h = url.find(L"://") == std::wstring::npos ? hostOf(L"https://" + url) : hostOf(url); return startsWith(h, L"www.") ? h.substr(4) : h;
}
// Endings under which anyone can have a site: an account for one of them must never be offered to its neighbours.
static bool shared(const std::wstring& host) {
    if (host.find(L'.') == std::wstring::npos) return true; static const wchar_t* const list = L" co.uk com.au co.jp co.kr co.in co.nz co.za com.br com.ph com.sg com.my com.hk com.tw com.cn com.mx edu.ph gov.ph org.ph net.ph org.uk ac.uk gov.uk net.au org.au github.io gitlab.io pages.dev workers.dev vercel.app netlify.app web.app firebaseapp.com herokuapp.com blogspot.com wordpress.com appspot.com azurewebsites.net cloudfront.net amazonaws.com onrender.com fly.dev glitch.me repl.co replit.app surge.sh neocities.org weebly.com wixsite.com ";
    return std::wstring(list).find(L" " + host + L" ") != std::wstring::npos;
}
bool sameSite(const std::wstring& saved, const std::wstring& page) {
    auto a = siteOf(saved), b = siteOf(page); if (a.empty() || b.empty()) return false; if (a == b) return true;
    return !shared(a) && b.size() > a.size() + 1 && b.compare(b.size() - a.size(), a.size(), a) == 0 && b[b.size() - a.size() - 1] == L'.';
}
bool sameOwner(const std::wstring& a, const std::wstring& b) {
    if (sameSite(a, b) || sameSite(b, a)) return true; auto h = siteOf(a); size_t dot = h.find(L'.'); return dot != std::wstring::npos && sameSite(L"https://" + h.substr(dot + 1), b);
}
std::vector<int> accountsFor(const Vault& v, const std::wstring& page) {
    std::vector<int> r; for (int i = 0; i < (int)v.all.size(); i++) if (!v.all[i].gone && sameSite(v.all[i].url, page)) r.push_back(i); auto host = siteOf(page);
    std::stable_sort(r.begin(), r.end(), [&](int a, int b) { bool x = siteOf(v.all[a].url) == host, y = siteOf(v.all[b].url) == host; return x != y ? x : v.all[a].used > v.all[b].used; }); return r;
}
Account* findAccount(Vault& v, const std::wstring& id) { for (auto& a : v.all) if (!a.gone && a.id == id) return &a; return nullptr; }
std::wstring nameFor(const std::wstring& site) {
    auto p = split(site, L'.'); if (p.size() < 2) return site; size_t k = p.size() - 2; if (k > 0 && p[k].size() <= 3 && p.back().size() == 2) k--; auto n = p[k]; if (!n.empty()) n[0] = (wchar_t)towupper(n[0]); return n;
}
Account newAccount(std::wstring url, std::wstring user, std::wstring pass, std::wstring name) {
    Account a; a.id = toWide(hex(randomBytes(12))); if (url.find(L"://") == std::wstring::npos) url = L"https://" + url; a.url = std::move(url); a.user = std::move(user); a.pass = std::move(pass); a.name = name.empty() ? nameFor(siteOf(a.url)) : std::move(name); a.changed = time(nullptr); a.dirty = true; return a;
}

std::string writeVault(const Vault& v) {
    std::wstring j = L"{\"v\":1,\"checked\":" + std::to_wstring(v.checked) + L",\"never\":["; bool first = true; auto sep = [&] { if (!first) j += L","; first = false; }; auto q = [](const std::wstring& s) { return jsonQuote(s); };
    for (auto& n : v.never) { sep(); j += q(n); } j += L"],\"all\":["; first = true;
    for (auto& a : v.all) { sep(); j += L"{\"id\":" + q(a.id) + L",\"n\":" + q(a.name) + L",\"u\":" + q(a.url) + L",\"w\":" + q(a.user) + L",\"p\":" + q(a.pass) + L",\"o\":" + q(a.note) + L",\"c\":" + std::to_wstring(a.changed) + L",\"l\":" + std::to_wstring(a.used) + L",\"r\":" + q(a.remote) + L",\"e\":" + q(a.revision) + L",\"f\":" + std::to_wstring(a.dirty + 2 * a.gone + 4 * a.leaked) + L"}"; }
    j += L"],\"sync\":{\"email\":" + q(v.sync.email) + L",\"device\":" + q(v.sync.device) + L",\"refresh\":" + q(v.sync.refresh) + L",\"key\":" + q(toWide(base64(v.sync.key))) + L",\"when\":" + std::to_wstring(v.sync.when) + L"}}";
    auto o = toUtf8(j); wipe(j); return o;
}
bool readVault(const std::string& s, Vault& v) {
    Json j; if (!Json::parse(s, j) || j[L"v"].number != 1) return false; v = {}; v.checked = (long long)j[L"checked"].number; for (auto& n : j[L"never"].items) v.never.push_back(n.text);
    for (auto& k : j[L"all"].items) { Account a; a.id = k[L"id"].text; a.name = k[L"n"].text; a.url = k[L"u"].text; a.user = k[L"w"].text; a.pass = k[L"p"].text; a.note = k[L"o"].text; a.changed = (long long)k[L"c"].number; a.used = (long long)k[L"l"].number; a.remote = k[L"r"].text; a.revision = k[L"e"].text; int f = (int)k[L"f"].number; a.dirty = f & 1; a.gone = f & 2; a.leaked = f & 4; if (!a.id.empty()) v.all.push_back(std::move(a)); }
    auto& y = j[L"sync"]; v.sync.email = y[L"email"].text; v.sync.device = y[L"device"].text; v.sync.refresh = y[L"refresh"].text; v.sync.when = (long long)y[L"when"].number; unbase64(toUtf8(y[L"key"].text), v.sync.key); return true;
}

bool readCsv(const std::string& file, std::vector<Account>& out) {
    std::wstring s = toWide(file); size_t i = !s.empty() && s[0] == 0xFEFF; std::vector<std::vector<std::wstring>> rows(1, { L"" }); bool quoted = false;
    for (; i < s.size(); i++) { wchar_t c = s[i]; auto& cell = rows.back().back();
        if (quoted) { if (c != L'"') cell += c; else if (i + 1 < s.size() && s[i + 1] == L'"') { cell += c; i++; } else quoted = false; }
        else if (c == L'"') quoted = true; else if (c == L',') rows.back().push_back(L""); else if (c == L'\n') rows.push_back({ L"" }); else if (c != L'\r') cell += c; }
    std::map<std::wstring, size_t> at; for (size_t k = 0; k < rows[0].size(); k++) at[lower(trim(rows[0][k]))] = k;
    auto col = [&](std::initializer_list<const wchar_t*> names) { for (auto n : names) if (auto k = at.find(n); k != at.end()) return (int)k->second; return -1; };
    int url = col({ L"url", L"login_uri", L"website" }), user = col({ L"username", L"login_username", L"user" }), pass = col({ L"password", L"login_password" }), name = col({ L"name", L"title" }), note = col({ L"note", L"notes" }), type = col({ L"type" });
    if (url < 0 || pass < 0) return false; auto get = [](const std::vector<std::wstring>& r, int k) { return k >= 0 && k < (int)r.size() ? r[k] : std::wstring(); };
    for (size_t k = 1; k < rows.size(); k++) { auto& r = rows[k]; if (type >= 0 && get(r, type) != L"login" && !get(r, type).empty()) continue; auto u = get(r, url), p = get(r, pass); if (p.empty() || siteOf(u).empty() || startsWith(lower(u), L"android://") || startsWith(lower(u), L"chrome://")) { if (r.size() > 1) { Account bad; out.push_back(bad); } continue; }
        auto n = trim(get(r, name)); if (n.empty() || n.find(L'.') != std::wstring::npos) n = nameFor(siteOf(u)); auto a = newAccount(u.substr(0, u.find(L',')), get(r, user), p, n); a.note = get(r, note); out.push_back(std::move(a)); }
    for (auto& r : rows) for (auto& c : r) wipe(c); wipe(s); return true;
}
Imported mergeAccounts(Vault& v, std::vector<Account> from) {
    Imported r; for (auto& a : from) {
        if (a.pass.empty()) { r.skipped++; continue; } Account* same = nullptr; for (auto& b : v.all) if (!b.gone && siteOf(b.url) == siteOf(a.url) && lower(b.user) == lower(a.user)) { same = &b; break; }
        if (!same) { v.all.push_back(std::move(a)); r.added++; } else if (same->pass == a.pass) r.already++; else { if (!same->pass.empty()) { if (!same->note.empty()) same->note += L"\n"; same->note += L"Password before the import: " + same->pass; } same->pass = a.pass; same->changed = a.changed; same->dirty = true; same->leaked = false; r.updated++; } }   // the old one is kept: the file may be the older of the two
    return r;
}
std::string writeCsv(const Vault& v) {
    auto q = [](const std::wstring& s) { std::wstring o = L"\""; for (wchar_t c : s) { if (c == L'"') o += c; o += c; } return o + L"\""; }; std::wstring s = L"name,url,username,password,note\r\n";
    for (auto& a : v.all) if (!a.gone) s += q(a.name) + L"," + q(a.url) + L"," + q(a.user) + L"," + q(a.pass) + L"," + q(a.note) + L"\r\n"; auto o = toUtf8(s); wipe(s); return o;
}
bool isWeak(const std::wstring& p) {
    if (p.size() < 8) return true; int kinds = 0; bool a = false, b = false, c = false, d = false; for (wchar_t k : p) { if (iswlower(k)) a = true; else if (iswupper(k)) b = true; else if (iswdigit(k)) c = true; else d = true; } kinds = a + b + c + d;
    std::wstring l = lower(p); for (auto w : { L"password", L"qwerty", L"12345", L"abc123", L"iloveyou", L"letmein", L"admin", L"welcome", L"111111" }) if (l.find(w) != std::wstring::npos && p.size() < 14) return true;
    int unique = 0; for (size_t i = 0; i < p.size(); i++) unique += p.find(p[i]) == i; return unique < 5 || (p.size() < 12 && kinds < 3);
}
bool isReused(const Vault& v, const Account& a) { if (a.pass.empty()) return false; for (auto& b : v.all) if (!b.gone && b.id != a.id && b.pass == a.pass && !sameSite(b.url, a.url) && !sameSite(a.url, b.url)) return true; return false; }
