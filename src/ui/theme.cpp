#include "ui/theme.h"
#include <dwmapi.h>
static D2D1_COLOR_F c(unsigned v) { return D2D1::ColorF(v); }
static Theme make(bool dark) {
    Theme t; t.dark = dark; t.white = c(0xffffff); t.black = c(0); t.danger = c(0xc42b1c); t.badge = c(0xc42b1c); t.privText = c(0xf5f5f5); t.privDim = c(0xa9a9b4);
    if (dark) { t.bar = c(0x202020); t.tab = c(0x353535); t.hover = c(0x303030); t.text = c(0xf5f5f5); t.dim = c(0xaaaaaa); t.line = c(0x3d3d3d); t.edge = c(0x454545); t.strong = c(0x8c8c8c); t.accent = c(0x60cdff); t.pop = c(0x2b2b2b); t.around = c(0x161616); t.onAccent = c(0x003350); t.priv = c(0x08080a); t.privHover = c(0x17171b); t.privLine = c(0xc9c9d2); }
    else { t.bar = c(0xf3f3f3); t.tab = c(0xffffff); t.hover = c(0xe5e5e5); t.text = c(0x1b1b1b); t.dim = c(0x626262); t.line = c(0xd9d9d9); t.edge = c(0xd0d0d0); t.strong = c(0x8a8a8a); t.accent = c(0x005fb8); t.pop = c(0xfcfcfc); t.around = c(0xe4e4e4); t.onAccent = c(0xffffff); t.priv = c(0x1a1a1e); t.privHover = c(0x2c2c33); t.privLine = c(0x9a9aa4); }
    return t;
}
static int chosen = 0, privLook = 0;
void choosePrivateLook(int look) { privLook = look < 0 || look > 2 ? 0 : look; }
int privateLook() { return privLook; }
void chooseTheme(int how) { chosen = how; }
static bool wantsDark() {
    if (chosen) return chosen == 2;
    DWORD v = 1, n = sizeof v;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &n);
    return v == 0;
}
static Theme& current() { static Theme t = make(wantsDark()); return t; }
const Theme& theme() { return current(); }
bool refreshTheme() { bool d = wantsDark(); if (d == current().dark) return false; current() = make(d); return true; }
COLORREF gdi(const D2D1_COLOR_F& k) { return RGB((int)(k.r * 255 + .5f), (int)(k.g * 255 + .5f), (int)(k.b * 255 + .5f)); }
D2D1_COLOR_F letterColor(const std::wstring& key) {
    static const unsigned set[] = { 0x0f766e, 0xb45309, 0x1d4ed8, 0xbe185d, 0x4d7c0f, 0x7e22ce };
    unsigned h = 2166136261u; for (wchar_t w : key) h = (h ^ w) * 16777619u;
    return c(set[h % 6]);
}
D2D1_COLOR_F groupColor(int i) {   // blue, red, amber, green, pink, purple, teal, grey
    static const unsigned light[] = { 0x1a66c9, 0xc4362b, 0x9a6200, 0x1c7c3a, 0xbf2f77, 0x7a3fc7, 0x0f766e, 0x5b6168 }, dark[] = { 0x8ab8ff, 0xff9d94, 0xf7c463, 0x86d79b, 0xff9cc8, 0xc9a4ff, 0x5eead4, 0xc3c7cc };
    return c((theme().dark ? dark : light)[((i % kGroupColors) + kGroupColors) % kGroupColors]);
}
D2D1_COLOR_F groupInk() { return c(theme().dark ? 0x17181a : 0xffffff); }
D2D1_COLOR_F agentColor(int state) { bool d = theme().dark; return c(state == 3 ? (d ? 0xff6b6b : 0xc42b1c) : state == 2 ? (d ? 0xaaaaaa : 0x6b6b6b) : d ? 0xff9d3c : 0xc75f00); }
D2D1_COLOR_F agentInk() { return c(theme().dark ? 0x231300 : 0xffffff); }
void darkFrame(HWND h) {
    BOOL d = theme().dark; DwmSetWindowAttribute(h, 20 /*immersive dark mode*/, &d, sizeof d);
    COLORREF line = gdi(theme().line); DwmSetWindowAttribute(h, 34 /*border colour*/, &line, sizeof line);
}
D2D1_COLOR_F faceColor(int i) {   // profiles; the last one is the guest. The same list is in res/pages/settings.html
    static const unsigned set[] = { 0x0f9d76, 0x2f7fe0, 0xd07a12, 0x7c5cff, 0xe2477f, 0xd9303e, 0xb07800, 0x6b7280 }; return c(set[i & 7]);
}
