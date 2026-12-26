// Two pages side by side in one window, and the list of tabs on the left.
#include "app/shared.h"
#include "app/window.h"
#include "common/log.h"
#include "ui/flyout.h"
#include "ui/theme.h"
#include <algorithm>
#include <windowsx.h>

static constexpr float kGap = 8, kFrame = 2;
TabPtr Window::mateOf(const TabPtr& t) const { if (!t) return nullptr; auto m = t->mate.lock(); return m && m->win == this && m->mate.lock() == t ? m : nullptr; }
TabPtr Window::besideNow() const { return tabs_.empty() || phone_ || pageFull_ ? nullptr : mateOf(current()); }
bool Window::shows(const TabPtr& t) const { return !tabs_.empty() && t && (t == current() || t == besideNow()); }
TabPtr Window::lastLooked(const TabPtr& but) const { TabPtr o; for (auto& t : tabs_) if (t != but && (!o || t->turn > o->turn)) o = t; return o; }
RECT Window::viewRect(const TabPtr& t) const {
    RECT r = pageRect(); if (!shows(t) || !besideNow()) return r; float s = scaleOf(h_); int gap = (int)(kGap * s), f = (int)(kFrame * s + .5f), x = r.left + (int)((r.right - r.left - gap) * std::clamp(t->part, .2f, .8f));
    if (t->right) r.left = x + gap; else r.right = x; InflateRect(&r, -f, -f); if (r.right < r.left) r.right = r.left; if (r.bottom < r.top) r.bottom = r.top; return r;
}
// Turns on what should be seen now and off what was seen before.
void Window::showNow() {
    if (tabs_.empty()) return; std::vector<std::weak_ptr<Tab>> was; was.swap(on_); auto a = current(), b = besideNow();
    for (auto& w : was) if (auto t = w.lock(); t && t->win == this && t != a && t != b) { t->seen = GetTickCount64(); showView(t, false); }
    for (auto& t : { a, b }) if (t) { on_.push_back(t); if (t->ctl) showView(t, true); else ensureView(t); } paneButtons(); placeWaits();
}
void Window::pair(const TabPtr& a, const TabPtr& b, bool bRight) {
    if (float_ || !a || !b || a == b || a->win != this || b->win != this) return; unpair(a, false); unpair(b, false); a->mate = b; b->mate = a; a->part = b->part = .5f; a->right = !bRight; b->right = bRight;
    if (a->pinned != b->pinned) visit(a); else { b->group = a->group; int from = indexOf(b.get()), to = indexOf(a.get()) + (bRight ? 1 : 0); if (from < to) to--; if (from != to) { auto cur = current(); tabs_.erase(tabs_.begin() + from); tabs_.insert(tabs_.begin() + to, b); cur_ = indexOf(cur.get()); } fixGroups(); }
    if (phone_) setPhone(false); note("split", L"tab " + std::to_wstring(a->id) + L" beside tab " + std::to_wstring(b->id)); select(indexOf(b.get())); handsUntil_ = GetTickCount64() + 3500; bar_.relayout();
}
void Window::unpair(const TabPtr& t, bool show) { auto m = t ? t->mate.lock() : nullptr; if (t) t->mate.reset(); if (m && m->mate.lock() == t) m->mate.reset(); if (m && t->win == this) { bool moved = comeBack(t); if (comeBack(m) || moved) bar_.relayout(); } if (m && show && !tabs_.empty()) { showNow(); layout(); refresh(); InvalidateRect(h_, nullptr, FALSE); later(); } }
// A pinned tab split with one that isn't: by the user's choice the pinned one comes over (0), the other one does (1), or both stay (2). The visitor goes back when the split ends.
bool Window::inPins(const TabPtr& t) const { auto m = t && t->win ? t->win->mateOf(t) : nullptr; int how = store_.number[L"pinsplit"]; return !m || m->pinned == t->pinned || how == 2 ? t->pinned : how == 1; }
bool Window::together(const TabPtr& t) const { auto m = t && t->win ? t->win->mateOf(t) : nullptr; return m && inPins(m) == inPins(t); }
void Window::visit(const TabPtr& a) {
    auto b = mateOf(a); if (!b || a->pinned == b->pinned) return; int how = store_.number[L"pinsplit"]; if (how == 2) { a->away = b->away = -1; return; }
    auto guest = a->pinned == (how != 1) ? a : b, host = guest == a ? b : a, front = current(); host->away = -1; int i = indexOf(guest.get());
    if (guest->away < 0) { guest->away = 0; guest->awayGroup = guest->group; guest->after.reset(); for (int k = 0; k < i; k++) if (tabs_[k] != host && tabs_[k]->pinned == guest->pinned && inPins(tabs_[k]) == guest->pinned) { guest->away++; guest->after = tabs_[k]; } }
    tabs_.erase(tabs_.begin() + i); tabs_.insert(tabs_.begin() + indexOf(host.get()) + (guest->right ? 1 : 0), guest); guest->group = host->group; cur_ = indexOf(front.get()); fixGroups();
}
bool Window::comeBack(const TabPtr& t) {
    int at = t->away, i = indexOf(t.get()); t->away = -1; if (at < 0 || i < 0) return false; auto front = current(); tabs_.erase(tabs_.begin() + i); int n = pins();
    if (t->pinned) { t->group = 0; at = std::clamp(at, 0, n); }
    else { auto k = t->after.lock(); auto g = store_.group(t->awayGroup); t->group = g && g->open ? g->id : 0; at = std::clamp(k && indexOf(k.get()) >= 0 ? indexOf(k.get()) + 1 : n + at, n, count()); }
    tabs_.insert(tabs_.begin() + at, t); cur_ = indexOf(front.get()); fixGroups(); return true;
}
void Window::splitPins(Shared& s, int how) {   // splits that are open now follow the new choice
    std::vector<std::pair<Window*, std::vector<Tie>>> all; for (auto& w : s.windows) { all.push_back({ w.get(), w->ties(w->tabs_) }); for (auto& k : all.back().second) w->unpair(k.left, false); }
    s.store.number[L"pinsplit"] = how; s.store.saveNumbers(); for (auto& [w, k] : all) if (!k.empty()) { w->retie(k); w->later(); }
}
void Window::openBeside(const TabPtr& t, const std::wstring& url) { if (float_ || t->win != this) { s_.openUrl(url, false); return; } int at = (std::max)(indexOf(t.get()) + 1, pins()); auto n = t->secret ? addSecret(url, at, false) : addTab(url, L"", false, at); n->cameFrom = t->url; pair(t, n, true); }
RECT Window::splitBar() const { auto b = besideNow(); if (!b) return {}; auto l = b->right ? current() : b, r = b->right ? b : current(); RECT x = viewRect(l), y = viewRect(r); return { x.right, x.top, y.left, x.bottom }; }
void Window::paintSplit(Canvas& c) {
    if (!besideNow() || s_.waking) return; float s = scaleOf(h_); RECT r = viewRect(current()); auto& t = theme(); c.ring(r.left / s - kFrame, r.top / s - kFrame, (r.right - r.left) / s + kFrame * 2, (r.bottom - r.top) / s + kFrame * 2, t.accent, 4, kFrame);
    RECT b = splitBar(); c.box((b.left + b.right) / 2 / s - 1.5f, (b.top + b.bottom) / 2 / s - 18, 3, 36, splitHeld_ ? t.accent : t.dim, 1.5f);
}
bool Window::splitMouse(UINT m, POINT p) {
    if (m == WM_LBUTTONDOWN) { RECT b = splitBar(); if (!b.right || !PtInRect(&b, p)) return false; auto now = GetTickCount64(); if (now - splitAt_ < GetDoubleClickTime()) { splitAt_ = 0; setPart(.5f); return true; } splitAt_ = now; splitHeld_ = true; splitFrom_ = p.x - b.left; SetCapture(h_); InvalidateRect(h_, nullptr, FALSE); return true; }
    if (!splitHeld_) return false; if (m == WM_LBUTTONUP || m == WM_CAPTURECHANGED) { splitHeld_ = false; if (m == WM_LBUTTONUP) ReleaseCapture(); InvalidateRect(h_, nullptr, FALSE); later(); return true; }
    if (m == WM_MOUSEMOVE) { RECT r = pageRect(); int wide = r.right - r.left - (int)(kGap * scaleOf(h_)); if (wide > 0) setPart((float)(p.x - splitFrom_ - r.left) / wide); return true; } return false;
}
void Window::setPart(float k) { auto a = current(), b = besideNow(); if (!b) return; if (std::abs(k - .5f) < .012f) k = .5f; a->part = b->part = std::clamp(k, .2f, .8f); layout(); InvalidateRect(h_, nullptr, FALSE); UpdateWindow(h_); }
void Window::swapSides() { auto a = current(), b = besideNow(); if (!b) return; std::swap(a->right, b->right); a->part = b->part = 1 - a->part; int i = indexOf(a.get()), k = indexOf(b.get()); if (std::abs(i - k) == 1 && inPins(a) == inPins(b) && a->group == b->group) { std::swap(tabs_[i], tabs_[k]); cur_ = k; } layout(); refresh(); bar_.relayout(); InvalidateRect(h_, nullptr, FALSE); later(); }

