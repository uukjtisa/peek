#include "ui/flyout.h"
#include "ui/theme.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>

namespace {
constexpr float kRow = 32, kPad = 4;
void cornered(HWND h) { int round = 2; DwmSetWindowAttribute(h, 33 /*corner preference*/, &round, sizeof round); darkFrame(h); }
void registerOnce(const wchar_t* name, WNDPROC p, UINT style = 0) {
    WNDCLASSW w{}; w.lpszClassName = name; w.lpfnWndProc = p; w.hInstance = GetModuleHandleW(nullptr); w.hCursor = LoadCursor(nullptr, IDC_ARROW); w.style = style; RegisterClassW(&w);
}
struct Menu {
    HWND h = nullptr, owner = nullptr; int tag = 0, hot = -1; int side = 0; std::vector<Row> rows; std::function<void(int)> pick; std::function<void(int, POINT)> right; std::function<void()> gone; float scroll = 0, total = 0;   // side: 0 the row, 1 its button at the end, 2 the one before that
} menu;
int closedTag = 0; ULONGLONG closedAt = 0;
float rowH(const Row& r) { return r.id == 0 ? 9 : kRow; }
int rowAt(float y) {
    y += menu.scroll - kPad;
    for (int i = 0; i < (int)menu.rows.size(); i++) { float k = rowH(menu.rows[i]); if (y >= 0 && y < k) return menu.rows[i].id > 0 && !menu.rows[i].off ? i : -1; y -= k; }
    return -1;
}
int sideAt(int i, float x, float w) { return i < 0 ? 0 : menu.rows[i].side && x > w - 40 ? 1 : menu.rows[i].side2 && x > w - 72 ? 2 : 0; }
void choose(int i, int side = 0) {
    if (i < 0) return;
    auto f = menu.pick; menu.gone = nullptr; int id = menu.rows[i].id + side * kSide; HWND o = menu.owner;
    closeMenu(); closedTag = 0; SetFocus(o); if (f) f(id);
}
LRESULT CALLBACK menuProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != menu.h && m != WM_NCCREATE && m != WM_CREATE) return DefWindowProcW(h, m, w, l);
    float s = scaleOf(h);
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) closeMenu(); return 0;
    case WM_MOUSEMOVE: { int i = rowAt(GET_Y_LPARAM(l) / s); RECT r; GetClientRect(h, &r); int side = sideAt(i, GET_X_LPARAM(l) / s, r.right / s); if (i != menu.hot || side != menu.side) { menu.hot = i; menu.side = side; InvalidateRect(h, nullptr, FALSE); } return 0; }
    case WM_LBUTTONUP: { RECT r; GetClientRect(h, &r); int i = rowAt(GET_Y_LPARAM(l) / s); choose(i, sideAt(i, GET_X_LPARAM(l) / s, r.right / s)); return 0; }
    case WM_RBUTTONUP: { int i = rowAt(GET_Y_LPARAM(l) / s); auto f = menu.right; if (!f || i < 0 || menu.rows[i].id < 1) return 0; int id = menu.rows[i].id; POINT p; GetCursorPos(&p); menu.gone = nullptr; closeMenu(); f(id, p); return 0; }
    case WM_MOUSEWHEEL: {
        RECT r; GetClientRect(h, &r); float most = (std::max)(0.f, menu.total - r.bottom / s);
        menu.scroll = std::clamp(menu.scroll - GET_WHEEL_DELTA_WPARAM(w) * .5f, 0.f, most); InvalidateRect(h, nullptr, FALSE); return 0; }
    case WM_KEYDOWN: {
        if (w == VK_ESCAPE) { HWND o = menu.owner; closeMenu(); SetFocus(o); return 0; }
        if (w == VK_RETURN || w == VK_SPACE) { choose(menu.hot, menu.side); return 0; }
        if ((w == VK_RIGHT || w == VK_LEFT) && menu.hot >= 0 && menu.rows[menu.hot].side) { auto& r = menu.rows[menu.hot]; menu.side = w == VK_RIGHT ? (menu.side == 0 && r.side2 ? 2 : 1) : (menu.side == 1 && r.side2 ? 2 : 0); InvalidateRect(h, nullptr, FALSE); return 0; }
        int step = w == VK_DOWN || (w == VK_TAB && GetKeyState(VK_SHIFT) >= 0) ? 1 : w == VK_UP || w == VK_TAB ? -1 : 0, n = (int)menu.rows.size();
        if (step) for (int k = 0, i = menu.hot; k < n; k++) {
            i = i < 0 && step < 0 ? n - 1 : (i + step + n) % n;
            if (menu.rows[i].id > 0 && !menu.rows[i].off) {
                menu.hot = i; menu.side = 0; float y = 0; for (int q = 0; q < i; q++) y += rowH(menu.rows[q]);
                RECT r; GetClientRect(h, &r); float view = r.bottom / s - 2 * kPad;
                menu.scroll = std::clamp(menu.scroll, (std::max)(0.f, y + kRow - view), (std::max)(0.f, y)); break;
            }
        }
        InvalidateRect(h, nullptr, FALSE); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        Canvas c(h); auto& t = theme(); c.clear(t.pop); float y = kPad - menu.scroll;
        for (int i = 0; i < (int)menu.rows.size(); i++) {
            auto& r = menu.rows[i]; float k = rowH(r), o = r.off ? .38f : r.dim ? .55f : 1;
            if (r.id == 0) c.line(kPad, y + 4.5f, c.width() - kPad, y + 4.5f, t.line);
            else if (r.id < 0) c.text(r.text, 14, y, c.width() - 28, k, t.dim);
            else {
                if (i == menu.hot || r.current) c.box(kPad, y, c.width() - 2 * kPad, k, t.hover, 4);
                float x = 14;
                if (r.picture) { c.picture(r.picture, x, y + 8, 16, o); x += 26; }
                else if (r.group >= 0) { c.box(x + 1, y + 9, 14, 14, groupColor(r.group), 7, o); x += 26; }
                else if (r.letter) { c.box(x, y + 8, 16, 16, letterColor(r.colorKey), 3, o); c.text(std::wstring(1, r.letter), x, y + 8, 16, 16, t.white, { 10, true, Align::Center }); x += 26; }
                else if (r.icon) { c.icon(r.icon, x, y, 16, k, r.off ? t.line : r.on ? t.accent : t.text); x += 26; }
                float cut = r.side ? r.side2 ? 62.f : 30.f : 0.f; if (r.on && !r.off) { c.icon(0xE73E, c.width() - 34 - cut, y, 20, k, t.accent); cut += 26; }   /* what is chosen has a tick, with an icon or without */ if (r.side) { if (i == menu.hot && menu.side == 1) c.box(c.width() - 38, y + 3, 30, k - 6, t.line, 4); if (r.side2) { if (i == menu.hot && menu.side == 2) c.box(c.width() - 70, y + 3, 30, k - 6, t.line, 4); c.icon(r.side2, c.width() - 70, y, 30, k, i == menu.hot && menu.side == 2 ? t.text : t.dim); } c.icon(r.side, c.width() - 38, y, 30, k, r.sideOn ? t.accent : t.dim); }
                const auto& tail = i == menu.hot && menu.side == 1 && !r.says.empty() ? r.says : i == menu.hot && menu.side == 2 && !r.says2.empty() ? r.says2 : r.right;
                float rw = tail.empty() ? 0 : (std::min)(Canvas::measure(tail), c.width() * .4f) + 1;
                c.text(r.text, x, y, c.width() - x - 14 - cut - (rw ? rw + 12 : 0), k, t.text, {}, o);
                if (rw) c.text(tail, c.width() - 14 - cut - rw, y, rw, k, t.dim, { 13, false, Align::Right }, o);
            }
            y += k;
        }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}

