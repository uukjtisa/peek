#include "import/groups.h"
#include "common/text.h"
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace {
// Every read is checked: these files belong to another program and may be cut off or changed at any time.
struct In { const std::string& b; size_t p, end; bool ok = true;
    In(const std::string& s, size_t from, size_t to) : b(s), p(from), end((std::min)(to, s.size())) { if (p > end) { p = end; ok = false; } }
    uint64_t var() { uint64_t r = 0; for (int s = 0; s < 64; s += 7) { if (p >= end) { ok = false; return 0; } auto c = (unsigned char)b[p++]; r |= (uint64_t)(c & 127) << s; if (c < 128) return r; } ok = false; return 0; }
    std::string take(uint64_t n) { if (!ok || n > end - p) { ok = false; return ""; } auto s = b.substr(p, (size_t)n); p += (size_t)n; return s; }
    bool more() const { return ok && p < end; } };
uint64_t fixed(const std::string& b, size_t at, int n) { uint64_t v = 0; if (at + n <= b.size()) memcpy(&v, b.data() + at, n); return v; }
bool unsnap(const std::string& s, std::string& o) {   // Snappy, the packing LevelDB uses
    In k(s, 0, s.size()); auto size = k.var(); if (!k.ok || size > 64u << 20) return false; o.clear(); o.reserve((size_t)size);
    while (k.more()) { auto t = (unsigned char)s[k.p++]; size_t len = 0, back = 0; if ((t & 3) == 0) { len = t >> 2; if (len >= 60) { int n = (int)len - 59; if (k.p + n > k.end) return false; len = (size_t)fixed(s, k.p, n); k.p += n; } len++; auto x = k.take(len); if (!k.ok) return false; o += x; continue; }
        int n = (t & 3) == 1 ? 1 : (t & 3) == 2 ? 2 : 4; if (k.p + n > k.end) return false; back = (size_t)fixed(s, k.p, n); k.p += n; if (n == 1) { len = ((t >> 2) & 7) + 4; back |= (size_t)(t >> 5) << 8; } else len = (t >> 2) + 1; if (!back || back > o.size() || o.size() + len > size) return false; for (size_t i = 0; i < len; i++) o += o[o.size() - back]; }
    return o.size() == size;
}
bool block(const std::string& f, uint64_t at, uint64_t size, std::vector<std::pair<std::string, std::string>>& out) {
    if (at > f.size() || size + 5 > f.size() - at) return false; auto raw = f.substr((size_t)at, (size_t)size), d = std::string(); auto how = f[(size_t)(at + size)]; if (how == 1) { if (!unsnap(raw, d)) return false; } else if (how == 0) d = raw; else return false;
    if (d.size() < 4) return false; auto marks = fixed(d, d.size() - 4, 4); if (marks * 4 + 4 > d.size()) return false; In k(d, 0, d.size() - 4 - (size_t)marks * 4); std::string key; while (k.more()) { auto same = k.var(), more = k.var(), len = k.var(); if (!k.ok || same > key.size()) return false; key = key.substr(0, (size_t)same) + k.take(more); auto v = k.take(len); if (!k.ok) return false; out.push_back({ key, std::move(v) }); } return k.ok;
}
struct Best { uint64_t at = 0; bool there = false; std::string value; };
}
std::map<std::string, std::string> readTable(const std::vector<std::string>& tables, const std::vector<std::string>& logs, const std::string& prefix) {
    std::map<std::string, Best> all; auto put = [&](const std::string& k, uint64_t at, bool there, std::string v) { if (k.compare(0, prefix.size(), prefix) != 0) return; auto& b = all[k]; if (at >= b.at) b = { at, there, std::move(v) }; };
    for (auto& f : tables) { if (f.size() < 48 || fixed(f, f.size() - 8, 8) != 0xdb4775248b80fb57ull) continue; In k(f, f.size() - 48, f.size() - 8); k.var(); k.var(); auto at = k.var(), size = k.var(); std::vector<std::pair<std::string, std::string>> index; if (!k.ok || !block(f, at, size, index)) continue;
        for (auto& [last, where] : index) { In w(where, 0, where.size()); auto a = w.var(), z = w.var(); std::vector<std::pair<std::string, std::string>> rows; if (w.ok) block(f, a, z, rows); for (auto& [key, v] : rows) if (key.size() >= 8) { auto tail = fixed(key, key.size() - 8, 8); put(key.substr(0, key.size() - 8), tail >> 8, (tail & 255) == 1, std::move(v)); } } }
    for (auto& f : logs) { std::string whole; for (size_t p = 0; p + 7 <= f.size();) { if (size_t left = 32768 - p % 32768; left < 7) { p += left; continue; } auto len = (size_t)fixed(f, p + 4, 2); int kind = f[p + 6]; if (!kind || p + 7 + len > f.size()) break; if (kind == 1 || kind == 2) whole.clear(); whole.append(f, p + 7, len); p += 7 + len; if (kind != 1 && kind != 4) continue;
            if (whole.size() < 12) continue; auto at = fixed(whole, 0, 8), n = fixed(whole, 8, 4); In k(whole, 12, whole.size()); for (uint64_t i = 0; i < n && k.more(); i++) { int what = whole[k.p++]; auto key = k.take(k.var()), v = what == 1 ? k.take(k.var()) : std::string(); if (k.ok) put(key, at + i, what == 1, std::move(v)); } } }
    std::map<std::string, std::string> o; for (auto& [k, b] : all) if (b.there) o[k] = std::move(b.value); return o;
}
namespace {
struct Fields { std::map<int, std::string> text; std::map<int, uint64_t> num; bool ok = true; };   // one message of Google's protobuf
Fields fieldsOf(const std::string& b) { Fields f; In k(b, 0, b.size()); while (k.more()) { auto t = k.var(); int n = (int)(t >> 3); switch (t & 7) { case 0: f.num[n] = k.var(); break; case 1: k.take(8); break; case 2: f.text[n] = k.take(k.var()); break; case 5: k.take(4); break; default: k.ok = false; } } f.ok = k.ok; return f; }
}
std::vector<OtherGroup> readGroups(const std::map<std::string, std::string>& saved) {
    std::map<std::string, OtherGroup> all; struct Row { uint64_t at; OtherTab tab; }; std::map<std::string, std::vector<Row>> rows; static const int colors[] = { 7, 7, 0, 1, 2, 3, 4, 5, 6, 2 };   // theirs: none, grey, blue, red, yellow, green, pink, purple, cyan, orange
    for (auto& [key, v] : saved) { if (key.compare(0, 19, "saved_tab_group-dt-") != 0) continue; auto out = fieldsOf(v); auto it = out.text.find(2); if (it == out.text.end()) continue; auto s = fieldsOf(it->second); if (!s.ok) continue;
        if (s.text.count(4)) { auto g = fieldsOf(s.text[4]); if (!g.ok) continue; auto& o = all[s.text[1]]; o.id = s.text[1]; o.title = trim(toWide(g.text[2])).substr(0, 80); auto c = g.num[3]; o.color = c < 10 ? colors[c] : 7; o.at = (long long)s.num[3]; }
        else if (s.text.count(5)) { auto t = fieldsOf(s.text[5]); auto url = toWide(t.text[3]); if (t.ok && (startsWith(url, L"http://") || startsWith(url, L"https://"))) rows[t.text[1]].push_back({ t.num[2], { url, toWide(t.text[4]) } }); } }
    std::vector<OtherGroup> o; for (auto& [id, g] : all) { auto r = rows.find(id); if (r == rows.end()) continue; std::stable_sort(r->second.begin(), r->second.end(), [](auto& a, auto& b) { return a.at < b.at; }); for (auto& t : r->second) g.tabs.push_back(std::move(t.tab)); o.push_back(std::move(g)); }
    std::stable_sort(o.begin(), o.end(), [](auto& a, auto& b) { return a.at > b.at; }); return o;
}