// ---- the three small buttons on each side: swap, take out, close. They show while the mouse is near the top of that side ----
namespace {
struct Pane { Window* w; bool right; int hot = -1; bool tracking = false; };
const wchar_t* const kSays[] = { L"Swap sides", L"Take it out of the split", L"Close this side" };
}
LRESULT CALLBACK Window::paneProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* p = (Pane*)GetWindowLongPtrW(h, GWLP_USERDATA); if (m == WM_NCCREATE) { SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams); return TRUE; } if (!p) return DefWindowProcW(h, m, w, l); if (m == WM_NCDESTROY) { delete p; SetWindowLongPtrW(h, GWLP_USERDATA, 0); return 0; }
    float s = scaleOf(h); int i = std::clamp((int)((GET_X_LPARAM(l) / s - 3) / 31), 0, 2);
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_ERASEBKGND: return 1;
    case WM_PAINT: { Canvas c(h); auto& t = theme(); c.clear(t.pop); static const wchar_t g[] = { 0xE8AB, 0xE8A7, 0xE711 }; for (int k = 0; k < 3; k++) { if (p->hot == k) c.box(3 + k * 31.f, 3, 30, 26, t.hover, 5); c.icon(g[k], 3 + k * 31.f, 3, 30, 26, t.text, 13); } return 0; }
    case WM_MOUSEMOVE: if (i != p->hot) { p->hot = i; InvalidateRect(h, nullptr, FALSE); } if (!p->tracking) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE | TME_HOVER, h, 400 }; p->tracking = TrackMouseEvent(&t); } return 0;
    case WM_MOUSEHOVER: if (p->hot >= 0) { RECT r; GetWindowRect(h, &r); hint(p->w->h_, kSays[p->hot], (r.bottom - r.top) / s + 60); } return 0;
    case WM_MOUSELEAVE: p->hot = -1; p->tracking = false; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { auto* v = p->w; auto a = v->current(), b = v->besideNow(); if (!b) return 0; auto mine = a->right == p->right ? a : b, other = mine == a ? b : a; v->after(0, [v, i, mine, other] { if (mine->win != v || other->win != v) return; if (i == 0) v->swapSides(); else if (i == 1) { v->unpair(mine, false); v->select(v->indexOf(other.get())); } else { v->unpair(mine, false); v->select(v->indexOf(other.get())); v->closeTab(v->indexOf(mine.get())); } }); return 0; }
    } return DefWindowProcW(h, m, w, l);
}
void Window::paneButtons() {
    bool two = besideNow() != nullptr && !float_; if (!two) { for (auto& h : hands_) if (h) ShowWindow(h, SW_HIDE); KillTimer(h_, kHands); return; }
    if (!hands_[0]) { static ATOM once = 0; if (!once) { WNDCLASSW w{}; w.lpszClassName = L"PeekPane"; w.lpfnWndProc = paneProc; w.hInstance = GetModuleHandleW(nullptr); w.hCursor = LoadCursorW(nullptr, IDC_ARROW); once = RegisterClassW(&w); } for (int i = 0; i < 2; i++) hands_[i] = CreateWindowExW(0, L"PeekPane", L"Split view", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 10, 10, h_, nullptr, GetModuleHandleW(nullptr), new Pane{ this, i == 1 }); }
    SetTimer(h_, kHands, 120, nullptr); float s = scaleOf(h_); POINT p; GetCursorPos(&p); ScreenToClient(h_, &p); bool front = GetForegroundWindow() == h_, fresh = GetTickCount64() < handsUntil_; auto a = current(), b = besideNow();
    for (int i = 0; i < 2; i++) { RECT r = viewRect(a->right == (i == 1) ? a : b); int w = (int)(98 * s), h = (int)(32 * s), x = r.right - w - (int)(18 * s), y = r.top + (int)(8 * s); RECT near_{ r.left, r.top, r.right, r.top + (LONG)(56 * s) }; bool on = fresh || (front && PtInRect(&near_, p)); if (on == (IsWindowVisible(hands_[i]) != 0)) { if (!on) continue; RECT k; GetWindowRect(hands_[i], &k); MapWindowPoints(nullptr, h_, (POINT*)&k, 2); if (k.left == x && k.top == y) continue; }
        SetWindowPos(hands_[i], HWND_TOP, x, y, w, h, SWP_NOACTIVATE | (on ? SWP_SHOWWINDOW : SWP_HIDEWINDOW)); if (on) SetWindowRgn(hands_[i], CreateRoundRectRgn(0, 0, w + 1, h + 1, (int)(14 * s), (int)(14 * s)), TRUE); }
}

