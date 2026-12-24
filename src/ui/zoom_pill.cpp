#include "ui/zoom_pill.h"
#include "browser/zoom.h"
#include "ui/canvas.h"
#include "ui/theme.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kWide = 246, kTall = 42, kBtn = 30; constexpr UINT_PTR kEnd = 1;
struct Pill { HWND h = nullptr, owner = nullptr; double zoom = 1; int hot = 0; ULONGLONG until = 0; std::function<void(int)> press; } p;   // hot: 1 smaller, 2 bigger, 3 back to 100%
float resetWide() { return Canvas::measure(L"Reset") + 24; }
float leftOf(int b) { return b == 1 ? kWide - 6 - resetWide() - 9 - 2 * kBtn : b == 2 ? kWide - 6 - resetWide() - 9 - kBtn : kWide - 6 - resetWide(); }
bool plain() { return std::fabs(p.zoom - 1) < .005; }
bool can(int b) { return b == 1 ? p.zoom > .255 : b == 2 ? p.zoom < 4.99 : !plain(); }
int hit(float x, float y) { if (y < 6 || y >= kTall - 6) return 0; for (int b = 1; b <= 3; b++) if (x >= leftOf(b) && x < leftOf(b) + (b == 3 ? resetWide() : kBtn)) return can(b) ? b : 0; return 0; }
void paint(HWND h) {
    Canvas c(h); auto& t = theme(); c.clear(t.pop); c.icon(0xE71E, 12, 0, 18, kTall, plain() ? t.dim : t.accent, 14); c.text(zoomText(p.zoom), 38, 0, 60, kTall, t.text, { 14, true });
    for (int b = 1; b <= 3; b++) { float x = leftOf(b), w = b == 3 ? resetWide() : kBtn; if (p.hot == b) { c.box(x, 6, w, kBtn, t.hover, 4); c.ring(x, 6, w, kBtn, t.strong, 4, 1); } auto& ink = can(b) ? t.text : t.dim; float o = can(b) ? 1.f : .5f; if (b == 3) c.text(L"Reset", x, 6, w, kBtn, ink, { 13, false, Align::Center }, o); else c.icon(b == 1 ? 0xE738 : 0xE710, x, 6, w, kBtn, ink, 12); }
    c.line(leftOf(3) - 5, 12, leftOf(3) - 5, kTall - 12, t.line);
}
bool pointedAt() { POINT m; RECT r; return GetCursorPos(&m) && GetWindowRect(p.h, &r) && PtInRect(&r, m) && WindowFromPoint(m) == p.h; }
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != p.h) return DefWindowProcW(h, m, w, l); float s = scaleOf(h);
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_TIMER: if (!IsWindowVisible(p.owner) || IsIconic(p.owner)) closeZoomPill(); else if (pointedAt()) p.until = (std::max)(p.until, GetTickCount64() + 900); else if (GetTickCount64() > p.until) closeZoomPill(); return 0;
    case WM_MOUSEMOVE: { int k = hit(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); if (k != p.hot) { p.hot = k; InvalidateRect(h, nullptr, FALSE); } TRACKMOUSEEVENT e{ sizeof e, TME_LEAVE, h, 0 }; TrackMouseEvent(&e); return 0; }
    case WM_MOUSELEAVE: p.hot = 0; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: if (int k = hit(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); k && p.press) { auto f = p.press; f(k == 1 ? -1 : k == 2 ? 1 : 0); } return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: paint(h); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
}
void closeZoomPill(HWND owner) { if (!p.h || (owner && owner != p.owner)) return; HWND h = p.h; p.h = nullptr; KillTimer(h, kEnd); DestroyWindow(h); }
void showZoomPill(HWND owner, POINT at, double zoom, bool stay, std::function<void(int)> press) {
    static bool made = false; if (!made) { WNDCLASSW k{}; k.lpszClassName = L"PeekZoom"; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); k.hCursor = LoadCursor(nullptr, IDC_ARROW); k.style = CS_DROPSHADOW; RegisterClassW(&k); made = true; }
    if (p.h && p.owner != owner) closeZoomPill(); float s = scaleOf(owner); int w = (int)(kWide * s), h = (int)(kTall * s); p.owner = owner; p.zoom = zoom; p.press = std::move(press); p.until = GetTickCount64() + (stay ? 6000 : 1900); if (!can(p.hot)) p.hot = 0;
    if (p.h) { SetWindowPos(p.h, nullptr, at.x - w, at.y, w, h, SWP_NOZORDER | SWP_NOACTIVATE); InvalidateRect(p.h, nullptr, FALSE); return; }
    p.hot = 0; p.h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"PeekZoom", L"Zoom", WS_POPUP, at.x - w, at.y, w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!p.h) return; int round = 2; DwmSetWindowAttribute(p.h, 33 /*corner preference*/, &round, sizeof round); darkFrame(p.h); SetTimer(p.h, kEnd, 200, nullptr); ShowWindow(p.h, SW_SHOWNOACTIVATE);
}
