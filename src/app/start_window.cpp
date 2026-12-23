#include "app/start_window.h"
#include "app/launch.h"
#include "app/owner.h"
#include "browser/address.h"
#include "common/text.h"
#include "ui/theme.h"
#include <windowsx.h>
#include <algorithm>

namespace {
constexpr UINT kDone = WM_APP + 1;   // askOwner's answer
constexpr float kCardW = 156, kCardH = 164, kCardGap = 14, kFoot = 36;
struct Spot { float x, y, w, h; };
struct Asker {
    std::wstring root; Profiles people; std::vector<std::wstring> open; bool phone = false, reload = false, byKey = false;
    const Profile* locked = nullptr; bool yes = false, asking = false;
    HWND h = nullptr; int hot = -1, at = 0; std::vector<Picture> faces; float scale = 0;
    int cards() const { return locked ? 0 : (int)people.all.size(); }
    int count() const { return cards() + (locked ? 1 : 2); }   // the cards, then New profile and Guest, or Unlock
    int across(float w) const { return std::clamp((int)((w - 40 + kCardGap) / (kCardW + kCardGap)), 1, (std::max)(1, cards())); }
    float link() const { return open.empty() || locked ? 0.f : 30.f; }
    Spot spot(int i, float w, float hh) const {
        if (locked) return { w / 2 - 95, hh / 2 + 62, 190, 36 };
        int per = across(w), rows = (cards() + per - 1) / per; float all = 40 + link() + 24 + rows * (kCardH + kCardGap) + 8 + kFoot, top = (std::max)(20.f, (hh - all) / 2) + 40 + link() + 24;
        if (i >= cards()) { float x = w / 2 - 148; return { x + (i - cards()) * 152, top + rows * (kCardH + kCardGap) + 8, 144, kFoot }; }
        int row = i / per, in = (std::min)(per, cards() - row * per); float left = (w - (in * kCardW + (in - 1) * kCardGap)) / 2; return { left + (i % per) * (kCardW + kCardGap), top + row * (kCardH + kCardGap), kCardW, kCardH };
    }
    int hit(POINT p) const { RECT r; GetClientRect(h, &r); float s = scaleOf(h), x = p.x / s, y = p.y / s; for (int i = 0; i < count(); i++) { auto k = spot(i, r.right / s, r.bottom / s); if (x >= k.x && x < k.x + k.w && y >= k.y && y < k.y + k.h) return i; } return -1; }
    void pick(int i) {
        if (i < 0 || i >= count() || asking) return; if (locked) { ask(); return; }
        std::wstring id = i < cards() ? people.all[i].id : kGuest; if (i == cards()) { id = people.find(lastProfile(root)) ? lastProfile(root) : kMain; open.insert(open.begin(), L"peek://settings/?new"); }
        ShowWindow(h, SW_HIDE); if (openPeek(root, id, open, phone, reload)) PostQuitMessage(0); else ShowWindow(h, SW_SHOW);
    }
    void ask() { asking = true; askOwner(h, h, kDone, L"Open the profile " + locked->name, [this](bool ok) { asking = false; if (ok) { yes = true; PostQuitMessage(0); } else InvalidateRect(h, nullptr, FALSE); }); }
    void paint() {
        Canvas c(h); auto& t = theme(); c.clear(t.bar); float w = c.width(), hh = c.height(), s = scaleOf(h);
        if (scale != s) { scale = s; faces.clear(); for (auto& p : locked ? std::vector<Profile>{ *locked } : people.all) faces.push_back(facePicture(faceOf(root, p), (UINT)(68 * s))); }
        if (locked) { auto k = spot(0, w, hh); if (faces[0]) c.picture(faces[0], w / 2 - 34, hh / 2 - 92, 68); c.text(locked->name + L" is locked", 20, hh / 2 - 8, w - 40, 32, t.text, { 22, true, Align::Center }); c.text(L"Windows checks that it's you", 20, hh / 2 + 26, w - 40, 22, t.dim, { 13, false, Align::Center });
            c.box(k.x, k.y, k.w, k.h, t.accent, 6, hot == 0 ? .88f : 1); c.text(L"Unlock", k.x, k.y, k.w, k.h, t.onAccent, { 14, true, Align::Center }); return; }
        float top = spot(0, w, hh).y; c.text(L"Who\u2019s using Peek?", 20, top - 64 - link(), w - 40, 40, t.text, { 26, true, Align::Center });
        if (link()) { auto what = shortAddress(open[0]); if (open.size() > 1) what += L" and " + std::to_wstring(open.size() - 1) + L" more"; c.text(L"Opens " + what, 40, top - 24 - link(), w - 80, 22, t.dim, { 14, false, Align::Center }); }
        for (int i = 0; i < cards(); i++) { auto& p = people.all[i]; auto k = spot(i, w, hh); bool on = hot == i || (byKey && at == i); c.box(k.x, k.y, k.w, k.h, on ? t.hover : t.tab, 12); c.ring(k.x, k.y, k.w, k.h, on ? faceColor(p.color) : t.edge, 12, on ? 2.f : 1.f);
            if (faces[i]) c.picture(faces[i], k.x + (k.w - 68) / 2, k.y + 24, 68); c.text(p.name, k.x + 8, k.y + 102, k.w - 16, 24, t.text, { 14, true, Align::Center }); auto sub = p.lock ? L"Locked" : hubOf(root, p.id) ? L"Open" : L""; c.text(sub, k.x + 8, k.y + 126, k.w - 16, 20, t.dim, { 12, false, Align::Center }); if (i < 9) c.text(std::to_wstring(i + 1), k.x + k.w - 24, k.y + 8, 14, 16, t.dim, { 11, false, Align::Right }); }
        for (int i = cards(); i < count(); i++) { auto k = spot(i, w, hh); bool on = hot == i || (byKey && at == i); if (on) c.box(k.x, k.y, k.w, k.h, t.hover, 6); if (byKey && at == i) c.ring(k.x, k.y, k.w, k.h, t.accent, 6, 2); bool add = i == cards(); auto n = add ? L"New profile" : L"Guest"; float wide = Canvas::measure(n, { 14 }), x = k.x + (k.w - wide - 26) / 2; c.icon(add ? 0xE710 : 0xE77B, x, k.y, 16, k.h, t.text); c.text(n, x + 26, k.y, wide + 4, k.h, t.text, { 14 }); }
    }
    LRESULT on(UINT m, WPARAM w, LPARAM l) {
        switch (m) {
        case WM_PAINT: paint(); return 0; case WM_ERASEBKGND: return 1; case WM_SIZE: InvalidateRect(h, nullptr, FALSE); return 0; case WM_CLOSE: PostQuitMessage(0); return 0;
        case WM_DPICHANGED: { auto* r = (RECT*)l; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
        case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = { (LONG)(380 * scaleOf(h)), (LONG)(400 * scaleOf(h)) }; return 0;
        case WM_SETTINGCHANGE: if (refreshTheme()) { darkFrame(h); InvalidateRect(h, nullptr, FALSE); } return 0;
        case WM_MOUSEMOVE: { int i = hit({ GET_X_LPARAM(l), GET_Y_LPARAM(l) }); TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); if (i != hot || byKey) { hot = i; byKey = false; InvalidateRect(h, nullptr, FALSE); } SetCursor(LoadCursor(nullptr, i >= 0 ? IDC_HAND : IDC_ARROW)); return 0; }
        case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) return TRUE; break; case WM_MOUSELEAVE: hot = -1; InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_LBUTTONUP: pick(hit({ GET_X_LPARAM(l), GET_Y_LPARAM(l) })); return 0;
        case WM_KEYDOWN: {
            if (w == VK_ESCAPE) { PostQuitMessage(0); return 0; } if (w == VK_RETURN || w == VK_SPACE) { pick(at); return 0; } if (!locked && w >= '1' && w <= '9' && (int)(w - '1') < cards()) { pick((int)(w - '1')); return 0; }
            int step = w == VK_TAB ? (GetKeyState(VK_SHIFT) < 0 ? -1 : 1) : w == VK_RIGHT ? 1 : w == VK_LEFT ? -1 : 0; RECT r; GetClientRect(h, &r); int per = across(r.right / scaleOf(h)); if (w == VK_DOWN) step = at < cards() ? (std::min)(per, cards() - at) : 0; if (w == VK_UP) step = at >= per ? -(at >= cards() ? at - cards() + 1 : per) : 0;
            if (step) { at = byKey ? (at + step + count()) % count() : at; byKey = true; InvalidateRect(h, nullptr, FALSE); } return 0; }
        case kDone: { auto* go = (std::function<void()>*)l; (*go)(); delete go; return 0; }
        case WM_COPYDATA: { auto* c = (COPYDATASTRUCT*)l; if (c->dwData != 0x5045454B || c->cbData % 2 || c->cbData > 1 << 20) return FALSE; for (auto& k : split(std::wstring((const wchar_t*)c->lpData, c->cbData / 2), L'\n')) { if (startsWith(k, L"open ") && open.size() < 50) open.push_back(k.substr(5)); else if (k == L"phone") phone = true; else if (k == L"reload") reload = true; }
            if (IsIconic(h)) ShowWindow(h, SW_RESTORE); SetForegroundWindow(h); InvalidateRect(h, nullptr, FALSE); return TRUE; }
        }
        return DefWindowProcW(h, m, w, l);
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_NCCREATE) { auto* a = (Asker*)((CREATESTRUCTW*)l)->lpCreateParams; a->h = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)a); } auto* a = (Asker*)GetWindowLongPtrW(h, GWLP_USERDATA); return a ? a->on(m, w, l) : DefWindowProcW(h, m, w, l); }
    bool show(const std::wstring& cls, float w, float hh) {
        WNDCLASSW k{}; k.lpszClassName = cls.c_str(); k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); k.hIcon = LoadIconW(k.hInstance, MAKEINTRESOURCEW(1)); RegisterClassW(&k);
        POINT p; GetCursorPos(&p); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTOPRIMARY), &mi); auto& a = mi.rcWork;
        CreateWindowExW(0, cls.c_str(), L"Peek", WS_OVERLAPPEDWINDOW, a.left, a.top, 100, 100, nullptr, nullptr, k.hInstance, this); if (!h) return false; darkFrame(h);   // made on that screen first, so its scale is known
        float s = scaleOf(h); int ww = (std::min)((int)(w * s), (int)(a.right - a.left)), t = (std::min)((int)(hh * s), (int)(a.bottom - a.top)); SetWindowPos(h, nullptr, (a.left + a.right - ww) / 2, (a.top + a.bottom - t) / 2, ww, t, SWP_NOZORDER); ShowWindow(h, SW_SHOWNORMAL); SetForegroundWindow(h); return true;
    }
    void loop() { MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m); }
};
void themeOf(const std::wstring& folder) { std::string s; if (readFile(folder + L"\\window.txt", s)) for (auto& l : split(toWide(s), L'\n')) if (startsWith(l, L"theme=")) chooseTheme(_wtoi(l.c_str() + 6)); refreshTheme(); }
}
std::wstring startClass(const std::wstring& root) { return hubClass(root) + L".start"; }
std::wstring lockClass(const std::wstring& root, const std::wstring& id) { return hubClass(profileFolder(root, id)) + L".lock"; }
int runStartWindow(const std::wstring& root, std::vector<std::wstring> open, bool phone, bool reload) {
    Asker a; a.root = root; a.people = loadProfiles(root); a.open = std::move(open); a.phone = phone; a.reload = reload; themeOf(root); prepareSeed(root);
    for (size_t i = 0; i < a.people.all.size(); i++) if (a.people.all[i].id == lastProfile(root)) a.at = (int)i;
    int n = a.cards(), per = (std::min)(n, 4), rows = (n + per - 1) / per; if (!a.show(startClass(root), (std::max)(620.f, 80 + per * (kCardW + kCardGap)), 270 + a.link() + rows * (kCardH + kCardGap))) return 1; a.loop(); return 0;
}
bool unlockProfile(const std::wstring& root, const Profile& p, std::vector<std::wstring>& open) { Asker a; a.open = open; a.root = root; a.locked = &p; themeOf(profileFolder(root, p.id)); if (!a.show(lockClass(root, p.id), 460, 400)) return false; a.ask(); a.loop();   // also when the answer was already there: the loop takes its quit message, or Peek would close on it later
    DestroyWindow(a.h); open = a.open; return a.yes; }
