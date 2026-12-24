#include "parts/pack.h"
#include "vault/crypto.h"

static const std::string kHead = "PEEKPART1\n";
std::string printOf(const std::string& b) { auto s = hex(sha256(b)); for (auto& c : s) if (c >= 'A' && c <= 'F') c += 'a' - 'A'; return s; }   // small letters, as in update.json
// The head, a line for each file (name, tab, size), an empty line, then the files one after another. The same files always give the same pack.
std::string writePack(const std::vector<std::pair<std::string, std::string>>& files) {
    std::string o = kHead, d; for (auto& [n, b] : files) { o += n + "\t" + std::to_string(b.size()) + "\n"; d += b; } return o + "\n" + d;
}
bool Pack::open(std::string bytes) {
    all_ = std::move(bytes); at_.clear(); if (all_.compare(0, kHead.size(), kHead) != 0) return false; std::vector<std::pair<std::string, size_t>> list; size_t p = kHead.size();
    for (;;) { size_t e = all_.find('\n', p); if (e == std::string::npos || list.size() > 500) return false; if (e == p) { p++; break; } size_t t = all_.find('\t', p); if (t == std::string::npos || t > e || e - t > 12) return false;
        size_t n = 0; for (size_t i = t + 1; i < e; i++) { if (all_[i] < '0' || all_[i] > '9') return false; n = n * 10 + (all_[i] - '0'); } list.push_back({ all_.substr(p, t - p), n }); p = e + 1; }
    for (auto& [n, size] : list) { if (size > all_.size() - p) { at_.clear(); return false; } at_[n] = { p, size }; p += size; } return p == all_.size();
}
std::string Pack::read(const std::string& n) const { auto k = at_.find(n); return k == at_.end() ? "" : all_.substr(k->second.first, k->second.second); }
std::vector<std::string> Pack::names() const { std::vector<std::string> o; for (auto& [n, p] : at_) o.push_back(n); return o; }