struct Ask { HWND h = nullptr, veil = nullptr, owner = nullptr; std::wstring title, body, verb; std::function<void()> yes; int focus = 0, hot = -1; } q;
void endAsk(bool yes) {
    if (!q.h) return;
    auto f = std::move(q.yes); HWND h = q.h, v = q.veil, o = q.owner; q = {};
    EnableWindow(o, TRUE); DestroyWindow(h); DestroyWindow(v); SetForegroundWindow(o); SetFocus(o);
    if (yes && f) f();
}
D2D1_RECT_F askButton(int i, float w, float h) {   // 0 cancel, 1 go
    float a = Canvas::measure(q.verb) + 30, b = Canvas::measure(L"Cancel") + 30;
    float x1 = w - 20 - a; return i ? D2D1::RectF(x1, h - 52, x1 + a, h - 20) : D2D1::RectF(x1 - 8 - b, h - 52, x1 - 8, h - 20);
}
LRESULT CALLBACK askProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != q.h) return DefWindowProcW(h, m, w, l);
    float s = scaleOf(h); RECT r; GetClientRect(h, &r);
    auto at = [&] { float x = GET_X_LPARAM(l) / s, y = GET_Y_LPARAM(l) / s; for (int i = 0; i < 2; i++) { auto b = askButton(i, r.right / s, r.bottom / s); if (x >= b.left && x < b.right && y >= b.top && y < b.bottom) return i; } return -1; };
    switch (m) {
    case WM_MOUSEMOVE: if (at() != q.hot) { q.hot = at(); InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_LBUTTONUP: { int i = at(); if (i >= 0) endAsk(i == 1); return 0; }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) endAsk(false); else if (w == VK_RETURN || w == VK_SPACE) endAsk(q.focus == 1);
        else if (w == VK_TAB || w == VK_LEFT || w == VK_RIGHT) { q.focus ^= 1; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_CLOSE: endAsk(false); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        Canvas c(h); auto& t = theme(); c.clear(t.pop);
        c.text(q.title, 20, 18, c.width() - 40, 26, t.text, { 18, true });
        c.text(q.body, 20, 52, c.width() - 40, 400, t.dim, { 13, false, Align::Left, true });
        for (int i = 0; i < 2; i++) {
            auto b = askButton(i, c.width(), c.height()); float bw = b.right - b.left, bh = b.bottom - b.top;
            if (i) c.box(b.left, b.top, bw, bh, t.accent, 4, q.hot == 1 ? .88f : 1); else { if (q.hot == 0) c.box(b.left, b.top, bw, bh, t.hover, 4); c.ring(b.left, b.top, bw, bh, t.line, 4, 1); }
            if (q.focus == i) c.ring(b.left - 3, b.top - 3, bw + 6, bh + 6, t.accent, 6, 2);
            c.text(i ? q.verb : L"Cancel", b.left, b.top, bw, bh, i ? t.onAccent : t.text, { 13, false, Align::Center });
        }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}

struct Card { HWND h = nullptr, owner = nullptr; std::wstring title, body; std::vector<std::wstring> buttons; std::function<void(int)> pick; int hot = -2; float height = 0; bool good = false; std::function<void()> gone; } note_;
D2D1_RECT_F cardButton(int i, float h) {   // -1 is the close button
    if (i < 0) return D2D1::RectF(328, 10, 352, 34);
    float x = 16; for (int k = 0; k < i; k++) x += Canvas::measure(note_.buttons[k]) + 24 + 8;
    return D2D1::RectF(x, h - 46, x + Canvas::measure(note_.buttons[i]) + 24, h - 16);
}
void endCard(bool answered = false) { if (!note_.h) return; HWND h = note_.h; auto gone = std::move(note_.gone); note_ = {}; DestroyWindow(h); if (!answered && gone) gone(); }
LRESULT CALLBACK cardProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != note_.h) return DefWindowProcW(h, m, w, l);
    float s = scaleOf(h); auto at = [&] { float x = GET_X_LPARAM(l) / s, y = GET_Y_LPARAM(l) / s; for (int i = -1; i < (int)note_.buttons.size(); i++) { auto b = cardButton(i, note_.height); if (x >= b.left && x < b.right && y >= b.top && y < b.bottom) return i; } return -2; };
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_MOUSEMOVE: { int i = at(); if (i != note_.hot) { note_.hot = i; InvalidateRect(h, nullptr, FALSE); } TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: note_.hot = -2; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { int i = at(); if (i == -2) return 0; auto f = note_.pick; if (i == -1 || i == 0) endCard(i == 0); if (i >= 0 && f) f(i); return 0; }   // copying or opening the folder leaves the card up
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        Canvas c(h); auto& t = theme(); c.clear(t.pop); c.box(0, 0, 4, c.height(), note_.good ? t.accent : t.danger);
        c.text(note_.title, 16, 12, 304, 22, t.text, { 14, true }); c.text(note_.body, 16, 38, 328, 300, t.dim, { 13, false, Align::Left, true });
        auto x = cardButton(-1, note_.height); if (note_.hot == -1) c.box(x.left, x.top, 24, 24, t.hover, 4); c.icon(0xE8BB, x.left, x.top, 24, 24, t.text, 9);
        for (int i = 0; i < (int)note_.buttons.size(); i++) { auto b = cardButton(i, note_.height); float bw = b.right - b.left, bh = b.bottom - b.top;
            if (i == 0) c.box(b.left, b.top, bw, bh, t.accent, 4, note_.hot == 0 ? .88f : 1); else { if (note_.hot == i) c.box(b.left, b.top, bw, bh, t.hover, 4); c.ring(b.left, b.top, bw, bh, t.line, 4, 1); }
            c.text(note_.buttons[i], b.left, b.top, bw, bh, i ? t.text : t.onAccent, { 13, false, Align::Center }); }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}