// ---- a tab held over one side of the page: that half lights up, and dropping it there opens it beside the other ----
static HWND ghost_ = nullptr; static std::wstring ghostSays_;
static void lightHalf(HWND owner, const RECT* r) {
    if (!r) { if (ghost_) { DestroyWindow(ghost_); ghost_ = nullptr; } return; }
    if (!ghost_) { static ATOM once = 0; if (!once) { WNDCLASSW w{}; w.lpszClassName = L"PeekHalf"; w.hInstance = GetModuleHandleW(nullptr); w.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT { if (m == WM_ERASEBKGND) return 1; if (m == WM_NCHITTEST) return HTTRANSPARENT; if (m == WM_PAINT) { Canvas c(h); auto& t = theme(); c.clear(t.accent); c.icon(0xE89F, 0, c.height() / 2 - 40, c.width(), 40, t.onAccent, 28); c.text(L"Open it here, beside this page", 0, c.height() / 2 + 4, c.width(), 26, t.onAccent, { 15, true, Align::Center }); return 0; } return DefWindowProcW(h, m, w, l); }; once = RegisterClassW(&w); }
        ghost_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"PeekHalf", L"", WS_POPUP, 0, 0, 10, 10, owner, nullptr, GetModuleHandleW(nullptr), nullptr); SetLayeredWindowAttributes(ghost_, 0, 205, LWA_ALPHA); }
    SetWindowPos(ghost_, HWND_TOPMOST, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
bool Window::holdOver(const TabPtr& t, POINT p, bool drop) {
    if (t && t->win && t->win->mateOf(t)) { lightHalf(h_, nullptr); heldSide_ = 0; return false; }   // two pages can't go into one half
    const bool mine = t && t->win == this; int side = 0;   // a tab already torn off, or from another window, can be dropped here too
    if (!float_ && !phone_ && t && !tabs_.empty() && (!mine || count() > 1)) { RECT r = pageRect(); MapWindowPoints(h_, nullptr, (POINT*)&r, 2); LONG edge = (r.right - r.left) * 24 / 100; if (PtInRect(&r, p) && r.right - r.left > 300 * scaleOf(h_)) side = p.x < r.left + edge ? 1 : p.x > r.right - edge ? 2 : 0; }
    auto with = heldWith_.lock(); if (!with || with == t || with->win != this) with = mine ? lastLooked(t) : current(); if (side && !with) side = 0;
    if (!side) { lightHalf(h_, nullptr); if (heldSide_) { heldSide_ = 0; if (!drop && mine) select(indexOf(t.get()), false); } return false; }
    if (!heldSide_) { heldWith_ = with; if (mine && current() != with) select(indexOf(with.get()), false); } heldSide_ = side;
    if (drop) { lightHalf(h_, nullptr); heldSide_ = 0; heldWith_.reset(); if (!mine) { Window* old = t->win; t->group = 0; if (old) old->release(t); adopt(t, count()); if (old) old->closeEmpty(); } pair(with, t, side == 2); return true; }
    RECT r = pageRect(); int mid = (r.left + r.right) / 2; if (side == 1) r.right = mid; else r.left = mid; MapWindowPoints(h_, nullptr, (POINT*)&r, 2); lightHalf(h_, &r); return true;
}
void Window::holdEnd() { lightHalf(h_, nullptr); heldSide_ = 0; heldWith_.reset(); }

// ---- the tabs on the left ----
bool Window::upright() const { auto i = store_.number.find(L"vertical"); return !float_ && i != store_.number.end() && i->second == 1; }
float Window::rail() const { if (!upright() || full_ || hidden_) return 0; auto i = store_.number.find(L"railnarrow"); return i != store_.number.end() && i->second == 1 ? SideTabs::kNarrow : SideTabs::kWide; }
void Window::sideSetUp() {
    if (float_) return; side_.create(h_); side_.pick = [this](int i) { if (i < count() && i != cur_) select(i); }; side_.close = [this](int i) { closeByHand(i); }; side_.sound = [this](int i) { if (i < count()) mute(tabs_[i], !tabs_[i]->muted); }; side_.menu = [this](int i, POINT p) { if (i < count()) tabActions(i, p); };
    side_.groupMenu = [this](int id, POINT p) { groupActions(id, p); }; side_.fold = [this](int id) { if (auto* g = store_.group(id)) foldGroup(id, !g->folded); }; side_.add = [this] { press(Part::Add, 0); }; side_.resize = [this] { auto& n = store_.number[L"railnarrow"]; n = n == 1 ? 0 : 1; store_.saveNumbers(); for (auto& w : s_.windows) { w->refresh(); w->layout(); InvalidateRect(w->h_, nullptr, FALSE); } };
    side_.move = [this](int from, int to, int group) { if (from >= count()) return; auto t = tabs_[from]; if (to > from) to--; if (!inPins(t)) t->group = group; to = slotFor(t, to); if (to != from) reorder(from, to); pairUp(t); fixGroups(); refresh(); later(); };
    side_.away = [this](int i, POINT p, bool drop) { if (i >= count()) return false; auto t = tabs_[i]; if (holdOver(t, p, drop)) return true; if (drop) { RECT r; GetWindowRect(h_, &r); for (auto& w : s_.windows) if (w.get() != this && w->overBar(p, 0) && !w->float_) { moveTo(t, w.get()); return false; } if (count() > 1 && !PtInRect(&r, p)) moveTo(t, nullptr); } return false; };
    side_.cancelled = [this] { if (heldSide_) { holdEnd(); } };
}
void Window::setUpright(bool on) { store_.number[L"vertical"] = on; store_.saveNumbers(); for (auto& w : s_.windows) { w->bar_.stopEdit(); w->refresh(); w->bar_.relayout(); w->layout(); InvalidateRect(w->h_, nullptr, FALSE); } s_.tellSettings(); }
