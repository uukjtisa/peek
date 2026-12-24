#include "ui/tab_list.h"
#include "ui/flyout.h"
#include "common/text.h"
#include "ui/theme.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cwctype>

namespace {
constexpr float kWide = 330, kTop = 34, kEdge = 5, kIndent = 14, kRowH = bar::kLine - 1;
struct Row_ { const void* key; bar::Line line; float y; };
struct List {
    HWND h = nullptr, owner = nullptr; const Bar* bar = nullptr; TabList calls; std::vector<Row_> rows; std::vector<bar::Chip> chips; float scroll = 0;
    int hot = -1, part = 0, sel = -1; bool tracking = false;                        // part: 1 the button at the end of a row
    const void* held = nullptr; bool moved = false; float grip = 0, top = 0, downY = 0;   // the row under the hand
} list;
const void* keyOf(const bar::Line& l) { auto& m = list.bar->model(); return l.head ? (const void*)(INT_PTR)m.groups[l.group].id : m.tabs[l.tab].id; }
float viewH() { RECT r; GetClientRect(list.h, &r); return r.bottom / scaleOf(list.h) - kTop - kEdge; }
float fullH() { return list.rows.size() * bar::kLine; }
int rowAt(float y) { y += list.scroll - kTop; int i = (int)std::floor(y / bar::kLine); return y >= 0 && i < (int)list.rows.size() ? i : -1; }
int find(const void* key) { for (int i = 0; i < (int)list.rows.size(); i++) if (list.rows[i].key == key) return i; return -1; }
bool held(const Row_& r) { if (!list.moved) return false; int i = find(list.held); return i >= 0 && (r.key == list.held || (list.rows[i].line.head && r.line.group == list.rows[i].line.group)); }

void read() {   // the rows as the bar has them now; each keeps where it was drawn, and slides from there
    list.chips = list.bar->chips(); std::vector<Row_> next; auto lines = bar::listLines((int)list.bar->model().tabs.size(), list.chips);
    for (int i = 0; i < (int)lines.size(); i++) { Row_ r{ nullptr, lines[i], i * bar::kLine }; r.key = keyOf(lines[i]); if (int was = find(r.key); was >= 0) r.y = list.rows[was].y; next.push_back(r); }
    list.rows = std::move(next); if (list.held && find(list.held) < 0) { list.held = nullptr; list.moved = false; if (GetCapture() == list.h) ReleaseCapture(); }
    list.sel = std::min(list.sel, (int)list.rows.size() - 1); SetTimer(list.h, 1, 10, nullptr); InvalidateRect(list.h, nullptr, FALSE);
}
void place() {
    float s = scaleOf(list.owner); POINT c = list.calls.corner(); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(c, MONITOR_DEFAULTTONEAREST), &mi); RECT o; GetWindowRect(list.owner, &o);
    int w = (int)(kWide * s), h = (int)(std::min(fullH(), 560.f) * s + (kTop + kEdge) * s), x = std::max((int)c.x - w, (int)std::max(o.left + (LONG)(10 * s), mi.rcWork.left)); h = std::min(h, (int)(mi.rcWork.bottom - c.y - 6 * s)); x = std::min(x, (int)mi.rcWork.right - w);
    SetWindowPos(list.h, nullptr, x, c.y, w, std::max(h, (int)(100 * s)), SWP_NOZORDER | SWP_NOACTIVATE); list.scroll = std::clamp(list.scroll, 0.f, std::max(0.f, fullH() - viewH()));
}
// Follows the hand: the bar is put in the new order at once, and this list is read back from it.
void carry() {
    int i = find(list.held); if (i < 0) return; auto line = list.rows[i].line; int n = (int)list.bar->model().tabs.size(); auto& m = list.bar->model(); auto d = bar::dropLine(n, list.chips, line, list.top);
    if (line.head) { if (d.at != list.chips[line.group].first) list.calls.moveGroup(m.groups[line.group].id, d.at); }
    else if (d.at != line.tab || d.group != line.group) list.calls.moveTab(line.tab, d.at, d.group < 0 ? 0 : m.groups[d.group].id);
}
void step(int way) {   // Alt and an arrow
    if (list.sel < 0) return; auto r = list.rows[list.sel]; auto& m = list.bar->model(); int n = (int)m.tabs.size();
    if (r.line.head) { int at = bar::stepGroup(n, list.chips, r.line.group, way); if (at != list.chips[r.line.group].first) list.calls.moveGroup(m.groups[r.line.group].id, at); }
    else { auto d = bar::dropLine(n, list.chips, r.line, (list.sel + way) * bar::kLine); if (d.at != r.line.tab || d.group != r.line.group) list.calls.moveTab(r.line.tab, d.at, d.group < 0 ? 0 : m.groups[d.group].id); }
    list.sel = find(r.key);
}
void act(int i, bool button) {
    auto l = list.rows[i].line; auto calls = list.calls; auto& m = list.bar->model();
    if (l.head) calls.fold(m.groups[l.group].id); else if (button) calls.close(l.tab); else { int k = l.tab; closeTabList(); calls.pick(k); }
}
void paint(HWND h) {
    Canvas c(h); auto& t = theme(); auto& m = list.bar->model(); c.clear(t.pop); int off = list.bar->hidden(); const float w = c.width();
    std::wstring n = std::to_wstring(m.tabs.size()) + (m.tabs.size() == 1 ? L" tab" : L" tabs"); float x = 14 + Canvas::measure(n, { 12 }); c.text(n, 14, 4, 120, 26, t.dim, { 12 });
    if (off) { c.box(x + 10, 11, 12, 12, t.accent, 3, .4f); c.text(std::to_wstring(off) + (off == 1 ? L" doesn't" : L" don't") + L" fit in the bar", x + 28, 4, 160, 26, t.dim, { 12 }); } c.text(L"Drag to reorder", w - 124, 4, 110, 26, t.dim, { 12, false, Align::Right });
    c.clip(0, kTop, w, c.height() - kTop - kEdge);
    for (int turn = 0; turn < 2; turn++) for (int i = 0; i < (int)list.rows.size(); i++) {   // held rows last, on top
        auto& r = list.rows[i]; bool up = held(r); if (up != (turn == 1)) continue; float y = kTop + r.y - list.scroll, in = r.line.group >= 0 && !r.line.head ? kIndent : 0, a = kEdge + in, b = w - kEdge - a; if (y > c.height() || y < -bar::kLine) continue;
        bool hot = i == list.hot && !list.moved, sel = i == list.sel; if (up) c.box(a, y, b, kRowH, t.pop, 5);
        if (r.line.head) {
            auto& g = m.groups[r.line.group]; if (hot || up || sel) { c.box(a, y, b, kRowH, t.hover, 5); c.ring(a, y, b, kRowH, up || sel ? t.accent : t.strong, 5, 1); }
            c.box(a + 11, y + 10, 12, 12, groupColor(g.color), 6); std::wstring name = g.name.empty() ? L"Tab group" : g.name; c.text(name, a + 34, y, b - 110, kRowH, t.text, { 13, true });
            if (g.folded) c.text(std::to_wstring(g.count) + (g.count == 1 ? L" tab" : L" tabs"), w - 110, y, 70, kRowH, t.dim, { 12, false, Align::Right });
        } else {
            auto& k = m.tabs[r.line.tab]; bool fits = list.bar->fits(r.line.tab), now = r.line.tab == m.active; if (r.line.group >= 0) c.box(kEdge + 6, y - 1, 2, kRowH + 1, groupColor(m.groups[r.line.group].color));
            if (!fits) c.box(a, y, b, kRowH, t.accent, 5, hot || up ? .24f : .14f); if (hot || up || sel) { if (fits) c.box(a, y, b, kRowH, t.hover, 5); c.ring(a, y, b, kRowH, up || sel ? t.accent : t.strong, 5, 1); }
            const int look = k.secret ? privateLook() : 2; const bool night = k.secret && look == 0; if (night) c.box(a, y, b, kRowH, hot || up || sel ? t.privHover : t.priv, 5); if (k.secret && look < 2) c.dash(a, y, b, kRowH, look ? t.strong : t.privLine, 5, look ? 1.5f : 1); const float ma = k.secret ? 23.f : 0; if (k.secret) c.mask(a + 8.5f, y + 7.5f, 17, night ? t.privText : t.text); a += ma;
            std::wstring s = k.title.empty() ? k.address : k.title; float o = k.asleep ? .6f : 1; if (k.secret && (k.url.empty() || startsWith(k.url, L"peek://private"))) a -= ma; else if (k.icon) c.picture(k.icon, a + 9, y + 8, 16, o); else { c.box(a + 9, y + 8, 16, 16, letterColor(k.address), 3, o); c.text(std::wstring(1, s.empty() ? L'?' : (wchar_t)towupper(s[0])), a + 9, y + 8, 16, 16, t.white, { 10, true, Align::Center }); }
            c.text(s, a + 34, y, b - ma - (hot ? 90 : 46), kRowH, night ? t.privText : t.text, { 13, now }, o);
        }
        if (hot && !list.held) c.icon(0xE76F, w - 62, y, 20, kRowH, t.dim, 12);
        bool head = r.line.head; if (head || hot) { if (hot && list.part) c.box(w - 36, y + 5, 22, 22, t.line, 4); c.icon(head ? (m.groups[r.line.group].folded ? 0xE76C : 0xE70D) : 0xE8BB, w - 36, y, 22, kRowH, t.text, 9); }
    }
    c.unclip();
}
void tick() {   // rows slide home; the held ones stay with the hand
    BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0); bool still = true; int first = -1;
    if (list.moved) { POINT p; GetCursorPos(&p); ScreenToClient(list.h, &p); float y = p.y / scaleOf(list.h), most = std::max(0.f, fullH() - viewH()); float go = y < kTop + 22 ? -5.f : y > kTop + viewH() - 22 ? 5.f : 0; if (go && GetCapture() == list.h) { float was = list.scroll; list.scroll = std::clamp(list.scroll + go, 0.f, most); list.top += list.scroll - was; if (list.scroll != was) carry(); } still = false; }
    for (int i = 0; i < (int)list.rows.size(); i++) { auto& r = list.rows[i]; if (held(r)) { if (first < 0) first = i; r.y = list.top + (i - first) * bar::kLine; continue; } float d = i * bar::kLine - r.y; if (!moves || (d < .6f && d > -.6f)) r.y = i * bar::kLine; else { r.y += d * .33f; still = false; } }
    if (still) KillTimer(list.h, 1); InvalidateRect(list.h, nullptr, FALSE);
}
// It isn't closed by losing the keyboard, so the window can be resized under it. A press anywhere else does it.
void watch() {
    HWND front = GetForegroundWindow(); if (front && front != list.h && front != list.owner && GetWindow(front, GW_OWNER) != list.owner) { closeTabList(); return; }
    if (IsIconic(list.owner)) { closeTabList(); return; } if (GetAsyncKeyState(VK_LBUTTON) >= 0 && GetAsyncKeyState(VK_RBUTTON) >= 0) return; if (GetCapture() == list.h) return;
    POINT p; GetCursorPos(&p); RECT r, o, c; GetWindowRect(list.h, &r); if (PtInRect(&r, p)) return; GetWindowRect(list.owner, &o); GetClientRect(list.owner, &c); MapWindowPoints(list.owner, nullptr, (POINT*)&c, 2);
    GUITHREADINFO g{ sizeof g }; if (GetGUIThreadInfo(GetCurrentThreadId(), &g) && (g.flags & GUI_INMOVESIZE)) return; if (!PtInRect(&c, p) && PtInRect(&o, p)) return;   // the window's edge
    RECT b; GetWindowRect(list.bar->hwnd(), &b); if (PtInRect(&b, p)) { ScreenToClient(list.bar->hwnd(), &p); if (list.bar->hit(p) == Part::AllTabs) return; } closeTabList();
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != list.h) return DefWindowProcW(h, m, w, l); float s = scaleOf(h), x = GET_X_LPARAM(l) / s, y = GET_Y_LPARAM(l) / s;
    switch (m) {
    case WM_MOUSEMOVE: {
        if (list.held && GetCapture() == h) { if (!list.moved && std::abs(y - list.downY) < 5) return 0; if (!list.moved) { list.moved = true; list.sel = -1; SetTimer(h, 1, 10, nullptr); } list.top = y - kTop + list.scroll - list.grip; carry(); tick(); return 0; }
        int i = rowAt(y); RECT r; GetClientRect(h, &r); int part = i >= 0 && x > r.right / s - 40; if (i != list.hot || part != list.part) { list.hot = i; list.part = part; InvalidateRect(h, nullptr, FALSE); }
        if (!list.tracking) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); list.tracking = true; } return 0; }
    case WM_MOUSELEAVE: list.tracking = false; list.hot = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: { int i = rowAt(y); RECT r; GetClientRect(h, &r); if (i < 0) return 0; list.hot = i; list.part = x > r.right / s - 40; if (list.part) return 0; list.held = list.rows[i].key; list.moved = false; list.downY = y; list.grip = y - kTop + list.scroll - i * bar::kLine; SetCapture(h); return 0; }
    case WM_LBUTTONUP: { bool had = list.held != nullptr, moved = list.moved; list.held = nullptr; list.moved = false; if (GetCapture() == h) ReleaseCapture(); SetTimer(h, 1, 10, nullptr); if (moved) return 0; int i = rowAt(y); RECT r; GetClientRect(h, &r); bool button = x > r.right / s - 40; if (i >= 0 && (had || button)) act(i, button); return 0; }
    case WM_MBUTTONUP: { int i = rowAt(y); if (i >= 0 && !list.rows[i].line.head) list.calls.close(list.rows[i].line.tab); return 0; }
    case WM_CAPTURECHANGED: if (list.held) { list.held = nullptr; list.moved = false; SetTimer(h, 1, 10, nullptr); } return 0;
    case WM_MOUSEWHEEL: list.scroll = std::clamp(list.scroll - GET_WHEEL_DELTA_WPARAM(w) * .5f, 0.f, std::max(0.f, fullH() - viewH())); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_SYSKEYDOWN: if (w == VK_UP || w == VK_DOWN) { step(w == VK_UP ? -1 : 1); InvalidateRect(h, nullptr, FALSE); return 0; } break;
    case WM_KEYDOWN: { int n = (int)list.rows.size(); if (w == VK_ESCAPE) { HWND o = list.owner; closeTabList(); SetFocus(o); return 0; } if ((w == VK_RETURN || w == VK_SPACE) && list.sel >= 0) { act(list.sel, false); return 0; }
        int way = w == VK_DOWN ? 1 : w == VK_UP ? -1 : 0; if (way && n) { list.sel = list.sel < 0 ? (way > 0 ? 0 : n - 1) : (list.sel + way + n) % n; float at = list.sel * bar::kLine; list.scroll = std::clamp(list.scroll, std::max(0.f, at + bar::kLine - viewH()), std::max(0.f, at)); InvalidateRect(h, nullptr, FALSE); } return 0; }
    case WM_TIMER: if (w == 1) tick(); else watch(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: paint(h); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
}
bool tabListOpen(HWND owner) { return list.h && list.owner == owner; }
void closeTabList() { if (!list.h) return; HWND h = list.h; auto done = list.calls.closed; list = {}; DestroyWindow(h); if (done) done(); }
void updateTabList(HWND owner) { if (!tabListOpen(owner)) return; read(); place(); }
void openTabList(HWND owner, const Bar& bar, TabList calls) {
    closeTabList(); closeMenu(); static ATOM once = 0; if (!once) { WNDCLASSW w{}; w.lpszClassName = L"PeekTabs"; w.lpfnWndProc = proc; w.hInstance = GetModuleHandleW(nullptr); w.hCursor = LoadCursor(nullptr, IDC_ARROW); w.style = CS_DROPSHADOW; once = RegisterClassW(&w); }
    list.owner = owner; list.bar = &bar; list.calls = std::move(calls); list.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekTabs", L"All tabs", WS_POPUP, 0, 0, 10, 10, owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!list.h) return;
    int round = 2; DwmSetWindowAttribute(list.h, 33 /*corner preference*/, &round, sizeof round); darkFrame(list.h); read(); for (int i = 0; i < (int)list.rows.size(); i++) list.rows[i].y = i * bar::kLine; place();
    for (int i = 0; i < (int)list.rows.size(); i++) if (list.rows[i].line.tab == bar.model().active) { float at = i * bar::kLine; list.scroll = std::clamp(list.scroll, std::max(0.f, at + bar::kLine - viewH()), std::max(0.f, at)); }
    ShowWindow(list.h, SW_SHOW); SetFocus(list.h); SetTimer(list.h, 2, 50, nullptr);
}
