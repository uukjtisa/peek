#include "optimize/limit.h"
#include <algorithm>

int snap(int v, const Range& r) { return v <= 0 ? r.first : std::clamp((v + r.step / 2) / r.step * r.step, r.least, r.most); }

Relief relieve(double mb, double limit, bool canSqueeze, std::vector<TabNow> tabs) {
    if (limit <= 0 || mb <= limit) return {};
    if (canSqueeze) return { Ease::Squeeze, {} };
    std::erase_if(tabs, [](auto& t) { return t.busy; }); Relief r;
    for (auto& t : tabs) if (!t.frozen && t.away >= kFreezeAfter) r.tabs.push_back(t.id);
    if (!r.tabs.empty()) { r.what = Ease::Freeze; return r; }
    const bool later = std::any_of(tabs.begin(), tabs.end(), [](auto& t) { return !t.frozen || (!t.keep && t.away < kLetGoAfter); });
    std::sort(tabs.begin(), tabs.end(), [](auto& a, auto& b) { return a.away > b.away; });
    for (auto& t : tabs) if (!t.keep && t.away >= kLetGoAfter && mb > limit && r.tabs.size() < kAtOnce) { r.tabs.push_back(t.id); mb -= t.mb; }
    r.what = !r.tabs.empty() ? Ease::LetGo : later ? Ease::Wait : Ease::Stuck; return r;
}
bool outgrown(const Growth& g) { return g.base > 0 && g.age >= 10 * 60 * 1000 && g.now >= 900 && g.now >= g.base * 2.5; }
std::vector<Share> shares(double limitMb, double othersMb, double limitCpu, const std::vector<PageNow>& pages) {
    size_t front = 0, back = 0; for (auto& p : pages) (p.front ? front : back)++;
    const double room = (std::max)(0., limitMb - othersMb), behind = front ? room * .35 : room, each = back ? (std::max)(kBackFloor, behind / back) : 0;
    double used = 0; for (auto& p : pages) if (!p.front) used += (std::min)(p.mb, each);                        // what quiet pages don't need goes to the one in front
    const double ahead = front ? (std::max)(kFrontFloor, (room - used) / front) : 0, cBack = back ? (std::max)(kCpuFloor, limitCpu * (front ? .25 : 1) / back) : 0, cFront = front ? (std::max)(kCpuFloor, limitCpu * (back ? .75 : 1) / front) : 0;
    std::vector<Share> out; for (auto& p : pages) out.push_back({ p.pid, limitMb > 0 ? p.front ? ahead : each : 0, limitCpu > 0 ? p.front ? cFront : cBack : 0 }); return out;
}
