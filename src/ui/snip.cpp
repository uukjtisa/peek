#include "ui/snip.h"
#include "ui/theme.h"
#include <windowsx.h>
#include <algorithm>
namespace {
struct Snip { HWND h = nullptr; Picture shot; std::wstring verb, say; std::function<void(RECT)> done; std::function<void()> closed; bool now = false; RECT box{}; POINT from{}; bool drag = false, seen = false; int hot = 0; } s_;
bool any() { return s_.box.right - s_.box.left > 7 && s_.box.bottom - s_.box.top > 7; }
RECT pill() { RECT c; GetClientRect(s_.h, &c); float s = scaleOf(s_.h); int w = (int)((Canvas::measure(s_.verb) + 92) * s), h = (int)(38 * s), g = (int)(10 * s); int x = std::clamp((int)s_.box.left, 0, (std::max)(0, (int)c.right - w)), y = s_.box.bottom + g; if (y + h > c.bottom) y = (std::max)(g, (int)s_.box.top - g - h); return { x, y, x + w, y + h }; }
int spot(POINT p) { if (!any() || s_.drag) return 0; RECT r = pill(); if (!PtInRect(&r, p)) return 0; return p.x > r.right - 38 * scaleOf(s_.h) ? 2 : 1; }
void finish() { auto f = s_.done; RECT b = s_.box; bool ok = any(); closeSnip(); if (ok && f) f(b); }
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != s_.h) return DefWindowProcW(h, m, w, l); POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: { GetCursorPos(&p); ScreenToClient(h, &p); SetCursor(LoadCursor(nullptr, spot(p) ? IDC_HAND : IDC_CROSS)); return TRUE; }
    case WM_LBUTTONDOWN: if (spot(p)) return 0; s_.from = p; s_.drag = true; s_.box = { p.x, p.y, p.x, p.y }; SetCapture(h); return 0;
    case WM_MOUSEMOVE: if (s_.drag) { RECT c; GetClientRect(h, &c); p.x = std::clamp(p.x, 0L, c.right); p.y = std::clamp(p.y, 0L, c.bottom); s_.box = { (std::min)(p.x, s_.from.x), (std::min)(p.y, s_.from.y), (std::max)(p.x, s_.from.x), (std::max)(p.y, s_.from.y) }; InvalidateRect(h, nullptr, FALSE); } else if (int k = spot(p); k != s_.hot) { s_.hot = k; InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_LBUTTONUP: if (s_.drag) { s_.drag = false; ReleaseCapture(); InvalidateRect(h, nullptr, FALSE); if (s_.now && any()) finish(); return 0; } if (int k = spot(p); k == 1) finish(); else if (k == 2) closeSnip(); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) closeSnip(); else if (w == VK_RETURN) finish(); return 0;
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE && s_.seen) PostMessageW(h, WM_CLOSE, 0, 0); else s_.seen = true; return 0;   // another window was picked. Focus alone may still move: the page hands it over late
    case WM_CLOSE: closeSnip(); return 0;
    case WM_PAINT: { Canvas c(h); auto& t = theme(); float s = scaleOf(h), W = c.width(), H = c.height(); c.image(s_.shot, 0, 0); auto dim = [&](float x, float y, float a, float b) { if (a > 0 && b > 0) c.box(x, y, a, b, t.around, 0, t.dark ? .66f : .7f); };
        if (!any()) { dim(0, 0, W, H); const auto& say = s_.say; float k = Canvas::measure(say) + 32; c.box((W - k) / 2, 16, k, 34, t.pop, 17); c.ring((W - k) / 2, 16, k, 34, t.line, 17, 1); c.text(say, (W - k) / 2, 16, k, 34, t.text, { 13, false, Align::Center }); return 0; }
        float x = s_.box.left / s, y = s_.box.top / s, r = s_.box.right / s, b = s_.box.bottom / s; dim(0, 0, W, y); dim(0, b, W, H - b); dim(0, y, x, b - y); dim(r, y, W - r, b - y); c.ring(x, y, r - x, b - y, t.accent, 3, 2);
        if (!s_.drag && !s_.now) { RECT q = pill(); float qx = q.left / s, qy = q.top / s, qw = (q.right - q.left) / s, qh = (q.bottom - q.top) / s; c.box(qx, qy, qw, qh, t.pop, 8); c.ring(qx, qy, qw, qh, t.line, 8, 1); if (s_.hot == 1) c.box(qx + 3, qy + 3, qw - 41, qh - 6, t.hover, 6); if (s_.hot == 2) c.box(qx + qw - 37, qy + 3, 34, qh - 6, t.hover, 6); c.icon(0xE721, qx + 12, qy, 18, qh, t.text); c.text(s_.verb, qx + 38, qy, qw - 78, qh, t.text); c.icon(0xE711, qx + qw - 37, qy, 34, qh, t.text, 11); } return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
}
void closeSnip() { if (!s_.h) return; HWND h = s_.h, o = GetWindow(h, GW_OWNER); auto f = std::move(s_.closed); s_ = {}; if (GetForegroundWindow() == h && o) SetForegroundWindow(o); DestroyWindow(h); if (f) f(); }
void showSnip(HWND owner, RECT r, Picture shot, const std::wstring& verb, std::function<void(RECT)> done) { Snipping k; k.verb = verb; k.done = std::move(done); showSnip(owner, r, shot, std::move(k)); }
void showSnip(HWND owner, RECT r, Picture shot, Snipping how) {
    closeSnip(); static bool once = false; if (!once) { WNDCLASSW w{}; w.lpszClassName = L"PeekSnip"; w.lpfnWndProc = proc; w.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&w); once = true; }
    s_.shot = shot; s_.verb = how.verb; s_.say = how.say; s_.now = how.now; s_.done = std::move(how.done); s_.closed = std::move(how.closed); s_.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekSnip", L"Search part of the page", WS_POPUP, r.left, r.top, r.right - r.left, r.bottom - r.top, owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (s_.h) { ShowWindow(s_.h, SW_SHOW); SetForegroundWindow(s_.h); SetFocus(s_.h); }
}
