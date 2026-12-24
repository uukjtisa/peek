#include "ui/agent_pill.h"
#include "ui/canvas.h"
#include "ui/theme.h"
#include <algorithm>
#include <cmath>
#include <dwmapi.h>
#include <windowsx.h>

namespace {
constexpr float kHigh = 30; HWND pill_ = nullptr; AgentPill now_; bool over_ = false, held_ = false, moves_ = false, onStop_ = false; POINT from_{}; RECT was_{}; float wide_ = 0; int border_ = -1;
float stopW() { return now_.brief && !over_ ? 24.f : 48.f; }
const std::wstring& says() { return over_ ? now_.full : now_.name; }
// Grows towards the middle of the screen, and always stays on one.
void place() {
    if (!pill_) return; float s = scaleOf(pill_); wide_ = 25 + (std::min)(320.f, (float)std::ceil(Canvas::measure(says(), { 12, true })) + 4) + 6 + stopW() + 5; int w = (int)(wide_ * s), h = (int)(kHigh * s); RECT r; GetWindowRect(pill_, &r);
    POINT at = held_ ? POINT{ r.left, r.top } : POINT{ now_.x, now_.y }; bool home = !held_ && now_.x == -1 && now_.y == -1; RECT look{ at.x, at.y, at.x + 40, at.y + h }; MONITORINFO m{ sizeof m }; GetMonitorInfoW(home ? MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY) : MonitorFromRect(&look, MONITOR_DEFAULTTONEAREST), &m); auto& a = m.rcWork;
    if (home) at = { a.right - w - (int)(16 * s), a.bottom - h - (int)(16 * s) }; else if (!held_) { const int rest = (int)((25 + Canvas::measure(now_.name, { 12, true }) + 10 + (now_.brief ? 24 : 48) + 5) * s); if (over_ && at.x + rest / 2 > (a.left + a.right) / 2) at.x += rest - w; }
    at.x = std::clamp((int)at.x, (int)m.rcMonitor.left, (std::max)((int)m.rcMonitor.left, (int)m.rcMonitor.right - w)); at.y = std::clamp((int)at.y, (int)m.rcMonitor.top, (std::max)((int)m.rcMonitor.top, (int)m.rcMonitor.bottom - h)); SetWindowPos(pill_, nullptr, at.x, at.y, w, h, SWP_NOACTIVATE | SWP_NOZORDER);
}
void paint(HWND h) {
    Canvas c(h); auto& t = theme(); c.clear(over_ ? t.pop : t.bar); auto k = agentColor(now_.state); c.box(11, kHigh / 2 - 3, 6, 6, k, 3); const float sw = stopW(), sx = c.width() - sw - 4; c.text(says(), 24, 0, sx - 26, kHigh, t.text, { 12, true });
    c.box(sx, 5, sw, kHigh - 10, t.danger, 6, onStop_ ? .8f : 1); if (sw > 30) c.text(L"Stop", sx, 5, sw, kHigh - 10, t.white, { 12, true, Align::Center }); else c.box(sx + sw / 2 - 4, kHigh / 2 - 4, 8, 8, t.white, 1.5f);
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    float s = scaleOf(h); POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; auto stopAt = [&](POINT q) { return q.x / s > wide_ - stopW() - 5; };
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_ERASEBKGND: return 1; case WM_PAINT: paint(h); return 0; case WM_DPICHANGED: place(); return 0;
    case WM_MOUSEMOVE:
        if (held_) { POINT q; GetCursorPos(&q); if (!moves_ && std::abs(q.x - from_.x) + std::abs(q.y - from_.y) < 6 * s) return 0; moves_ = true; SetWindowPos(h, nullptr, was_.left + q.x - from_.x, was_.top + q.y - from_.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
        if (!over_) { over_ = true; TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); place(); InvalidateRect(h, nullptr, FALSE); } if (bool on = stopAt(p); on != onStop_) { onStop_ = on; InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_MOUSELEAVE: over_ = onStop_ = false; if (!held_) place(); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: GetCursorPos(&from_); GetWindowRect(h, &was_); held_ = true; moves_ = false; SetCapture(h); return 0;
    case WM_CAPTURECHANGED: held_ = false; return 0;
    case WM_LBUTTONUP: { if (!held_) return 0; bool went = moves_; held_ = moves_ = false; ReleaseCapture(); if (went) { RECT r; GetWindowRect(h, &r); now_.x = r.left; now_.y = r.top; place(); if (now_.moved) now_.moved(now_.x, now_.y); return 0; }
        if (stopAt(p)) { if (now_.stop) now_.stop(); return 0; } RECT r; GetWindowRect(h, &r); if (now_.call) now_.call({ r.left, r.bottom }); return 0; }
    case WM_RBUTTONUP: { RECT r; GetWindowRect(h, &r); if (now_.menu) now_.menu({ r.left, r.bottom + 4 }); return 0; }
    case WM_DESTROY: pill_ = nullptr; over_ = held_ = moves_ = onStop_ = false; border_ = -1; return 0;
    } return DefWindowProcW(h, m, w, l);
}
}
HWND agentPill() { return pill_; }
void hideAgentPill() { if (pill_) DestroyWindow(pill_); }
void showAgentPill(AgentPill p) {
    const bool same = pill_ && p.name == now_.name && p.full == now_.full && p.state == now_.state && p.brief == now_.brief && p.x == now_.x && p.y == now_.y; now_ = std::move(p); if (same) return;
    if (!pill_) { static bool once = false; if (!once) { WNDCLASSW k{}; k.lpszClassName = L"PeekAgentPill"; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); k.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassW(&k); once = true; }
        pill_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"PeekAgentPill", L"Agent in Peek", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr); if (!pill_) return; int round = 2; DwmSetWindowAttribute(pill_, 33, &round, sizeof round); }
    if (border_ != now_.state) { border_ = now_.state; COLORREF c = gdi(agentColor(now_.state)); DwmSetWindowAttribute(pill_, 34 /*border colour*/, &c, sizeof c); }
    place(); InvalidateRect(pill_, nullptr, FALSE); if (!IsWindowVisible(pill_)) ShowWindow(pill_, SW_SHOWNA);
}
void liftAgentPill(const std::function<bool(HWND)>& leave) {
    if (!pill_ || held_) return; RECT me, r, x; GetWindowRect(pill_, &me);
    for (HWND w = GetWindow(pill_, GW_HWNDPREV); w; w = GetWindow(w, GW_HWNDPREV)) if (IsWindowVisible(w) && GetWindowRect(w, &r) && IntersectRect(&x, &r, &me) && !(GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TRANSPARENT) && !leave(w)) { SetWindowPos(pill_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); return; }
}
