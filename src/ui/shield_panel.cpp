#include "ui/shield_panel.h"
#include "ui/flyout.h"
#include "ui/theme.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>

namespace {
constexpr float kWide = 344, kPad = 14;
struct Panel { HWND h = nullptr, owner = nullptr; ShieldView v; int blocked = -1; std::vector<std::pair<std::wstring, int>> by; int hot = -1; } p; ULONGLONG closedAt = 0;   // hot: 0-3 a level, 10-13 an action
struct Ask { HWND h = nullptr, owner = nullptr; ShieldAsk a; int hot = -1; float textH = 20; } q;   // hot: 0.. an option, 100 no, 101 yes
const wchar_t* const kSay[] = { L"Nothing is blocked", L"Ads and trackers. The page itself is left alone", L"Ads, trackers, pop-ups and click traps", L"Everything Strong blocks, more trackers, every pop-up you didn't click, and cleaner links" };
struct Line { int id; wchar_t icon; std::wstring text, more; };
std::vector<Line> lines() {
    std::vector<Line> l; if (!p.v.host.empty()) { l.push_back({ 10, 0xED1A, L"Hide something on this page", L"Point at it and it stays gone" }); l.push_back({ 11, 0xE7C9, L"Catch a bad click", L"Click what annoys you. Peek learns the trick" });
        if (p.v.level != Guard::Off) l.push_back({ 14, 0xE82F, L"Teach the shield", L"See everything on this page and decide what goes" });
        if (p.v.level != Guard::Off) l.push_back({ 12, 0xE90F, L"This page looks broken", L"Turns this site down to " + std::wstring(levelName((Guard)((int)p.v.level - 1))) + L" and reloads" }); } l.push_back({ 13, 0xE713, L"Shield home", L"" }); return l;
}
float sayH() { float h = 18; Canvas::measure(kSay[(int)p.v.level] + std::wstring(p.v.level != p.v.start ? L". Only on this site" : L""), { 12, false, Align::Left, true }, kWide - 2 * kPad, &h); return h; }
int rowsBy() { return p.v.level == Guard::Off ? 0 : (int)(std::min)(p.by.size(), (size_t)3) + (p.v.traps > 0); }
float actsTop() { return p.v.host.empty() ? 76 : 92 + sayH() + 14 + 36 + rowsBy() * 27.f + 10; }
float lineH(const Line& l) { return l.more.empty() ? 36.f : 48.f; }
float tall() { float y = actsTop() + 6; for (auto& l : lines()) y += lineH(l); return y + 6; }
int hitPanel(float x, float y) { if (!p.v.host.empty() && y >= 44 && y < 80 && x >= kPad && x < kWide - kPad) return std::clamp((int)((x - kPad) / ((kWide - 2 * kPad) / 4)), 0, 3); float at = actsTop() + 6; for (auto& l : lines()) { if (y >= at && y < at + lineH(l) && x > 6 && x < kWide - 6) return l.id; at += lineH(l); } return -1; }
void look(HWND h) { int round = 2; DwmSetWindowAttribute(h, 33 /*corner preference*/, &round, sizeof round); darkFrame(h); }
void shutPanel() { if (!p.h) return; HWND h = p.h; p.h = nullptr; closedAt = GetTickCount64(); DestroyWindow(h); }
void sizePanel() { float s = scaleOf(p.h); SetWindowPos(p.h, nullptr, 0, 0, (int)(kWide * s), (int)(tall() * s), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); InvalidateRect(p.h, nullptr, FALSE); }
void choosePanel(int k) {
    if (k >= 0 && k < 4) { auto l = (Guard)k; if (l == p.v.level) return; p.v.level = l; p.blocked = -1; p.by.clear(); auto f = p.v.set; sizePanel(); if (f) f(l); return; }
    if (k >= 10) { auto f = p.v.act; HWND o = p.owner; shutPanel(); closedAt = 0; SetForegroundWindow(o); if (f) f((ShieldAct)(k - 10)); }
}
void paintPanel(HWND h) {
    Canvas c(h); auto& t = theme(); c.clear(t.pop); const float w = kWide - 2 * kPad; c.icon(0xEA18, kPad, 12, 20, 22, p.v.level == Guard::Off ? t.dim : t.accent, 16); c.text(p.v.host.empty() ? L"Shield" : p.v.host, kPad + 28, 12, w - 28, 22, t.text, { 14, true });
    if (p.v.host.empty()) c.text(L"Pages of Peek and of this PC are never touched.", kPad, 42, w, 20, t.dim, { 12 });
    else {
        c.ring(kPad, 44, w, 36, t.edge, 7, 1); float each = (w - 6) / 4;
        for (int i = 0; i < 4; i++) { float x = kPad + 3 + i * each; bool on = (int)p.v.level == i; if (on) c.box(x, 47, each - 1, 30, i ? t.accent : t.dim, 5); else if (p.hot == i) c.box(x, 47, each - 1, 30, t.hover, 5); c.text(levelName((Guard)i), x, 47, each - 1, 30, on ? (i ? t.onAccent : t.pop) : t.text, { 13, on, Align::Center }); }
        float y = 88, sh = sayH(); c.text(kSay[(int)p.v.level] + std::wstring(p.v.level != p.v.start ? L". Only on this site" : L""), kPad, y, w, sh, t.dim, { 12, false, Align::Left, true }); y = 92 + sh + 6;
        std::wstring n = p.v.level == Guard::Off ? L"0" : p.blocked < 0 ? L"\u2026" : std::to_wstring(p.blocked); float nw = Canvas::measure(n, { 28, true }); c.text(n, kPad, y, nw + 4, 38, t.text, { 28, true }); c.text(L"blocked on this page", kPad + nw + 10, y + 9, w - nw - 10, 24, t.dim, { 12 }); y += 44;
        auto row = [&](const std::wstring& a, int k) { c.line(kPad, y + .5f, kPad + w, y + .5f, t.line); c.text(a, kPad, y, w - 50, 27, t.text); c.text(std::to_wstring(k), kPad + w - 50, y, 50, 27, t.dim, { 12, false, Align::Right }); y += 27; };
        if (p.v.level != Guard::Off) { for (int i = 0; i < (int)(std::min)(p.by.size(), (size_t)3); i++) row(p.by[i].first, p.by[i].second); if (p.v.traps > 0) row(L"Click traps and pop-ups stopped", p.v.traps); }
    }
    float y = actsTop(); c.line(0, y + .5f, kWide, y + .5f, t.line); y += 6;
    for (auto& l : lines()) { float k = lineH(l); if (p.hot == l.id) c.box(6, y, kWide - 12, k, t.hover, 5); c.icon(l.icon, kPad, y, 20, k, t.text); if (l.more.empty()) c.text(l.text, kPad + 32, y, w - 32, k, t.text); else { c.text(l.text, kPad + 32, y + 5, w - 32, 20, t.text); c.text(l.more, kPad + 32, y + 24, w - 32, 18, t.dim, { 12 }); } y += k; }
}
LRESULT CALLBACK panelProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != p.h) return DefWindowProcW(h, m, w, l); float s = scaleOf(h);
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) PostMessageW(h, WM_APP, 0, 0); return 0;
    case WM_APP: shutPanel(); return 0;
    case WM_MOUSEMOVE: { int k = hitPanel(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); if (k != p.hot) { p.hot = k; InvalidateRect(h, nullptr, FALSE); } return 0; }
    case WM_LBUTTONUP: choosePanel(hitPanel(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s)); return 0;
    case WM_KEYDOWN: {
        if (w == VK_ESCAPE) { HWND o = p.owner; shutPanel(); SetForegroundWindow(o); return 0; } if ((w == VK_RETURN || w == VK_SPACE) && p.hot >= 0) { choosePanel(p.hot); return 0; }
        if ((w == VK_LEFT || w == VK_RIGHT) && !p.v.host.empty()) { p.hot = std::clamp((p.hot >= 0 && p.hot < 4 ? p.hot : (int)p.v.level) + (w == VK_RIGHT ? 1 : -1), 0, 3); InvalidateRect(h, nullptr, FALSE); return 0; }
        if (w == VK_DOWN || w == VK_UP || w == VK_TAB) { auto a = lines(); int i = -1; for (int k = 0; k < (int)a.size(); k++) if (a[k].id == p.hot) i = k; i = std::clamp(i + (w == VK_UP ? -1 : 1), 0, (int)a.size() - 1); p.hot = a[i].id; InvalidateRect(h, nullptr, FALSE); } return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: paintPanel(h); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
// ---- the question ----
constexpr float kAsk = 460;
float optTop(int i) { return 44 + q.textH + 8 + i * 30.f; }
float askTall() { return optTop((int)q.a.options.size()) + 8 + 32 + 14; }
float wide(const std::wstring& t) { return Canvas::measure(t) + 28; }
int hitAsk(float x, float y) { for (int i = 0; i < (int)q.a.options.size(); i++) if (y >= optTop(i) && y < optTop(i) + 30) return i; float b = askTall() - 46, yes = wide(q.a.yes), no = wide(q.a.no); if (y >= b && y < b + 32) { if (x >= kAsk - 16 - yes && x < kAsk - 16) return 101; if (x >= kAsk - 24 - yes - no && x < kAsk - 24 - yes) return 100; } return -1; }
void answer(bool yes) { auto a = q.a; HWND h = q.h, o = q.owner; q = {}; DestroyWindow(h); SetForegroundWindow(o); std::vector<bool> on; for (auto& k : a.options) on.push_back(k.second); if (a.done) a.done(yes, on); }
void chooseAsk(int k) { if (k >= 0 && k < (int)q.a.options.size()) { q.a.options[k].second = !q.a.options[k].second; InvalidateRect(q.h, nullptr, FALSE); } else if (k >= 100) answer(k == 101); }
LRESULT CALLBACK askProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != q.h) return DefWindowProcW(h, m, w, l); float s = scaleOf(h);
    switch (m) {
    case WM_MOUSEMOVE: { int k = hitAsk(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); if (k != q.hot) { q.hot = k; InvalidateRect(h, nullptr, FALSE); } return 0; }
    case WM_LBUTTONUP: chooseAsk(hitAsk(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s)); return 0;
    case WM_CLOSE: answer(false); return 0;
    case WM_KEYDOWN: { if (w == VK_ESCAPE) { answer(false); return 0; } if (w == VK_RETURN || w == VK_SPACE) { chooseAsk(q.hot < 0 ? 101 : q.hot); return 0; }
        if (w == VK_TAB || w == VK_DOWN || w == VK_UP) { std::vector<int> all; for (int i = 0; i < (int)q.a.options.size(); i++) all.push_back(i); all.push_back(100); all.push_back(101); int i = -1; for (int k = 0; k < (int)all.size(); k++) if (all[k] == q.hot) i = k; int back = w == VK_UP || (w == VK_TAB && GetKeyState(VK_SHIFT) < 0) ? -1 : 1, n = (int)all.size(); q.hot = all[((i < 0 && back < 0 ? 0 : i) + back + n) % n]; InvalidateRect(h, nullptr, FALSE); } return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        Canvas c(h); auto& t = theme(); c.clear(t.pop); c.text(q.a.title, 16, 12, kAsk - 32, 24, t.text, { 15, true }); c.text(q.a.text, 16, 42, kAsk - 32, q.textH + 2, t.dim, { 13, false, Align::Left, true });
        for (int i = 0; i < (int)q.a.options.size(); i++) { float y = optTop(i); bool on = q.a.options[i].second; if (q.hot == i) c.box(10, y, kAsk - 20, 30, t.hover, 5); if (on) { c.box(18, y + 7, 16, 16, t.accent, 3); c.icon(0xE73E, 18, y + 7, 16, 16, t.onAccent, 11); } else c.ring(18, y + 7, 16, 16, t.strong, 3, 1); c.text(q.a.options[i].first, 46, y, kAsk - 70, 30, t.text); }
        float b = askTall() - 46, yes = wide(q.a.yes), no = wide(q.a.no), x = kAsk - 16 - yes; c.box(x, b, yes, 32, t.accent, 5, q.hot == 101 ? .88f : 1); if (q.hot == 101) c.ring(x, b, yes, 32, t.text, 5, 1); c.text(q.a.yes, x, b, yes, 32, t.onAccent, { 13, false, Align::Center });
        x -= 8 + no; if (q.hot == 100) c.box(x, b, no, 32, t.hover, 5); c.ring(x, b, no, 32, q.hot == 100 ? t.strong : t.edge, 5, 1); c.text(q.a.no, x, b, no, 32, t.text, { 13, false, Align::Center }); return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
void once(const wchar_t* name, WNDPROC proc) { WNDCLASSW k{}; k.lpszClassName = name; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); k.hCursor = LoadCursor(nullptr, IDC_ARROW); k.style = CS_DROPSHADOW; RegisterClassW(&k); }
}
bool shieldPanelOpen() { return p.h != nullptr; }
bool shieldPanelClosedJustNow() { return GetTickCount64() - closedAt < 250; }
void showShieldPanel(HWND owner, POINT at, ShieldView v) {
    once(L"PeekShield", panelProc); closeMenu(); shutPanel(); p = {}; p.v = std::move(v); p.owner = owner; float s = scaleOf(owner); int w = (int)(kWide * s), h = (int)(tall() * s); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST), &mi); int x = std::clamp((int)at.x - w, (int)mi.rcWork.left, (std::max)((int)mi.rcWork.left, (int)mi.rcWork.right - w));
    p.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekShield", L"Shield", WS_POPUP, x, at.y, w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!p.h) return; look(p.h); ShowWindow(p.h, SW_SHOW); SetForegroundWindow(p.h); SetFocus(p.h);
}
void updateShieldPanel(int n, std::vector<std::pair<std::wstring, int>> by) { if (!p.h) return; p.blocked = n; p.by = std::move(by); sizePanel(); }
void showShieldAsk(HWND owner, ShieldAsk a) {
    once(L"PeekShieldAsk", askProc); if (q.h) answer(false); q.a = std::move(a); q.owner = owner; Canvas::measure(q.a.text, { 13, false, Align::Left, true }, kAsk - 32, &q.textH); float s = scaleOf(owner); int w = (int)(kAsk * s), h = (int)(askTall() * s); RECT r; GetWindowRect(owner, &r);
    q.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekShieldAsk", L"Shield", WS_POPUP, (r.left + r.right - w) / 2, r.top + (int)(56 * s), w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!q.h) return; look(q.h); ShowWindow(q.h, SW_SHOW); SetForegroundWindow(q.h); SetFocus(q.h);
}
