#include "ui/side_tabs.h"
#include "common/text.h"
#include "ui/theme.h"
#include <algorithm>
#include <commctrl.h>
#include <windowsx.h>

static constexpr float kFoot = 38;   // the row at the bottom: wide or narrow
enum { kFootLine = -2 };
HWND SideTabs::create(HWND parent) {
    static ATOM once = 0; if (!once) { WNDCLASSW w{}; w.lpszClassName = L"PeekSide"; w.lpfnWndProc = proc; w.hInstance = GetModuleHandleW(nullptr); w.hCursor = LoadCursorW(nullptr, IDC_ARROW); once = RegisterClassW(&w); }
    CreateWindowExW(0, L"PeekSide", L"Tabs", WS_CHILD, 0, 0, 10, 10, parent, nullptr, GetModuleHandleW(nullptr), this); if (!h_) return nullptr;
    tip_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, h_, nullptr, GetModuleHandleW(nullptr), nullptr); TOOLINFOW t{ sizeof t, TTF_SUBCLASS, h_, 1 }; GetClientRect(h_, &t.rect); t.lpszText = (LPWSTR)L""; SendMessageW(tip_, TTM_ADDTOOLW, 0, (LPARAM)&t); SendMessageW(tip_, TTM_SETMAXTIPWIDTH, 0, 420); return h_;
}
void SideTabs::set(const BarModel& m, bool narrow) { bool other = m.active != m_.active || m.tabs.size() != m_.tabs.size() || narrow != narrow_; m_ = m; narrow_ = narrow; place(); if (other && !moving_) show(m_.active); if (h_) InvalidateRect(h_, nullptr, FALSE); }
void SideTabs::place() {
    lines_.clear(); if (!h_) return; RECT r; GetClientRect(h_, &r); float s = scaleOf(h_), wide = r.right / s, y = 8; int n = (int)m_.tabs.size(), i = 0;
    int across = narrow_ ? 1 : 4; float cell = narrow_ ? 36 : (wide - 16 - 6 * 3) / 4; for (; i < n && m_.tabs[i].pinned; i++) lines_.push_back({ Line::Pin, i, 8 + (i % across) * (cell + 6), y + (i / across) * 40, cell, 34 }); if (i) y += (float)((i + across - 1) / across) * 40 + 6;
    for (; i < n; i++) {
        const BarGroup* g = nullptr; for (auto& k : m_.groups) if (i >= k.first && i < k.first + k.count) g = &k;
        if (g && g->first == i) { y += 4; lines_.push_back({ Line::Group, (int)(g - m_.groups.data()), 8, y, wide - 16, 24 }); y += 27; } if (g && g->folded) continue;
        float in = g && !narrow_ ? 10.f : 0; lines_.push_back({ Line::Tab, i, 8 + in, y, wide - 16 - in, 32 }); y += 35; if (g && i + 1 == g->first + g->count) y += 5;
    }
    lines_.push_back({ Line::Add, 0, 8, y, wide - 16, 32 }); all_ = y + 40; float room = r.bottom / s - kFoot; scroll_ = std::clamp(scroll_, 0.f, (std::max)(0.f, all_ - room));
}
void SideTabs::show(int tab) { RECT r; if (!h_) return; GetClientRect(h_, &r); float room = r.bottom / scaleOf(h_) - kFoot; if (room < 60) return; for (auto& l : lines_) if ((l.kind == Line::Tab || l.kind == Line::Pin) && l.at == tab) { if (l.y - 8 < scroll_) scroll_ = l.y - 8; else if (l.y + l.h + 8 > scroll_ + room) scroll_ = l.y + l.h + 8 - room; } }
int SideTabs::hit(float x, float y, int* part) const {
    if (part) *part = 0; RECT r; GetClientRect(h_, &r); if (y >= r.bottom / scaleOf(h_) - kFoot) return kFootLine; y += scroll_;
    for (int i = 0; i < (int)lines_.size(); i++) { auto& l = lines_[i]; if (x < l.x || x >= l.x + l.w || y < l.y || y >= l.y + l.h) continue; if (part && l.kind == Line::Tab && !narrow_) { if (x >= l.x + l.w - 27) *part = 1; else if (m_.tabs[l.at].sound && x >= l.x + l.w - 51) *part = 2; } return i; } return -1;
}
void SideTabs::paint() {
    Canvas c(h_); auto& t = theme(); c.clear(t.bar); float foot = c.height() - kFoot; c.clip(0, 0, c.width(), foot);
    for (int i = 0; i < (int)lines_.size(); i++) {
        auto& l = lines_[i]; float y = l.y - scroll_; if (y + l.h < 0 || y > foot) continue; bool h = hot_ == i && !moving_;
        if (l.kind == Line::Add) { if (h) c.box(l.x, y, l.w, l.h, t.hover, 7); c.icon(0xE710, l.x + (narrow_ ? (l.w - 16) / 2 : 9), y, 16, l.h, t.dim, 12); if (!narrow_) c.text(L"New tab", l.x + 34, y, l.w - 40, l.h, t.dim); continue; }
        if (l.kind == Line::Group) { auto& g = m_.groups[l.at]; std::wstring n = g.name.empty() ? std::to_wstring(g.count) : narrow_ ? g.name.substr(0, 1) : g.name + (g.folded ? L"  " + std::to_wstring(g.count) : L""); float w = narrow_ ? l.w : (std::min)(l.w, Canvas::measure(n, { 12, true }) + 22); c.box(l.x, y + 1, w, 22, groupColor(g.color), 6, h ? .85f : 1); c.text(n, l.x + 4, y + 1, w - 8, 22, groupInk(), { 12, true, Align::Center }); continue; }
        auto& b = m_.tabs[l.at]; bool on = l.at == m_.active, held = moving_ && (down_ == i || (b.join && down_ >= 0 && down_ < (int)lines_.size() && lines_[down_].kind == Line::Tab && lines_[down_].at == l.at + (b.join == 1 ? 1 : -1))); float o = b.asleep && !on ? .5f : held ? .4f : 1;
        const bool one = b.join && l.kind == Line::Tab; if (one) { bool pairOn = on || b.beside; if (pairOn || h) c.box(l.x, b.join == 1 ? y : y - 3, l.w, l.h + 3, on ? t.tab : t.hover, 7, on ? 1.f : .6f); if (b.join == 2) { c.ring(l.x, y - 35, l.w, l.h + 35, pairOn ? t.strong : t.edge, 7, 1); c.line(l.x + 10, y - 1.5f, l.x + l.w - 10, y - 1.5f, t.edge); } }
        else if (on || b.beside) { c.box(l.x, y, l.w, l.h, t.tab, 7); c.ring(l.x, y, l.w, l.h, on ? t.strong : t.edge, 7, 1); } else if (h || l.kind == Line::Pin) c.box(l.x, y, l.w, l.h, t.hover, 7, h ? 1 : .55f);
        const int look = b.secret ? privateLook() : 2; const bool night = b.secret && look == 0; const auto& ink = night ? t.privText : t.text; const auto& soft = night ? t.privDim : t.dim; const auto& under = night ? h && !on ? t.privHover : t.priv : on ? t.tab : h ? t.hover : t.bar; const auto& press = night ? t.white : t.line; const float lit = night ? .2f : 1;
        if (night) c.box(l.x, y, l.w, l.h, under, 7); if (b.secret && look < 2) c.dash(l.x, y, l.w, l.h, look ? t.strong : t.privLine, 7, look ? 1.5f : 1);
        const bool tied = b.apart || (b.join && l.kind == Line::Pin); if (tied && (on || b.beside)) c.ring(l.x, y, l.w, l.h, t.accent, 7, 1.5f);
        for (auto& g : m_.groups) if (l.kind == Line::Tab && !narrow_ && l.at >= g.first && l.at < g.first + g.count) c.box(l.x - 6, y - 2, 2, l.h + 4, groupColor(g.color), 1);
        float x = l.kind == Line::Pin || narrow_ ? l.x + (l.w - 16) / 2 : l.x + 9, m = y + (l.h - 16) / 2;
        const bool thin = l.kind == Line::Pin || narrow_, only = b.secret && (thin || b.url.empty() || startsWith(b.url, L"peek://private")); if (b.secret) { c.mask(x - .5f, m - .5f, 17, ink); if (!only) x += 23; }
        if (only) { } else if (b.loading) c.icon(0xF16A, x, m, 16, 16, t.accent, 12); else if (b.icon) c.picture(b.icon, x, m, 16, o); else if (b.url.empty()) c.icon(0xE710, x, m, 16, 16, t.dim, 10); else { auto n = b.title.empty() ? b.address : b.title; c.box(x, m, 16, 16, letterColor(b.address), 3, o); c.text(std::wstring(1, n.empty() ? L'?' : (wchar_t)towupper(n[0])), x, m, 16, 16, t.white, { 10, true, Align::Center }); }
        if (b.bolt && l.kind == Line::Tab && !narrow_) { c.box(x + 9, m + 8, 11, 12, on ? t.tab : h ? t.hover : t.bar, 3); c.icon(0xE945, x + 9, m + 8, 11, 12, t.accent, 10); }
        if (tied && !b.sound && !b.priv) { c.box(x + 8, m + 8, 13, 12, t.bar, 3); c.icon(0xE89F, x + 8, m + 8, 13, 12, t.accent, 10); }
        if (l.kind == Line::Pin || narrow_) { if (b.sound) { c.box(x + 8, m + 8, 13, 12, night ? under : t.bar, 3); c.icon(b.sound == 2 ? 0xE74F : 0xE767, x + 8, m + 8, 13, 12, ink, 10); } else if (b.priv && !b.secret) { c.box(x + 8, m + 8, 13, 12, t.bar, 3); c.icon(0xE72E, x + 8, m + 8, 13, 12, agentColor(1), 9); } continue; }
        float right = l.x + l.w - 8; if (h || on) { bool k = h && part_ == 1; if (k) c.box(l.x + l.w - 26, y + 6, 20, 20, press, 4, lit); c.icon(0xE8BB, l.x + l.w - 26, y + 6, 20, 20, k ? ink : soft, 9); } if (h || on || b.sound) right = l.x + l.w - 28;
        if (b.sound) { bool k = h && part_ == 2; if (k) c.box(l.x + l.w - 49, y + 6, 20, 20, press, 4, lit); c.icon(b.sound == 2 ? 0xE74F : 0xE767, l.x + l.w - 49, y + 6, 20, 20, b.sound == 2 ? soft : ink, 12); right -= 22; } else if (b.priv && !b.secret) { c.icon(0xE72E, right - 16, y, 14, l.h, agentColor(1), 11.f); right -= 18; }
        c.text(b.title.empty() ? b.address : b.title, x + 25, y, right - x - 25, l.h, on ? ink : soft, {}, o);
    }
    if (moving_ && drop_ >= 0) c.box(10, dropY_ - scroll_ - 1, c.width() - 20, 2, t.accent, 1);
    c.unclip(); c.line(0, foot, c.width(), foot, t.line); if (hot_ == kFootLine) c.box(8, foot + 4, c.width() - 16, 30, t.hover, 7); c.icon(narrow_ ? 0xE76C : 0xE76B, narrow_ ? (c.width() - 16) / 2 : 17, foot + 4, 16, 30, t.dim, 11); if (!narrow_) c.text(L"Make it narrow", 42, foot + 4, c.width() - 50, 30, t.dim); c.line(c.width() - .5f, 0, c.width() - .5f, c.height(), t.line);
}
// Where the held tab would land: between the two rows nearest to the mouse.
void SideTabs::find(float y) {
    y += scroll_; drop_ = -1; int held = lines_[down_].at; bool pin = m_.tabs[held].pinned; float best = 1e9f; auto offer = [&](float at, int to, int group) { float d = std::abs(at - y); if (d < best) { best = d; drop_ = to; dropY_ = at; dropGroup_ = group; } };
    for (auto& l : lines_) { if (l.kind == Line::Pin && pin) { offer(l.y - 3, l.at, 0); offer(l.y + l.h + 3, l.at + 1, 0); } if (pin) continue; int g = 0; if (l.kind == Line::Tab) for (auto& k : m_.groups) if (l.at >= k.first && l.at < k.first + k.count) g = k.id;
        if (l.kind == Line::Tab) { offer(l.y - 1.5f, l.at, g); offer(l.y + l.h + 1.5f, l.at + 1, g); } else if (l.kind == Line::Add) offer(l.y - 1, (int)m_.tabs.size(), 0); else if (l.kind == Line::Group) offer(l.y - 3, m_.groups[l.at].first, 0); }
}
void SideTabs::end(bool drop, POINT screen) {
    if (down_ < 0) return; int line = down_, to = drop_, group = dropGroup_; bool was = moving_; down_ = drop_ = -1; moving_ = false; if (GetCapture() == h_) ReleaseCapture(); InvalidateRect(h_, nullptr, FALSE); if (!was) return; RECT r; GetWindowRect(h_, &r);
    int tab = line < (int)lines_.size() ? lines_[line].at : -1; if (!drop || tab < 0) { if (cancelled) cancelled(); return; } if (PtInRect(&r, screen)) { if (cancelled) cancelled(); if (to >= 0 && move) move(tab, to, group); } else if (away) away(tab, screen, true);
}
void SideTabs::tell(int i) {
    std::wstring s; if (i == kFootLine) s = narrow_ ? L"Show the tabs' names" : L""; else if (i >= 0) { auto& l = lines_[i]; if (l.kind == Line::Add) s = withKeys(L"New tab", L"newtab"); else if (l.kind == Line::Group) s = m_.groups[l.at].name; else { auto& b = m_.tabs[l.at]; s = part_ == 1 ? L"Close tab" : part_ == 2 ? (b.sound == 2 ? L"Unmute tab" : L"Mute tab") : b.title + (b.url.empty() ? L"" : L"\n" + b.url.substr(0, 300)) + (b.asleep ? L"\nAsleep, wakes when clicked" : L""); } }
    if (s == said_) return; said_ = s; TOOLINFOW t{ sizeof t }; t.hwnd = h_; t.uId = 1; t.lpszText = said_.data(); SendMessageW(tip_, TTM_POP, 0, 0); SendMessageW(tip_, TTM_UPDATETIPTEXTW, 0, (LPARAM)&t);
}
LRESULT SideTabs::on(UINT m, WPARAM w, LPARAM l) {
    float s = scaleOf(h_), x = GET_X_LPARAM(l) / s, y = GET_Y_LPARAM(l) / s; POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }, at = p; ClientToScreen(h_, &at);
    switch (m) {
    case WM_PAINT: paint(); return 0; case WM_ERASEBKGND: return 1; case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SIZE: { place(); TOOLINFOW t{ sizeof t }; t.hwnd = h_; t.uId = 1; GetClientRect(h_, &t.rect); SendMessageW(tip_, TTM_NEWTOOLRECTW, 0, (LPARAM)&t); InvalidateRect(h_, nullptr, FALSE); return 0; }
    case WM_MOUSEWHEEL: scroll_ -= GET_WHEEL_DELTA_WPARAM(w) / 120.f * 70; place(); InvalidateRect(h_, nullptr, FALSE); return 0;
    case WM_MOUSEMOVE: {
        if (down_ >= 0 && !(w & MK_LBUTTON)) end(false, at);
        if (down_ >= 0 && down_ < (int)lines_.size() && (lines_[down_].kind == Line::Tab || lines_[down_].kind == Line::Pin)) { if (!moving_ && (std::abs(p.x - from_.x) > 5 * s || std::abs(p.y - from_.y) > 5 * s)) moving_ = true;
            if (moving_) { RECT r; GetClientRect(h_, &r); if (PtInRect(&r, p)) { if (cancelled) cancelled(); if (y < 20) scroll_ -= 12; else if (y > r.bottom / s - kFoot - 20) scroll_ += 12; place(); find(y); } else { drop_ = -1; if (away) away(lines_[down_].at, at, false); } InvalidateRect(h_, nullptr, FALSE); return 0; } }
        int k = 0, i = hit(x, y, &k); if (i != hot_ || k != part_) { hot_ = i; part_ = k; tell(i); InvalidateRect(h_, nullptr, FALSE); } if (!tracking_) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h_, 0 }; tracking_ = TrackMouseEvent(&t); } return 0; }
    case WM_MOUSELEAVE: tracking_ = false; hot_ = -1; part_ = 0; InvalidateRect(h_, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: { int k = 0, i = hit(x, y, &k); if (i == kFootLine) { if (resize) resize(); return 0; } if (i < 0) return 0; auto z = lines_[i]; if (z.kind == Line::Add) { if (add) add(); } else if (z.kind == Line::Group) { if (fold) fold(m_.groups[z.at].id); } else if (k == 1) { if (close) close(z.at); } else if (k == 2) { if (sound) sound(z.at); } else { from_ = p; down_ = i; SetCapture(h_); if (pick) pick(z.at); } return 0; }
    case WM_LBUTTONUP: end(true, at); return 0; case WM_CAPTURECHANGED: if ((HWND)l != h_) end(false, at); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) end(false, at); return 0;
    case WM_MBUTTONUP: { int i = hit(x, y); if (i >= 0 && (lines_[i].kind == Line::Tab || lines_[i].kind == Line::Pin) && close) close(lines_[i].at); return 0; }
    case WM_RBUTTONUP: { int i = hit(x, y); if (i < 0) return 0; auto z = lines_[i]; if (z.kind == Line::Group) { if (groupMenu) groupMenu(m_.groups[z.at].id, at); } else if (z.kind != Line::Add && menu) menu(z.at, at); return 0; }
    } return DefWindowProcW(h_, m, w, l);
}
LRESULT CALLBACK SideTabs::proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_NCCREATE) { auto* b = (SideTabs*)((CREATESTRUCTW*)l)->lpCreateParams; b->h_ = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)b); } auto* b = (SideTabs*)GetWindowLongPtrW(h, GWLP_USERDATA); if (m == WM_NCDESTROY && b) { b->h_ = nullptr; SetWindowLongPtrW(h, GWLP_USERDATA, 0); } return b && b->h_ ? b->on(m, w, l) : DefWindowProcW(h, m, w, l); }
