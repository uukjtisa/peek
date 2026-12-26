#include "ui/flyout.h"
#include "ui/theme.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace {
constexpr float kRow = 32, kTight = 27, kPad = 4; constexpr int kLong = 24;   // a menu with more rows than that is a list: tighter rows, and it scrolls
void cornered(HWND h) { int round = 2; DwmSetWindowAttribute(h, 33 /*corner preference*/, &round, sizeof round); darkFrame(h); }
void registerOnce(const wchar_t* name, WNDPROC p, UINT style = 0) {
    WNDCLASSW w{}; w.lpszClassName = name; w.lpfnWndProc = p; w.hInstance = GetModuleHandleW(nullptr); w.hCursor = LoadCursor(nullptr, IDC_ARROW); w.style = style; RegisterClassW(&w);
}
// Menus stand in levels: a menu opened from a row of another one appears beside that row, and the first stays open with the row lit.
struct Menu {
    HWND h = nullptr, owner = nullptr, guest = nullptr;   // guest: a card of another kind that stands beside it in place of a menu
    int tag = 0, hot = -1, side = 0, lit = -1; bool byHand = false, over = false; std::vector<Row> rows; std::function<void(int)> pick; std::function<void(int, POINT)> right; std::function<void()> gone;
    float scroll = 0, total = 0, row = kRow, grip = -1; POINT at{}; bool fromRight = false; float width = 0;   // side: 0 the row, 1 its button at the end, 2 the one before that. lit: the row whose own menu is open; byHand: by a right click. grip: where the scroll bar is held
};
using MenuPtr = std::shared_ptr<Menu>;
std::vector<MenuPtr> chain, held; MenuPtr from; int fromRow = -1;   // held: they stand while a tick is carried out, and the menu that comes back takes its old place. from: the row that is opening something now
int closedTag = 0; ULONGLONG closedAt = 0;
constexpr UINT_PTR kSoon = 1;
int levelOf(HWND h) { for (int i = 0; i < (int)chain.size(); i++) if (chain[i]->h == h) return i; return -1; }
float rowH(const Menu& m, const Row& r) { return r.id == 0 ? (m.row < kRow ? 7.f : 9.f) : m.row; }
float rowTop(const Menu& m, int i) { float y = kPad - m.scroll; for (int k = 0; k < i; k++) y += rowH(m, m.rows[k]); return y; }
float viewOf(const Menu& m) { RECT r; GetClientRect(m.h, &r); return r.bottom / scaleOf(m.h); }
bool scrolls(const Menu& m) { return m.total > viewOf(m) + 1; }
void scrollTo(Menu& m, float y) { m.scroll = std::clamp(y, 0.f, (std::max)(0.f, m.total - viewOf(m))); InvalidateRect(m.h, nullptr, FALSE); }
int rowAt(const Menu& m, float y) {
    y += m.scroll - kPad;
    for (int i = 0; i < (int)m.rows.size(); i++) { float k = rowH(m, m.rows[i]); if (y >= 0 && y < k) return m.rows[i].id > 0 && !m.rows[i].off ? i : -1; y -= k; }
    return -1;
}
int sideAt(const Menu& m, int i, float x, float w) { if (scrolls(m)) w -= 8; return i < 0 ? 0 : m.rows[i].side && x > w - 40 ? 1 : m.rows[i].side2 && x > w - 72 ? 2 : 0; }
void closeFrom(size_t n) {   // the last one first; each belongs to the one before it
    while (chain.size() > n) { auto m = chain.back(); chain.pop_back(); if (!chain.empty()) { chain.back()->lit = -1; chain.back()->byHand = false; InvalidateRect(chain.back()->h, nullptr, FALSE); } if (m->guest) SendMessageW(std::exchange(m->guest, nullptr), WM_CLOSE, 0, 0); DestroyWindow(m->h); }
}
void letHeldGo() { auto all = std::move(held); held.clear(); while (!all.empty()) { auto m = all.back(); all.pop_back(); DestroyWindow(m->h); } }
// Opens what belongs to a row, beside it. Whatever menu or card is made meanwhile finds its place through `from`.
void openBeside(int level, int i, bool byRight) {
    auto m = chain[level]; if (m->lit == i && m->byHand == byRight) return; closeFrom(level + 1); if (m->guest) SendMessageW(std::exchange(m->guest, nullptr), WM_CLOSE, 0, 0); m->lit = i; m->byHand = byRight; InvalidateRect(m->h, nullptr, FALSE);
    int id = m->rows[i].id; RECT r; GetWindowRect(m->h, &r); float s = scaleOf(m->h); POINT p{ r.right, r.top + (LONG)(rowTop(*m, i) * s) }; from = m; fromRow = i; if (byRight) { auto f = m->right; if (f) f(id, p); } else { auto f = m->pick; if (f) f(id); } from = nullptr;
    if (levelOf(m->h) == (int)chain.size() - 1 && !m->guest) { m->lit = -1; m->byHand = false; InvalidateRect(m->h, nullptr, FALSE); }   // nothing came
}
void choose(int level, int i, int side = 0) {
    if (i < 0) return; auto m = chain[level]; auto& r = m->rows[i]; if (r.more && !side) { openBeside(level, i, false); return; }
    auto f = m->pick; int id = r.id + side * kSide; HWND o = chain[0]->owner; for (auto& k : chain) k->gone = nullptr;
    if (r.stays || side) { closeFrom(level + 1); held = std::move(chain); chain.clear(); closedTag = 0; SetForegroundWindow(o); SetFocus(o); if (f) f(id); letHeldGo(); return; }
    closeMenu(); closedTag = 0; SetFocus(o); if (f) f(id);
}
RECT workOf(POINT p) { MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi); return mi.rcWork; }
// Beside a row: to the right of its menu, to the left when there is no room, and always whole on the screen.
POINT besideRow(const Menu& m, int i, int w, int h) {
    RECT r; GetWindowRect(m.h, &r); float s = scaleOf(m.h); RECT a = workOf({ (r.left + r.right) / 2, (r.top + r.bottom) / 2 }); int lap = (int)(4 * s), edge = (int)(8 * s), x = r.right - lap, y = r.top + (int)((rowTop(m, i) - kPad) * s);
    if (x + w > a.right - edge) x = r.left - w + lap >= a.left + edge ? r.left - w + lap : a.right - edge - w; return { (std::max)((int)a.left + edge, x), (std::max)((int)a.top + edge, (std::min)(y, (int)a.bottom - edge - h)) };
}
// How big it is and where it stands. A long list has tighter rows and a height that is easy to look over; the rest scrolls.
void settle(Menu& m, const Menu* parent, int row, bool first) {
    float s = scaleOf(m.owner); auto tall = [&](float k) { float t = 2 * kPad; m.row = k; for (auto& r : m.rows) t += rowH(m, r); return t; }; int n = 0; for (auto& r : m.rows) n += r.id > 0;
    POINT p = m.at; if (parent) { RECT r; GetWindowRect(parent->h, &r); p = { (r.left + r.right) / 2, (r.top + r.bottom) / 2 }; } RECT a = workOf(p); int edge = (int)(8 * s), low = a.bottom - edge, high = a.top + edge; float most = (low - high) / s;
    m.total = tall(kRow); if (n > kLong || m.total > most) { m.total = tall(kTight); if (n > kLong) most = (std::min)(most, 2 * kPad + kLong * kTight); if (m.total > most) most = 2 * kPad + std::floor((most - 2 * kPad) / kTight) * kTight; }
    int w = (std::min)((int)(m.width * s), (int)(a.right - a.left) - 2 * edge), h = (int)((std::min)(m.total, most) * s + .5f), x, y;
    if (!first) { RECT r; GetWindowRect(m.h, &r); x = r.left; y = (std::max)(high, (std::min)((int)r.top, low - h)); }
    else if (parent) { auto q = besideRow(*parent, row, w, h); x = q.x; y = q.y; }
    else { y = m.at.y + h <= low ? m.at.y : m.at.y - h >= high ? m.at.y - h : low - h; y = (std::max)(y, high); x = std::clamp((int)(m.fromRight ? m.at.x - w : m.at.x), (int)a.left + 4, (std::max)((int)a.left + 4, (int)a.right - w - 4)); }   // near the bottom of the screen it opens upwards, whole
    SetWindowPos(m.h, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE); m.scroll = std::clamp(m.scroll, 0.f, (std::max)(0.f, m.total - h / s)); InvalidateRect(m.h, nullptr, FALSE);
}
D2D1_RECT_F thumbOf(const Menu& m, float w) { float v = viewOf(m) - 2 * kPad, t = (std::max)(28.f, v * v / (m.total - 2 * kPad)), y = kPad + (v - t) * m.scroll / (std::max)(1.f, m.total - viewOf(m)); return D2D1::RectF(w - 9, y, w - 3, y + t); }
void paintMenu(HWND h, const Menu& m) {
    Canvas c(h); auto& t = theme(); c.clear(t.pop); const bool bar = scrolls(m); const float wide = c.width() - (bar ? 8 : 0), mid = (m.row - 16) / 2; float y = kPad - m.scroll;
    for (int i = 0; i < (int)m.rows.size(); i++) {
        auto& r = m.rows[i]; float k = rowH(m, r), o = r.off ? .38f : r.dim ? .55f : 1; if (y + k < 0 || y > c.height()) { y += k; continue; }
        if (r.id == 0) c.line(kPad, y + k / 2, wide - kPad, y + k / 2, t.line);
        else if (r.id < 0) c.text(r.text, 14, y, wide - 28, k, t.dim);
        else {
            if (i == m.hot || i == m.lit || r.current) c.box(kPad, y, wide - 2 * kPad, k, t.hover, 4);
            float x = 14;
            if (r.picture) { c.picture(r.picture, x, y + mid, 16, o); x += 26; }
            else if (r.group >= 0) { c.box(x + 1, y + mid + 1, 14, 14, groupColor(r.group), 7, o); x += 26; }
            else if (r.letter) { c.box(x, y + mid, 16, 16, letterColor(r.colorKey), 3, o); c.text(std::wstring(1, r.letter), x, y + mid, 16, 16, t.white, { 10, true, Align::Center }); x += 26; }
            else if (r.icon) { c.icon(r.icon, x, y, 16, k, r.off ? t.line : r.on ? t.accent : t.text); x += 26; }
            float cut = r.side ? r.side2 ? 62.f : 30.f : 0.f; if (r.more) { c.icon(0xE76C, wide - 30, y, 16, k, r.off ? t.line : t.dim, 10); cut += 20; } if (r.on && !r.off) { c.icon(0xE73E, wide - 34 - cut, y, 20, k, t.accent); cut += 26; }   /* what is chosen has a tick, with an icon or without */ if (r.side) { if (i == m.hot && m.side == 1) c.box(wide - 38, y + 3, 30, k - 6, t.line, 4); if (r.side2) { if (i == m.hot && m.side == 2) c.box(wide - 70, y + 3, 30, k - 6, t.line, 4); c.icon(r.side2, wide - 70, y, 30, k, i == m.hot && m.side == 2 ? t.text : t.dim); } c.icon(r.side, wide - 38, y, 30, k, r.sideOn ? t.accent : t.dim); }
            const auto& tail = i == m.hot && m.side == 1 && !r.says.empty() ? r.says : i == m.hot && m.side == 2 && !r.says2.empty() ? r.says2 : r.right;
            float rw = tail.empty() ? 0 : (std::min)(Canvas::measure(tail), wide * .4f) + 1;
            c.text(r.text, x, y, wide - x - 14 - cut - (rw ? rw + 12 : 0), k, t.text, {}, o);
            if (rw) c.text(tail, wide - 14 - cut - rw, y, rw, k, t.dim, { 13, false, Align::Right }, o);
        }
        y += k;
    }
    if (bar) { auto b = thumbOf(m, c.width()); const bool big = m.over || m.grip >= 0; c.box(big ? b.left : b.left + 2, b.top, big ? 6.f : 3.f, b.bottom - b.top, t.dim, big ? 3.f : 1.5f, big ? .9f : .6f); }
}
LRESULT CALLBACK menuProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ERASEBKGND) return 1; const int level = levelOf(h); MenuPtr me; if (level >= 0) me = chain[level]; else for (auto& k : held) if (k->h == h) me = k;
    if (!me) return DefWindowProcW(h, m, w, l); if (m == WM_PAINT) { paintMenu(h, *me); return 0; } if (level < 0) return DefWindowProcW(h, m, w, l);
    auto& k = *me; const float s = scaleOf(h); RECT r; GetClientRect(h, &r); const float x = GET_X_LPARAM(l) / s, y = GET_Y_LPARAM(l) / s, wide = r.right / s;
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) { HWND to = (HWND)l; if (levelOf(to) < 0 && (!to || std::none_of(chain.begin(), chain.end(), [&](auto& q) { return q->guest == to; }))) closeMenu(); } return 0;
    case WM_MOUSEMOVE: {
        if (k.grip >= 0) { auto b = thumbOf(k, wide); float room = viewOf(k) - 2 * kPad - (b.bottom - b.top); if (room > 1) scrollTo(k, (y - k.grip - kPad) / room * (k.total - viewOf(k))); return 0; }
        TRACKMOUSEEVENT e{ sizeof e, TME_LEAVE, h, 0 }; TrackMouseEvent(&e); const bool on = scrolls(k) && x > wide - 12; int i = on ? -1 : rowAt(k, y), side = sideAt(k, i, x, wide); if (i == k.hot && side == k.side && on == k.over) return 0; const bool other = i != k.hot; k.hot = i; k.side = side; k.over = on; InvalidateRect(h, nullptr, FALSE);
        if (other) { KillTimer(h, kSoon); const bool open = k.lit >= 0; if (i >= 0 && i != k.lit && !(open && k.byHand) && (k.rows[i].more || open)) SetTimer(h, kSoon, 350, nullptr); } return 0; }   // resting on a row opens its menu, or closes the one of another row
    case WM_TIMER: if (w == kSoon) { KillTimer(h, kSoon); int i = k.hot; if (i >= 0 && i != k.lit && !(k.lit >= 0 && k.byHand)) { if (k.rows[i].more) openBeside(level, i, false); else closeFrom(level + 1); } } return 0;
    case WM_MOUSELEAVE: KillTimer(h, kSoon); k.hot = k.lit; k.side = 0; k.over = false; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: if (scrolls(k) && x > wide - 12) { auto b = thumbOf(k, wide); k.grip = y >= b.top && y < b.bottom ? y - b.top : (b.bottom - b.top) / 2; SetCapture(h); if (y < b.top || y >= b.bottom) SendMessageW(h, WM_MOUSEMOVE, w, l); InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_CAPTURECHANGED: k.grip = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { if (k.grip >= 0) { k.grip = -1; ReleaseCapture(); return 0; } if (scrolls(k) && x > wide - 12) return 0; int i = rowAt(k, y); KillTimer(h, kSoon); if (i < 0) { closeFrom(level + 1); return 0; } choose(level, i, sideAt(k, i, x, wide)); return 0; }
    case WM_RBUTTONUP: { int i = rowAt(k, y); if (i < 0 || !k.right) return 0; KillTimer(h, kSoon); k.hot = i; openBeside(level, i, true); return 0; }
    case WM_MOUSEWHEEL: if (scrolls(k)) { closeFrom(level + 1); scrollTo(k, k.scroll - GET_WHEEL_DELTA_WPARAM(w) / 120.f * 3 * k.row); POINT p; GetCursorPos(&p); ScreenToClient(h, &p); k.hot = PtInRect(&r, p) ? rowAt(k, p.y / s) : k.hot; } return 0;
    case WM_KEYDOWN: {
        if (w == VK_ESCAPE || (w == VK_LEFT && level > 0 && !(k.hot >= 0 && k.rows[k.hot].side && k.side))) { if (level > 0) { closeFrom(level); SetFocus(chain.back()->h); return 0; } HWND o = k.owner; closeMenu(); SetFocus(o); return 0; }
        if (w == VK_RETURN || w == VK_SPACE) { choose(level, k.hot, k.side); return 0; }
        if (w == VK_APPS && k.hot >= 0 && k.right) { openBeside(level, k.hot, true); return 0; } if (w == VK_RIGHT && k.hot >= 0 && k.rows[k.hot].more) { openBeside(level, k.hot, false); if (chain.size() > (size_t)level + 1 && chain.back()->hot < 0) SendMessageW(chain.back()->h, WM_KEYDOWN, VK_DOWN, 0); return 0; }
        if ((w == VK_RIGHT || w == VK_LEFT) && k.hot >= 0 && k.rows[k.hot].side) { auto& q = k.rows[k.hot]; k.side = w == VK_RIGHT ? (k.side == 0 && q.side2 ? 2 : 1) : (k.side == 1 && q.side2 ? 2 : 0); InvalidateRect(h, nullptr, FALSE); return 0; }
        int step = w == VK_DOWN || (w == VK_TAB && GetKeyState(VK_SHIFT) >= 0) ? 1 : w == VK_UP || w == VK_TAB ? -1 : 0, n = (int)k.rows.size(); if (w == VK_HOME) { k.hot = -1; step = 1; } else if (w == VK_END) { k.hot = -1; step = -1; }
        if (step) for (int q = 0, i = k.hot; q < n; q++) {
            i = i < 0 && step < 0 ? n - 1 : (i + step + n) % n;
            if (k.rows[i].id > 0 && !k.rows[i].off) { k.hot = i; k.side = 0; float top = rowTop(k, i) + k.scroll - kPad, view = viewOf(k) - 2 * kPad; k.scroll = std::clamp(k.scroll, (std::max)(0.f, top + k.row - view), (std::max)(0.f, top)); break; }
        }
        InvalidateRect(h, nullptr, FALSE); return 0; }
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
bool menuOpen() { return !chain.empty(); }
bool menuJustClosed(int tag) { return closedTag == tag && GetTickCount64() - closedAt < 250; }
void closeMenu() {
    if (chain.empty()) return;
    closedTag = chain[0]->tag; closedAt = GetTickCount64(); std::vector<std::function<void()>> gone; for (auto& k : chain) if (k->gone) gone.push_back(std::move(k->gone)); closeFrom(0); for (auto& f : gone) f();
}
void menuRight(std::function<void(int, POINT)> f) { if (!chain.empty()) chain.back()->right = std::move(f); }
void menuRows(int tag, std::vector<Row> rows) {
    for (int i = (int)chain.size() - 1; i >= 0; i--) if (auto& m = *chain[i]; m.tag == tag) { if (rows.empty()) { closeMenu(); return; } const int id = m.lit >= 0 && m.lit < (int)m.rows.size() ? m.rows[m.lit].id : 0; m.rows = std::move(rows); m.hot = -1; for (int k = 0; id && k < (int)m.rows.size(); k++) if (m.rows[k].id == id) m.lit = m.hot = k; settle(m, nullptr, 0, false); return; }
}
bool menuBeside(int w, int h, HWND& owner, POINT& at) { if (!from) return false; at = besideRow(*from, fromRow, w, h); owner = from->h; return true; }
void menuGuest(HWND h) { if (from) from->guest = h; }
void menuGuestGone(HWND h, HWND to) { for (auto& m : chain) if (m->guest == h) { m->guest = nullptr; m->lit = -1; m->byHand = false; InvalidateRect(m->h, nullptr, FALSE); if (levelOf(to) < 0) closeMenu(); return; } }
void showMenu(HWND owner, int tag, POINT at, bool fromRight, float width, std::vector<Row> rows, std::function<void(int)> pick, std::function<void()> gone) {
    registerOnce(L"PeekMenu", menuProc, CS_DROPSHADOW);
    if (tag) for (int i = (int)held.size() - 1; i >= 0; i--) if (held[i]->tag == tag) {   // the same menu again, after a tick: it changes where it stands
        auto all = std::move(held); held.clear(); std::vector<MenuPtr> above(all.begin() + i + 1, all.end()); all.resize(i + 1); chain = std::move(all); while (!above.empty()) { DestroyWindow(above.back()->h); above.pop_back(); }
        auto& m = *chain.back(); m.rows = std::move(rows); m.pick = std::move(pick); m.gone = std::move(gone); m.right = nullptr; m.lit = -1; m.byHand = false; if (m.hot >= (int)m.rows.size()) m.hot = -1; settle(m, nullptr, 0, false); SetForegroundWindow(m.h); SetFocus(m.h); return; }
    MenuPtr parent = from; const int row = fromRow; from = nullptr; if (!parent) closeMenu();
    auto m = std::make_shared<Menu>(); m->owner = owner; m->tag = tag; m->at = at; m->fromRight = fromRight; m->width = width; m->rows = std::move(rows); m->pick = std::move(pick); m->gone = std::move(gone);
    m->h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekMenu", L"Menu", WS_POPUP, at.x, at.y, 10, 10, parent ? parent->h : owner, nullptr, GetModuleHandleW(nullptr), nullptr); if (!m->h) return;
    settle(*m, parent.get(), row, true); chain.push_back(m); cornered(m->h); ShowWindow(m->h, SW_SHOW); SetForegroundWindow(m->h); SetFocus(m->h);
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
