#include "ui/bar.h"
#include "ui/optimizer_panel.h"
#include "common/text.h"
#include "ui/theme.h"
#include <commctrl.h>
#include <uxtheme.h>
#include <windowsx.h>
#include <algorithm>
#include <cwctype>

HWND Bar::create(HWND parent) {
    WNDCLASSW w{}; w.lpszClassName = L"PeekBar"; w.lpfnWndProc = proc; w.hInstance = GetModuleHandleW(nullptr); w.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&w);
    CreateWindowExW(0, L"PeekBar", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 10, 10, parent, nullptr, w.hInstance, this);
    tip_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, hwnd_, nullptr, w.hInstance, nullptr);
    TOOLINFOW t{ sizeof t }; t.uFlags = TTF_SUBCLASS; t.hwnd = hwnd_; t.uId = 1; t.rect = { 0, 0, 1, 1 }; t.lpszText = (LPWSTR)L"";
    SendMessageW(tip_, TTM_ADDTOOLW, 0, (LPARAM)&t); SendMessageW(tip_, TTM_SETMAXTIPWIDTH, 0, 500);
    return hwnd_;
}
LRESULT CALLBACK Bar::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) { auto* b = (Bar*)((CREATESTRUCTW*)l)->lpCreateParams; b->hwnd_ = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)b); }
    auto* b = (Bar*)GetWindowLongPtrW(h, GWLP_USERDATA);
    return b ? b->on(m, w, l) : DefWindowProcW(h, m, w, l);
}
const bar::Span* Bar::span(Part p, int i) const {
    switch (p) {
    case Part::Back: return &l_.back; case Part::Forward: return &l_.forward; case Part::Reload: return &l_.reload; case Part::AllTabs: return &l_.all; case Part::Add: return &l_.add;
    case Part::Agent: return &l_.agent; case Part::AgentStop: return &l_.stop; case Part::Lead: return &l_.lead; case Part::Face: return &l_.face; case Part::Gauge: return &l_.gauge; case Part::More: return &l_.more; case Part::Minimise: return &l_.minimise; case Part::Maximise: return &l_.maximise; case Part::Close: return &l_.close;
    case Part::Tab: case Part::CloseTab: case Part::Star: case Part::Sound: return i >= 0 && i < (int)l_.tabs.size() ? &l_.tabs[i] : nullptr;
    case Part::Extension: return i >= 0 && i < (int)l_.extensions.size() ? &l_.extensions[i] : nullptr;
    case Part::Group: return i >= 0 && i < (int)l_.chips.size() ? &l_.chips[i] : nullptr;
    default: return nullptr;
    }
}
Part Bar::hit(POINT pt, int* index) const {
    float s = scaleOf(hwnd_), x = pt.x / s, y = pt.y / s; int dummy; if (!index) index = &dummy; *index = 0;
    if (y < 0 || y >= bar::kHeight) return Part::None;
    if (l_.strip.has(x)) {
        for (int i = 0; i < (int)l_.chips.size(); i++) if (l_.chips[i].has(x)) { *index = i; return Part::Group; }
        for (int i = 0; i < l_.last && i < (int)l_.tabs.size(); i++) if (l_.fits(i) && l_.tabs[i].has(x)) {
            *index = i; auto& t = l_.tabs[i]; if (i < (int)m_.tabs.size() && m_.tabs[i].sound && soundButton(i) && !(i == m_.active && edit_) && x >= t.x + soundLeft(i) && x < t.x + soundLeft(i) + 21) return Part::Sound;
            if (starAt(i) && x >= t.x + starLeft(i) && x < t.x + starLeft(i) + 21) return Part::Star;
            return closable(i) && x >= t.x + closeLeft(i) - 1 && x < t.x + t.w - 2 ? Part::CloseTab : Part::Tab;
        }
        return Part::Drag;
    }
    for (auto p : { Part::Agent, Part::AgentStop, Part::Lead, Part::Face, Part::Back, Part::Forward, Part::Reload, Part::AllTabs, Part::Add, Part::Gauge, Part::More, Part::Minimise, Part::Maximise, Part::Close }) if (span(p, 0)->has(x)) return p;
    for (int i = 0; i < (int)l_.extensions.size(); i++) if (l_.extensions[i].has(x)) { *index = i; return Part::Extension; }
    return Part::Drag;
}
POINT Bar::below(Part p, int i, bool rightEdge) const {
    float s = scaleOf(hwnd_); auto* k = span(p, i); POINT r{ k ? (int)((k->x + (rightEdge ? k->w : 0)) * s) : 0, (int)((bar::kHeight + 2) * s) };
    ClientToScreen(hwnd_, &r); return r;
}
void Bar::relayout(bool keep) {
    RECT r; GetClientRect(hwnd_, &r); if (l_.tabs.size() == m_.tabs.size() && dragged_ < 0) remember(); if (!l_.tabs.empty()) near_ = l_.first;
    if (carries) l_ = bar::floating(r.right / scaleOf(hwnd_)); else l_ = bar::arrange(r.right / scaleOf(hwnd_), (int)m_.tabs.size(), m_.active, (int)m_.extensions.size(), keep ? -1 : near_, held_, (int)std::count_if(m_.tabs.begin(), m_.tabs.end(), [](auto& t) { return t.pinned; }), shape());
    if (!carries && !edit_) shownNow_ = l_.last - l_.first + l_.pins;
    placeEdit(); InvalidateRect(hwnd_, nullptr, FALSE);
}
float Bar::chipWidth(const BarGroup& g) const {
    std::wstring n = g.name.substr(0, 40); if (g.folded) n += (n.empty() ? L"" : L"  ") + std::to_wstring(g.count);
    return n.empty() ? 20.f : std::min(150.f, Canvas::measure(n, { 12, true }) + 18);
}
// The open tab is as long as what it shows, between two limits. While its address is being typed it takes the full length.
static constexpr float kMask = 23, kWord = 62;   // a private tab: the mask in front of the site's icon, and the word before its address
bar::Shape Bar::shape() const {
    bar::Shape s; if (!m_.agent.empty() && !carries) { RECT r; GetClientRect(hwnd_, &r); float w = r.right / scaleOf(hwnd_); const bool brief = !m_.agentShort.empty(); s.agent = w < 820 ? 24.f : (std::min)(brief ? 130.f : 230.f, Canvas::measure(brief ? m_.agentShort : m_.agent, { 12, true }) + (brief ? 28 : 32)); s.stop = brief ? 28.f : 44.f; s.agentLeft = m_.agentLeft; } s.lead = m_.lead != 0; s.gauge = m_.gauge >= 0; s.face = m_.face != nullptr; s.start = near_; s.list = list_; s.shown = shownNow_; s.edit = edit_ != nullptr; for (int i = 0; i < (int)m_.tabs.size(); i++) if (m_.tabs[i].sound && i != m_.active && !m_.tabs[i].pinned) s.loud.push_back(i); for (auto& g : m_.groups) s.chips.push_back({ g.first, g.count, chipWidth(g), g.folded });
    if (m_.active < (int)m_.tabs.size() && !edit_) { auto& t = m_.tabs[m_.active]; float w = 9 + 23 + Canvas::measure(t.address) + 36 + (t.sound || (t.priv && !t.secret) ? 22 : 0) + (t.secret ? kMask + kWord : 0) + (t.canStar ? 22 : 0) + (t.insecure ? Canvas::measure(L"Not secure") + 8 : 0); s.active = std::clamp(w, bar::kTab, bar::kActive); }
    return s;
}
std::vector<float> Bar::rowWidths() const { std::vector<float> w; for (auto& t : l_.tabs) w.push_back(t.w); return w; }
std::vector<bar::Chip> Bar::chipsNow() const { auto c = shape().chips; for (size_t i = 0; i < c.size() && i < l_.chips.size(); i++) if (l_.chips[i].w > 0) c[i].w = l_.chips[i].w; return c; }   // as wide as they are drawn
bar::Drop Bar::dropFor(POINT p, float in, int dragged, int was) const {
    if (dragged >= 0 && dragged < (int)m_.tabs.size() && m_.tabs[dragged].join && m_.tabs.size() == l_.tabs.size()) { bool right = m_.tabs[dragged].join == 2; int first = dragged - right; if (first >= 0 && first + 1 < (int)l_.tabs.size()) { auto d = bar::dropPair(rowWidths(), chipsNow(), first, l_.inRow(tabLeft(p, in) - (right ? l_.tabs[first].w + bar::kGap : 0)), was); d.at += right; return d; } }
    return bar::dropTab(rowWidths(), chipsNow(), dragged, l_.inRow(tabLeft(p, in)), was); }
