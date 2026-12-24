#include "ui/wait_pane.h"
#include "ui/theme.h"
#include <algorithm>
#include <cmath>
#include <windowsx.h>

namespace { constexpr float kRing = 108, kTile = 60, kIcon = 34; constexpr int kSlow = 8, kTick = 1, kSay = 2; }
D2D1_COLOR_F colorOf(const Picture& icon, const D2D1_COLOR_F& other) {
    UINT w = 0, h = 0; if (!icon || FAILED(icon->GetSize(&w, &h)) || w > 256 || h > 256) return other; std::vector<BYTE> b((size_t)w * h * 4); if (FAILED(icon->CopyPixels(nullptr, w * 4, (UINT)b.size(), b.data()))) return other;
    float sum[12][4]{}; for (size_t i = 0; i < b.size(); i += 4) {   // the hue with the most strong pixels
        float B = b[i] / 255.f, G = b[i + 1] / 255.f, R = b[i + 2] / 255.f, top = (std::max)({ R, G, B }), low = (std::min)({ R, G, B }), d = top - low; if (b[i + 3] < 160 || d < .16f || top < .2f) continue;
        float hue = top == R ? fmodf((G - B) / d + 6, 6) : top == G ? (B - R) / d + 2 : (R - G) / d + 4; auto* k = sum[(int)(hue * 2) % 12]; k[0] += d; k[1] += R * d; k[2] += G * d; k[3] += B * d; }
    auto* best = std::max_element(sum, sum + 12, [](auto& a, auto& b) { return a[0] < b[0]; }); if ((*best)[0] < 3) return theme().dim; float R = (*best)[1] / (*best)[0], G = (*best)[2] / (*best)[0], B = (*best)[3] / (*best)[0], top = (std::max)({ R, G, B });
    float up = theme().dark ? (std::max)(1.f, .85f / top) : 1; return { (std::min)(1.f, R * up), (std::min)(1.f, G * up), (std::min)(1.f, B * up), 1 };
}
int WaitPane::seconds() const { return (int)((GetTickCount64() - k_.since) / 1000); }
D2D1_POINT_2F WaitPane::middle() const { RECT r; GetClientRect(h_, &r); float s = scaleOf(h_); return { r.right / s / 2, r.bottom / s / 2 - 40 }; }
RECT WaitPane::ringAt(float grow) const { float s = scaleOf(h_); auto c = middle(); RECT all; GetClientRect(h_, &all); float half = k_.ghost ? 20 : kRing / 2 + grow; if (k_.ghost) c = { c.x - 62, all.bottom / s - 48 }; return { (LONG)floorf((c.x - half) * s), (LONG)floorf((c.y - half) * s), (LONG)ceilf((c.x + half) * s), (LONG)ceilf((c.y + half) * s) }; }
int WaitPane::hit(float x, float y) const { if (k_.ghost || seconds() < kSlow) return 0; auto c = middle(); float top = c.y + 126; if (y < top || y > top + 34) return 0; return x >= c.x - 82 && x < c.x - 10 ? 1 : x >= c.x - 4 && x < c.x + 98 ? 2 : 0; }
void WaitPane::show(HWND parent, HWND under, const RECT& r, const WaitLook& look) {
    if (h_ && GetParent(h_) != parent) hide(); const bool fresh = !h_;
    if (!h_) {
        static ATOM once = 0; if (!once) { WNDCLASSW w{}; w.lpszClassName = L"PeekWait"; w.lpfnWndProc = proc; w.hInstance = GetModuleHandleW(nullptr); w.hCursor = LoadCursorW(nullptr, IDC_ARROW); once = RegisterClassW(&w); }
        h_ = CreateWindowExW(0, L"PeekWait", L"Opening a page", WS_CHILD | WS_CLIPSIBLINGS, r.left, r.top, r.right - r.left, r.bottom - r.top, parent, nullptr, GetModuleHandleW(nullptr), this); if (!h_) return;
        BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0); calm_ = !moves; turn_ = 0; hot_ = 0; told_ = -1; if (!calm_) SetTimer(h_, kTick, 33, nullptr); SetTimer(h_, kSay, 250, nullptr); }
    if (fresh || !(k_ == look)) { k_ = look; InvalidateRect(h_, nullptr, FALSE); }
    SetWindowPos(h_, under, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
void WaitPane::hide() { if (auto h = h_) { h_ = nullptr; SetWindowLongPtrW(h, GWLP_USERDATA, 0); DestroyWindow(h); } k_ = {}; }
void WaitPane::paint() {
    Canvas c(h_, true); auto& t = theme(); auto m = middle(); const float w = c.width(), h = c.height(); c.clear(k_.ghost ? t.around : t.bar);
    auto tile = [&](float x, float y, float side, float icon) { if (k_.icon) { c.box(x - side / 2, y - side / 2, side, side, t.tab, side * .24f); c.picture(k_.icon, x - icon / 2, y - icon / 2, icon); } else { c.box(x - side / 2, y - side / 2, side, side, k_.color, side * .24f); c.text(k_.letter, x - side / 2, y - side / 2, side, side, t.white, { side * .5f, true, Align::Center }); } };
    if (k_.ghost) {   // its last picture, dimmed, and a small sign at the bottom
        c.image(k_.ghost, 0, 0); c.box(0, 0, w, h, t.black, 0, t.dark ? .34f : .18f); std::wstring s = L"Waking up " + k_.name; const float x = w / 2 - 62, y = h - 48, wide = (std::min)(w - 24, Canvas::measure(s, { 13.5f }) + 62); (void)wide;
        c.box(x - 26, y - 23, 62 + 150, 46, t.pop, 23); c.ring(x - 26, y - 23, 62 + 150, 46, t.line, 23, 1); tile(x, y, 22, 14); c.arc(x, y, 16, 0, 1, t.line, 2); c.arc(x, y, 16, turn_, .3f, k_.color, 2); c.text(s, x + 26, y - 23, 150, 46, t.text, { 13.5f }); return; }
    c.glow(m.x, m.y, 300, k_.color, t.dark ? .2f : .16f); tile(m.x, m.y, kTile, kIcon); c.arc(m.x, m.y, kRing / 2 - 3, 0, 1, t.line, 3); c.arc(m.x, m.y, kRing / 2 - 3, turn_, .28f, k_.color, 3);
    c.text(k_.name, 20, m.y + 66, w - 40, 30, t.text, { 20, true, Align::Center }); const int n = seconds(); if (n < 1) return;
    c.text(n < kSlow ? L"Opening" : L"Still waiting for an answer, " + std::to_wstring(n) + L" seconds", 20, m.y + 96, w - 40, 22, t.dim, { 14, false, Align::Center }); if (n < kSlow) return;
    c.box(m.x - 82, m.y + 126, 72, 34, hot_ == 1 ? t.hover : t.tab, 6); c.ring(m.x - 82, m.y + 126, 72, 34, t.line, 6, 1); c.text(L"Stop", m.x - 82, m.y + 126, 72, 34, t.text, { 14, false, Align::Center });
    c.box(m.x - 4, m.y + 126, 102, 34, t.accent, 6, hot_ == 2 ? .85f : 1); c.text(L"Try again", m.x - 4, m.y + 126, 102, 34, t.onAccent, { 14, true, Align::Center });
}
LRESULT WaitPane::on(UINT m, WPARAM w, LPARAM l) {
    HWND h = h_; float s = scaleOf(h); auto at = hit(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s);
    switch (m) {
    case WM_ERASEBKGND: return 1; case WM_PAINT: paint(); return 0; case WM_SIZE: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_TIMER: if (w == kTick) { turn_ = fmodf(turn_ + .03f, 1); RECT r = ringAt(2); InvalidateRect(h, &r, FALSE); return 0; }
        if (int n = seconds(); n != told_ && !k_.ghost) { told_ = n; RECT r; GetClientRect(h, &r); r.top = (LONG)((middle().y + 90) * s); InvalidateRect(h, &r, FALSE); } return 0;
    case WM_MOUSEMOVE: if (at != hot_) { hot_ = at; TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_MOUSELEAVE: if (hot_) { hot_ = 0; InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_LBUTTONUP: if (at && pressed) { auto f = pressed; f(at == 2); } return 0; }
    return DefWindowProcW(h, m, w, l);
}
LRESULT CALLBACK WaitPane::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) { auto* s = (WaitPane*)((CREATESTRUCTW*)l)->lpCreateParams; s->h_ = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)s); }
    auto* s = (WaitPane*)GetWindowLongPtrW(h, GWLP_USERDATA); return s && s->h_ == h ? s->on(m, w, l) : DefWindowProcW(h, m, w, l);
}
