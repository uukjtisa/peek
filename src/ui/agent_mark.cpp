#include "ui/agent_mark.h"
#include "ui/face.h"
#include "ui/theme.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <dwmapi.h>

namespace {
struct Mark { HWND cursor = nullptr, edge = nullptr, wall = nullptr; std::wstring name; double x = 0, y = 0; POINT from{}, to{}; ULONGLONG at = 0, hit = 0; int state = 0; bool placed = false; SIZE size{}; };
std::map<HWND, Mark> all_;
constexpr int kTravel = 260, kRing = 320, kSpot = 24;   // kSpot: the arrow's tip in the picture, so the ring has room around it
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
HWND make(const wchar_t* title, DWORD more) { static bool once = false; if (!once) { WNDCLASSW k{}; k.lpszClassName = L"PeekAgentMark"; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&k); once = true; } return CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | more, L"PeekAgentMark", title, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr); }
void draw(HWND owner, Mark& k) {
    auto now = GetTickCount64(); double t = std::clamp((now - k.at) / (double)kTravel, 0.0, 1.0); t = 1 - std::pow(1 - t, 3); k.x = k.from.x + (k.to.x - k.from.x) * t; k.y = k.from.y + (k.to.y - k.from.y) * t; float s = scaleOf(owner); float ring = k.hit && now >= k.hit && now - k.hit < kRing ? (now - k.hit) / (float)kRing : -1;
    Picture p = agentCursor(k.name, s, ring); UINT w = 0, h = 0; if (!p || FAILED(p->GetSize(&w, &h))) return; BITMAPINFO b{}; b.bmiHeader = { sizeof(BITMAPINFOHEADER), (LONG)w, -(LONG)h, 1, 32, BI_RGB }; void* bits = nullptr; HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen); HBITMAP bmp = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bmp) { p->CopyPixels(nullptr, w * 4, w * h * 4, (BYTE*)bits); auto old = SelectObject(dc, bmp); POINT at{ (LONG)(k.x - kSpot * s), (LONG)(k.y - kSpot * s) }, zero{}; SIZE size{ (LONG)w, (LONG)h }; BLENDFUNCTION f{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(k.cursor, screen, &at, &size, dc, &zero, 0, &f, ULW_ALPHA); SelectObject(dc, old); DeleteObject(bmp); } DeleteDC(dc); ReleaseDC(nullptr, screen);
    if (t >= 1 && (!k.hit || now - k.hit >= kRing)) KillTimer(k.cursor, 1);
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
void moveAgentCursor(HWND o, POINT to, const std::wstring& name, bool press) {
    auto& k = all_[o]; if (!k.cursor) k.cursor = make(L"Agent cursor", WS_EX_TRANSPARENT); if (!k.cursor) return; if (!k.placed) { RECT r; GetWindowRect(o, &r); k.x = (r.left + r.right) / 2; k.y = (r.top + r.bottom) / 2; k.placed = true; }
    k.name = name; k.from = { (LONG)k.x, (LONG)k.y }; k.to = to; k.at = GetTickCount64(); k.hit = press ? k.at + kTravel * 2 / 3 : 0; draw(o, k); sitOn(o, k.cursor); ShowWindow(k.cursor, SW_SHOWNA); SetTimer(k.cursor, 1, 15, nullptr);
}
void markAgentEdge(HWND o, int state) {
    RECT c; GetClientRect(o, &c); MapWindowPoints(o, nullptr, (POINT*)&c, 2); auto& k = all_[o]; bool fresh = !k.edge; if (fresh) { k.edge = make(L"Agent edge", WS_EX_TRANSPARENT); SetLayeredWindowAttributes(k.edge, 0, 255, LWA_ALPHA); } int w = c.right - c.left, h = c.bottom - c.top, t = (std::max)(2, (int)(2 * scaleOf(o)));
    sitOn(o, k.edge); if (k.cursor) sitOn(o, k.cursor);
    if (fresh || k.size.cx != w || k.size.cy != h) { HRGN a = CreateRectRgn(0, 0, w, h), b = CreateRectRgn(t, t, w - t, h - t); CombineRgn(a, a, b, RGN_DIFF); DeleteObject(b); SetWindowRgn(k.edge, a, FALSE); k.size = { w, h }; } SetWindowPos(k.edge, nullptr, c.left, c.top, w, h, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW); if (k.state != state) { k.state = state; InvalidateRect(k.edge, nullptr, TRUE); }
}
void hideAgentMarks(HWND o) { for (auto i = all_.begin(); i != all_.end();) if (!o || i->first == o) { for (HWND h : { i->second.cursor, i->second.edge, i->second.wall }) if (h) DestroyWindow(h); i = all_.erase(i); } else ++i; }
void shieldFromUser(HWND o, RECT r) { if (IsRectEmpty(&r)) { if (auto i = all_.find(o); i != all_.end() && i->second.wall) { DestroyWindow(i->second.wall); i->second.wall = nullptr; } return; } auto& k = all_[o]; if (!k.wall) { k.wall = make(L"Agent at work", 0); SetLayeredWindowAttributes(k.wall, 0, 1, LWA_ALPHA); } sitOn(o, k.wall); SetWindowPos(k.wall, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW); }
void settleAgentMarks() { for (auto& [o, k] : all_) for (HWND h : { k.edge, k.cursor, k.wall }) if (h) sitOn(o, h); }
