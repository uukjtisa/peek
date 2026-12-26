#include "ui/group_card.h"
#include "ui/theme.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>

namespace {
constexpr float kWide = 268, kRow = 32, kTop = 92;
struct Open { HWND h = nullptr, owner = nullptr, base = nullptr, edit = nullptr; HFONT font = nullptr; HBRUSH back = nullptr; GroupCard c; int hot = -1; } o;   // hot: 0-7 a colour, 100+ a row. owner: the list it stands beside, or `base`, the window
float rowTop(int i) { float y = kTop; for (int k = 0; k < i; k++) y += o.c.rows[k].id ? kRow : 9; return y; }
int at(float x, float y) {
    if (y >= 52 && y < 84) { int i = (int)((x - 14) / 30); if (x >= 14 && i < kGroupColors) return i; }
    for (int i = 0; i < (int)o.c.rows.size(); i++) if (o.c.rows[i].id && !o.c.rows[i].off && y >= rowTop(i) && y < rowTop(i) + kRow && x >= 4 && x < kWide - 4) return 100 + i;
    return -1;
}
void shut(HWND to = nullptr) { if (!o.h) return; auto k = o; o = {}; DestroyWindow(k.h); DeleteObject(k.font); DeleteObject(k.back); menuGuestGone(k.h, to); }
void choose(int i) { auto pick = o.c.pick; int id = o.c.rows[i].id; HWND base = o.base; shut(); closeMenu(); SetForegroundWindow(base); if (pick) pick(id); }
LRESULT CALLBACK editProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (m == WM_KEYDOWN && (w == VK_RETURN || w == VK_ESCAPE)) { HWND owner = o.owner; shut(owner); SetForegroundWindow(owner); SetFocus(owner); return 0; }
    if (m == WM_CHAR && (w == L'\r' || w == 27 || w == L'\t')) return 0;
    if (m == WM_KEYDOWN && (w == VK_DOWN || w == VK_UP)) {   // the arrows walk the rows, Enter is the name's
        int n = (int)o.c.rows.size(), i = o.hot >= 100 ? o.hot - 100 : w == VK_DOWN ? -1 : n; do i += w == VK_DOWN ? 1 : -1; while (i >= 0 && i < n && (!o.c.rows[i].id || o.c.rows[i].off)); if (i >= 0 && i < n) { o.hot = 100 + i; SetFocus(o.h); InvalidateRect(o.h, nullptr, FALSE); } return 0;
    }
    return DefSubclassProc(h, m, w, l);
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (h != o.h) return DefWindowProcW(h, m, w, l);
    float s = scaleOf(h);
    switch (m) {
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) PostMessageW(h, WM_APP, 0, l); return 0;
    case WM_APP: shut((HWND)l); return 0; case WM_CLOSE: shut(); return 0;
    case WM_COMMAND: if (HIWORD(w) == EN_CHANGE && o.edit && o.c.named) { wchar_t t[64]; GetWindowTextW(o.edit, t, 64); auto f = o.c.named; f(t); } return 0;
    case WM_CTLCOLOREDIT: SetTextColor((HDC)w, gdi(theme().text)); SetBkColor((HDC)w, gdi(theme().hover)); return (LRESULT)o.back;
    case WM_MOUSEMOVE: { int i = at(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); if (i != o.hot) { o.hot = i; InvalidateRect(h, nullptr, FALSE); } return 0; }
    case WM_LBUTTONUP: { int i = at(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); if (i >= 100) choose(i - 100); else if (i >= 0) { o.c.color = i; InvalidateRect(h, nullptr, FALSE); if (o.c.colored) o.c.colored(i); } return 0; }
    case WM_KEYDOWN: if (w == VK_ESCAPE) { HWND owner = o.owner; shut(owner); SetForegroundWindow(owner); SetFocus(owner); } else if (w == VK_RETURN && o.hot >= 100) choose(o.hot - 100); else if (w == VK_DOWN || w == VK_UP) editProc(o.edit, m, w, l, 0, 0); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        Canvas c(h); auto& t = theme(); c.clear(t.pop); c.box(12, 12, kWide - 24, 32, t.hover, 5); c.box(12, 42, kWide - 24, 2, groupColor(o.c.color), 1);
        for (int i = 0; i < kGroupColors; i++) { float x = 14 + 30.f * i; c.box(x + 5, 58, 20, 20, groupColor(i), 10); if (i == o.c.color || i == o.hot) c.ring(x + 1.5f, 54.5f, 27, 27, i == o.c.color ? t.text : t.line, 13.5f, 2); }
        for (int i = 0; i < (int)o.c.rows.size(); i++) {
            auto& r = o.c.rows[i]; float y = rowTop(i); if (!r.id) { c.line(4, y + 4.5f, kWide - 4, y + 4.5f, t.line); continue; }
            if (o.hot == 100 + i) c.box(4, y, kWide - 8, kRow, t.hover, 4); auto& ink = r.off ? t.line : t.text; c.icon(r.icon, 12, y, 20, kRow, ink); c.text(r.text, 40, y, kWide - 52, kRow, ink);
        }
        return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
}
void showGroupCard(HWND owner, POINT at, GroupCard card) {
    static bool once = false; HINSTANCE in = GetModuleHandleW(nullptr); if (!once) { WNDCLASSW k{}; k.lpszClassName = L"PeekGroup"; k.lpfnWndProc = proc; k.hInstance = in; k.hCursor = LoadCursor(nullptr, IDC_ARROW); k.style = CS_DROPSHADOW; RegisterClassW(&k); once = true; }
    shut(); o.c = std::move(card); o.base = owner; float s = scaleOf(owner); int w = (int)(kWide * s), h = (int)((rowTop((int)o.c.rows.size()) + 6) * s);
    HWND host = owner; const bool beside = menuBeside(w, h, host, at); if (!beside) closeMenu(); o.owner = host; MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST), &mi); at.x = std::clamp(at.x, mi.rcWork.left, (std::max)(mi.rcWork.left, mi.rcWork.right - w)); at.y = std::clamp(at.y, mi.rcWork.top, (std::max)(mi.rcWork.top, mi.rcWork.bottom - h));
    o.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekGroup", L"Tab group", WS_POPUP | WS_CLIPCHILDREN, at.x, at.y, w, h, host, nullptr, in, nullptr); if (!o.h) return; if (beside) menuGuest(o.h);
    int round = 2; DwmSetWindowAttribute(o.h, 33, &round, sizeof round); darkFrame(o.h);
    o.font = CreateFontW(-(int)(14 * s + .5f), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Variable Text"); o.back = CreateSolidBrush(gdi(theme().hover));
    HWND e = CreateWindowExW(0, L"EDIT", o.c.name.c_str(), WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, (int)(22 * s), (int)(18 * s), w - (int)(44 * s), (int)(20 * s), o.h, nullptr, in, nullptr);
    SendMessageW(e, EM_SETLIMITTEXT, 60, 0); SendMessageW(e, WM_SETFONT, (WPARAM)o.font, FALSE); SendMessageW(e, EM_SETCUEBANNER, TRUE, (LPARAM)L"Name this group"); SetWindowSubclass(e, editProc, 1, 0); o.edit = e;
    ShowWindow(o.h, SW_SHOW); SetForegroundWindow(o.h); SetFocus(e); SendMessageW(e, EM_SETSEL, 0, -1);
}
