#include "ui/agent_mark.h"
#include "ui/face.h"
#include "ui/theme.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <vector>
#include <dwmapi.h>

namespace {
// A way of the cursor: a bent line from a to c, walked the way a hand does it: slow, fast, slow.
struct Leg { double ax, ay, bx, by, cx, cy; ULONGLONG at; int ms; };
struct Mark { HWND cursor = nullptr, edge = nullptr, wall = nullptr; std::wstring name, drawn; double x = 0, y = 0, tilt = 0; std::vector<Leg> way; ULONGLONG still = 0, hit = 0, taps = 0, beat = 0; int state = 0; bool placed = false, slow = false; SIZE size{}; };
std::map<HWND, Mark> all_;
constexpr int kRing = 320, kSpot = 24, kIdle = 25000;   // kSpot: the arrow's tip in the picture, so the ring has room around it. kIdle: how long it goes on breathing with nothing to do
double some(double a, double b) { static std::minstd_rand r(GetTickCount()); return a + (b - a) * (r() % 10000) / 10000.0; }
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
HWND make(const wchar_t* title, DWORD more) { static bool once = false; if (!once) { WNDCLASSW k{}; k.lpszClassName = L"PeekAgentMark"; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&k); once = true; } return CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | more, L"PeekAgentMark", title, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr); }
void pace(Mark& k, bool slow) { if (slow != k.slow || !k.beat) SetTimer(k.cursor, 1, slow ? 40 : 15, nullptr); k.slow = slow; k.beat = 1; }
void draw(HWND owner, Mark& k) {
    const auto now = GetTickCount64(); const float s = scaleOf(owner); const double wasX = k.x; double px = k.x, py = k.y;
    while (k.way.size() > 1 && now >= k.way[1].at) k.way.erase(k.way.begin());
    if (!k.way.empty()) { auto& l = k.way[0]; double t = now <= l.at ? 0 : std::clamp((now - l.at) / (double)l.ms, 0.0, 1.0), e = t * t * t * (10 - 15 * t + 6 * t * t), u = 1 - e; px = u * u * l.ax + 2 * u * e * l.bx + e * e * l.cx; py = u * u * l.ay + 2 * u * e * l.by + e * e * l.cy; k.x = px; k.y = py; if (t >= 1 && k.way.size() == 1) { k.way.clear(); k.still = now; } }
    const bool rests = k.way.empty(), press = k.hit && now + 60 >= k.hit && now < k.hit + 110, ringOn = k.hit && now >= k.hit && now - k.hit < kRing, taps = now < k.taps;
    if (rests) { double q = (now - k.still) / 1000.0, a = (std::min)(1.0, q) * 2.4 * s; px += (std::sin(q * 1.3) + .35 * std::sin(q * 3.1)) * a; py += (std::sin(q * 1.9) * .6 + .3 * std::sin(q * .7)) * a; }   // a hand that rests is never quite still
    k.tilt += (std::clamp((k.x - wasX) * .55, -13.0, 13.0) - k.tilt) * .3; if (std::abs(k.tilt) < .4) k.tilt = 0;
    const float ring = ringOn ? (now - k.hit) / (float)kRing : taps ? (now % 180) / 180.f * .55f : -1, dip = press ? 1 - .13f * (float)std::sin(3.14159 * std::clamp((now + 60.0 - k.hit) / 170.0, 0.0, 1.0)) : taps ? 1 - .04f * (now % 180 < 70) : 1;
    wchar_t look[160]; swprintf_s(look, L"%.100s|%.3f|%.2f|%.1f", k.name.c_str(), s * dip, ring, k.tilt); POINT at{ (LONG)std::lround(px - kSpot * s * dip), (LONG)std::lround(py - kSpot * s * dip) };
    if (k.drawn == look) SetWindowPos(k.cursor, nullptr, at.x, at.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);   // only its place changed: nothing to paint
    else {
        Picture p = agentCursor(k.name, s * dip, ring, (float)k.tilt); UINT w = 0, h = 0; if (!p || FAILED(p->GetSize(&w, &h))) return; k.drawn = look; BITMAPINFO b{}; b.bmiHeader = { sizeof(BITMAPINFOHEADER), (LONG)w, -(LONG)h, 1, 32, BI_RGB }; void* bits = nullptr; HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen); HBITMAP bmp = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bmp) { p->CopyPixels(nullptr, w * 4, w * h * 4, (BYTE*)bits); auto old = SelectObject(dc, bmp); POINT zero{}; SIZE size{ (LONG)w, (LONG)h }; BLENDFUNCTION f{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(k.cursor, screen, &at, &size, dc, &zero, 0, &f, ULW_ALPHA); SelectObject(dc, old); DeleteObject(bmp); } DeleteDC(dc); ReleaseDC(nullptr, screen); }
    if (!rests || press || ringOn || taps || k.tilt) pace(k, false); else if (now - k.still < kIdle) pace(k, true); else { KillTimer(k.cursor, 1); k.beat = 0; }
}
// One more way, from where the last one ends. Far ones bend more, take longer, and go a little too far before they settle.
int go(Mark& k, double x, double y, double quick = 1) {
    double ax = k.x, ay = k.y; ULONGLONG at = GetTickCount64(); if (!k.way.empty()) { ax = k.way.back().cx; ay = k.way.back().cy; at = k.way.back().at + k.way.back().ms; } const double dx = x - ax, dy = y - ay, d = std::hypot(dx, dy); if (d < 1.5) return (int)(at - GetTickCount64());
    int ms = (int)(std::clamp(110 + d * .34, 120.0, 430.0) * quick); double bend = some(.07, .16) * (some(0, 1) < .5 ? -1 : 1), over = d > 260 ? (std::min)(11.0, d * .02) : 0, tx = x + dx / d * over, ty = y + dy / d * over;
    k.way.push_back({ ax, ay, (ax + tx) / 2 - dy * bend, (ay + ty) / 2 + dx * bend, tx, ty, at, ms }); if (over > 0) { k.way.push_back({ tx, ty, (tx + x) / 2, (ty + y) / 2, x, y, at + ms, 90 }); ms += 90; } return (int)(at + ms - GetTickCount64());
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) { for (auto& [o, k] : all_) if (k.cursor == h) { draw(o, k); return 0; } KillTimer(h, w); return 0; } if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (m == WM_ERASEBKGND) { for (auto& [o, k] : all_) if (k.edge == h) { RECT r; GetClientRect(h, &r); HBRUSH b = CreateSolidBrush(gdi(agentColor(k.state))); FillRect((HDC)w, &r, b); DeleteObject(b); return 1; } } return DefWindowProcW(h, m, w, l);
}
}
// Right above its own window and under whatever covers that one. The marks have no owner: Windows moves an owned window and its owner together, which pulled the agent's window in front of the user's.
static void sitOn(HWND o, HWND mark) {
    auto ours = [&](HWND h) { auto i = all_.find(o); return i != all_.end() && (h == i->second.cursor || h == i->second.edge || h == i->second.wall); }; auto top = [](HWND h) { return (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0; };
    HWND above = GetWindow(o, GW_HWNDPREV); bool there = false; while (above && ours(above)) { there = there || above == mark; above = GetWindow(above, GW_HWNDPREV); } if (there) return;
    if (!above || top(above) != top(o)) above = top(o) ? HWND_TOPMOST : top(mark) ? HWND_NOTOPMOST : HWND_TOP;
    SetWindowPos(mark, above, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
static Mark* ready(HWND o, const std::wstring& name) {
    auto& k = all_[o]; if (!k.cursor) k.cursor = make(L"Agent cursor", WS_EX_TRANSPARENT); if (!k.cursor) return nullptr; if (!k.placed) { RECT r; GetWindowRect(o, &r); k.x = (r.left + r.right) / 2; k.y = (r.top + r.bottom) / 2; k.placed = true; } k.name = name; return &k;
}
static void begin(HWND o, Mark& k) { k.beat = 0; draw(o, k); sitOn(o, k.cursor); ShowWindow(k.cursor, SW_SHOWNA); }
int moveAgentCursor(HWND o, POINT to, const std::wstring& name, bool press) {
    auto* k = ready(o, name); if (!k) return 0; k->way.clear(); int ms = go(*k, to.x, to.y); if (k->way.empty()) { k->x = to.x; k->y = to.y; k->still = GetTickCount64(); ms = 0; } k->hit = press ? GetTickCount64() + ms : 0; k->taps = 0; begin(o, *k); return ms;
}
void glanceAgentCursor(HWND o, RECT r, const std::wstring& name, int how) {   // over the lines it reads, or along with a scroll. Nobody waits for it
    auto* k = ready(o, name); if (!k) return; k->way.clear(); const double w = r.right - r.left, h = r.bottom - r.top; if (w < 60 || h < 60) return; auto at = [&](double x, double y, double q) { go(*k, r.left + w * (x + some(-.03, .03)), r.top + h * (y + some(-.02, .02)), q); };
    if (how) { at(.55, .5 - how * .16, .8); at(.56, .5 + how * .16, .9); } else { at(.24, .2, 1); at(.62, .24, 1.1); at(.26, .4, .8); at(.58, .45, 1.1); at(.3, .64, .8); } k->hit = k->taps = 0; begin(o, *k);
}
void tapAgentCursor(HWND o, int ms) { if (auto i = all_.find(o); i != all_.end() && i->second.cursor) { i->second.taps = GetTickCount64() + ms; i->second.beat = 0; draw(o, i->second); } }
void markAgentEdge(HWND o, int state) {
    RECT c; GetClientRect(o, &c); MapWindowPoints(o, nullptr, (POINT*)&c, 2); auto& k = all_[o]; bool fresh = !k.edge; if (fresh) { k.edge = make(L"Agent edge", WS_EX_TRANSPARENT); SetLayeredWindowAttributes(k.edge, 0, 255, LWA_ALPHA); } int w = c.right - c.left, h = c.bottom - c.top, t = (std::max)(2, (int)(2 * scaleOf(o)));
    sitOn(o, k.edge); if (k.cursor) sitOn(o, k.cursor);
    if (fresh || k.size.cx != w || k.size.cy != h) { HRGN a = CreateRectRgn(0, 0, w, h), b = CreateRectRgn(t, t, w - t, h - t); CombineRgn(a, a, b, RGN_DIFF); DeleteObject(b); SetWindowRgn(k.edge, a, FALSE); k.size = { w, h }; } SetWindowPos(k.edge, nullptr, c.left, c.top, w, h, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW); if (k.state != state) { k.state = state; InvalidateRect(k.edge, nullptr, TRUE); }
}
void hideAgentMarks(HWND o) { for (auto i = all_.begin(); i != all_.end();) if (!o || i->first == o) { for (HWND h : { i->second.cursor, i->second.edge, i->second.wall }) if (h) DestroyWindow(h); i = all_.erase(i); } else ++i; }
void shieldFromUser(HWND o, RECT r) { if (IsRectEmpty(&r)) { if (auto i = all_.find(o); i != all_.end() && i->second.wall) { DestroyWindow(i->second.wall); i->second.wall = nullptr; } return; } auto& k = all_[o]; if (!k.wall) { k.wall = make(L"Agent at work", 0); SetLayeredWindowAttributes(k.wall, 0, 1, LWA_ALPHA); } sitOn(o, k.wall); SetWindowPos(k.wall, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW); }
void settleAgentMarks() { for (auto& [o, k] : all_) for (HWND h : { k.edge, k.cursor, k.wall }) if (h) sitOn(o, h); }
