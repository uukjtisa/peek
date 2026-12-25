#include "ui/site_box.h"
#include "ui/canvas.h"
#include "ui/theme.h"
#include <algorithm>
#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>

constexpr float kEdge = 20, kField = 56, kMost = 260;   // kMost: a longer message scrolls
SiteBox::SiteBox(HWND owner, SiteAsk ask, std::function<void(How, std::vector<std::wstring>)> done) : a_(std::move(ask)), done_(std::move(done)) {
    static bool once = false; HINSTANCE in = GetModuleHandleW(nullptr); if (!once) { WNDCLASSW k{}; k.lpszClassName = L"PeekSiteBox"; k.lpfnWndProc = proc; k.hInstance = in; k.hCursor = LoadCursorW(nullptr, IDC_ARROW); k.style = CS_DROPSHADOW; RegisterClassW(&k); once = true; }
    if (a_.body.size() > 6000) a_.body = a_.body.substr(0, 6000) + L"\u2026"; float s = scaleOf(owner);
    if (!a_.body.empty()) { Canvas::measure(a_.body, { 14, false, Align::Left, true }, wide_ - kEdge * 2 - 6, &text_); text_ += 4; } high_ = fieldAt((int)a_.fields.size()) + 8 + 34 + 18;
    h_ = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekSiteBox", a_.title.c_str(), WS_POPUP | WS_CLIPCHILDREN, 0, 0, (int)(wide_ * s), (int)(high_ * s), owner, nullptr, in, this); if (!h_) return; int round = 2; DwmSetWindowAttribute(h_, 33, &round, sizeof round); darkFrame(h_);
    font_ = CreateFontW(-(int)(14 * s + .5f), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Variable Text"); back_ = CreateSolidBrush(gdi(theme().hover));
    for (size_t i = 0; i < a_.fields.size(); i++) { HWND e = CreateWindowExW(0, L"EDIT", a_.fields[i].value.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | (a_.fields[i].secret ? ES_PASSWORD : 0), 0, 0, 10, 10, h_, nullptr, in, nullptr); SendMessageW(e, WM_SETFONT, (WPARAM)font_, FALSE); SendMessageW(e, EM_SETLIMITTEXT, 2000, 0); SetWindowSubclass(e, edit, 1, (DWORD_PTR)this); edits_.push_back(e); }
}
SiteBox::~SiteBox() { answer(No); if (font_) DeleteObject(font_); if (back_) DeleteObject(back_); }
void SiteBox::answer(How how) {
    if (!done_) return; auto f = std::move(done_); done_ = nullptr; std::vector<std::wstring> said; for (HWND e : edits_) { std::wstring t(GetWindowTextLengthW(e) + 1, 0); t.resize(GetWindowTextW(e, t.data(), (int)t.size())); said.push_back(std::move(t)); } edits_.clear();
    HWND h = h_, owner = GetWindow(h, GW_OWNER); bool front = GetForegroundWindow() == h; h_ = nullptr; if (h) { SetWindowLongPtrW(h, GWLP_USERDATA, 0); if (front && owner) SetForegroundWindow(owner); DestroyWindow(h); } f(how, std::move(said));
}
void SiteBox::type(const std::wstring& first) { if (!edits_.empty()) SetWindowTextW(edits_[0], first.c_str()); }
void SiteBox::place(HWND owner, RECT page, bool show) {
    if (!h_) return; if (GetWindow(h_, GW_OWNER) != owner) SetWindowLongPtrW(h_, GWLP_HWNDPARENT, (LONG_PTR)owner); float s = scaleOf(owner); int w = (std::min)((int)(wide_ * s), (int)(page.right - page.left) - 8), h = (int)(high_ * s);
    SetWindowPos(h_, nullptr, (page.left + page.right - w) / 2, page.top + (int)(8 * s), w, h, SWP_NOZORDER | SWP_NOACTIVATE | (show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW)); shown_ = show;
    for (size_t i = 0; i < edits_.size(); i++) SetWindowPos(edits_[i], nullptr, (int)((kEdge + 11) * s), (int)((fieldAt((int)i) + 25) * s), w - (int)((kEdge * 2 + 22) * s), (int)(20 * s), SWP_NOZORDER | SWP_NOACTIVATE);
}
void SiteBox::focus() { if (!h_ || !shown_) return; SetForegroundWindow(h_); HWND to = nullptr; for (HWND e : edits_) if (!to && !GetWindowTextLengthW(e)) to = e; if (!to && !edits_.empty()) to = edits_[0]; SetFocus(to ? to : h_); if (to) SendMessageW(to, EM_SETSEL, 0, -1); }
float SiteBox::fieldAt(int i) const { float y = 50 + (text_ > 0 ? (std::min)(text_, kMost) + 10 : 0); if (!a_.fields.empty() && a_.fields[0].label.empty()) y -= 16; for (int k = 0; k < i; k++) y += kField; return y; }
SiteBox::Spot SiteBox::button(int i) const {   // 0 no, 1 yes, 2 the small one
    RECT r; GetClientRect(h_, &r); float w = r.right / scaleOf(h_), y = high_ - 18 - 34; auto wide = [](const std::wstring& t) { return (std::max)(84.f, Canvas::measure(t, { 14, true }) + 36); }; float yes = wide(a_.yes), x = w - kEdge - yes; if (i == 1) return { x, y, yes, 34 };
    if (i == 0) { if (a_.no.empty()) return { 0, 0, 0, 0 }; float no = wide(a_.no); return { x - 10 - no, y, no, 34 }; } return a_.extra.empty() ? Spot{ 0, 0, 0, 0 } : Spot{ kEdge - 8, y, Canvas::measure(a_.extra, { 12.5f }) + 16, 34 };
}
int SiteBox::under(float x, float y) const { for (int i = 0; i < 3; i++) { auto b = button(i); if (b.w > 0 && x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return i; } return -1; }
void SiteBox::step(int by) {   // Tab: the fields, then the buttons
    std::vector<int> all; for (int i = 0; i < (int)edits_.size(); i++) all.push_back(100 + i); if (!a_.extra.empty()) all.push_back(2); if (!a_.no.empty()) all.push_back(0); all.push_back(1);
    int now = at_; HWND f = GetFocus(); for (int i = 0; i < (int)edits_.size(); i++) if (edits_[i] == f) now = 100 + i; int k = (int)(std::find(all.begin(), all.end(), now) - all.begin()); k = (k + by + (int)all.size()) % (int)all.size(); if (all[k] >= 100) { SetFocus(edits_[all[k] - 100]); SendMessageW(edits_[all[k] - 100], EM_SETSEL, 0, -1); } else { at_ = all[k]; SetFocus(h_); } InvalidateRect(h_, nullptr, FALSE);
}
void SiteBox::paint() {
    Canvas c(h_); auto& t = theme(); c.clear(t.pop); float w = c.width(); c.text(a_.title, kEdge, 16, w - kEdge * 2, 24, t.text, { 16, true });
    if (text_ > 0) { float see = (std::min)(text_, kMost); c.clip(kEdge, 48, w - kEdge * 2, see); c.text(a_.body, kEdge, 48 - scroll_, w - kEdge * 2 - 6, text_ + 20, t.text, { 14, false, Align::Left, true }, .86f); c.unclip(); if (text_ > see) c.box(w - 9, 48 + see * scroll_ / text_, 3, see * see / text_, t.dim, 1.5f, .7f); }
    HWND f = GetFocus(); for (int i = 0; i < (int)a_.fields.size(); i++) { float y = fieldAt(i); c.text(a_.fields[i].label, kEdge, y - 2, w - kEdge * 2, 18, t.dim, { 12.5f }); c.box(kEdge, y + 18, w - kEdge * 2, 32, t.hover, 6); if (i < (int)edits_.size() && edits_[i] == f) c.box(kEdge + 2, y + 48, w - kEdge * 2 - 4, 2, t.accent, 1); }
    for (int i = 0; i < 3; i++) { auto b = button(i); if (b.w <= 0) continue; if (i == 1) c.box(b.x, b.y, b.w, b.h, t.accent, 6, hot_ == 1 ? .88f : 1); else { if (hot_ == i) c.box(b.x, b.y, b.w, b.h, t.hover, 6); if (!i) c.ring(b.x, b.y, b.w, b.h, t.edge, 6, 1); }
        if (at_ == i && f == h_) c.ring(b.x - 3, b.y - 3, b.w + 6, b.h + 6, t.accent, 8, 2); c.text(i == 1 ? a_.yes : i ? a_.extra : a_.no, b.x, b.y, b.w, b.h, i == 1 ? t.onAccent : i ? t.dim : t.text, { i == 2 ? 12.5f : 14.f, i == 1, Align::Center }); }
}
LRESULT SiteBox::on(UINT m, WPARAM w, LPARAM l) {
    float s = scaleOf(h_); auto press = [&](int i) { answer(i == 1 ? Yes : i == 2 ? Extra : No); };
    switch (m) {
    case WM_PAINT: paint(); return 0; case WM_ERASEBKGND: return 1; case WM_CLOSE: answer(a_.no.empty() ? Yes : No); return 0;
    case WM_CTLCOLOREDIT: SetTextColor((HDC)w, gdi(theme().text)); SetBkColor((HDC)w, gdi(theme().hover)); return (LRESULT)back_;
    case WM_ACTIVATE: case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h_, nullptr, FALSE); break;
    case WM_MOUSEMOVE: { int i = under(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); if (i != hot_) { hot_ = i; InvalidateRect(h_, nullptr, FALSE); } TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h_, 0 }; TrackMouseEvent(&t); return 0; } case WM_MOUSELEAVE: hot_ = -1; InvalidateRect(h_, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { int i = under(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); if (i >= 0) press(i); return 0; }
    case WM_MOUSEWHEEL: if (text_ > kMost) { scroll_ = std::clamp(scroll_ - GET_WHEEL_DELTA_WPARAM(w) * .4f, 0.f, text_ - kMost); InvalidateRect(h_, nullptr, FALSE); } return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) press(a_.no.empty() ? 1 : 0); else if (w == VK_RETURN || w == VK_SPACE) press(at_); else if (w == VK_TAB) step(GetKeyState(VK_SHIFT) < 0 ? -1 : 1); else if (w == VK_LEFT || w == VK_RIGHT) { if (!a_.no.empty()) at_ = at_ == 1 ? 0 : 1; InvalidateRect(h_, nullptr, FALSE); } return 0;
    }
    return DefWindowProcW(h_, m, w, l);
}
LRESULT CALLBACK SiteBox::proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_NCCREATE) { auto* b = (SiteBox*)((CREATESTRUCTW*)l)->lpCreateParams; b->h_ = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)b); } auto* b = (SiteBox*)GetWindowLongPtrW(h, GWLP_USERDATA); return b && b->h_ ? b->on(m, w, l) : DefWindowProcW(h, m, w, l); }
LRESULT CALLBACK SiteBox::edit(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR me) {
    auto* b = (SiteBox*)me; if (m == WM_KEYDOWN && w == VK_RETURN) { b->answer(Yes); return 0; } if (m == WM_KEYDOWN && w == VK_ESCAPE) { b->answer(No); return 0; } if (m == WM_KEYDOWN && w == VK_TAB) { b->step(GetKeyState(VK_SHIFT) < 0 ? -1 : 1); return 0; }
    if (m == WM_CHAR && (w == L'\r' || w == 27 || w == L'\t')) return 0; if ((m == WM_SETFOCUS || m == WM_KILLFOCUS) && b->h_) InvalidateRect(b->h_, nullptr, FALSE); return DefSubclassProc(h, m, w, l);
}
