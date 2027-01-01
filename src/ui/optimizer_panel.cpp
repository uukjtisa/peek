#include "ui/optimizer_panel.h"
#include "optimize/limit.h"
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
struct Panel { HWND h = nullptr, owner = nullptr; OptView v; int hot = -1, drag = -1; float room = 9999; bool few = false; } p; ULONGLONG closedAt = 0;   // few: no room for the list of tabs at all. drag: the slider being held. room: how tall it may be
struct Spots { float button, rows, list, disk, go, end; };
const float kRows[] = { 0, 64, 110, 174, 220, 266, 312, 358 };   // where each row begins: limit, hard limit, processor limit, timer, then the switches
Spots spots() { Spots s; s.button = 130; s.rows = 172; s.list = s.rows + kRows[7] + 8; s.disk = p.few ? s.list : s.list + 24 + (float)(std::max)((size_t)1, p.v.tabs.size()) * kTab + 8; s.go = s.disk + 54; s.end = s.go + 34 + 6; return s; }
int hit(float x, float y) {
    auto s = spots(); if (x < 6 || x > kWide - 6) return -1; if (y >= s.button && y < s.button + 34) return p.v.done ? -1 : (int)OptAct::Squeeze; for (int i = 0; i < 7; i++) if (y >= s.rows + kRows[i] && y < s.rows + kRows[i + 1]) return (int)OptAct::Limit + i;
    if (y >= s.disk + 10 && y < s.disk + 42 && x >= kWide - kPad - 70) return p.v.packed ? -1 : (int)OptAct::Pack; if (y >= s.go && y < s.go + 34) return (int)OptAct::Monitoring; return -1;
}
std::wstring megs(double v) { return std::to_wstring((long long)std::llround(v)) + L" MB"; }
void shut() { if (!p.h) return; HWND h = p.h; p.h = nullptr; closedAt = GetTickCount64(); DestroyWindow(h); }
std::wstring size(int mb) { if (mb < 1000) return std::to_wstring(mb) + L" MB"; wchar_t b[32]; swprintf_s(b, mb % 1000 ? L"%.1f GB" : L"%.0f GB", mb / 1000.); return b; }
bool slides(int k) { return k == (int)OptAct::Limit || k == (int)OptAct::Cpu; }
float rail() { return kWide - 2 * kPad; }
void slide(int k, float x) { const float f = std::clamp((x - kPad - 7) / (rail() - 14), 0.f, 1.f); if (k == (int)OptAct::Limit) { p.v.limit = (std::min)(snap((int)std::lround(kMemoryRange.least + f * (p.v.most - kMemoryRange.least)), kMemoryRange), p.v.most); p.v.limited = true; } else { p.v.cpuLimit = snap((int)std::lround(kCpuRange.least + f * (kCpuRange.most - kCpuRange.least)), kCpuRange); p.v.cpuLimited = true; } InvalidateRect(p.h, nullptr, FALSE); }
void send(int k) { if (p.v.set) { auto f = p.v.set; k == (int)OptAct::Limit ? f(L"limit", p.v.limit) : f(L"cpu", p.v.cpuLimit); } }
void turn(int k) { if (!p.v.set) return; auto f = p.v.set; if (k == (int)OptAct::Limit) f(L"limit", p.v.limited ? 0 : -1); else if (k == (int)OptAct::Hard) f(L"hard", p.v.hard ? 0 : 1); else if (k == (int)OptAct::Timer) f(L"timer", p.v.timed ? 0 : -1); else f(L"cpu", p.v.cpuLimited ? 0 : -1); }
void choose(int k) { if (k >= (int)OptAct::Limit && k <= (int)OptAct::Timer) { turn(k); return; } if (k < 0 || !p.v.act) return; auto f = p.v.act; if (k == (int)OptAct::Monitoring) { HWND o = p.owner; shut(); closedAt = 0; SetForegroundWindow(o); } f((OptAct)k); }
void paint(HWND h) {
    Canvas c(h); auto& t = theme(); auto& v = p.v; const float w = kWide - 2 * kPad; auto s = spots(); c.clear(t.pop);
    drawGauge(c, kPad, 14, 18, v.fill, t.accent); c.text(L"Optimizer", kPad + 28, 12, w - 28, 22, t.text, { 14, true });
    auto n = v.known ? megs(v.mb) : std::wstring(L"\u2026"); float nw = Canvas::measure(n, { 28, true }); c.text(n, kPad, 42, nw + 4, 38, t.text, { 28, true }); c.text(L"in use by Peek", kPad + nw + 10, 53, w - nw - 10, 22, t.dim, { 12 });
    const double all = (std::max)(1., v.mb + v.saved); const float gone = v.saved > 1 ? (std::max)(6.f, (float)(w * v.saved / all)) : 0, used = w - gone - (gone ? 2 : 0); if (gone) c.box(kPad + w - gone, 84, gone, 7, t.accent, 3.5f, .3f); c.box(kPad, 84, used, 7, t.accent, 3.5f);
    { wchar_t b[24]; swprintf_s(b, L"%.1f%%", v.cpu); float cw = Canvas::measure(b, { 15, true }); c.text(L"processor", kPad + w - 58, 53, 58, 22, t.dim, { 12, false, Align::Right }); c.text(b, kPad + w - 62 - cw - 2, 51, cw + 2, 22, t.text, { 15, true }); }
    const bool over = v.limited && v.known && v.mb > v.limit; c.text(over ? v.stuck ? L"Over your limit. What\u2019s left is in use." : L"Over your limit. Making room\u2026" : v.saved > 1 ? megs(v.saved) + L" squeezed away. Those tabs still run." : L"Nothing is squeezed right now.", kPad, 97, w, 20, t.dim, { 12 });
    c.box(kPad, s.button, w, 34, v.done ? t.hover : t.accent, 5, p.hot == 0 && !v.done ? .9f : 1); c.text(v.done ? L"Squeezed just now" : L"Squeeze now", kPad, s.button, w, 34, v.done ? t.dim : t.onAccent, { 13, true, Align::Center });
    auto row = [&](int i, const wchar_t* a, const wchar_t* b, bool on) {
        float y = s.rows + kRows[i]; if (p.hot == 1 + i) c.box(6, y, kWide - 12, kRows[i + 1] - kRows[i], t.hover, 5); c.text(a, kPad, y + 4, w - 52, 20, t.text); c.text(b, kPad, y + 23, w - 52, 18, t.dim, { 12 });
        const float x = kPad + w - 38, m = y + 13; if (on) { c.box(x, m, 38, 20, t.accent, 10); c.box(x + 21, m + 4, 12, 12, t.onAccent, 6); } else { c.ring(x, m, 38, 20, t.dim, 10, 1); c.box(x + 5, m + 5, 10, 10, t.dim, 5); } };
    auto bar = [&](int i, float f, bool on) { const float y = s.rows + kRows[i] + 50, x = kPad + 7 + (rail() - 14) * std::clamp(f, 0.f, 1.f); const auto ink = on ? t.accent : t.dim; c.box(kPad, y, w, 4, t.line, 2); c.box(kPad, y, x - kPad, 4, ink, 2, on ? 1 : .5f); c.box(x - 7, y - 5, 14, 14, ink, 7); };
    row(0, (L"Memory limit, " + size(v.limit)).c_str(), v.limited ? L"Peek does all it can to stay under it" : L"Off", v.limited); bar(0, (float)(v.limit - kMemoryRange.least) / (v.most - kMemoryRange.least), v.limited);
    row(1, L"Hard limit", L"Windows holds pages to it. They get slower", v.hard); row(2, (L"Processor limit, " + std::to_wstring(v.cpuLimit) + L"%").c_str(), v.cpuLimited ? L"For pages. Low makes videos stutter" : L"Off", v.cpuLimited); bar(2, (float)(v.cpuLimit - kCpuRange.least) / (kCpuRange.most - kCpuRange.least), v.cpuLimited);
    row(3, (L"Squeeze every " + (v.every < 60 ? std::to_wstring(v.every) + L" seconds" : v.every == 60 ? std::wstring(L"minute") : std::to_wstring(v.every / 60) + L" minutes")).c_str(), L"Costs processor time, pages may stutter", v.timed);
    row(4, L"Squeeze quiet tabs", L"By itself, and they keep running", v.quiet); row(5, L"Also the tab I\u2019m on", L"Only after it loads, or when I leave it alone", v.open); row(6, L"Save memory", L"Lets go of tabs I haven\u2019t used for long", v.saver);
    c.line(kPad, s.list - 3.5f, kPad + w, s.list - 3.5f, t.line); float y = s.list + 24; if (!p.few) c.text(L"Using the most", kPad, s.list, w, 24, t.dim, { 12 });
    if (v.tabs.empty() && !p.few) c.text(v.known ? L"No page is open." : L"Counting\u2026", kPad, y, w, kTab, t.dim, { 12 });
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
    case WM_LBUTTONDOWN: { const float x = GET_X_LPARAM(l) / s, y = GET_Y_LPARAM(l) / s; const int on = hit(x, y); if (slides(on) && y >= spots().rows + kRows[on - 1] + 40) { p.drag = on; SetCapture(h); slide(on, x); } return 0; }
    case WM_CAPTURECHANGED: p.drag = -1; return 0;
    case WM_MOUSEMOVE: if (p.drag >= 0) { slide(p.drag, GET_X_LPARAM(l) / s); return 0; } if (k != p.hot) { p.hot = k; InvalidateRect(h, nullptr, FALSE); } return 0; case WM_LBUTTONUP: if (p.drag >= 0) { const int d = p.drag; p.drag = -1; ReleaseCapture(); send(d); return 0; } if (slides(k) && GET_Y_LPARAM(l) / s >= spots().rows + kRows[k - 1] + 40) return 0; choose(k); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) { HWND o = p.owner; shut(); SetForegroundWindow(o); } else if (w == VK_RETURN || w == VK_SPACE) choose(p.hot); else if ((w == VK_LEFT || w == VK_RIGHT) && slides(p.hot)) { const int d = w == VK_LEFT ? -1 : 1; if (p.hot == (int)OptAct::Limit) p.v.limit = (std::min)(snap((std::max)(1, p.v.limit + d * kMemoryRange.step), kMemoryRange), p.v.most); else p.v.cpuLimit = snap((std::max)(1, p.v.cpuLimit + d * kCpuRange.step), kCpuRange); send(p.hot); } else if (w == VK_DOWN || w == VK_UP || w == VK_TAB) { bool up = w == VK_UP || (w == VK_TAB && GetKeyState(VK_SHIFT) < 0); for (int i = 0, n = p.hot; i < 10; i++) { n = (n + (up ? 9 : 1)) % 10; if (n < 0) n = 0; if ((n == 0 && p.v.done) || (n == (int)OptAct::Pack && p.v.packed)) continue; p.hot = n; break; } InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_ERASEBKGND: return 1; case WM_PAINT: paint(h); return 0; }
    return DefWindowProcW(h, m, w, l);
}
}
// On a low screen the list of tabs is shorter, and the rest is in Monitoring.
static void fit(OptView& v) { const size_t most = (size_t)std::clamp((int)((p.room - 172 - kRows[7] - 8 - 24 - 8 - 54 - 40) / kTab), 0, 4); p.few = !most; if (v.tabs.size() > most) { v.more += (int)(v.tabs.size() - most); v.tabs.resize(most); } }
void showOptimizer(HWND owner, POINT at, OptView v) {
    static bool made = [] { WNDCLASSW c{}; c.lpszClassName = L"PeekOptimizer"; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.hCursor = LoadCursorW(nullptr, IDC_ARROW); return RegisterClassW(&c) != 0; }(); (void)made;
    closeMenu(); shut(); p = {}; p.owner = owner; float s = scaleOf(owner); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST), &mi); p.room = (mi.rcWork.bottom - mi.rcWork.top) / s; fit(v); p.v = std::move(v); int w = (int)(kWide * s), h = (int)(spots().end * s);
    int x = std::clamp((int)at.x - w, (int)mi.rcWork.left, (std::max)((int)mi.rcWork.left, (int)mi.rcWork.right - w)), y = std::clamp((int)at.y, (int)mi.rcWork.top, (std::max)((int)mi.rcWork.top, (int)mi.rcWork.bottom - h));
    p.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekOptimizer", L"Optimizer", WS_POPUP, x, y, w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!p.h) return; int round = 2; DwmSetWindowAttribute(p.h, 33 /*corner preference*/, &round, sizeof round); darkFrame(p.h); ShowWindow(p.h, SW_SHOW); SetForegroundWindow(p.h); SetFocus(p.h);
}
void updateOptimizer(double mb, double cpu, int fill) { if (!p.h) return; p.v.mb = mb; p.v.cpu = cpu; p.v.fill = fill; p.v.known = true; InvalidateRect(p.h, nullptr, FALSE); }
void updateOptimizer(OptView v) { if (!p.h) return; if (p.drag >= 0) { v.limit = p.v.limit; v.cpuLimit = p.v.cpuLimit; v.limited = p.v.limited; v.cpuLimited = p.v.cpuLimited; } fit(v); bool same = v.tabs.size() == p.v.tabs.size(); p.v = std::move(v); if (same) InvalidateRect(p.h, nullptr, FALSE); else sizeIt(); }
bool optimizerOpen() { return p.h != nullptr; }
bool optimizerClosedJustNow() { return GetTickCount64() - closedAt < 250; }
