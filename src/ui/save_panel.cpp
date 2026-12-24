#include "ui/save_panel.h"
#include "ui/flyout.h"
#include "ui/theme.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kWide = 372, kPad = 14, kHead = 48, kRow = 56, kAct = 30; constexpr UINT_PTR kWatch = 1;
constexpr int kAll = 1000000;                                         // what is under the mouse: row * 10, plus 1 to 3 for a button of it
struct Panel { HWND h = nullptr, owner = nullptr; std::vector<SaveRow> rows; std::function<void(SaveAct, const std::wstring&)> act; int hot = -1; bool byItself = false, busy = true, down = false; ULONGLONG quietAt = 0; POINT corner{}; float turn = 0; } p; ULONGLONG closedAt = 0;
const wchar_t* word(SaveAct a) { switch (a) { case SaveAct::Folder: return L"Show in folder"; case SaveAct::Pause: return L"Pause"; case SaveAct::Resume: return L"Go on"; case SaveAct::Cancel: return L"Cancel"; case SaveAct::Again: return L"Try again"; case SaveAct::Review: return L"Review it"; default: return L"Open"; } }
wchar_t glyph(SaveAct a) { switch (a) { case SaveAct::Folder: return 0xE838; case SaveAct::Pause: return 0xE769; case SaveAct::Resume: return 0xE768; case SaveAct::Cancel: return 0xE711; case SaveAct::Again: return 0xE72C; default: return 0xE7BA; } }
const wchar_t* const kWord = L"All downloads";
float allWide() { return Canvas::measure(kWord, { 13, true }) + 42; }
float tall() { return kHead + (p.rows.empty() ? 54 : p.rows.size() * kRow) + 6; }
float actX(int n, int i) { return kWide - 8 - (n - i) * kAct; }
int hit(float x, float y) {
    if (y < kHead) return y >= 9 && y < 39 && x >= kWide - 10 - allWide() && x < kWide - 10 ? kAll : -1; int r = (int)((y - kHead) / kRow); if (r < 0 || r >= (int)p.rows.size() || x < 6 || x > kWide - 6) return -1;
    int n = (int)p.rows[r].acts.size(); for (int i = 0; i < n; i++) if (x >= actX(n, i) && x < actX(n, i) + kAct) return r * 10 + 1 + i; return r * 10;
}
void shut() { if (!p.h) return; HWND h = p.h; p.h = nullptr; closedAt = GetTickCount64(); KillTimer(h, kWatch); DestroyWindow(h); }
void place() { if (!p.h) return; float s = scaleOf(p.owner); int w = (int)(kWide * s), h = (int)(tall() * s); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(p.corner, MONITOR_DEFAULTTONEAREST), &mi); int x = std::clamp((int)p.corner.x - w, (int)mi.rcWork.left, (std::max)((int)mi.rcWork.left, (int)mi.rcWork.right - w)); SetWindowPos(p.h, nullptr, x, p.corner.y, w, h, SWP_NOZORDER | SWP_NOACTIVATE); }
void choose(int k) {
    if (k < 0) return; auto f = p.act; if (k == kAll) { HWND o = p.owner; shut(); closedAt = 0; SetForegroundWindow(o); if (f) f(SaveAct::All, L""); return; }
    auto& r = p.rows[k / 10]; int i = k % 10; if (!i && r.faint) return; auto a = i ? r.acts[i - 1] : SaveAct::Open; auto key = r.key; if (a == SaveAct::Open || a == SaveAct::Folder || a == SaveAct::Review) shut(); if (f) f(a, key);
}
void paint(HWND h) {
    Canvas c(h); auto& t = theme(); c.clear(t.pop); c.text(L"Downloads", kPad, 0, 160, kHead, t.text, { 14, true });
    { float w = allWide(), x = kWide - 10 - w; bool on = p.hot == kAll; c.box(x, 9, w, 30, on ? t.hover : t.pop, 6); c.ring(x, 9, w, 30, on ? t.strong : t.edge, 6, 1); c.icon(0xE8FD, x + 9, 9, 18, 30, t.text, 13); c.text(kWord, x + 32, 9, w - 36, 30, t.text, { 13, true }); }
    c.line(0, kHead - .5f, kWide, kHead - .5f, t.line); if (p.rows.empty()) c.text(L"Nothing downloaded yet.", kPad, kHead, kWide - 2 * kPad, 54, t.dim);
    for (int i = 0; i < (int)p.rows.size(); i++) {
        auto& r = p.rows[i]; float y = kHead + i * kRow; bool over = p.hot >= 0 && p.hot != kAll && p.hot / 10 == i; int which = over ? p.hot % 10 : 0; if (over && !which && !r.faint) c.box(6, y + 3, kWide - 12, kRow - 6, t.hover, 6);
        if (r.icon) c.picture(r.icon, kPad, y + (kRow - 22) / 2, 22, r.faint ? .5f : 1); else c.icon(0xE7C3, kPad, y, 22, kRow, t.dim, 17);
        int n = (int)r.acts.size(); float w = actX(n, 0) - kPad - 40; c.text(r.name, kPad + 34, y + 9, w, 19, r.faint ? t.dim : t.text); auto line = which ? std::wstring(word(r.acts[which - 1])) : r.line; c.text(line, kPad + 34, y + 27, w, 17, which ? t.text : t.dim, { 12 });
        if (r.share != -1) { float full = w, at = kPad + 34; c.box(at, y + 47, full, 3, t.line, 1.5f); if (r.share >= 0) c.box(at, y + 47, (std::max)(3.f, full * (std::min)(1.f, r.share)), 3, t.accent, 1.5f); else { float k = std::fmod(p.turn, 1.3f) - .3f; float x0 = (std::max)(0.f, k) * full, x1 = (std::min)(1.f, k + .3f) * full; if (x1 > x0) c.box(at + x0, y + 47, x1 - x0, 3, t.accent, 1.5f); } }
        for (int k = 0; k < n; k++) { float x = actX(n, k); if (which == k + 1) { c.box(x, y + 13, kAct, kAct, t.hover, 6); c.ring(x, y + 13, kAct, kAct, t.strong, 6, 1); } c.icon(glyph(r.acts[k]), x, y + 13, kAct, kAct, r.acts[k] == SaveAct::Review ? t.danger : which == k + 1 ? t.text : t.dim, 14); }
    }
}
bool pointedAt() { POINT m; RECT r; return GetCursorPos(&m) && GetWindowRect(p.h, &r) && PtInRect(&r, m) && WindowFromPoint(m) == p.h; }
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != p.h) return DefWindowProcW(h, m, w, l); float s = scaleOf(h);
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) PostMessageW(h, WM_APP, 0, 0); else p.byItself = false; return 0;
    case WM_APP: shut(); return 0;
    case WM_MOUSEACTIVATE: return p.byItself ? MA_NOACTIVATE : MA_ACTIVATE;                    // a press on it leaves the page its keyboard
    case WM_TIMER: {
        if (std::any_of(p.rows.begin(), p.rows.end(), [](auto& r) { return r.share == -2; })) { p.turn += .035f; InvalidateRect(h, nullptr, FALSE); } if (!p.byItself) return 0; bool on = pointedAt(), down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        if (down && !p.down && !on) { POINT m2; HWND under = GetCursorPos(&m2) ? GetAncestor(WindowFromPoint(m2), GA_ROOT) : nullptr; if (under == p.owner) { shut(); return 0; } } p.down = down;   // a press in Peek, beside the list
        HWND front = GetForegroundWindow(); DWORD pid = 0; if (front) GetWindowThreadProcessId(front, &pid); if (IsIconic(p.owner) || !IsWindowVisible(p.owner)) { shut(); return 0; }
        if (p.busy || on) p.quietAt = GetTickCount64(); else if (GetTickCount64() - p.quietAt > 6000) shut(); return 0; }
    case WM_MOUSEMOVE: { int k = hit(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); if (k != p.hot) { p.hot = k; InvalidateRect(h, nullptr, FALSE); } TRACKMOUSEEVENT e{ sizeof e, TME_LEAVE, h, 0 }; TrackMouseEvent(&e); return 0; }
    case WM_MOUSELEAVE: p.hot = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: choose(hit(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s)); return 0;
    case WM_KEYDOWN: { if (w == VK_ESCAPE) { HWND o = p.owner; shut(); SetForegroundWindow(o); return 0; } if ((w == VK_RETURN || w == VK_SPACE) && p.hot >= 0) { choose(p.hot); return 0; }
        if (w == VK_DOWN || w == VK_UP || w == VK_TAB) { std::vector<int> a{ kAll }; for (int i = 0; i < (int)p.rows.size(); i++) for (int k = 0; k <= (int)p.rows[i].acts.size(); k++) a.push_back(i * 10 + k); int i = (int)(std::find(a.begin(), a.end(), p.hot) - a.begin()); if (i == (int)a.size()) i = -1; bool back = w == VK_UP || (w == VK_TAB && GetKeyState(VK_SHIFT) < 0); i = std::clamp(i + (back ? -1 : 1), 0, (int)a.size() - 1); p.hot = a[i]; InvalidateRect(h, nullptr, FALSE); } return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: paint(h); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
}
void showSavePanel(HWND owner, POINT corner, bool byItself, std::vector<SaveRow> rows, std::function<void(SaveAct, const std::wstring&)> act) {
    static bool made = false; if (!made) { WNDCLASSW k{}; k.lpszClassName = L"PeekDownloads"; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); k.hCursor = LoadCursor(nullptr, IDC_ARROW); k.style = CS_DROPSHADOW; RegisterClassW(&k); made = true; }
    if (p.h && p.owner == owner && byItself) { p.rows = std::move(rows); p.act = std::move(act); p.corner = corner; p.quietAt = GetTickCount64(); p.busy = true; place(); InvalidateRect(p.h, nullptr, FALSE); return; }
    if (!byItself) closeMenu(); shut(); p = {}; p.owner = owner; p.corner = corner; p.byItself = byItself; p.rows = std::move(rows); p.act = std::move(act); p.quietAt = GetTickCount64(); p.down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    p.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekDownloads", L"Downloads", WS_POPUP, corner.x, corner.y, 10, 10, owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!p.h) return; int round = 2; DwmSetWindowAttribute(p.h, 33 /*corner preference*/, &round, sizeof round); darkFrame(p.h); place(); SetTimer(p.h, kWatch, 50, nullptr);
    if (byItself) ShowWindow(p.h, SW_SHOWNOACTIVATE); else { ShowWindow(p.h, SW_SHOW); SetForegroundWindow(p.h); SetFocus(p.h); }
}
void updateSavePanel(POINT corner, std::vector<SaveRow> rows, bool busy) { if (!p.h) return; bool moved = rows.size() != p.rows.size() || corner.x != p.corner.x || corner.y != p.corner.y; p.rows = std::move(rows); p.corner = corner; p.busy = busy; if (p.hot != kAll && p.hot / 10 >= (int)p.rows.size()) p.hot = -1; if (p.hot >= 0 && p.hot != kAll && p.hot % 10 > (int)p.rows[p.hot / 10].acts.size()) p.hot = -1; if (moved) place(); InvalidateRect(p.h, nullptr, FALSE); }
HWND savePanelOwner() { return p.h ? p.owner : nullptr; }
void closeSavePanel() { shut(); }
bool savePanelClosedJustNow() { return GetTickCount64() - closedAt < 300; }