int Bar::groupSlot(int g, float edge) const { return bar::dropGroup(rowWidths(), chipsNow(), g, l_.inRow(edge)); }
// Where everything that can move belongs. A tab that doesn't fit is a sliver at the end it left by.
std::vector<Bar::Spot> Bar::spots() const {
    std::vector<Spot> o; float end = l_.strip.x + l_.strip.w; for (int i = 0; i < (int)l_.tabs.size() && i < (int)m_.tabs.size(); i++) { auto& t = l_.tabs[i]; o.push_back(l_.fits(i) ? Spot{ m_.tabs[i].id, t.x, t.w } : Spot{ m_.tabs[i].id, i < l_.first ? l_.strip.x + l_.pinsW : end, 0 }); }
    for (int g = 0; g < (int)l_.chips.size() && g < (int)m_.groups.size(); g++) { auto& c = l_.chips[g]; o.push_back({ (const void*)(INT_PTR)m_.groups[g].id, c.w > 0 ? c.x : m_.groups[g].first < l_.first ? l_.strip.x + l_.pinsW : end, c.w }); }
    if (l_.all.w > 0) o.push_back({ &l_.all, l_.all.x, l_.all.w }); o.push_back({ &l_.add, l_.add.x, l_.add.w }); return o;
}
Bar::Spot Bar::drawn(const void* id, float x, float w) const { for (auto& s : shown_) if (s.id == id) return s; return { id, x, w }; }
int Bar::hidden() const { int n = 0; for (int i = 0; i < (int)l_.tabs.size(); i++) n += !l_.fits(i) && l_.tabs[i].w > 0; return n; }
void Bar::remember() { if (l_.tabs.empty()) return; auto now = spots(); for (auto& s : now) s = drawn(s.id, s.x, s.w); shown_ = std::move(now); SetTimer(hwnd_, 3, 10, nullptr); }
float Bar::chipLeft(int g) const { auto& c = m_.groups[g]; auto& k = l_.chips[g]; if (dragged_ >= 0 && !c.folded && c.first < (int)l_.tabs.size() && !held(c.first) && l_.fits(c.first)) return shownLeft(c.first) - k.w - bar::kGap; return drawn((const void*)(INT_PTR)c.id, k.x, k.w).x; }
void Bar::set(BarModel m) {
    if (m.tabs.size() > m_.tabs.size()) held_ = {};
    bool same = m.active == m_.active && m.tabs.size() == m_.tabs.size(); const bool inView = l_.fits(m_.active);   // only scrolling the row by hand may leave the open tab out
    if (dragged_ < 0) remember(); if (!l_.tabs.empty()) near_ = l_.first; l_.tabs.clear(); m_ = std::move(m);
    bool busy = std::any_of(m_.tabs.begin(), m_.tabs.end(), [](auto& t) { return t.loading; });
    if (busy) SetTimer(hwnd_, 1, 33, nullptr); else KillTimer(hwnd_, 1);
    relayout(!same || inView);
}
void Bar::flash(int i) { flash_ = i; SetTimer(hwnd_, 2, 900, nullptr); InvalidateRect(hwnd_, nullptr, FALSE); }
void Bar::hoverMaximise(bool on) { if (on) hover(Part::Maximise, 0); else if (hot_ == Part::Maximise) hover(Part::None, 0); }
float Bar::insideTab(int i, POINT p) const { ScreenToClient(hwnd_, &p); return i < (int)l_.tabs.size() ? std::clamp(p.x / scaleOf(hwnd_) - l_.tabs[i].x, 0.f, l_.tabs[i].w) : 0; }
float Bar::tabLeft(POINT p, float in) const { ScreenToClient(hwnd_, &p); return p.x / scaleOf(hwnd_) - in; }
void Bar::hold() {
    if (held_.tab > 0 || m_.active >= (int)l_.tabs.size()) return;
    held_.active = l_.tabs[m_.active].w; for (int i = 0; i < (int)l_.tabs.size(); i++) if (i != m_.active && !m_.tabs[i].pinned) { held_.tab = l_.tabs[i].w; break; }
}
void Bar::letGo() {
    if (held_.tab <= 0) return;
    held_ = {}; relayout();
}
void Bar::drag(int i, float at) {
    if (i < 0 && dragged_ < 0) return;
    if (dragged_ < 0) { remember(); hover(Part::None, 0); }
    if (i < 0 && dragged_ < (int)m_.tabs.size()) { int o = other(); for (auto& s : shown_) if (s.id == m_.tabs[dragged_].id) s.x = dragLeft_; else if (o >= 0 && s.id == m_.tabs[o].id) s.x = shownLeft(o); }
    dragged_ = i; dragLeft_ = at; SetTimer(hwnd_, 3, 10, nullptr); InvalidateRect(hwnd_, nullptr, FALSE);
}
float Bar::shownLeft(int i) const {
    if (held(i) && i < (int)l_.tabs.size() && dragged_ < (int)l_.tabs.size()) {   // both halves of a split move as one block
        int o = other(), first = o >= 0 ? (std::min)(o, dragged_) : dragged_; float lead = o >= 0 && first != dragged_ ? l_.tabs[first].w + bar::kGap : 0, all = o >= 0 ? l_.tabs[o].w + l_.tabs[dragged_].w + bar::kGap : l_.tabs[dragged_].w;
        return std::clamp(dragLeft_ - lead, l_.strip.x, std::max(l_.strip.x, l_.strip.x + l_.strip.w - all)) + (i == first ? 0 : l_.tabs[first].w + bar::kGap); }
    return drawn(m_.tabs[i].id, l_.tabs[i].x, l_.tabs[i].w).x;
}
// Each tab covers a third of the distance home every frame, which eases out by itself.
void Bar::slide() {
    BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0); bool still = true; auto next = spots();
    auto step = [&](float now, float to) { float d = to - now; if (!moves || (d < .6f && d > -.6f)) return to; still = false; return now + d * .33f; };
    for (auto& s : next) { auto was = drawn(s.id, s.x, s.w); if (dragged_ >= 0 && dragged_ < (int)m_.tabs.size() && s.id == m_.tabs[dragged_].id) s.x = dragLeft_; else if (int o = other(); o >= 0 && s.id == m_.tabs[o].id) s.x = shownLeft(o); else s.x = step(was.x, s.x); s.w = step(was.w, s.w); }
    shown_ = std::move(next); if (still && dragged_ < 0) { shown_.clear(); KillTimer(hwnd_, 3); } InvalidateRect(hwnd_, nullptr, FALSE);
}
std::wstring withKeys(const std::wstring& tip, const wchar_t* act) { auto k = keysOf ? keysOf(act) : L""; return k.empty() ? tip : tip + L" (" + k + L")"; }
std::wstring Bar::tipFor(Part p, int i) const {
    switch (p) {
    case Part::Back: return withKeys(L"Back", L"back"); case Part::Forward: return withKeys(L"Forward", L"forward");
    case Part::Reload: return m_.active < (int)m_.tabs.size() && m_.tabs[m_.active].loading ? std::wstring(L"Stop (Esc)") : withKeys(L"Reload", L"reload");
    case Part::Tab: if (i < (int)m_.tabs.size()) { auto& t = m_.tabs[i]; return t.title + (t.url.empty() ? L"" : L"\n" + t.url.substr(0, 300)) + (t.asleep ? L"\nAsleep, wakes when clicked" : L""); } break;
    case Part::Group: if (i < (int)m_.groups.size()) { auto& g = m_.groups[i]; return (g.name.empty() ? L"Tab group" : g.name) + L", " + std::to_wstring(g.count) + (g.count == 1 ? L" tab" : L" tabs") + (g.folded ? L"\nClick to unfold" : L"\nClick to fold, right-click for more"); } break;
    case Part::CloseTab: return i == m_.active ? withKeys(L"Close tab", L"close") : L"Close tab"; case Part::Sound: return i < (int)m_.tabs.size() && m_.tabs[i].sound == 2 ? L"Unmute tab" : L"Mute tab"; case Part::AllTabs: return hidden() ? std::to_wstring(hidden()) + (hidden() == 1 ? L" tab doesn't" : L" tabs don't") + L" fit. Show all" : L"All tabs"; case Part::Add: return carries ? L"Back to its tab" : withKeys(L"New tab", L"newtab");
    case Part::Star: return i < (int)m_.tabs.size() && m_.tabs[i].starred ? withKeys(L"Bookmarked", L"bookmark") : withKeys(L"Bookmark this page", L"bookmark");
    case Part::Extension: if (i < (int)m_.extensions.size()) return m_.extensions[i].name; break;
    case Part::Agent: return m_.agent + L"\nClick to write to it, right-click for more" + (m_.agentState == 3 ? L"\nFull control: also private tabs, private sites and your logins" : L""); case Part::AgentStop: return m_.agents > 1 ? L"Stop them all. For just one, click the name" : L"Stop. It has to ask before it can come back";
    case Part::Lead: return m_.lead == 1 ? L"Main window. Closing it closes the side windows too" : L"Move these tabs back to the main window"; case Part::Face: return m_.who;
    case Part::Gauge: return L"Optimizer"; case Part::More: return L"More";
    default: break;
    }
    return L"";
}
void Bar::hover(Part p, int i) {
    if (p == hot_ && i == hotI_) return;
    hot_ = p; hotI_ = i; InvalidateRect(hwnd_, nullptr, FALSE);
    std::wstring s = tipFor(p, i); TOOLINFOW t{ sizeof t }; t.hwnd = hwnd_; t.uId = 1; t.lpszText = s.data();
    SendMessageW(tip_, TTM_POP, 0, 0); SendMessageW(tip_, TTM_UPDATETIPTEXTW, 0, (LPARAM)&t);
    if (auto* k = span(p, i)) { float d = scaleOf(hwnd_); t.rect = { (int)(k->x * d), 0, (int)((k->x + k->w) * d), (int)(bar::kHeight * d) }; } else t.rect = {};
    SendMessageW(tip_, TTM_NEWTOOLRECTW, 0, (LPARAM)&t);
}
void Bar::paint() {
    Canvas c(hwnd_); auto& t = theme(); c.clear(t.bar); const float y = 4;
    auto button = [&](const bar::Span& s, Part p, wchar_t g, bool on = false, bool off = false) {
        if (s.w <= 0) return;
        bool h = hot_ == p && !off; if (h || on) c.box(s.x, y, s.w, bar::kButtonH, t.hover, 4); if (h) c.ring(s.x, y, s.w, bar::kButtonH, t.strong, 4, 1);
        if (g) c.icon(g, s.x, y, s.w, bar::kButtonH, off ? t.line : on ? t.accent : t.text);
    };
    bool busy = m_.active < (int)m_.tabs.size() && m_.tabs[m_.active].loading;
    button(l_.back, Part::Back, 0xE72B, false, !m_.canBack); button(l_.forward, Part::Forward, 0xE72A, false, !m_.canForward); button(l_.reload, Part::Reload, busy ? 0xE711 : 0xE72C);
    auto allAt = drawn(&l_.all, l_.all.x, l_.all.w), addAt = drawn(&l_.add, l_.add.x, l_.add.w); addAt.x = (std::min)(addAt.x, (std::max)(l_.add.x, l_.drag.x + l_.drag.w - l_.add.w)); allAt.x = (std::min)(allAt.x, addAt.x - l_.all.w); const float stripEnd = l_.all.w > 0 ? allAt.x : addAt.x;   // the buttons after the tabs move with them
    c.clip(l_.strip.x, 0, (std::max)(0.f, stripEnd - l_.strip.x), bar::kHeight);
    for (int g = 0; g < (int)std::min(l_.chips.size(), m_.groups.size()); g++) {   // the name, and a line in its colour under its tabs
        auto& k = m_.groups[g]; float x = chipLeft(g), w = drawn((const void*)(INT_PTR)k.id, 0, l_.chips[g].w).w; if (w < 2) continue; c.clip(x, 0, w, bar::kHeight); auto ink = groupColor(k.color); bool on = hot_ == Part::Group && hotI_ == g; std::wstring n = k.name.substr(0, 40); if (k.folded) n += (n.empty() ? L"" : L"  ") + std::to_wstring(k.count);
        if (n.empty() || (l_.chips[g].w > 0 && l_.chips[g].w <= bar::kDot)) c.box(x + 3, y + 7, 14, 14, ink, 7, on ? .8f : 1); else { const float cy = k.folded ? y + 4 : y, ch = k.folded ? 20.f : bar::kButtonH;   /* an open group's name is the solid end of its outline */ c.box(x, cy, w, ch, ink, 6, on ? .85f : 1); if (!k.folded) c.box(x + w - 7, cy, 7, ch, ink, 0, on ? .85f : 1); c.text(n, x + 9, cy, l_.chips[g].w > 0 ? l_.chips[g].w - 14 : w, ch, groupInk(), { 12, true }); if (on && k.folded) c.ring(x, cy, w, ch, t.text, 6, 1); }
        c.unclip();
    }
    // Tabs in an open group sit a little smaller inside its outline, with their gaps. Only a split looks merged.
    auto inGroup = [&](int i) { for (auto& g : m_.groups) if (!g.folded && i >= g.first && i < g.first + g.count) return i == g.first + g.count - 1 ? 2 : 1; return 0; };
    auto under = [&](bool top) {   // one line around each open group: its name and all its tabs. A held tab from elsewhere passes over it; one of its own carries it along
        for (int g = 0; g < (int)std::min(l_.chips.size(), m_.groups.size()); g++) { auto& k = m_.groups[g]; if (k.folded) continue; float from = 1e9f, to = -1; bool mine = false;
            for (int i = k.first; i < k.first + k.count && i < (int)std::min(l_.tabs.size(), m_.tabs.size()); i++) { if (!l_.fits(i) && !held(i)) continue; mine |= held(i); float x = shownLeft(i), w = held(i) ? l_.tabs[i].w : drawn(m_.tabs[i].id, l_.tabs[i].x, l_.tabs[i].w).w; if (w < 2) continue; from = (std::min)(from, x - 2); to = (std::max)(to, x + w); }
            if (to < 0 || (top && !mine)) continue; if (float w = drawn((const void*)(INT_PTR)k.id, 0, l_.chips[g].w).w; w >= 2) from = (std::min)(from, chipLeft(g)); if (to - from > 12) c.ring(from, y, to - from, bar::kButtonH, groupColor(k.color), 6, 1.5f); }
    };
    for (int turn = 0, total = (int)std::min(l_.tabs.size(), m_.tabs.size()); turn <= total + 1; turn++) {
        if (turn == total) under(false);
        int i = turn == total ? other() : turn > total ? dragged_ : turn; if (i < 0 || i >= total || (turn < total && held(i))) continue;   // the held tab is drawn last, on top
        bar::Span s = l_.tabs[i]; auto at = drawn(m_.tabs[i].id, l_.fits(i) || held(i) ? s.x : 0, l_.fits(i) || held(i) ? s.w : 0); s = { shownLeft(i), held(i) ? s.w : at.w }; if (!l_.fits(i) && !held(i)) s.x = at.x; if (s.w < 2) continue; auto& b = m_.tabs[i]; bool a = i == m_.active, h = (hot_ == Part::Tab || hot_ == Part::CloseTab || hot_ == Part::Sound) && hotI_ == i;
        if (s.x + s.w < l_.strip.x || s.x > stripEnd) continue; c.clip(s.x - 2, 0, s.w + 4, bar::kHeight); if (!l_.fits(i) && !held(i)) h = false;
        if (held(i)) c.box(s.x - 2, y, s.w + 4, bar::kButtonH, t.bar);
        const int look = b.secret ? privateLook() : 2; const bool night = b.secret && look == 0 && !carries; const auto& ink = night ? t.privText : t.text; const auto& soft = night ? t.privDim : t.dim; const auto& under0 = night ? h && !a ? t.privHover : t.priv : a ? t.tab : h ? t.hover : t.bar; const float lit = night ? .2f : 1; const auto& lit0 = night ? t.white : t.line;
        const int in = inGroup(i); const float ty = y + (in ? 3 : 0), th = bar::kButtonH - (in ? 6 : 0), tw = s.w - (in == 2 ? 4 : 0);
        const bool one = joined(i), pairOn = one && (a || i + (b.join == 1 ? 1 : -1) == m_.active);
        if (one) { float x0 = s.x - (b.join == 2 ? bar::kGap / 2 : 0), w0 = tw + bar::kGap / 2; auto k = a ? t.tab : h ? t.hover : t.tab; float o = a || h ? 1.f : pairOn ? .5f : 0.f; if (o > 0) { c.box(x0, ty, w0, th, k, 4, o); if (o == 1) c.box(b.join == 1 ? x0 + w0 - 4 : x0, ty, 4, th, k); } }
        else if (carries) { } else if (night) c.box(s.x, ty, tw, th, h && !a ? t.privHover : t.priv, 4); else if (a) c.box(s.x, ty, tw, th, t.tab, 4); else if (h) c.box(s.x, ty, tw, th, t.hover, 4);
        if (night && one) c.box(s.x, ty, tw, th, h && !a ? t.privHover : t.priv, 4);
        if (b.secret && look < 2 && !carries) c.dash(s.x, ty, tw, th, look ? a || !b.asleep ? t.strong : t.edge : t.privLine, 4, look ? 1.5f : 1);
        else if (!carries && !one) c.ring(s.x, ty, tw, th, b.apart && (a || b.beside) ? t.accent : h ? t.text : a || !b.asleep ? t.strong : t.edge, 4, b.apart ? 1.5f : 1);   // clear: awake. Soft: asleep
        if (b.beside && !one && !b.apart) c.box(s.x + 5, ty, tw - 10, 2, t.accent, 1);   // on show beside the open tab
        bool slim = !a && s.w < bar::kCloseMin; float x = s.x + (b.pinned && !a ? (s.w - 16) / 2 : slim && h && closable(i) ? 4 : 9), o = b.asleep && !a ? .45f : 1;
        bool heard = b.sound && !(a && edit_), beside = heard && soundButton(i);
        bool only = false; if (b.secret) {   // the mask never leaves: not with sound, not pinned, not in the narrowest tab
            c.mask(x - .5f, y + 5.5f, 17, ink); only = (b.pinned && !a) || (!a && s.w < bar::kCloseMin + 30) || (a && edit_) || b.url.empty() || startsWith(b.url, L"peek://private"); if (!only) x += kMask; }
        if (only) { }
        else if (b.loading) c.spinner(x, y + 6, 16, turn_);
        else if (b.icon) c.picture(b.icon, x, y + 6, 16, o);
        else if (b.url.empty()) c.icon(0xE710, x, y + 6, 16, 16, t.dim, 10);
        else { std::wstring n = b.title.empty() ? b.address : b.title; c.box(x, y + 6, 16, 16, letterColor(b.address), 3, o); c.text(std::wstring(1, n.empty() ? L'?' : (wchar_t)towupper(n[0])), x, y + 6, 16, 16, t.white, { 10, true, Align::Center }); }
        if (b.bolt) { c.box(x + 9, y + 13, 11, 12, under0, 3); c.icon(0xE945, x + 9, y + 13, 11, 12, t.accent, 10); }   // a priority tab
        x += 23;
        if (!(a && edit_) && (a || s.w >= bar::kCloseMin + 16)) {
            const bool lock = b.priv && !b.secret && !heard; if (b.secret && a && !carries && tw > 250) { c.text(L"Private", x, y, kWord - 14, bar::kButtonH, ink, { 13, true }); c.box(x + kWord - 11, y + 7, 1, bar::kButtonH - 14, soft, 0, .5f); x += kWord; } float right = starAt(i) ? s.x + starLeft(i) - 2 : lock ? s.x + closeLeft(i) - 20 : beside ? s.x + soundLeft(i) - 2 : s.x + s.w - (a || closable(i) ? 28 : 7);
            if (a && b.insecure) { std::wstring n = L"Not secure"; float w = Canvas::measure(n) + 8; c.text(n, x, y, (std::min)(w, right - x), bar::kButtonH, t.danger); x += w; }
            if (right - x > 16) c.text(a && !(carries && !b.title.empty()) ? b.address : b.title.empty() ? b.address : b.title, x, y, right - x, bar::kButtonH, a ? ink : soft, {}, b.asleep && !a ? .6f : 1);
        }
        if (b.priv && !b.secret && !heard && !(a && edit_)) { if (a || s.w >= bar::kCloseMin + 16) c.icon(0xE72E, s.x + closeLeft(i) - 18, y + 4, 16, 20, agentColor(1), 11.f); else { c.box(x - 15, y + 14, 13, 12, h ? t.hover : t.bar, 3); c.icon(0xE72E, x - 15, y + 14, 13, 12, agentColor(1), 9); } }
        if (b.apart && !heard && !b.priv && !(a && edit_)) { c.box(x - 15, y + 14, 13, 12, under0, 3); c.icon(0xE89F, x - 15, y + 14, 13, 12, t.accent, 10); }
        if (heard && !beside) { float bx = x - 23 + 8; c.box(bx, y + 14, 13, 12, under0, 3); c.icon(b.sound == 2 ? 0xE74F : 0xE767, bx, y + 14, 13, 12, b.sound == 2 ? soft : ink, 10); }
        if (beside) { float bx = s.x + soundLeft(i); bool on = hot_ == Part::Sound && hotI_ == i; if (on) c.box(bx, y + 4, 21, 20, lit0, 3, lit); c.icon(b.sound == 2 ? 0xE74F : 0xE767, bx, y + 4, 21, 20, b.sound == 2 ? soft : ink, 13); }
        if (starAt(i)) { float bx = s.x + starLeft(i); bool on = hot_ == Part::Star; if (on) c.box(bx, y + 4, 21, 20, lit0, 3, lit); c.icon(b.starred ? 0xE735 : 0xE734, bx, y + 4, 21, 20, b.starred ? D2D1_COLOR_F{ 1, .8f, .3f, 1 } : on ? ink : soft, 12); }
        if (closable(i) && (!slim || h)) { float bx = s.x + closeLeft(i); bool on = hot_ == Part::CloseTab && hotI_ == i; if (on) c.box(bx, y + 4, 20, 20, lit0, 3, lit); c.icon(0xE8BB, bx, y + 4, 20, 20, on || h ? ink : soft, 9); }
        if ((a && edit_) || flash_ == i) c.ring(s.x, ty, tw, th, t.accent);
        c.unclip();
    }
    if (dragged_ >= 0) under(true);
    for (int i = 0; i + 1 < (int)m_.tabs.size(); i++) if (m_.tabs[i].join == 1 && joined(i)) {   // one outline around both halves of a split, and a thin line between them
        float x0 = shownLeft(i), x1 = shownLeft(i + 1); if (x0 > stripEnd || x1 < x0) continue; float end = x1 + (held(i) ? l_.tabs[i + 1].w : drawn(m_.tabs[i + 1].id, l_.tabs[i + 1].x, l_.tabs[i + 1].w).w); if (end - x0 < 12) continue;   /* folded away with its group */ bool on = i == m_.active || i + 1 == m_.active, asleep = m_.tabs[i].asleep && m_.tabs[i + 1].asleep;
        const int in = inGroup(i + 1); const float ty = y + (in ? 3 : 0), th = bar::kButtonH - (in ? 6 : 0); if (in == 2) end -= 4;
        if (!(on && edit_)) { c.ring(x0, ty, end - x0, th, on || !asleep ? t.strong : t.edge, 4, 1); c.box(x1 - bar::kGap / 2 - .5f, y + 6, 1, bar::kButtonH - 12, t.strong); } }
    c.unclip();
    if (l_.all.w > 0) {
        bar::Span a{ allAt.x, l_.all.w }; int n = hidden(); button(a, Part::AllTabs, 0, list_); if (hot_ != Part::AllTabs) c.ring(a.x, y, a.w, bar::kButtonH, t.edge, 4, 1);
        if (n) c.text(L"+" + std::to_wstring(n), a.x + 2, y, 28, bar::kButtonH, t.text, { 13, true, Align::Right }); c.icon(0xE70D, n ? a.x + 32 : a.x, y, n ? 12 : a.w, bar::kButtonH, t.text, 9);
    }
    button({ addAt.x, l_.add.w }, Part::Add, carries ? 0xE8A7 : 0xE710);
    for (int i = 0; i < (int)l_.extensions.size(); i++) {
        auto& s = l_.extensions[i]; auto& e = m_.extensions[i];
        if (hot_ == Part::Extension && hotI_ == i) { c.box(s.x, y, s.w, bar::kButtonH, t.hover, 4); c.ring(s.x, y, s.w, bar::kButtonH, t.strong, 4, 1); }
        if (e.ring != -1) { const float cx = s.x + s.w / 2, cy = y + bar::kButtonH / 2.f; if (e.ring < 1) { c.arc(cx, cy, 10, 0, 1, t.strong, 1.5f); if (e.ring > 0) c.arc(cx, cy, 10, -.25f, (std::max)(.03f, e.ring), t.accent, 2); } c.icon(e.glyph, s.x, y, s.w, bar::kButtonH, t.accent, e.ring < 1 ? 10.f : 14.f); }
        else if (e.glyph) c.icon(e.glyph, s.x, y, s.w, bar::kButtonH, e.on ? t.accent : t.dim);
        else if (e.icon) c.picture(e.icon, s.x + 8, y + 6, 16);
        else { c.box(s.x + 8, y + 6, 16, 16, letterColor(e.name), 3); c.text(e.name.substr(0, 1), s.x + 8, y + 6, 16, 16, t.white, { 10, true, Align::Center }); }
        if (!e.badge.empty()) { std::wstring b = e.badge.substr(0, 4); float w = (std::max)(12.f, Canvas::measure(b, { 9, true }) + 6); c.box(s.x + s.w - w, y + 15, w, 12, t.badge, 3); c.text(b, s.x + s.w - w, y + 15, w, 12, t.white, { 9, true, Align::Center }); }
    }
    if (l_.gauge.w > 0) { button(l_.gauge, Part::Gauge, 0); drawGauge(c, l_.gauge.x + 8, y + 6, 16, m_.gauge, t.text); } button(l_.more, Part::More, 0xE712);
    if (l_.agent.w > 0) {   // one pill: a dot, the name, Stop
        auto k = agentColor(m_.agentState); float x = l_.agent.x, w = l_.agent.w + l_.stop.w; c.box(x, y + 1, w, 26, hot_ == Part::Agent ? t.hover : t.bar, 13); c.ring(x, y + 1, w, 26, k, 13, 1); c.box(x + 11, y + 11, 6, 6, k, 3); if (l_.agent.w > 40) c.text(m_.agentShort.empty() ? m_.agent : m_.agentShort, x + 24, y, l_.agent.w - 26, bar::kButtonH, t.text, { 12, true });
        c.box(l_.stop.x + 1, y + 4, l_.stop.w - 4, 20, t.danger, 10, hot_ == Part::AgentStop ? .8f : 1); if (l_.stop.w > 30) c.text(L"Stop", l_.stop.x + 1, y + 4, l_.stop.w - 4, 20, t.white, { 12, true, Align::Center }); else c.box(l_.stop.x + l_.stop.w / 2 - 5, y + 10, 8, 8, t.white, 1.5f); }
    if (l_.lead.w > 0) { button(l_.lead, Part::Lead, m_.lead == 2 ? 0xE944 : 0); if (m_.lead == 1 && m_.mark) c.picture(m_.mark, l_.lead.x + 6, y + 4, 20); }
    if (l_.face.w > 0) { button(l_.face, Part::Face, 0); c.picture(m_.face, l_.face.x + 6, y + 4, 20); }
    auto cap = [&](const bar::Span& s, Part p, wchar_t g) { if (s.w <= 0) return; bool h = hot_ == p, x = p == Part::Close; if (h) c.box(s.x, 0, s.w, bar::kHeight - 1, x ? t.danger : t.hover); c.icon(g, s.x, 0, s.w, bar::kHeight - 1, h && x ? t.white : t.text, 10); };
    cap(l_.minimise, Part::Minimise, 0xE921); cap(l_.maximise, Part::Maximise, m_.maximised ? 0xE923 : 0xE922); cap(l_.close, Part::Close, 0xE8BB);
    const bool hidden1 = m_.active >= 0 && m_.active < (int)m_.tabs.size() && m_.tabs[m_.active].secret && privateLook() < 2;
    if (m_.line) c.box(0, bar::kHeight - 2, c.width(), 2, m_.color); else if (hidden1) for (float x = 0; x < c.width(); x += 12) c.box(x, bar::kHeight - 2, 7, 2, t.strong); else c.line(0, bar::kHeight - .5f, c.width(), bar::kHeight - .5f, t.line);
}
void Bar::placeEdit() {
    if (!edit_ || m_.active >= (int)l_.tabs.size()) return;
    float s = scaleOf(hwnd_); auto& t = l_.tabs[m_.active]; float x = t.x + 32, w = t.w - 32 - 28;
    SetWindowPos(edit_, nullptr, (int)(x * s), (int)(9.5f * s), (int)((std::max)(20.f, w) * s), (int)(18 * s), SWP_NOZORDER | SWP_NOACTIVATE);
}
void Bar::edit(const std::wstring& text) {
    if (!edit_) {
        float s = scaleOf(hwnd_); font_ = CreateFontW(-(int)(13 * s + .5f), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Variable Text");
        tabBrush_ = CreateSolidBrush(gdi(theme().tab));
        edit_ = CreateWindowExW(0, L"EDIT", text.c_str(), WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, hwnd_, nullptr, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(edit_, EM_SETLIMITTEXT, 1 << 20, 0); SendMessageW(edit_, WM_SETFONT, (WPARAM)font_, FALSE);
        SetWindowSubclass(edit_, editProc, 1, (DWORD_PTR)this);
    } else { quiet_ = true; SetWindowTextW(edit_, text.c_str()); quiet_ = false; }
    relayout(); SetFocus(edit_); SendMessageW(edit_, EM_SETSEL, 0, -1); InvalidateRect(hwnd_, nullptr, FALSE);
}
void Bar::retype(const std::wstring& text) { if (!edit_) return; quiet_ = true; SetWindowTextW(edit_, text.c_str()); SendMessageW(edit_, EM_SETSEL, text.size(), text.size()); quiet_ = false; }
void Bar::fill(const std::wstring& rest) { if (!edit_ || erased_ || rest.empty()) return; int n = GetWindowTextLengthW(edit_); DWORD a = 0, b = 0; SendMessageW(edit_, EM_GETSEL, (WPARAM)&a, (LPARAM)&b); if ((int)a != n || a != b) return; quiet_ = true; SendMessageW(edit_, EM_REPLACESEL, TRUE, (LPARAM)rest.c_str()); SendMessageW(edit_, EM_SETSEL, n + (int)rest.size(), n); quiet_ = false; }
std::wstring Bar::typed() const { if (!edit_) return L""; int n = GetWindowTextLengthW(edit_); std::wstring s(n + 1, 0); GetWindowTextW(edit_, s.data(), n + 1); s.resize(n); return s; }
void Bar::stopEdit() {
    if (!edit_) return;
    HWND e = edit_; edit_ = nullptr; DestroyWindow(e); DeleteObject(font_); DeleteObject(tabBrush_); relayout();
    if (left) left();
}
LRESULT CALLBACK Bar::editProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref) {
    auto* b = (Bar*)ref;
    if (m == WM_KILLFOCUS && b->edit_ == h) PostMessageW(b->hwnd_, WM_APP, (WPARAM)h, 0);
    if (m == WM_PAINT && !GetWindowTextLengthW(h)) {   // the built-in hint text is too faint on a dark bar
        LRESULT r = DefSubclassProc(h, m, w, l); HDC d = GetDC(h); HGDIOBJ f = SelectObject(d, b->font_); SetBkMode(d, TRANSPARENT); SetTextColor(d, gdi(theme().dim));
        RECT k; GetClientRect(h, &k); k.left += 2; DrawTextW(d, L"Address, file or search", -1, &k, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX); SelectObject(d, f); ReleaseDC(h, d); return r;
    }
    if (m == WM_CHAR && !GetWindowTextLengthW(h)) InvalidateRect(h, nullptr, TRUE);
    if (m == WM_CHAR && (w == L'\r' || w == 27 || w == 1 || w == 127 || w == L'\t')) return 0;
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        bool ctrl = GetKeyState(VK_CONTROL) < 0; b->erased_ = w == VK_BACK || w == VK_DELETE || (ctrl && w != 'V');
        if (!ctrl && b->listKey && b->listKey((UINT)w)) return 0;
        if (w == VK_ESCAPE) { b->stopEdit(); return 0; }
        if (w == VK_RETURN) { int n = GetWindowTextLengthW(h); std::wstring s(n + 1, 0); GetWindowTextW(h, s.data(), n + 1); s.resize(n); b->stopEdit(); if (b->go) b->go(s); return 0; }
        if (ctrl && w == 'A') { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
        if (b->key && !(ctrl && (w == 'C' || w == 'V' || w == 'X' || w == 'Z')) && b->key((UINT)w)) return 0;
    }
    return DefSubclassProc(h, m, w, l);
}
LRESULT Bar::on(UINT m, WPARAM w, LPARAM l) {
    HWND h = hwnd_; POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; int i = 0;
    switch (m) {
    case WM_APP: if ((HWND)w == edit_) stopEdit(); return 0;
    case WM_NCHITTEST: {
        if (covers) return HTCLIENT;   // the page lies under the bar, and would get what the bar lets through
        ScreenToClient(h, &p); Part k = hit(p);
        RECT wr; GetWindowRect(h, &wr); RECT pr; GetClientRect(GetParent(h), &pr);
        bool edge = !IsZoomed(GetParent(h)) && (p.y < 5 * scaleOf(h));
        return edge || (carries && k == Part::Tab) || k == Part::Drag || k == Part::Maximise || k == Part::None ? HTTRANSPARENT : HTCLIENT; }
    case WM_SETCURSOR: { GetCursorPos(&p); ScreenToClient(h, &p); if (LOWORD(l) == HTCLIENT && (HWND)w == h) { bool text = hit(p, &i) == Part::Tab && i == m_.active; SetCursor(LoadCursor(nullptr, text ? IDC_IBEAM : IDC_ARROW)); return TRUE; } break; }
    case WM_MOUSEMOVE: { KillTimer(h, 4); if (agentHeld_ && GetCapture() == h) { if (!agentMoved_ && std::abs(p.x - agentAt_.x) < 24 * scaleOf(h)) return 0; agentMoved_ = true; SetCursor(LoadCursor(nullptr, IDC_SIZEWE)); RECT r; GetClientRect(h, &r); if (bool lower = p.x < r.right / 2; lower != m_.agentLeft && agentSide) agentSide(lower); return 0; } if (heldGroup_ && GetCapture() == h) { float s = scaleOf(h); if (!groupMoves_ && std::abs(p.x - groupAt_.x) < 5 * s) return 0; if (!groupMoves_) { groupMoves_ = true; hover(Part::None, 0); } if (groupMove) groupMove(heldGroup_, p.x / s - inGroup_); return 0; }
        if (GetCapture() == h && dragMove) { ClientToScreen(h, &p); dragMove(p); return 0; } if (!tracking_) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); tracking_ = true; } Part k = hit(p, &i); hover(k, i); return 0; }
    case WM_MOUSELEAVE: tracking_ = false; if (held_.tab > 0) SetTimer(h, 4, 450, nullptr);   /* a hand may slip off for a moment */ if (hot_ != Part::Maximise) hover(Part::None, 0); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: if (covers) if (Part k = hit(p); p.y < 5 * scaleOf(h) || k == Part::Drag || k == Part::None) {   // so it starts the move itself
        POINT at = p; ClientToScreen(h, &at); LPARAM where = MAKELPARAM(at.x, at.y); HWND top = GetParent(h); LRESULT spot = SendMessageW(top, WM_NCHITTEST, 0, where); if (spot != HTCLIENT && spot != HTMAXBUTTON) { stopEdit(); SendMessageW(top, m == WM_LBUTTONDOWN ? WM_NCLBUTTONDOWN : WM_NCLBUTTONDBLCLK, spot, where); return 0; } }
        down_ = hit(p, &downI_); if (down_ == Part::Agent) { agentHeld_ = true; agentMoved_ = false; agentAt_ = p; SetCapture(h); return 0; } if (down_ == Part::Group) { stopEdit(); heldGroup_ = m_.groups[downI_].id; groupAt_ = p; groupMoves_ = false; inGroup_ = p.x / scaleOf(h) - l_.chips[downI_].x; SetCapture(h); return 0; } if (down_ == Part::Tab && press) { bool was = downI_ == m_.active; int at = downI_; down_ = Part::None; if (!was) press(Part::Tab, at); ClientToScreen(h, &p); if (grab) grab(at, p, was); } return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE && GetCapture() == h && dragCancel) dragCancel(); return 0;
    case WM_CAPTURECHANGED: if (agentHeld_) { agentHeld_ = false; return 0; } heldGroup_ = 0; if (dragLost) dragLost((HWND)l); return 0;
    case WM_LBUTTONUP: { if (agentHeld_) { bool moved = agentMoved_; ReleaseCapture(); agentHeld_ = false; down_ = Part::None; if (!moved && press) press(Part::Agent, 0); return 0; } if (heldGroup_) { int id = heldGroup_; bool moved = groupMoves_; heldGroup_ = 0; ReleaseCapture(); down_ = Part::None; if (!moved && press) press(Part::Group, id); return 0; } if (GetCapture() == h && dragDrop) { ClientToScreen(h, &p); dragDrop(p); return 0; } Part k = hit(p, &i), d = down_; down_ = Part::None; if (k == d && i == downI_ && k != Part::None && press) { if (k == Part::CloseTab) hold(); press(k, i); } return 0; }
    case WM_MBUTTONUP: if (hit(p, &i) == Part::Tab || hit(p, &i) == Part::CloseTab) if (closeTab) { hold(); closeTab(i); } return 0;
    case WM_RBUTTONUP: if (Part k = hit(p, &i); (k == Part::Agent || k == Part::AgentStop) && press) { press(Part::Agent, 1); return 0; } if (hit(p, &i) == Part::Group && groupMenu) { int id = m_.groups[i].id; ClientToScreen(h, &p); groupMenu(id, p); return 0; } if (Part k = hit(p, &i); (k == Part::Tab || k == Part::CloseTab || k == Part::Star || k == Part::Sound) && tabMenu && !(edit_ && i == m_.active)) { ClientToScreen(h, &p); tabMenu(i, p); return 0; } if (hit(p, &i) == Part::Gauge && press) { press(Part::Gauge, 1); return 0; } if (hit(p, &i) == Part::Extension && extensionMenu) extensionMenu(i); return 0;
    case WM_MOUSEWHEEL: if (hidden()) { near_ = std::clamp(l_.first + (GET_WHEEL_DELTA_WPARAM(w) < 0 ? 1 : -1), 0, (int)m_.tabs.size() - 1); int to = near_; remember(); l_.first = to; relayout(false); } return 0;
    case WM_TIMER: if (w == 5) { KillTimer(h, 5); shownNow_ = 0; relayout(); return 0; } if (w == 3) { slide(); return 0; } if (w == 4) { KillTimer(h, 4); letGo(); return 0; } if (w == 1) { turn_ += .042f; if (turn_ > 1) turn_ -= 1; } else { flash_ = -1; KillTimer(h, 2); } InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_CTLCOLOREDIT: if (m_.active < (int)m_.tabs.size() && m_.tabs[m_.active].secret && !privateLook()) { static HBRUSH night = nullptr; static COLORREF of = 0; auto k = gdi(theme().priv); if (!night || of != k) { if (night) DeleteObject(night); night = CreateSolidBrush(of = k); } SetTextColor((HDC)w, gdi(theme().privText)); SetBkColor((HDC)w, k); return (LRESULT)night; }
        SetTextColor((HDC)w, gdi(theme().text)); SetBkColor((HDC)w, gdi(theme().tab)); return (LRESULT)tabBrush_;
    case WM_COMMAND: if (HIWORD(w) == EN_CHANGE && edit_ && (HWND)l == edit_ && !quiet_ && typing) typing(typed()); return 0;
    case WM_SIZE: relayout(); SetTimer(h, 5, 250, nullptr); return 0;   // while a window is being resized tabs come back a little late, so they don't flicker. Once it rests, all that fit do
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: paint(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
