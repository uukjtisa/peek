#include "ui/bar_layout.h"
#include <algorithm>
#include <cmath>

namespace bar {
// Shrinks like CSS flexbox: in proportion to the starting width, never below the minimum.
static bool folded(const Shape& s, int i) { for (auto& c : s.chips) if (c.folded && i >= c.first && i < c.first + c.count) return true; return false; }
static bool loud(const Shape& s, int i) { return std::find(s.loud.begin(), s.loud.end(), i) != s.loud.end(); }
static float extras(int n, const Shape& s) {   // names and gaps
    float t = 0; int items = (int)s.chips.size(); for (auto& c : s.chips) t += c.w; for (int i = 0; i < n; i++) items += !folded(s, i); return t + kGap * std::max(0, items - 1);
}
static std::vector<float> widths(int n, int active, float room, int pinned, const Shape& s, float least0 = kActiveMin) {
    std::vector<float> w(n); std::vector<bool> fixed(n, false); for (int i = 0; i < n; i++) if (folded(s, i)) fixed[i] = true; else if (i < pinned && i != active) { w[i] = kPinned; fixed[i] = true; }
    auto want = [&](int i) { return i == active ? s.active : kTab; };
    auto least = [&](int i) { return i == active ? std::min(least0, s.active) : loud(s, i) ? kSoundMin : kTabMin; };
    room -= extras(n, s);
    // The open tab keeps its text for as long as the others can still show a name.
    if (active >= 0 && active < n) { float left = room - s.active; int others = 0; for (int i = 0; i < n; i++) if (i != active) { if (fixed[i]) left -= w[i]; else others++; }
        if (others && left / others >= kCloseMin + 24 && left / others < kTab) { for (int i = 0; i < n; i++) if (i != active && !fixed[i]) w[i] = left / others; w[active] = s.active; return w; } }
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
Drop dropTab(const std::vector<float>& w, const std::vector<Chip>& chips, int dragged, float left, int was) {
    struct Seat { float x, w; int group; bool hidden; }; std::vector<Seat> seats; std::vector<float> chipX(chips.size(), 0); float x = 0;
    for (int i = 0; i < (int)w.size(); i++) {
        int g = -1; for (int k = 0; k < (int)chips.size(); k++) if (i >= chips[k].first && i < chips[k].first + chips[k].count) g = k;
        if (g >= 0 && i == chips[g].first) { chipX[g] = x; x += chips[g].w + kGap; }
        if (i == dragged) continue;
        bool hide = g >= 0 && chips[g].folded; seats.push_back({ hide ? chipX[g] : x, hide ? chips[g].w : w[i], g, hide }); if (!hide) x += w[i] + kGap;
    }
    Drop d; for (auto& s : seats) if (s.x + s.w / 2 < left) d.at++;
    int a = d.at > 0 ? seats[d.at - 1].group : -1, b = d.at < (int)seats.size() ? seats[d.at].group : -1;
    if (a >= 0 && a == b) { if (!chips[a].folded) d.group = a; else while (d.at < (int)seats.size() && seats[d.at].group == a) d.at++; return d; }
    if (a >= 0 && !chips[a].folded) { auto& s = seats[d.at - 1]; if (left < s.x + s.w + (was == a ? 24 : -10)) { d.group = a; return d; } }
    if (b >= 0 && !chips[b].folded && left > chipX[b] + (was == b ? -6 : chips[b].w * .5f)) { d.group = b; return d; }
    // the only tab of its group stays with the name until it is pulled well away
    if (was >= 0 && chips[was].count == 1 && dragged == chips[was].first && left > chipX[was] - 24 && left < chipX[was] + chips[was].w + w[dragged] * .6f) d.group = was;
    return d;
}
Drop dropPair(std::vector<float> w, std::vector<Chip> chips, int first, float left, int group) {
    if (first < 0 || first + 1 >= (int)w.size()) return dropTab(w, chips, first, left, group);
    w[first] += kGap + w[first + 1]; w.erase(w.begin() + first + 1); for (auto& c : chips) if (first >= c.first && first < c.first + c.count) c.count--; else if (c.first > first) c.first--; return dropTab(w, chips, first, left, group);
}
std::vector<Line> listLines(int n, const std::vector<Chip>& chips) {
    std::vector<Line> o; for (int i = 0; i < n; i++) { int g = -1; for (int k = 0; k < (int)chips.size(); k++) if (i >= chips[k].first && i < chips[k].first + chips[k].count) g = k; if (g >= 0 && chips[g].first == i) o.push_back({ -1, g, true }); if (g < 0 || !chips[g].folded) o.push_back({ i, g }); } return o;
}
Drop dropLine(int n, const std::vector<Chip>& chips, Line held, float top) {
    Drop d; if (held.head) {   // whole blocks: a single tab, or another group
        float y = 0; for (int i = 0; i < n;) { int g = -1; for (int k = 0; k < (int)chips.size(); k++) if (chips[k].first == i) g = k; int many = g >= 0 ? chips[g].count : 1; float h = kLine * (g < 0 ? 1 : chips[g].folded ? 1 : 1 + many); if (g != held.group) { if (y + h / 2 < top + 4) d.at += many; y += h; } i += many; }
        d.group = held.group; return d; }
    auto all = listLines(n, chips); std::vector<Line> rest; int was = held.group; for (auto& l : all) if (l.head || l.tab != held.tab) rest.push_back(l);
    int i = std::clamp((int)std::lround(top / kLine), 0, (int)rest.size()); const Line* a = i > 0 ? &rest[i - 1] : nullptr; const Line* b = i < (int)rest.size() ? &rest[i] : nullptr; float into = top + kLine / 2 - i * kLine;
    auto without = [&](int k) { return k - (held.tab < k); };
    d.at = !b ? n - 1 : without(b->head ? chips[b->group].first : b->tab);
    if (a && a->group >= 0) { auto& g = chips[a->group]; if (g.folded) d.at = std::max(d.at, without(g.first + g.count)); else if ((b && !b->head && b->group == a->group) || into < kLine * (was == a->group ? .9f : .35f)) d.group = a->group; }
    return d;
}
int stepGroup(int n, const std::vector<Chip>& chips, int g, int way) {
    int first = chips[g].first; if (way > 0) { int next = first + chips[g].count; if (next >= n) return first; for (auto& c : chips) if (c.first == next) return first + c.count; return first + 1; }
    if (first <= 0) return first; for (auto& c : chips) if (c.first + c.count == first) return first - c.count; return first - 1;
}
int dropGroup(const std::vector<float>& w, const std::vector<Chip>& chips, int group, float left) {
    auto in = [&](int i) { for (int k = 0; k < (int)chips.size(); k++) if (i >= chips[k].first && i < chips[k].first + chips[k].count) return k; return -1; };
    float x = 0; int at = 0, seen = 0;
    for (int i = 0; i < (int)w.size();) {
        int g = in(i), n = g >= 0 ? chips[g].count : 1; float size = g >= 0 ? chips[g].w : w[i];
        if (g >= 0 && !chips[g].folded) for (int k = i; k < i + n; k++) size += kGap + w[k];
        if (g != group || group < 0) { if (x + size / 2 < left) at = seen + n; x += size + kGap; seen += n; } i += n;
    }
    return at;
}
int extensionRoom(float width) { float left = width - 8 - kButton * 3 - kButton * 2 - kCaption * 3 - kButton - kDragMin; return std::clamp((int)((left * .42f) / kButton), 2, 10); }
Layout floating(float width) { Layout l; float name = std::max(0.f, width - kCaption - kButton - 8); l.strip = { 4, name }; l.tabs = { { 4, name } }; l.last = 1; l.add = { width - kCaption - kButton, kButton }; l.close = { width - kCaption, kCaption }; return l; }
Layout arrange(float width, int n, int active, int ext, int from, Held held, int pinned, const Shape& given) {
    Shape shape = given; const bool tight = width < kTight; const float gap = tight ? kDragTight : kDragMin, least = tight ? kActiveTight : kActiveMin;
    Layout l; float x = 4;
    auto put = [&](Span& s, float w) { s = { x, w }; x += w; };
    if (shape.lead) put(l.lead, kButton);
    put(l.back, kButton); put(l.forward, tight ? 0 : kButton); put(l.reload, kButton); x += 4;
    if (shape.agent > 0 && shape.agentLeft) { put(l.agent, shape.agent); put(l.stop, shape.stop); x += 6; }
    // Extension buttons give way before the tabs do; the menu still reaches them.
    const float before = (tight || !shape.gauge ? 0 : kButton) + (shape.face ? kButton : 0), agent = shape.agent > 0 && !shape.agentLeft ? shape.agent + shape.stop + 10 : 0;   // the gauge and the face, left of the menu
    float fixedRight = agent + before + kButton + kCaption * 3, fixedMid = kButton + gap;
    int shown = std::max(std::min(ext, 2), tight ? 0 : std::min(ext, (int)((width - x - fixedMid - fixedRight - kActiveMin - kButton) / kButton)));
    float room = width - x - fixedMid - fixedRight - shown * kButton;
    auto total = [&](const std::vector<float>& w) { float t = extras(n, shape); for (float v : w) t += v; return t; };
    auto w = widths(n, active, room, pinned, shape, least);
    auto small = [&](int i) { return (i < pinned && i != active) || folded(shape, i); };
    if (held.tab > 0) { std::vector<float> k(n, held.tab); for (int i = 0; i < n; i++) if (small(i)) k[i] = folded(shape, i) ? 0 : kPinned; if (active >= 0 && active < n) k[active] = held.active; for (int i = 0; i < n; i++) if (i != active && !small(i) && loud(shape, i)) k[i] = std::max(k[i], kSoundMin); if (total(k) <= room + .5f) w = k; }
    float all = shape.list ? kAll : 0; room -= all; const bool partly = shape.shown > 0 && shape.shown < n; bool over = n > 0 && total(w) > room + .5f - (partly ? kSpare : 0);
    if (over) { room -= kAll - all; all = kAll; 
        // The open tab comes with its group's name. When both don't fit, the name becomes a dot.
        float beside = 0; if (active >= 0 && active < n) for (auto& c : shape.chips) if (!c.folded && active >= c.first && active < c.first + c.count) { if (room - c.w - kGap < std::min(kActiveShare, shape.active)) c.w = std::min(c.w, kDot); beside = c.w + kGap; }
        w = widths(n, active, room, pinned, shape, least);
        // Pinned tabs don't scroll away. In a very narrow window as many stay as leave the open tab its room, or the others half of the row.
        for (int k = std::min(pinned, n - 1); k > 0; k--) { float t = 0; for (int i = 0; i < k; i++) t += w[i] + kGap; bool in = active >= 0 && active < k; const float give = in ? std::max(0.f, w[active] - kActivePins) : 0, cut = in ? std::max(0.f, t - kGap - room) : 0; if (cut > give + .5f || (!in && room - t - beside < (active >= 0 && active < n ? std::min(w[active], kActivePins) : room / 2))) continue; if (in) w[active] -= cut, t -= cut; l.pins = k; l.pinsW = t; break; }
        if (active >= 0 && active < n) w[active] = std::clamp(room - (active >= l.pins ? l.pinsW : 0) - beside, 0.f, w[active]); }
    if (held.tab <= 0 && n > 1 && active >= 0 && active < n && w[active] > kActiveShare) {
        int others = 0; float other = 0; for (int i = 0; i < n; i++) if (i != active && !small(i) && !loud(shape, i)) { others++; other = w[i]; }
        float spare = w[active] - kActiveShare, wish = (kCloseMin - other) * others;
        if (others && wish > 0) { float take = std::min(spare, wish); for (int i = 0; i < n; i++) if (i != active && !small(i) && !loud(shape, i)) w[i] += take / others; w[active] -= take; }
    }
    // The full row first, then the part of it that shows.
    float pos = 0; std::vector<float> starts(n), ends(n); std::vector<int> of(n, -1); std::vector<Span> chips(shape.chips.size());
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < (int)shape.chips.size(); k++) { auto& c = shape.chips[k]; if (i >= c.first && i < c.first + c.count) of[i] = k; if (c.first == i) { chips[k] = { pos, c.w }; pos += c.w + kGap; } }
        bool in = folded(shape, i), head = of[i] >= 0 && shape.chips[of[i]].first == i; l.tabs.push_back({ pos, in ? 0 : w[i] }); starts[i] = head || in ? chips[of[i]].x : pos; ends[i] = in ? chips[of[i]].x + chips[of[i]].w : pos + w[i]; if (!in) pos += w[i] + kGap;
    }
    int a = 0, b = n; float extra = 0; const float sum = std::max(0.f, pos - (n ? kGap : 0));
    if (over) {
        const int P = l.pins, on = active >= P ? active : -1; const float free = room - l.pinsW; auto name = [&](int i) { int k = of[i]; return k >= 0 && i > shape.chips[k].first && !shape.chips[k].folded ? shape.chips[k].w + kGap : 0; };   // its group's name comes along
        auto cost = [&](int i, int j) { return ends[j] - starts[i] + name(i); };
        a = std::clamp(from < 0 ? shape.start : from, P, n - 1); if (folded(shape, a)) a = shape.chips[of[a]].first;
        if (from < 0 && on >= 0 && on < n) { a = std::min(a, on); while (a < on && cost(a, on) > free + .5f) a++; }
        b = on < 0 && l.pins && cost(a, a) > free + .5f ? a : a + 1; if (from < 0 && on >= a && on < n) b = on + 1; auto fits = [&](int i, int j) { return cost(i, j) <= free + .5f - (partly && j - i + 1 + P > shape.shown ? kSpare : 0); }; while (b < n && fits(a, b)) b++;
        while (a > P && fits(a - 1, b - 1)) a--; if (folded(shape, a)) a = shape.chips[of[a]].first;
        if (partly && a == P && b == n) { Shape loose = given; loose.shown = 0; return arrange(width, n, active, ext, from, held, pinned, loose); }   // everything fits after all
        extra = name(a); if (extra + ends[b - 1] - starts[a] > free + .5f || b == a) extra = 0;
        if (on >= a && on < b) { float more = std::clamp(free - extra - (ends[b - 1] - starts[a]), 0.f, std::max(0.f, shape.active - w[active])); l.tabs[active].w += more; for (int i = active; i < n; i++) { ends[i] += more; if (i > active) { l.tabs[i].x += more; starts[i] += more; } } for (auto& c : chips) if (c.x > l.tabs[active].x) c.x += more; }
    }
    l.first = a; l.last = b; l.scroll = n ? starts[a] - extra - l.pinsW : 0; l.strip = { x, over ? std::min(room, l.pinsW + extra + ends[b - 1] - starts[a]) : std::max(0.f, std::min(sum, room)) };
    for (int i = 0; i < n; i++) l.tabs[i].x += l.strip.x - (i < l.pins ? 0 : l.scroll);
    for (int k = 0; k < (int)chips.size(); k++) { auto& c = shape.chips[k]; bool some = c.first < b && c.first + c.count > a; float at = chips[k].x + l.strip.x - l.scroll; if (over && some && c.first < a) { at = l.strip.x + l.pinsW; some = extra > 0; } l.chips.push_back({ at, some ? c.w : 0 }); }
    x += l.strip.w;
    if (all) put(l.all, all);
    put(l.add, kButton);
    float right = std::max(x + gap, width - fixedRight - shown * kButton);
    l.drag = { x, right - x }; x = right; if (agent > 0) { x += 4; put(l.agent, shape.agent); put(l.stop, shape.stop); x += 6; }
    for (int i = 0; i < shown; i++) { Span s; put(s, kButton); l.extensions.push_back(s); }
    put(l.gauge, tight || !shape.gauge ? 0 : kButton); if (shape.face) put(l.face, kButton); put(l.more, kButton);
    put(l.minimise, kCaption); put(l.maximise, kCaption); put(l.close, kCaption);
    if (shape.edit && !shape.list && active >= 0 && active < n && width < kTypeAlone && l.tabs[active].w < kTypeRoom) {
        const float left = l.strip.x, wide = std::min(kActive, l.more.x - before - agent - gap - left);
        for (auto& t : l.tabs) t = { left, 0 }; for (auto& c : l.chips) c = { left, 0 };
        l.tabs[active] = l.strip = { left, wide }; l.first = active; l.last = active + 1; l.pins = 0; l.pinsW = 0; l.scroll = 0; l.all = { left + wide, 0 }; l.add = { left + wide, 0 }; l.extensions.clear(); l.drag = { left + wide, l.more.x - before - left - wide };
    }
    return l;
}
}
