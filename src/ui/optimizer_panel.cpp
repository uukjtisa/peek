#include "ui/optimizer_panel.h"
#include "ui/flyout.h"
#include "ui/theme.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>

void drawGauge(Canvas& c, float x, float y, float size, int fill, const D2D1_COLOR_F& ink) {
    const float cx = x + size / 2, cy = y + size * .56f, r = size * .44f, from = .40f, span = .70f, part = std::clamp(fill, 0, 100) / 100.f; auto faint = ink; faint.a = .46f;
    c.arc(cx, cy, r, from, span, faint, size * .105f); if (part > .01f) c.arc(cx, cy, r, from, span * part, ink, size * .115f);
    const float a = (from + span * part) * 6.2832f; c.stroke(cx, cy, cx + r * .64f * cosf(a), cy + r * .64f * sinf(a), ink, size * .085f); c.box(cx - size * .115f, cy - size * .115f, size * .23f, size * .23f, ink, size * .115f);
}
namespace {
constexpr float kWide = 344, kPad = 14, kTab = 29;
struct Panel { HWND h = nullptr, owner = nullptr; OptView v; int hot = -1; } p; ULONGLONG closedAt = 0;
struct Spots { float button, rows, list, disk, go, end; };
Spots spots() { Spots s; s.button = 130; s.rows = 172; s.list = s.rows + 3 * 46 + 8; s.disk = s.list + 24 + (float)(std::max)((size_t)1, p.v.tabs.size()) * kTab + 8; s.go = s.disk + 54; s.end = s.go + 34 + 6; return s; }
int hit(float x, float y) {
    auto s = spots(); if (x < 6 || x > kWide - 6) return -1; if (y >= s.button && y < s.button + 34) return p.v.done ? -1 : (int)OptAct::Squeeze; if (y >= s.rows && y < s.rows + 138) return (int)OptAct::Quiet + (int)((y - s.rows) / 46);
    if (y >= s.disk + 10 && y < s.disk + 42 && x >= kWide - kPad - 70) return p.v.packed ? -1 : (int)OptAct::Pack; if (y >= s.go && y < s.go + 34) return (int)OptAct::Monitoring; return -1;
}
std::wstring megs(double v) { return std::to_wstring((long long)std::llround(v)) + L" MB"; }
void shut() { if (!p.h) return; HWND h = p.h; p.h = nullptr; closedAt = GetTickCount64(); DestroyWindow(h); }
void choose(int k) { if (k < 0 || !p.v.act) return; auto f = p.v.act; if (k == (int)OptAct::Monitoring) { HWND o = p.owner; shut(); closedAt = 0; SetForegroundWindow(o); } f((OptAct)k); }
void paint(HWND h) {
    Canvas c(h); auto& t = theme(); auto& v = p.v; const float w = kWide - 2 * kPad; auto s = spots(); c.clear(t.pop);
    drawGauge(c, kPad, 14, 18, (int)(v.mb / 15), t.accent); c.text(L"Optimizer", kPad + 28, 12, w - 28, 22, t.text, { 14, true });
    auto n = v.known ? megs(v.mb) : std::wstring(L"\u2026"); float nw = Canvas::measure(n, { 28, true }); c.text(n, kPad, 42, nw + 4, 38, t.text, { 28, true }); c.text(L"in use by Peek", kPad + nw + 10, 53, w - nw - 10, 22, t.dim, { 12 });
    const double all = (std::max)(1., v.mb + v.saved); const float gone = v.saved > 1 ? (std::max)(6.f, (float)(w * v.saved / all)) : 0, used = w - gone - (gone ? 2 : 0); if (gone) c.box(kPad + w - gone, 84, gone, 7, t.accent, 3.5f, .3f); c.box(kPad, 84, used, 7, t.accent, 3.5f);
    c.text(v.saved > 1 ? megs(v.saved) + L" squeezed away. Those tabs still run." : L"Nothing is squeezed right now.", kPad, 97, w, 20, t.dim, { 12 });
    c.box(kPad, s.button, w, 34, v.done ? t.hover : t.accent, 5, p.hot == 0 && !v.done ? .9f : 1); c.text(v.done ? L"Squeezed just now" : L"Squeeze now", kPad, s.button, w, 34, v.done ? t.dim : t.onAccent, { 13, true, Align::Center });
    auto row = [&](int i, const wchar_t* a, const wchar_t* b, bool on) {
        float y = s.rows + i * 46; if (p.hot == 1 + i) c.box(6, y, kWide - 12, 46, t.hover, 5); c.text(a, kPad, y + 4, w - 52, 20, t.text); c.text(b, kPad, y + 23, w - 52, 18, t.dim, { 12 });
        const float x = kPad + w - 38, m = y + 13; if (on) { c.box(x, m, 38, 20, t.accent, 10); c.box(x + 21, m + 4, 12, 12, t.onAccent, 6); } else { c.ring(x, m, 38, 20, t.dim, 10, 1); c.box(x + 5, m + 5, 10, 10, t.dim, 5); } };
    row(0, L"Squeeze quiet tabs", L"By itself, and they keep running", v.quiet); row(1, L"Also the tab I\u2019m on", L"Only after it loads, or when I leave it alone", v.open); row(2, L"Save memory", L"Lets go of tabs I haven\u2019t used for long", v.saver);
    c.line(kPad, s.list - 3.5f, kPad + w, s.list - 3.5f, t.line); c.text(L"Using the most", kPad, s.list, w, 24, t.dim, { 12 }); float y = s.list + 24;
    if (v.tabs.empty()) c.text(v.known ? L"No page is open." : L"Counting\u2026", kPad, y, w, kTab, t.dim, { 12 });
    for (auto& k : v.tabs) { if (k.icon) c.picture(k.icon, kPad, y + 6, 16); else c.icon(0xE774, kPad, y + 6, 16, 16, t.dim, 13); float sw = Canvas::measure(k.state, { 12 }); c.text(k.name, kPad + 26, y, w - 26 - 62 - sw - 10, kTab, t.text); c.text(k.state, kPad + w - 62 - sw - 2, y, sw + 2, kTab, t.dim, { 12 }); c.text(megs(k.mb), kPad + w - 60, y, 60, kTab, t.text, { 13, false, Align::Right }); y += kTab; }
    c.line(kPad, s.disk - 3.5f, kPad + w, s.disk - 3.5f, t.line); c.text(L"Peek on the disk", kPad, s.disk + 6, w - 80, 20, t.text);
    std::wstring d = v.packing >= 0 ? L"Packing. Nothing gets deleted" : v.disk < 0 ? L"Counting\u2026" : v.packed ? megs(v.disk) + (v.won > 1 ? L", " + megs(v.won) + L" less than before" : L", packed") : megs(v.disk) + L". Packing makes it smaller"; c.text(d, kPad, s.disk + 25, w - 78, 18, t.dim, { 12 });
    if (v.packing >= 0) { c.box(kPad, s.disk + 46, w - 82, 4, t.line, 2); c.box(kPad, s.disk + 46, (std::max)(4.f, (w - 82) * v.packing / 100.f), 4, t.accent, 2); }
    if (v.packed && v.packing < 0) c.icon(0xE73E, kPad + w - 30, s.disk + 12, 30, 28, t.accent, 15); else { if (p.hot == (int)OptAct::Pack) c.box(kPad + w - 66, s.disk + 11, 66, 30, t.hover, 5); c.ring(kPad + w - 66, s.disk + 11, 66, 30, t.edge, 5, 1); c.text(v.packing >= 0 ? L"Stop" : L"Pack", kPad + w - 66, s.disk + 11, 66, 30, t.text, { 13, false, Align::Center }); }
    if (p.hot == (int)OptAct::Monitoring) c.box(6, s.go, kWide - 12, 34, t.hover, 5); c.text(v.more > 0 ? std::to_wstring(v.more) + (v.more == 1 ? L" more tab in Monitoring" : L" more tabs in Monitoring") : L"Open Monitoring", kPad, s.go, w - 24, 34, t.text); c.icon(0xE76C, kPad + w - 16, s.go, 16, 34, t.dim, 10);
}
void sizeIt() { float s = scaleOf(p.h); SetWindowPos(p.h, nullptr, 0, 0, (int)(kWide * s), (int)(spots().end * s), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); InvalidateRect(p.h, nullptr, FALSE); }
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != p.h) return DefWindowProcW(h, m, w, l); float s = scaleOf(h); const int k = m == WM_MOUSEMOVE || m == WM_LBUTTONUP ? hit(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s) : -1;
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) PostMessageW(h, WM_APP, 0, 0); return 0; case WM_APP: shut(); return 0;
    case WM_MOUSEMOVE: if (k != p.hot) { p.hot = k; InvalidateRect(h, nullptr, FALSE); } return 0; case WM_LBUTTONUP: choose(k); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) { HWND o = p.owner; shut(); SetForegroundWindow(o); } else if (w == VK_RETURN || w == VK_SPACE) choose(p.hot); else if (w == VK_DOWN || w == VK_UP || w == VK_TAB) { bool up = w == VK_UP || (w == VK_TAB && GetKeyState(VK_SHIFT) < 0); for (int i = 0, n = p.hot; i < 6; i++) { n = (n + (up ? 5 : 1)) % 6; if (n < 0) n = 0; if ((n == 0 && p.v.done) || (n == (int)OptAct::Pack && p.v.packed)) continue; p.hot = n; break; } InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_ERASEBKGND: return 1; case WM_PAINT: paint(h); return 0; }
    return DefWindowProcW(h, m, w, l);
}
}
void showOptimizer(HWND owner, POINT at, OptView v) {
    static bool made = [] { WNDCLASSW c{}; c.lpszClassName = L"PeekOptimizer"; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.hCursor = LoadCursorW(nullptr, IDC_ARROW); return RegisterClassW(&c) != 0; }(); (void)made;
    closeMenu(); shut(); p = {}; p.v = std::move(v); p.owner = owner; float s = scaleOf(owner); int w = (int)(kWide * s), h = (int)(spots().end * s); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST), &mi);
    int x = std::clamp((int)at.x - w, (int)mi.rcWork.left, (std::max)((int)mi.rcWork.left, (int)mi.rcWork.right - w)), y = std::clamp((int)at.y, (int)mi.rcWork.top, (std::max)((int)mi.rcWork.top, (int)mi.rcWork.bottom - h));
    p.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekOptimizer", L"Optimizer", WS_POPUP, x, y, w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!p.h) return; int round = 2; DwmSetWindowAttribute(p.h, 33 /*corner preference*/, &round, sizeof round); darkFrame(p.h); ShowWindow(p.h, SW_SHOW); SetForegroundWindow(p.h); SetFocus(p.h);
}
void updateOptimizer(OptView v) { if (!p.h) return; bool same = v.tabs.size() == p.v.tabs.size(); p.v = std::move(v); if (same) InvalidateRect(p.h, nullptr, FALSE); else sizeIt(); }
bool optimizerOpen() { return p.h != nullptr; }
bool optimizerClosedJustNow() { return GetTickCount64() - closedAt < 250; }
