#include "ui/theme.h"
#include <dwmapi.h>
static D2D1_COLOR_F c(unsigned v) { return D2D1::ColorF(v); }
static Theme make(bool dark) {
    Theme t; t.dark = dark; t.white = c(0xffffff); t.danger = c(0xc42b1c); t.badge = c(0xc42b1c);
    if (dark) { t.bar = c(0x202020); t.tab = c(0x353535); t.hover = c(0x303030); t.text = c(0xf5f5f5); t.dim = c(0xaaaaaa); t.line = c(0x3d3d3d); t.accent = c(0x60cdff); t.pop = c(0x2b2b2b); t.around = c(0x161616); t.onAccent = c(0x003350); }
    else { t.bar = c(0xf3f3f3); t.tab = c(0xffffff); t.hover = c(0xe5e5e5); t.text = c(0x1b1b1b); t.dim = c(0x626262); t.line = c(0xd9d9d9); t.accent = c(0x005fb8); t.pop = c(0xfcfcfc); t.around = c(0xe4e4e4); t.onAccent = c(0xffffff); }
    return t;
}
static bool wantsDark() {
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
void darkFrame(HWND h) {
    BOOL d = theme().dark; DwmSetWindowAttribute(h, 20 /*immersive dark mode*/, &d, sizeof d);
    COLORREF line = gdi(theme().line); DwmSetWindowAttribute(h, 34 /*border colour*/, &line, sizeof line);
}
