#include "parts/pack.h"
#include "vault/crypto.h"
#include <windows.h>
#include <compressapi.h>

static const std::string kHead = "PEEKPART1\n", kSmall = "PEEKPART2\n";   // the second is the first, pressed as a whole by Windows
std::string printOf(const std::string& b) { auto s = hex(sha256(b)); for (auto& c : s) if (c >= 'A' && c <= 'F') c += 'a' - 'A'; return s; }   // small letters, as in update.json
static std::string pressed(const std::string& in) {
    COMPRESSOR_HANDLE h = nullptr; if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h)) return in; std::string o(in.size() + 4096, 0); SIZE_T n = 0; bool ok = Compress(h, in.data(), in.size(), o.data(), o.size(), &n) != 0; CloseCompressor(h); if (!ok || n + 512 > in.size()) return in; o.resize(n); return kSmall + o;
}
static bool unpress(std::string& s) {
    DECOMPRESSOR_HANDLE h = nullptr; if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h)) return false; auto* from = s.data() + kSmall.size(); SIZE_T z = s.size() - kSmall.size(), n = 0; Decompress(h, from, z, nullptr, 0, &n); std::string o; bool ok = n > 0 && n <= 200u << 20; if (ok) { o.resize(n); ok = Decompress(h, from, z, o.data(), o.size(), &n) && n == o.size(); } CloseDecompressor(h); if (ok) s = std::move(o); return ok;
}
// The head, a line for each file (name, tab, size), an empty line, then the files one after another. The same files always give the same pack.
std::string writePack(const std::vector<std::pair<std::string, std::string>>& files) {
    std::string o = kHead, d; for (auto& [n, b] : files) { o += n + "\t" + std::to_string(b.size()) + "\n"; d += b; } return pressed(o + "\n" + d);
}
bool Pack::open(std::string bytes) {
    all_ = std::move(bytes); at_.clear(); if (all_.compare(0, kSmall.size(), kSmall) == 0 && !unpress(all_)) return false; if (all_.compare(0, kHead.size(), kHead) != 0) return false; std::vector<std::pair<std::string, size_t>> list; size_t p = kHead.size();
    for (;;) { size_t e = all_.find('\n', p); if (e == std::string::npos || list.size() > 500) return false; if (e == p) { p++; break; } size_t t = all_.find('\t', p); if (t == std::string::npos || t > e || e - t > 12) return false;
        size_t n = 0; for (size_t i = t + 1; i < e; i++) { if (all_[i] < '0' || all_[i] > '9') return false; n = n * 10 + (all_[i] - '0'); } list.push_back({ all_.substr(p, t - p), n }); p = e + 1; }
    for (auto& [n, size] : list) { if (size > all_.size() - p) { at_.clear(); return false; } at_[n] = { p, size }; p += size; } return p == all_.size();
}
std::string Pack::read(const std::string& n) const { auto k = at_.find(n); return k == at_.end() ? "" : all_.substr(k->second.first, k->second.second); }
std::vector<std::string> Pack::names() const { std::vector<std::string> o; for (auto& [n, p] : at_) o.push_back(n); return o; }
