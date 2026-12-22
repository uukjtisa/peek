#include "ui/bar_layout.h"
#include <algorithm>

namespace bar {
// Shrinks like CSS flexbox: in proportion to the starting width, never below the minimum.
static std::vector<float> widths(int n, int active, float room, int pinned) {
    std::vector<float> w(n); std::vector<bool> fixed(n, false); for (int i = 0; i < pinned && i < n; i++) if (i != active) { w[i] = kPinned; fixed[i] = true; }
    auto want = [&](int i) { return i == active ? kActive : kTab; };
    auto least = [&](int i) { return i == active ? kActiveMin : kTabMin; };
    room -= kGap * std::max(0, n - 1);
    for (;;) {
        float left = room, base = 0;
        for (int i = 0; i < n; i++) if (fixed[i]) left -= w[i]; else base += want(i);
        float k = base > 0 ? std::min(1.f, std::max(0.f, left / base)) : 1;
        bool again = false;
        for (int i = 0; i < n; i++) if (!fixed[i]) {
            w[i] = want(i) * k;
            if (w[i] < least(i)) { w[i] = least(i); fixed[i] = true; again = true; }
        }
        if (!again) return w;
    }
}
int slot(const std::vector<float>& w, int dragged, float left) {
    float x = 0; int at = 0;
    for (int i = 0; i < (int)w.size(); i++) { if (i == dragged) continue; if (x + w[i] / 2 < left) at++; x += w[i] + kGap; }
    return at;
}
Layout arrange(float width, int n, int active, int ext, float scroll, Held held, int pinned) {
    Layout l; float x = 4;
    auto put = [&](Span& s, float w) { s = { x, w }; x += w; };
    put(l.back, kButton); put(l.forward, kButton); put(l.reload, kButton); x += 4;
    // Extension buttons give way before the tabs do; the menu still reaches them.
    float fixedRight = kButton * 3 + kCaption * 3, fixedMid = kButton + kDragMin;
    int shown = std::max(0, std::min(ext, (int)((width - x - fixedMid - fixedRight - kActiveMin - kButton) / kButton)));
    float room = width - x - fixedMid - fixedRight - shown * kButton;
    auto total = [&](const std::vector<float>& w) { float t = kGap * std::max(0, n - 1); for (float v : w) t += v; return t; };
    auto w = widths(n, active, room, pinned);
    auto small = [&](int i) { return i < pinned && i != active; };
    if (held.tab > 0) { std::vector<float> k(n, held.tab); for (int i = 0; i < n; i++) if (small(i)) k[i] = kPinned; if (active >= 0 && active < n) k[active] = held.active; if (total(k) <= room + .5f) w = k; }
    float all = 0;
    if (total(w) > room + .5f) { l.overflow = true; all = 44; room -= all; w = widths(n, active, room, pinned); if (active >= 0 && active < n) w[active] = std::clamp(room, 0.f, w[active]); }
    if (held.tab <= 0 && n > 1 && active >= 0 && active < n && w[active] > kActiveShare) {
        int others = 0; float other = 0; for (int i = 0; i < n; i++) if (i != active && !small(i)) { others++; other = w[i]; }
        float spare = w[active] - kActiveShare, wish = (kCloseMin - other) * others;
        if (others && wish > 0) { float take = std::min(spare, wish); for (int i = 0; i < n; i++) if (i != active && !small(i)) w[i] += take / others; w[active] -= take; }
    }
    float sum = total(w);
    l.strip = { x, std::max(0.f, std::min(sum, room)) };
    l.scrollMax = std::max(0.f, sum - l.strip.w);
    float pos = 0, a0 = 0, a1 = 0;
    for (int i = 0; i < n; i++) { l.tabs.push_back({ pos, w[i] }); if (i == active) { a0 = pos; a1 = pos + w[i]; } pos += w[i] + kGap; }
    if (scroll < 0) scroll = a1 > l.strip.w ? a1 - l.strip.w : 0, scroll = std::min(scroll, a0);
    l.scroll = std::clamp(scroll, 0.f, l.scrollMax);
    for (auto& t : l.tabs) t.x += l.strip.x - l.scroll;
    x += l.strip.w;
    if (all) put(l.all, all);
    put(l.add, kButton);
    float right = std::max(x + kDragMin, width - fixedRight - shown * kButton);
    l.drag = { x, right - x }; x = right;
    for (int i = 0; i < shown; i++) { Span s; put(s, kButton); l.extensions.push_back(s); }
    put(l.phone, kButton); put(l.pin, kButton); put(l.more, kButton);
    put(l.minimise, kCaption); put(l.maximise, kCaption); put(l.close, kCaption);
    return l;
}
}
