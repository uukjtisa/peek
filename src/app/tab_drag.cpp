#include "app/tab_drag.h"
#include "app/shared.h"
#include "app/window.h"
#include "ui/flyout.h"
#include <dwmapi.h>
#include <algorithm>

static constexpr float kStart = 5, kLeave = 22;   // how far before a drag begins, and before a tab leaves its bar

void TabDrag::hold(Window* w) { switching_ = true; holder_ = w; SetCapture(w->bar().hwnd()); SetFocus(w->bar().hwnd()); switching_ = false; }
void TabDrag::press(Window* w, int i, POINT p, bool was) {
    tab_ = w->tab(i); fromGroup_ = tab_->group; holder_ = from_ = w; fromIndex_ = i; start_ = p; wasActive_ = was; moving_ = floating_ = false; alone_ = w->count() == 1 || (w->count() == 2 && w->mateOf(tab_));
    GetWindowRect(w->hwnd(), &fromRect_); inTab_ = w->bar().insideTab(i, p); SetCapture(w->bar().hwnd());
}
void TabDrag::bring(Window* from, Window* to, int at) {
    auto m = from->mateOf(tab_); if (!from->together(tab_)) { from->release(tab_); to->adopt(tab_, at); return; }
    bool right = tab_->right; float part = tab_->part; int group = tab_->group; from->release(m); from->release(tab_); m->group = tab_->group = group; to->adopt(m, at); to->adopt(tab_, at); to->pair(m, tab_, right); to->setPart(part);
}
void TabDrag::finish() { tab_.reset(); holder_ = from_ = nullptr; moving_ = floating_ = false; }

