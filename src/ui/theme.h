// Every colour in Peek. Nothing outside theme.cpp may name one.
#pragma once
#include <windows.h>
#include <d2d1.h>
#include <string>

struct Theme {
    bool dark = false;
    D2D1_COLOR_F bar, tab, hover, text, dim, line, accent, pop, around, onAccent, danger, white, badge;
};
const Theme& theme();
bool refreshTheme();                       // re-reads Windows' light/dark setting; true if it changed
COLORREF gdi(const D2D1_COLOR_F& c);
D2D1_COLOR_F letterColor(const std::wstring& key);   // steady colour for a page with no icon
void darkFrame(HWND h);                    // window border and shadow follow the theme
