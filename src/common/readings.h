// Readings kept for a graph: the newest ten minutes as they came, everything older merged, with the lowest and highest of each stretch so a spike never disappears.
#pragma once
#include <algorithm>
#include <vector>

struct Beat { long long at; double mb, cpu; double mbLo, mbHi, cpuLo, cpuHi; int n = 1; Beat(long long t, double m, double c) : at(t), mb(m), cpu(c), mbLo(m), mbHi(m), cpuLo(c), cpuHi(c) {} };
class Readings {
public:
    static constexpr long long kFine = 615000; static constexpr size_t kMost = 4000;   // about 11 hours at 10 seconds; after that a stretch gets twice as long, so memory stays flat
    std::vector<Beat> fine, old; long long width = 10000;
    void add(long long t, double mb, double cpu) {
        auto later = [t](const Beat& b) { return b.at > t; }; fine.erase(std::remove_if(fine.begin(), fine.end(), later), fine.end()); old.erase(std::remove_if(old.begin(), old.end(), later), old.end());   // the clock was set back
        fine.push_back({ t, mb, cpu }); size_t k = 0; while (k < fine.size() && fine[k].at < t - kFine) put(old, fine[k++]); fine.erase(fine.begin(), fine.begin() + k);
        if (old.size() > kMost) { width *= 2; std::vector<Beat> all; for (auto& b : old) put(all, b); old = std::move(all); }
    }
private:
    void put(std::vector<Beat>& to, const Beat& b) {
        if (to.empty() || to.back().at / width != b.at / width) { to.push_back(b); return; } auto& a = to.back(); int n = a.n + b.n; a.mb = (a.mb * a.n + b.mb * b.n) / n; a.cpu = (a.cpu * a.n + b.cpu * b.n) / n; a.n = n;
        a.mbLo = (std::min)(a.mbLo, b.mbLo); a.mbHi = (std::max)(a.mbHi, b.mbHi); a.cpuLo = (std::min)(a.cpuLo, b.cpuLo); a.cpuHi = (std::max)(a.cpuHi, b.cpuHi);
    }
};