HWND toast = nullptr; std::wstring toastText;
LRESULT CALLBACK toastProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) { DestroyWindow(h); return 0; }
    if (m == WM_DESTROY && h == toast) { toast = nullptr; return 0; }
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) { Canvas c(h); c.clear(theme().pop); c.text(toastText, 0, 0, c.width(), c.height(), theme().text, { 13, false, Align::Center }); return 0; }
    return DefWindowProcW(h, m, w, l);
}
}
bool menuOpen() { return menu.h != nullptr; }
bool menuJustClosed(int tag) { return closedTag == tag && GetTickCount64() - closedAt < 250; }
void closeMenu() {
    if (!menu.h) return;
    HWND h = menu.h; menu.h = nullptr; closedTag = menu.tag; closedAt = GetTickCount64(); menu.pick = nullptr; menu.right = nullptr; auto gone = std::move(menu.gone); menu.gone = nullptr; DestroyWindow(h); if (gone) gone();
}
void menuRight(std::function<void(int, POINT)> f) { if (menu.h) menu.right = std::move(f); }
void showMenu(HWND owner, int tag, POINT at, bool fromRight, float width, std::vector<Row> rows, std::function<void(int)> pick, std::function<void()> gone) {
    registerOnce(L"PeekMenu", menuProc, CS_DROPSHADOW); closeMenu();
    float s = scaleOf(owner), total = 2 * kPad; for (auto& r : rows) total += rowH(r);
    MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST), &mi);
    int w = (int)(width * s), low = mi.rcWork.bottom - (int)(8 * s), high = mi.rcWork.top + (int)(8 * s), h = (std::min)((int)(total * s + .5f), low - high);
    int y = at.y + h <= low ? at.y : at.y - h >= high ? at.y - h : low - h;   // near the bottom of the screen it opens upwards, whole
    int x = std::clamp((int)(fromRight ? at.x - w : at.x), (int)mi.rcWork.left + 4, (std::max)((int)mi.rcWork.left + 4, (int)mi.rcWork.right - w - 4));
    menu.owner = owner; menu.tag = tag; menu.hot = -1; menu.scroll = 0; menu.total = total; menu.rows = std::move(rows); menu.pick = std::move(pick); menu.gone = std::move(gone); menu.right = nullptr;
    menu.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekMenu", L"Menu", WS_POPUP, x, y, w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    cornered(menu.h); ShowWindow(menu.h, SW_SHOW); SetForegroundWindow(menu.h); SetFocus(menu.h);
}
void ask(HWND owner, const std::wstring& title, const std::wstring& body, const std::wstring& verb, std::function<void()> yes) {
    static WNDPROC plain = DefWindowProcW;
    registerOnce(L"PeekAsk", askProc); registerOnce(L"PeekVeil", plain); closeMenu(); endAsk(false);
    float s = scaleOf(owner), bh; Canvas::measure(body, { 13, false, Align::Left, true }, 320, &bh);
    RECT r; GetClientRect(owner, &r); POINT o{ 0, 0 }; ClientToScreen(owner, &o);
    int w = (int)(360 * s), h = (int)((52 + bh + 20 + 52) * s);
    HINSTANCE in = GetModuleHandleW(nullptr);
    q.owner = owner; q.title = title; q.body = body; q.verb = verb; q.yes = std::move(yes);
    q.veil = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"PeekVeil", L"", WS_POPUP, o.x, o.y, r.right, r.bottom, owner, nullptr, in, nullptr);
    SetClassLongPtrW(q.veil, GCLP_HBRBACKGROUND, (LONG_PTR)GetStockObject(BLACK_BRUSH)); SetLayeredWindowAttributes(q.veil, 0, 96, LWA_ALPHA);
    q.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekAsk", title.c_str(), WS_POPUP, o.x + (r.right - w) / 2, o.y + (r.bottom - h) / 2, w, h, q.veil, nullptr, in, nullptr);
    cornered(q.h); EnableWindow(owner, FALSE); ShowWindow(q.veil, SW_SHOWNOACTIVATE); ShowWindow(q.h, SW_SHOW); SetForegroundWindow(q.h); SetFocus(q.h);
}
void hint(HWND owner, const std::wstring& text, float top) {
    registerOnce(L"PeekHint", toastProc); if (toast) DestroyWindow(toast);
    toastText = text; float s = scaleOf(owner); RECT r; GetClientRect(owner, &r); POINT o{ 0, 0 }; ClientToScreen(owner, &o);
    int w = (int)((Canvas::measure(text) + 30) * s), h = (int)(34 * s);
    toast = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"PeekHint", L"", WS_POPUP, o.x + (r.right - w) / 2, o.y + (int)(top * s), w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    cornered(toast); SetTimer(toast, 1, 2600, nullptr); ShowWindow(toast, SW_SHOWNOACTIVATE);
}
void placeCard(HWND owner) {
    if (!note_.h || note_.owner != owner) return;
    float s = scaleOf(owner); RECT r; GetClientRect(owner, &r); POINT o{ r.right, r.bottom }; ClientToScreen(owner, &o); int w = (int)(360 * s), h = (int)(note_.height * s);
    SetWindowPos(note_.h, nullptr, o.x - w - (int)(16 * s), o.y - h - (int)(16 * s), w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}
void card(HWND owner, const std::wstring& title, const std::wstring& body, std::vector<std::wstring> buttons, std::function<void(int)> pick, bool good, std::function<void()> gone) {
    registerOnce(L"PeekCard", cardProc, CS_DROPSHADOW); endCard(); float bh; Canvas::measure(body, { 13, false, Align::Left, true }, 328, &bh);
    note_.owner = owner; note_.good = good; note_.title = title; note_.body = body; note_.buttons = std::move(buttons); note_.pick = std::move(pick); note_.gone = std::move(gone); note_.height = 38 + bh + 14 + 46;
    note_.h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"PeekCard", title.c_str(), WS_POPUP, 0, 0, 10, 10, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    cornered(note_.h); placeCard(owner); ShowWindow(note_.h, SW_SHOWNOACTIVATE);
}
void closeCard() { endCard(true); }
POINT cardCorner() { RECT r{}; if (note_.h) GetWindowRect(note_.h, &r); return { r.right, r.bottom }; }

// ---- accounts under a login box ----
namespace {
struct Suggest { HWND h = nullptr, owner = nullptr; std::vector<Row> rows; std::function<void(int)> pick; int hot = -1; bool side = false; } hint2_;   // side: the mouse is on the small button of the hot row
float tall(const Row& r) { return !r.id ? 9.f : r.icon ? 36.f : 46.f; }
LRESULT CALLBACK suggestProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != hint2_.h) return DefWindowProcW(h, m, w, l); float s = scaleOf(h); auto at = [&] { float y = GET_Y_LPARAM(l) / s - 5; for (int i = 0; i < (int)hint2_.rows.size(); i++) { float k = tall(hint2_.rows[i]); if (y >= 0 && y < k) return hint2_.rows[i].id ? i : -1; y -= k; } return -1; };
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_MOUSEMOVE: { int i = at(); RECT c; GetClientRect(h, &c); bool on = i >= 0 && hint2_.rows[i].side && GET_X_LPARAM(l) > c.right - 38 * s; if (i != hint2_.hot || on != hint2_.side) { hint2_.hot = i; hint2_.side = on; InvalidateRect(h, nullptr, FALSE); } TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: hint2_.hot = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { int i = at(); if (i < 0) return 0; auto f = hint2_.pick; int id = hint2_.rows[i].id; RECT c; GetClientRect(h, &c); if (hint2_.rows[i].side && GET_X_LPARAM(l) > c.right - 38 * s) { if (f) f(id + kSide); return 0; } endSuggest(); if (f) f(id); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { Canvas c(h); auto& t = theme(); c.clear(t.pop); float y = 5; for (int i = 0; i < (int)hint2_.rows.size(); i++) { auto& r = hint2_.rows[i]; float k = tall(r); if (!r.id) { c.line(8, y + 4.5f, c.width() - 8, y + 4.5f, t.line); y += k; continue; } if (i == hint2_.hot) c.box(5, y, c.width() - 10, k, t.hover, 5);
            if (r.icon) { float side = r.right.empty() ? 0 : (std::min)(Canvas::measure(r.right, { 12 }) + 10, c.width() * .42f); c.icon(r.icon, 14, y, 20, k, r.dim ? t.dim : t.text); c.text(r.text, 46, y, c.width() - 58 - side, k, t.text); if (side) c.text(r.right, c.width() - 12 - side, y, side, k, t.dim, { 12, false, Align::Right }); } else { if (r.picture) c.picture(r.picture, 15, y + 14, 18); else { c.box(14, y + 13, 20, 20, letterColor(r.colorKey), 4); c.text(std::wstring(1, r.letter), 14, y + 13, 20, 20, t.white, { 11, true, Align::Center }); } float room = c.width() - 58 - (r.side ? 32 : 0); c.text(r.text, 46, y + 5, room, 20, t.text); c.text(r.right, 46, y + 23, room, 18, t.dim, { 12 }); if (r.side && i == hint2_.hot) { if (hint2_.side) c.box(c.width() - 37, y + 10, 26, 26, t.line, 5); c.icon(r.side, c.width() - 37, y + 10, 26, 26, hint2_.side ? t.text : t.dim, 11); } } y += k; } return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
}
bool suggestKey(UINT vk) {
    if (!hint2_.h) return false; int n = (int)hint2_.rows.size();
    if (vk == VK_RETURN) { if (hint2_.hot < 0) return false; auto f = hint2_.pick; int id = hint2_.rows[hint2_.hot].id; endSuggest(); if (f) f(id); return true; }
    if (vk == VK_DELETE) { if (GetKeyState(VK_SHIFT) >= 0 || hint2_.hot < 0 || !hint2_.rows[hint2_.hot].side) return false; auto f = hint2_.pick; int id = hint2_.rows[hint2_.hot].id; if (f) f(id + kSide); return true; }
    if (vk != VK_DOWN && vk != VK_UP) return false; int i = hint2_.hot; do i += vk == VK_DOWN ? 1 : -1; while (i >= 0 && i < n && !hint2_.rows[i].id); hint2_.hot = i < 0 || i >= n ? -1 : i; InvalidateRect(hint2_.h, nullptr, FALSE); return true;
}
void endSuggest() { if (!hint2_.h) return; HWND h = hint2_.h; hint2_ = {}; DestroyWindow(h); }
void suggest(HWND owner, RECT box, std::vector<Row> rows, std::function<void(int)> pick, float most) {
    registerOnce(L"PeekSuggest", suggestProc, CS_DROPSHADOW); if (hint2_.owner != owner) endSuggest(); float s = scaleOf(owner), high = 10; for (auto& r : rows) high += tall(r); int w = (int)std::clamp((float)(box.right - box.left), 250 * s, most * s), h = (int)(high * s);
    MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromRect(&box, MONITOR_DEFAULTTONEAREST), &mi); int y = box.bottom + (int)(4 * s); if (y + h > mi.rcWork.bottom) y = box.top - h - (int)(4 * s);
    int was = hint2_.hot >= 0 && hint2_.hot < (int)hint2_.rows.size() ? hint2_.rows[hint2_.hot].id : 0; hint2_.hot = -1; for (int i = 0; was && i < (int)rows.size(); i++) if (rows[i].id == was) hint2_.hot = i;
    hint2_.rows = std::move(rows); hint2_.pick = std::move(pick); hint2_.owner = owner; if (hint2_.h) { SetWindowPos(hint2_.h, nullptr, box.left, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE); InvalidateRect(hint2_.h, nullptr, FALSE); return; }   // the list changes with every letter: the window stays
    hint2_.h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"PeekSuggest", L"Accounts", WS_POPUP, box.left, y, w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr); cornered(hint2_.h); ShowWindow(hint2_.h, SW_SHOWNOACTIVATE);
}
