#include "shield/hosts.h"
#include "common/text.h"
#include <algorithm>

template <class C> static uint64_t numberOf(const C* s, size_t n) { uint64_t h = 1469598103934665603ull; for (size_t i = 0; i < n; i++) { h ^= (uint64_t)(unsigned)s[i]; h *= 1099511628211ull; } return h; }
size_t HostList::add(const std::string& rules) {
    Json j; if (!Json::parse(rules, j)) return 0; size_t was = all_.size();
    for (auto& r : j.items) {
        if (r[L"action"][L"type"].text != L"block") continue; auto& c = r[L"condition"]; bool plain = true;
        for (auto& [k, v] : c.fields) if (k != L"requestDomains" && k != L"domainType" && k != L"urlFilter" && !(k == L"resourceTypes" && v.items.size() > 3)) plain = false; if (!plain) continue;
        auto& f = c[L"urlFilter"].text; for (auto& d : c[L"requestDomains"].items) if (f.empty()) all_.push_back(numberOf(d.text.data(), d.text.size()));
        if (f.size() > 4 && startsWith(f, L"||") && f.back() == L'^' && f.find_first_of(L"/*?=:|^", 2) == f.size() - 1) all_.push_back(numberOf(f.data() + 2, f.size() - 3));   // ||server^
    } return all_.size() - was;
}
void HostList::done() { std::sort(all_.begin(), all_.end()); all_.erase(std::unique(all_.begin(), all_.end()), all_.end()); all_.shrink_to_fit(); }
bool HostList::has(const std::wstring& host) const {
    for (size_t at = 0;;) { size_t dot = host.find(L'.', at); if (dot == std::wstring::npos) return false; if (std::binary_search(all_.begin(), all_.end(), numberOf(host.data() + at, host.size() - at))) return true; at = dot + 1; }   // never a whole ending like "com"
}
