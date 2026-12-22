#include "ui/bar.h"
#include "ui/theme.h"
#include <commctrl.h>
#include <uxtheme.h>
#include <windowsx.h>
#include <algorithm>
#include <cwctype>

HWND Bar::create(HWND parent) {
    WNDCLASSW w{}; w.lpszClassName = L"PeekBar"; w.lpfnWndProc = proc; w.hInstance = GetModuleHandleW(nullptr); w.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&w);
    CreateWindowExW(0, L"PeekBar", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 10, 10, parent, nullptr, w.hInstance, this);
    tip_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, hwnd_, nullptr, w.hInstance, nullptr);
    TOOLINFOW t{ sizeof t }; t.uFlags = TTF_SUBCLASS; t.hwnd = hwnd_; t.uId = 1; t.rect = { 0, 0, 1, 1 }; t.lpszText = (LPWSTR)L"";
    SendMessageW(tip_, TTM_ADDTOOLW, 0, (LPARAM)&t); SendMessageW(tip_, TTM_SETMAXTIPWIDTH, 0, 500);
    return hwnd_;
}
LRESULT CALLBACK Bar::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) { auto* b = (Bar*)((CREATESTRUCTW*)l)->lpCreateParams; b->hwnd_ = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)b); }
    auto* b = (Bar*)GetWindowLongPtrW(h, GWLP_USERDATA);
    return b ? b->on(m, w, l) : DefWindowProcW(h, m, w, l);
}
const bar::Span* Bar::span(Part p, int i) const {
    switch (p) {
    case Part::Back: return &l_.back; case Part::Forward: return &l_.forward; case Part::Reload: return &l_.reload; case Part::AllTabs: return &l_.all; case Part::Add: return &l_.add;
    case Part::Phone: return &l_.phone; case Part::Pin: return &l_.pin; case Part::More: return &l_.more; case Part::Minimise: return &l_.minimise; case Part::Maximise: return &l_.maximise; case Part::Close: return &l_.close;
    case Part::Tab: case Part::CloseTab: case Part::Sound: return i >= 0 && i < (int)l_.tabs.size() ? &l_.tabs[i] : nullptr;
    case Part::Extension: return i >= 0 && i < (int)l_.extensions.size() ? &l_.extensions[i] : nullptr;
    default: return nullptr;
    }
}
Part Bar::hit(POINT pt, int* index) const {
    float s = scaleOf(hwnd_), x = pt.x / s, y = pt.y / s; int dummy; if (!index) index = &dummy; *index = 0;
    if (y < 0 || y >= bar::kHeight) return Part::None;
    if (l_.strip.has(x)) {
        for (int i = 0; i < (int)l_.tabs.size(); i++) if (l_.tabs[i].has(x)) {
            *index = i; auto& t = l_.tabs[i]; if (i < (int)m_.tabs.size() && m_.tabs[i].sound && !(i == m_.active && edit_) && x >= t.x + soundLeft(i) && x < t.x + soundLeft(i) + 21) return Part::Sound;
            return closable(i) && x >= t.x + closeLeft(i) - 1 && x < t.x + t.w - 2 ? Part::CloseTab : Part::Tab;
        }
        return Part::Drag;
    }
    for (auto p : { Part::Back, Part::Forward, Part::Reload, Part::AllTabs, Part::Add, Part::Phone, Part::Pin, Part::More, Part::Minimise, Part::Maximise, Part::Close }) if (span(p, 0)->has(x)) return p;
    for (int i = 0; i < (int)l_.extensions.size(); i++) if (l_.extensions[i].has(x)) { *index = i; return Part::Extension; }
    return Part::Drag;
}
POINT Bar::below(Part p, int i, bool rightEdge) const {
    float s = scaleOf(hwnd_); auto* k = span(p, i); POINT r{ k ? (int)((k->x + (rightEdge ? k->w : 0)) * s) : 0, (int)((bar::kHeight + 2) * s) };
    ClientToScreen(hwnd_, &r); return r;
}
void Bar::relayout(bool keep) {
    RECT r; GetClientRect(hwnd_, &r);
    l_ = bar::arrange(r.right / scaleOf(hwnd_), (int)m_.tabs.size(), m_.active, (int)m_.extensions.size(), keep ? -1 : l_.scroll, held_, (int)std::count_if(m_.tabs.begin(), m_.tabs.end(), [](auto& t) { return t.pinned; }));
    placeEdit(); InvalidateRect(hwnd_, nullptr, FALSE);
}
void Bar::set(BarModel m) {
    if (m.tabs.size() > m_.tabs.size()) held_ = {};
    bool same = m.active == m_.active && m.tabs.size() == m_.tabs.size(); m_ = std::move(m);
    bool busy = std::any_of(m_.tabs.begin(), m_.tabs.end(), [](auto& t) { return t.loading; });
    if (busy) SetTimer(hwnd_, 1, 33, nullptr); else KillTimer(hwnd_, 1);
    relayout(!same);
}
void Bar::flash(int i) { flash_ = i; SetTimer(hwnd_, 2, 900, nullptr); InvalidateRect(hwnd_, nullptr, FALSE); }
void Bar::hoverMaximise(bool on) { if (on) hover(Part::Maximise, 0); else if (hot_ == Part::Maximise) hover(Part::None, 0); }
float Bar::insideTab(int i, POINT p) const { ScreenToClient(hwnd_, &p); return i < (int)l_.tabs.size() ? std::clamp(p.x / scaleOf(hwnd_) - l_.tabs[i].x, 0.f, l_.tabs[i].w) : 0; }
float Bar::tabLeft(POINT p, float in) const { ScreenToClient(hwnd_, &p); return p.x / scaleOf(hwnd_) - in; }
int Bar::slotFor(POINT p, float in, int dragged) const {
    std::vector<float> w; for (auto& t : l_.tabs) w.push_back(t.w);
    return bar::slot(w, dragged, tabLeft(p, in) - l_.strip.x + l_.scroll);
}
void Bar::hold() {
    if (held_.tab > 0 || m_.active >= (int)l_.tabs.size()) return;
    held_.active = l_.tabs[m_.active].w; for (int i = 0; i < (int)l_.tabs.size(); i++) if (i != m_.active && !m_.tabs[i].pinned) { held_.tab = l_.tabs[i].w; break; }
}
void Bar::letGo() {
    if (held_.tab <= 0) return;
    shown_.clear(); for (int k = 0; k < (int)l_.tabs.size() && k < (int)m_.tabs.size(); k++) shown_.push_back({ m_.tabs[k].id, l_.tabs[k].x });
    held_ = {}; relayout(); SetTimer(hwnd_, 3, 10, nullptr);
}
void Bar::drag(int i, float at) {
    if (i < 0 && dragged_ < 0) return;
    if (dragged_ < 0) { shown_.clear(); for (int k = 0; k < (int)l_.tabs.size() && k < (int)m_.tabs.size(); k++) shown_.push_back({ m_.tabs[k].id, l_.tabs[k].x }); hover(Part::None, 0); }
    if (i < 0 && dragged_ < (int)m_.tabs.size()) for (auto& s : shown_) if (s.first == m_.tabs[dragged_].id) s.second = dragLeft_;
    dragged_ = i; dragLeft_ = at; SetTimer(hwnd_, 3, 10, nullptr); InvalidateRect(hwnd_, nullptr, FALSE);
}
float Bar::shownLeft(int i) const {
    if (i == dragged_) return std::clamp(dragLeft_, l_.strip.x, std::max(l_.strip.x, l_.strip.x + l_.strip.w - l_.tabs[i].w));
    for (auto& s : shown_) if (s.first == m_.tabs[i].id) return s.second;
    return l_.tabs[i].x;
}
// Each tab covers a third of the distance home every frame, which eases out by itself.
void Bar::slide() {
    BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0); bool still = true; std::vector<std::pair<const void*, float>> next;
    for (int i = 0; i < (int)l_.tabs.size() && i < (int)m_.tabs.size(); i++) { float x = i == dragged_ ? dragLeft_ : shownLeft(i), d = l_.tabs[i].x - x; if (i != dragged_) { if (!moves || (d < .6f && d > -.6f)) x = l_.tabs[i].x; else { x += d * .33f; still = false; } } next.push_back({ m_.tabs[i].id, x }); }
    shown_ = std::move(next); if (still && dragged_ < 0) { shown_.clear(); KillTimer(hwnd_, 3); } InvalidateRect(hwnd_, nullptr, FALSE);
}
std::wstring Bar::tipFor(Part p, int i) const {
    switch (p) {
    case Part::Back: return L"Back (Alt+Left)"; case Part::Forward: return L"Forward (Alt+Right)";
    case Part::Reload: return m_.active < (int)m_.tabs.size() && m_.tabs[m_.active].loading ? L"Stop (Esc)" : L"Reload (F5)";
    case Part::Tab: if (i < (int)m_.tabs.size()) { auto& t = m_.tabs[i]; return t.title + (t.url.empty() ? L"" : L"\n" + t.url.substr(0, 300)) + (t.asleep ? L"\nAsleep, wakes when clicked" : L""); } break;
    case Part::CloseTab: return i == m_.active ? L"Close tab (Ctrl+W)" : L"Close tab"; case Part::Sound: return i < (int)m_.tabs.size() && m_.tabs[i].sound == 2 ? L"Unmute tab" : L"Mute tab"; case Part::AllTabs: return L"All tabs"; case Part::Add: return L"New tab (Ctrl+T)";
    case Part::Extension: if (i < (int)m_.extensions.size()) return m_.extensions[i].name; break;
    case Part::Phone: return L"Phone size (F8)"; case Part::Pin: return L"Stay on top (F7)"; case Part::More: return L"More";
    default: break;
    }
    return L"";
}
void Bar::hover(Part p, int i) {
    if (p == hot_ && i == hotI_) return;
    hot_ = p; hotI_ = i; InvalidateRect(hwnd_, nullptr, FALSE);
    std::wstring s = tipFor(p, i); TOOLINFOW t{ sizeof t }; t.hwnd = hwnd_; t.uId = 1; t.lpszText = s.data();
    SendMessageW(tip_, TTM_POP, 0, 0); SendMessageW(tip_, TTM_UPDATETIPTEXTW, 0, (LPARAM)&t);
    if (auto* k = span(p, i)) { float d = scaleOf(hwnd_); t.rect = { (int)(k->x * d), 0, (int)((k->x + k->w) * d), (int)(bar::kHeight * d) }; } else t.rect = {};
    SendMessageW(tip_, TTM_NEWTOOLRECTW, 0, (LPARAM)&t);
}
void Bar::paint() {
    Canvas c(hwnd_); auto& t = theme(); c.clear(t.bar); const float y = 4;
    auto button = [&](const bar::Span& s, Part p, wchar_t g, bool on = false, bool off = false) {
        bool h = hot_ == p && !off; if (h || on) c.box(s.x, y, s.w, bar::kButtonH, t.hover, 4);
        c.icon(g, s.x, y, s.w, bar::kButtonH, off ? t.line : on ? t.accent : t.text);
    };
    bool busy = m_.active < (int)m_.tabs.size() && m_.tabs[m_.active].loading;
    button(l_.back, Part::Back, 0xE72B, false, !m_.canBack); button(l_.forward, Part::Forward, 0xE72A, false, !m_.canForward); button(l_.reload, Part::Reload, busy ? 0xE711 : 0xE72C);
    c.clip(l_.strip.x, 0, l_.strip.w, bar::kHeight);
    for (int turn = 0, total = (int)std::min(l_.tabs.size(), m_.tabs.size()); turn <= total; turn++) {
        int i = turn == total ? dragged_ : turn; if (i < 0 || i >= total || (turn < total && i == dragged_)) continue;   // the held tab is drawn last, on top
        bar::Span s = l_.tabs[i]; s.x = shownLeft(i); auto& b = m_.tabs[i]; bool a = i == m_.active, h = (hot_ == Part::Tab || hot_ == Part::CloseTab || hot_ == Part::Sound) && hotI_ == i;
        if (s.x + s.w < l_.strip.x || s.x > l_.strip.x + l_.strip.w) continue;
        if (i == dragged_) c.box(s.x - 2, y, s.w + 4, bar::kButtonH, t.bar);
        if (a) c.box(s.x, y, s.w, bar::kButtonH, t.tab, 4); else if (h) c.box(s.x, y, s.w, bar::kButtonH, t.hover, 4);
        bool slim = !a && s.w < bar::kCloseMin; float x = s.x + (b.pinned && !a ? (s.w - 16) / 2 : slim && h && closable(i) ? 4 : 9), o = b.asleep && !a ? .45f : 1;
        bool heard = b.sound && !(a && edit_), beside = heard && soundLeft(i) > 6;
        if (heard && !beside) { }   // the speaker sits here instead, drawn below
        else if (b.loading) c.spinner(x, y + 6, 16, turn_);
        else if (b.icon) c.picture(b.icon, x, y + 6, 16, o);
        else if (b.url.empty()) c.icon(0xE710, x, y + 6, 16, 16, t.dim, 10);
        else { std::wstring n = b.title.empty() ? b.address : b.title; c.box(x, y + 6, 16, 16, letterColor(b.address), 3, o); c.text(std::wstring(1, n.empty() ? L'?' : (wchar_t)towupper(n[0])), x, y + 6, 16, 16, t.white, { 10, true, Align::Center }); }
        x += 23;
        if (!(a && edit_) && (a || s.w >= bar::kCloseMin + 16)) {
            float right = beside ? s.x + soundLeft(i) - 2 : s.x + s.w - (a || closable(i) ? 28 : 7);
            if (a && b.insecure) { std::wstring n = L"Not secure"; float w = Canvas::measure(n) + 8; c.text(n, x, y, (std::min)(w, right - x), bar::kButtonH, t.danger); x += w; }
            c.text(a ? b.address : b.title.empty() ? b.address : b.title, x, y, right - x, bar::kButtonH, a ? t.text : t.dim, {}, b.asleep && !a ? .6f : 1);
        }
        if (heard) { float bx = s.x + soundLeft(i); bool on = hot_ == Part::Sound && hotI_ == i; if (on) c.box(bx, y + 4, 21, 20, t.line, 3); c.icon(b.sound == 2 ? 0xE74F : 0xE767, bx, y + 4, 21, 20, b.sound == 2 ? t.dim : t.text, 13); }
        if (closable(i) && (!slim || h)) { float bx = s.x + closeLeft(i); bool on = hot_ == Part::CloseTab && hotI_ == i; if (on) c.box(bx, y + 4, 20, 20, t.line, 3); c.icon(0xE8BB, bx, y + 4, 20, 20, on || h ? t.text : t.dim, 9); }
        if ((a && edit_) || flash_ == i) c.ring(s.x, y, s.w, bar::kButtonH, t.accent);
    }
    c.unclip();
    if (l_.overflow) {
        auto& s = l_.all; if (hot_ == Part::AllTabs) c.box(s.x, y, s.w, bar::kButtonH, t.hover, 4);
        c.text(std::to_wstring(m_.tabs.size()), s.x + 2, y, 24, bar::kButtonH, t.text, { 13, false, Align::Right }); c.icon(0xE70D, s.x + 28, y, 12, bar::kButtonH, t.text, 9);
    }
    button(l_.add, Part::Add, 0xE710);
    for (int i = 0; i < (int)l_.extensions.size(); i++) {
        auto& s = l_.extensions[i]; auto& e = m_.extensions[i];
        if (hot_ == Part::Extension && hotI_ == i) c.box(s.x, y, s.w, bar::kButtonH, t.hover, 4);
        if (e.glyph) c.icon(e.glyph, s.x, y, s.w, bar::kButtonH, e.on ? t.accent : t.dim);
        else if (e.icon) c.picture(e.icon, s.x + 8, y + 6, 16);
        else { c.box(s.x + 8, y + 6, 16, 16, letterColor(e.name), 3); c.text(e.name.substr(0, 1), s.x + 8, y + 6, 16, 16, t.white, { 10, true, Align::Center }); }
        if (!e.badge.empty()) { std::wstring b = e.badge.substr(0, 4); float w = (std::max)(12.f, Canvas::measure(b, { 9, true }) + 6); c.box(s.x + s.w - w, y + 15, w, 12, t.badge, 3); c.text(b, s.x + s.w - w, y + 15, w, 12, t.white, { 9, true, Align::Center }); }
    }
    button(l_.phone, Part::Phone, 0xE8EA, m_.phone); button(l_.pin, Part::Pin, m_.pinned ? 0xE840 : 0xE718, m_.pinned); button(l_.more, Part::More, 0xE712);
    auto cap = [&](const bar::Span& s, Part p, wchar_t g) { bool h = hot_ == p, x = p == Part::Close; if (h) c.box(s.x, 0, s.w, bar::kHeight - 1, x ? t.danger : t.hover); c.icon(g, s.x, 0, s.w, bar::kHeight - 1, h && x ? t.white : t.text, 10); };
    cap(l_.minimise, Part::Minimise, 0xE921); cap(l_.maximise, Part::Maximise, m_.maximised ? 0xE923 : 0xE922); cap(l_.close, Part::Close, 0xE8BB);
    c.line(0, bar::kHeight - .5f, c.width(), bar::kHeight - .5f, t.line);
}
void Bar::placeEdit() {
    if (!edit_ || m_.active >= (int)l_.tabs.size()) return;
    float s = scaleOf(hwnd_); auto& t = l_.tabs[m_.active]; float x = t.x + 32, w = t.w - 32 - 28;
    SetWindowPos(edit_, nullptr, (int)(x * s), (int)(9.5f * s), (int)((std::max)(20.f, w) * s), (int)(18 * s), SWP_NOZORDER | SWP_NOACTIVATE);
}
void Bar::edit(const std::wstring& text) {
    if (!edit_) {
        float s = scaleOf(hwnd_); font_ = CreateFontW(-(int)(13 * s + .5f), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Variable Text");
        tabBrush_ = CreateSolidBrush(gdi(theme().tab));
        edit_ = CreateWindowExW(0, L"EDIT", text.c_str(), WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, hwnd_, nullptr, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(edit_, EM_SETLIMITTEXT, 1 << 20, 0); SendMessageW(edit_, WM_SETFONT, (WPARAM)font_, FALSE);
        SetWindowSubclass(edit_, editProc, 1, (DWORD_PTR)this);
    } else SetWindowTextW(edit_, text.c_str());
    placeEdit(); SetFocus(edit_); SendMessageW(edit_, EM_SETSEL, 0, -1); InvalidateRect(hwnd_, nullptr, FALSE);
}
void Bar::stopEdit() {
    if (!edit_) return;
    HWND e = edit_; edit_ = nullptr; DestroyWindow(e); DeleteObject(font_); DeleteObject(tabBrush_); InvalidateRect(hwnd_, nullptr, FALSE);
    if (left) left();
}
LRESULT CALLBACK Bar::editProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref) {
    auto* b = (Bar*)ref;
    if (m == WM_KILLFOCUS && b->edit_ == h) PostMessageW(b->hwnd_, WM_APP, (WPARAM)h, 0);
    if (m == WM_PAINT && !GetWindowTextLengthW(h)) {   // the built-in hint text is too faint on a dark bar
        LRESULT r = DefSubclassProc(h, m, w, l); HDC d = GetDC(h); HGDIOBJ f = SelectObject(d, b->font_); SetBkMode(d, TRANSPARENT); SetTextColor(d, gdi(theme().dim));
        RECT k; GetClientRect(h, &k); k.left += 2; DrawTextW(d, L"Address, file or search", -1, &k, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX); SelectObject(d, f); ReleaseDC(h, d); return r;
    }
    if (m == WM_CHAR && !GetWindowTextLengthW(h)) InvalidateRect(h, nullptr, TRUE);
    if (m == WM_CHAR && (w == L'\r' || w == 27 || w == 1 || w == 127 || w == L'\t')) return 0;
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        bool ctrl = GetKeyState(VK_CONTROL) < 0;
        if (w == VK_ESCAPE) { b->stopEdit(); return 0; }
        if (w == VK_RETURN) { int n = GetWindowTextLengthW(h); std::wstring s(n + 1, 0); GetWindowTextW(h, s.data(), n + 1); s.resize(n); b->stopEdit(); if (b->go) b->go(s); return 0; }
        if (ctrl && w == 'A') { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
        if (b->key && !(ctrl && (w == 'C' || w == 'V' || w == 'X' || w == 'Z')) && b->key((UINT)w)) return 0;
    }
    return DefSubclassProc(h, m, w, l);
}
LRESULT Bar::on(UINT m, WPARAM w, LPARAM l) {
    HWND h = hwnd_; POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; int i = 0;
    switch (m) {
    case WM_APP: if ((HWND)w == edit_) stopEdit(); return 0;
    case WM_NCHITTEST: {
        ScreenToClient(h, &p); Part k = hit(p);
        RECT wr; GetWindowRect(h, &wr); RECT pr; GetClientRect(GetParent(h), &pr);
        bool edge = !IsZoomed(GetParent(h)) && (p.y < 5 * scaleOf(h));
        return edge || k == Part::Drag || k == Part::Maximise || k == Part::None ? HTTRANSPARENT : HTCLIENT; }
    case WM_SETCURSOR: { GetCursorPos(&p); ScreenToClient(h, &p); if (LOWORD(l) == HTCLIENT && (HWND)w == h) { bool text = hit(p, &i) == Part::Tab && i == m_.active; SetCursor(LoadCursor(nullptr, text ? IDC_IBEAM : IDC_ARROW)); return TRUE; } break; }
    case WM_MOUSEMOVE: { KillTimer(h, 4); if (GetCapture() == h && dragMove) { ClientToScreen(h, &p); dragMove(p); return 0; } if (!tracking_) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); tracking_ = true; } Part k = hit(p, &i); hover(k, i); return 0; }
    case WM_MOUSELEAVE: tracking_ = false; if (held_.tab > 0) SetTimer(h, 4, 450, nullptr);   /* a hand may slip off for a moment */ if (hot_ != Part::Maximise) hover(Part::None, 0); return 0;
    case WM_LBUTTONDOWN: down_ = hit(p, &downI_); if (down_ == Part::Tab && press) { bool was = downI_ == m_.active; int at = downI_; down_ = Part::None; if (!was) press(Part::Tab, at); ClientToScreen(h, &p); if (grab) grab(at, p, was); } return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE && GetCapture() == h && dragCancel) dragCancel(); return 0;
    case WM_CAPTURECHANGED: if (dragLost) dragLost((HWND)l); return 0;
    case WM_LBUTTONUP: { if (GetCapture() == h && dragDrop) { ClientToScreen(h, &p); dragDrop(p); return 0; } Part k = hit(p, &i), d = down_; down_ = Part::None; if (k == d && i == downI_ && k != Part::None && press) { if (k == Part::CloseTab) hold(); press(k, i); } return 0; }
    case WM_MBUTTONUP: if (hit(p, &i) == Part::Tab || hit(p, &i) == Part::CloseTab) if (closeTab) { hold(); closeTab(i); } return 0;
    case WM_RBUTTONUP: if (Part k = hit(p, &i); (k == Part::Tab || k == Part::CloseTab || k == Part::Sound) && tabMenu && !(edit_ && i == m_.active)) { ClientToScreen(h, &p); tabMenu(i, p); return 0; } if (hit(p, &i) == Part::Extension && extensionMenu) extensionMenu(i); return 0;
    case WM_MOUSEWHEEL: l_.scroll = std::clamp(l_.scroll - GET_WHEEL_DELTA_WPARAM(w) * .8f, 0.f, l_.scrollMax); relayout(false); return 0;
    case WM_TIMER: if (w == 3) { slide(); return 0; } if (w == 4) { KillTimer(h, 4); letGo(); return 0; } if (w == 1) { turn_ += .042f; if (turn_ > 1) turn_ -= 1; } else { flash_ = -1; KillTimer(h, 2); } InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_CTLCOLOREDIT: SetTextColor((HDC)w, gdi(theme().text)); SetBkColor((HDC)w, gdi(theme().tab)); return (LRESULT)tabBrush_;
    case WM_SIZE: relayout(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: paint(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