// The Peek bar under the mouse, looking through the window being dragged but not through other programs.
Window* TabDrag::barUnder(POINT p, bool page) const {
    for (HWND h = GetTopWindow(nullptr); h; h = GetWindow(h, GW_HWNDNEXT)) {
        if (h == holder_->hwnd() || !IsWindowVisible(h) || IsIconic(h)) continue;
        RECT r; GetWindowRect(h, &r); if (!PtInRect(&r, p)) continue;
        if (GetWindowLongPtrW(h, GWL_EXSTYLE) & (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE)) continue;
        int cloaked = 0; if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked) continue;
        for (auto& w : s_.windows) if (w->hwnd() == h) return w->overBar(p, 0) != page ? w.get() : nullptr;
        return nullptr;
    }
    return nullptr;
}
void TabDrag::follow(POINT p) { SetWindowPos(holder_->hwnd(), nullptr, p.x - grip_.x, p.y - grip_.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); }
void TabDrag::tearOff(POINT p) {
    float s = scaleOf(holder_->hwnd()); WINDOWPLACEMENT w{ sizeof w }; GetWindowPlacement(holder_->hwnd(), &w); RECT n = w.rcNormalPosition;
    grip_ = { (LONG)((holder_->bar().stripStart() + inTab_) * s) + GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER), (LONG)(bar::kHeight / 2 * s) };
    RECT at{ p.x - grip_.x, p.y - grip_.y, p.x - grip_.x + (n.right - n.left), p.y - grip_.y + (n.bottom - n.top) };
    Window* old = holder_; Window* fresh = s_.open(&at); if (!fresh) return;
    bool phone = old->phone(); tab_->group = 0; bring(old, fresh, 0); if (phone) fresh->setPhone(true); grip_.x = (LONG)((fresh->bar().leftOf(fresh->indexOf(tab_.get())) + inTab_) * s) + GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
    old->bar().drag(-1, 0); ShowWindow(fresh->hwnd(), SW_SHOW); hold(fresh); floating_ = true; follow(p);
}
// Where the held tab goes in this window. It joins or leaves a group on the way, by where it is held.
int TabDrag::landing(Window* w, POINT p) {
    auto& m = w->bar().model(); int was = -1; for (int g = 0; g < (int)m.groups.size(); g++) if (tab_->group && m.groups[g].id == tab_->group) was = g;
    if (w->upright()) return w->slotFor(tab_, w->indexOf(tab_.get()) >= 0 ? w->indexOf(tab_.get()) : w->count());
    auto d = w->bar().dropFor(p, inTab_, w->indexOf(tab_.get()), was); int at = w->slotFor(tab_, d.at); tab_->group = w->inPins(tab_) || d.group < 0 || at != d.at ? 0 : m.groups[d.group].id; return w->clearOf(tab_, at);
}
void TabDrag::move(POINT p) {
    if (!tab_) return;
    float s = scaleOf(holder_->hwnd());
    if (!moving_) {
        if (std::abs(p.x - start_.x) < kStart * s && std::abs(p.y - start_.y) < kStart * s) return;
        moving_ = true; closeMenu(); holder_->bar().stopEdit(); hold(holder_);
        if (alone_) {   // a window's only tab carries the window with it
            HWND h = holder_->hwnd();
            if (holder_->fullScreen()) { finish(); ReleaseCapture(); return; }
            if (IsZoomed(h)) {
                RECT big; GetWindowRect(h, &big); double part = double(start_.x - big.left) / std::max(1L, big.right - big.left); ShowWindow(h, SW_RESTORE); RECT r; GetWindowRect(h, &r);
                grip_ = { (LONG)((r.right - r.left) * part), (LONG)(bar::kHeight / 2 * s) };
            } else grip_ = { start_.x - fromRect_.left, start_.y - fromRect_.top };
            floating_ = true;
        }
    }
    if (floating_) {
        if (Window* w = barUnder(p)) {
            if (over_) { over_->holdEnd(); over_ = nullptr; }
            Window* old = holder_; int i = landing(w, p); bring(old, w, i); hold(w); floating_ = false;
            SetWindowPos(w->hwnd(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); if (old == from_) from_ = nullptr; old->closeEmpty();
        } else {
            Window* w2 = alone_ ? nullptr : barUnder(p, true); if (over_ && over_ != w2) over_->holdEnd(); over_ = w2 && w2->holdOver(tab_, p, false) ? w2 : nullptr; follow(p); return; }
    }
    if (!holder_->overBar(p, kLeave)) { if (holder_->holdOver(tab_, p, false)) return; tearOff(p); return; } holder_->holdOver(tab_, p, false);
    int now = holder_->indexOf(tab_.get()), group = tab_->group, want = landing(holder_, p); if (want != now) { holder_->carry(tab_, want); want = holder_->indexOf(tab_.get()); } else if (group != tab_->group) { int to = tab_->group; tab_->group = group; holder_->regroup(tab_, to); }
    holder_->bar().drag(want, holder_->bar().tabLeft(p, inTab_));
}
void TabDrag::drop(POINT p) {
    if (!tab_) return; Window* onto = moving_ && floating_ && over_ ? over_ : nullptr; over_ = nullptr;
    Window* w = holder_; bool moved = moving_, was = wasActive_, floated = floating_; auto keep = tab_; finish();
    switching_ = true; ReleaseCapture(); switching_ = false; w->bar().drag(-1, 0);
    if (onto && onto->holdOver(keep, p, true)) { SetForegroundWindow(onto->hwnd()); onto->settle(); return; } if (onto) onto->holdEnd();
    if (moved && !floated && !w->overBar(p, kLeave) && w->holdOver(keep, p, true)) { SetForegroundWindow(w->hwnd()); w->settle(); return; } w->holdEnd();
    if (!moved) { if (was) w->editAddress(); return; }
    MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi);
    if (floated && p.y <= mi.rcMonitor.top) ShowWindow(w->hwnd(), SW_MAXIMIZE);
    SetForegroundWindow(w->hwnd()); w->settle();
}
void TabDrag::cancel() {
    if (!tab_) return;
    auto t = tab_; if (over_) { over_->holdEnd(); over_ = nullptr; } t->group = fromGroup_; Window* at = holder_; at->holdOver(t, { -32000, -32000 }, false); at->holdEnd(); Window* home = from_; int i = fromIndex_; RECT r = fromRect_; bool alone = alone_, moved = moving_; finish();
    switching_ = true; ReleaseCapture(); switching_ = false; at->bar().drag(-1, 0);
    if (!moved) return;
    if (home && home != at) { tab_ = t; bring(at, home, i); tab_.reset(); at->closeEmpty(); SetForegroundWindow(home->hwnd()); home->settle(); return; }
    if (home && alone) SetWindowPos(home->hwnd(), nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
    else if (home) { at->carry(t, i); at->fixGroups(); at->refresh(); }
    at->settle();
}
// Something else took the mouse (a system dialog, Alt+Tab): leave the tab where it is.
void TabDrag::captureLost(HWND now) { if (switching_ || !tab_ || now == holder_->bar().hwnd()) return; Window* w = holder_; bool moved = moving_; finish(); if (over_) { over_->holdEnd(); over_ = nullptr; } w->holdEnd(); w->bar().drag(-1, 0); if (moved) w->settle(); }
