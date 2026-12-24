#include "import/snss.h"
#include "common/text.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>

namespace {
// Their files hold a row of orders: "tab 5 went to this page", "tab 5 is the third one", "tab 5 closed".
struct Bits { const std::string& b; size_t p, end; bool ok = true;
    int32_t num() { if (p + 4 > end) { ok = false; return 0; } int32_t v; memcpy(&v, b.data() + p, 4); p += 4; return v; }
    std::string text(int size) { auto n = num(); size_t len = (size_t)n * size; if (!ok || n < 0 || len > end - p) { ok = false; return ""; } auto s = b.substr(p, len); p += (len + 3) & ~(size_t)3; return s; } };
struct Tab { int window = 0, at = 0, now = -1; bool pinned = false; std::map<int, OtherTab> pages; };
}
std::vector<OtherTab> readSession(const std::string& b) {
    std::vector<OtherTab> o; if (b.size() < 8 || b.compare(0, 4, "SNSS") != 0) return o; std::map<int, Tab> tabs; std::map<int, int> order;
    for (size_t p = 8; p + 3 <= b.size();) {
        uint16_t size; memcpy(&size, b.data() + p, 2); p += 2; if (!size || p + size > b.size()) break; auto what = (unsigned char)b[p]; Bits k{ b, p + 1, p + size }; p += size;
        if (what == 0) { int w = k.num(), t = k.num(); if (k.ok) { tabs[t].window = w; order.emplace(w, (int)order.size()); } } else if (what == 2) { int t = k.num(), at = k.num(); if (k.ok) tabs[t].at = at; } else if (what == 7) { int t = k.num(), at = k.num(); if (k.ok) tabs[t].now = at; }
        else if (what == 12) { int t = k.num(); if (k.ok && k.p < k.end) tabs[t].pinned = b[k.p] != 0; } else if (what == 16) { int t = k.num(); if (k.ok) tabs.erase(t); } else if (what == 17) { int w = k.num(); if (k.ok) std::erase_if(tabs, [&](auto& t) { return t.second.window == w; }); }
        else if (what == 6) { k.num(); int t = k.num(), at = k.num(); auto url = k.text(1); auto title = k.text(2); if (!k.ok) continue; std::wstring name(title.size() / 2, 0); memcpy(name.data(), title.data(), name.size() * 2); tabs[t].pages[at] = { toWide(url), name }; }
    }
    std::vector<const Tab*> all; for (auto& [id, t] : tabs) if (!t.pages.empty()) all.push_back(&t);
    std::stable_sort(all.begin(), all.end(), [&](auto* x, auto* y) { int a = order.count(x->window) ? order[x->window] : 999, c = order.count(y->window) ? order[y->window] : 999; return a != c ? a < c : x->at < y->at; });
    for (auto* t : all) { auto k = t->pages.find(t->now); if (k == t->pages.end()) k = std::prev(t->pages.end()); auto page = k->second; if (startsWith(page.url, L"http://") || startsWith(page.url, L"https://")) { page.pinned = t->pinned; o.push_back(page); } }
    return o;
}
