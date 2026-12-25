#include "ui/marks_bar.h"
#include "ui/theme.h"
#include <algorithm>
#include <windowsx.h>

static constexpr int kRest = 1000000;
HWND MarksBar::create(HWND parent) {
    static ATOM once = 0; if (!once) { WNDCLASSW w{}; w.lpszClassName = L"PeekMarks"; w.lpfnWndProc = proc; w.hInstance = GetModuleHandleW(nullptr); w.hCursor = LoadCursorW(nullptr, IDC_ARROW); w.style = CS_DBLCLKS; once = RegisterClassW(&w); }
    return h_ = CreateWindowExW(0, L"PeekMarks", L"Bookmarks", WS_CHILD, 0, 0, 10, 10, parent, nullptr, GetModuleHandleW(nullptr), this);
}
void MarksBar::set(std::vector<MarkItem> items) { items_ = std::move(items); std::stable_partition(items_.begin(), items_.end(), [](auto& m) { return !m.off; }); place(); if (h_) InvalidateRect(h_, nullptr, FALSE); }
void MarksBar::place() {
    spots_.clear(); restAt_ = 0; if (!h_) return; RECT r; GetClientRect(h_, &r); float wide = r.right / scaleOf(h_), x = 6;
    for (size_t i = 0; i < items_.size(); i++) { if (items_[i].off) { restAt_ = wide - 34; break; } float w = std::clamp(Canvas::measure(items_[i].title, { 12.5f }) + 38, 40.f, 180.f); if (x + w > wide - (i + 1 < items_.size() ? 36 : 6)) { restAt_ = wide - 34; break; } spots_.push_back({ x, w }); x += w + 2; }
}
int MarksBar::at(float x) const { if (restAt_ > 0 && x >= restAt_) return kRest; for (int i = 0; i < (int)spots_.size(); i++) if (x >= spots_[i].x && x < spots_[i].x + spots_[i].w) return i; return -1; }
POINT MarksBar::under(int i) const { float s = scaleOf(h_); POINT p{ (LONG)((i == kRest ? restAt_ : spots_[i].x) * s), (LONG)(kHeight * s) }; ClientToScreen(h_, &p); return p; }
void MarksBar::paint() {
    Canvas c(h_); auto& t = theme(); c.clear(t.bar); if (items_.empty()) c.text(L"Press Ctrl+D on a page to put it here.", 12, 0, c.width() - 24, kHeight - 1, t.dim, { 12.5f });
    for (int i = 0; i < (int)spots_.size(); i++) {
        auto& m = items_[i]; auto [x, w] = spots_[i]; if (hot_ == i) c.box(x, 2, w, 25, t.hover, 5);
        if (m.folder) c.icon(0xE8B7, x + 7, 2, 18, 25, t.dim, 14); else if (m.icon) c.picture(m.icon, x + 8, 6, 16); else { c.box(x + 8, 6, 16, 16, letterColor(m.url), 3); c.text(m.title.substr(0, 1), x + 8, 6, 16, 16, t.white, { 10, true, Align::Center }); }
        c.text(m.title, x + 30, 2, w - 36, 25, t.text, { 12.5f });
    }
    if (restAt_ > 0) { if (hot_ == kRest) c.box(restAt_, 2, 28, 25, t.hover, 5); c.icon(0xE712, restAt_, 2, 28, 25, t.text, 13); } c.line(0, kHeight - .5f, c.width(), kHeight - .5f, t.line);
}
LRESULT MarksBar::on(UINT m, WPARAM w, LPARAM l) {
    float x = GET_X_LPARAM(l) / scaleOf(h_); auto press = [&](int i, bool fresh) { if (i < 0) return; if (i == kRest) { std::vector<int> left; for (int k = (int)spots_.size(); k < (int)items_.size(); k++) left.push_back(k); if (rest) rest(left, under(i)); } else if (items_[i].folder) { if (folder) folder(i, under(i)); } else if (open) open(i, fresh); };
    switch (m) {
    case WM_PAINT: paint(); ValidateRect(h_, nullptr); return 0; case WM_ERASEBKGND: return 1; case WM_SIZE: place(); InvalidateRect(h_, nullptr, FALSE); return 0; case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_MOUSEMOVE: { int i = at(x); if (i != hot_) { hot_ = i; InvalidateRect(h_, nullptr, FALSE); } if (!tracking_) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h_, 0 }; tracking_ = TrackMouseEvent(&t); } return 0; }
    case WM_MOUSELEAVE: tracking_ = false; hot_ = down_ = -1; InvalidateRect(h_, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_MBUTTONDOWN: down_ = at(x); return 0;
    case WM_LBUTTONUP: { int i = at(x); if (i == down_) press(i, GetKeyState(VK_CONTROL) < 0); if (IsWindow(h_)) down_ = -1; return 0; } case WM_MBUTTONUP: { int i = at(x); if (i == down_) press(i, true); down_ = -1; return 0; }
    case WM_RBUTTONUP: { int i = at(x); if (i != kRest && menu) { POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ClientToScreen(h_, &p); menu(i, p); } return 0; }
    } return DefWindowProcW(h_, m, w, l);
}
LRESULT CALLBACK MarksBar::proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_NCCREATE) { auto* b = (MarksBar*)((CREATESTRUCTW*)l)->lpCreateParams; b->h_ = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)b); } auto* b = (MarksBar*)GetWindowLongPtrW(h, GWLP_USERDATA); return b ? b->on(m, w, l) : DefWindowProcW(h, m, w, l); }
