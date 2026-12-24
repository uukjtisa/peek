// Every colour in Peek. Nothing outside theme.cpp may name one.
#pragma once
#include <windows.h>
#include <d2d1.h>
#include <string>

struct Theme {
    bool dark = false;
    D2D1_COLOR_F bar, tab, hover, text, dim, line, edge, strong, accent, pop, around, onAccent, danger, white, black, badge, priv, privHover, privText, privDim, privLine;   // black: the wait before a scene's intro
};
const Theme& theme();
void chooseTheme(int how);                 // 0 like Windows, 1 light, 2 dark
bool refreshTheme();                       // re-reads Windows' light/dark setting; true if it changed
void choosePrivateLook(int look); int privateLook();   // private tabs: 0 dark and dashed, 1 dashed, 2 only the mask. A shape and a darkness, never a colour, so nobody takes one for a group
COLORREF gdi(const D2D1_COLOR_F& c);
D2D1_COLOR_F letterColor(const std::wstring& key);   // steady colour for a page with no icon
constexpr int kGroupColors = 8;
D2D1_COLOR_F groupColor(int i);            // tab groups; readable under groupInk in light and dark
D2D1_COLOR_F groupInk();
D2D1_COLOR_F faceColor(int i);             // profiles
D2D1_COLOR_F agentColor(int state); D2D1_COLOR_F agentInk();   // an agent: 1 working, 2 waiting for the user, 3 full control
void darkFrame(HWND h);                    // window border and shadow follow the theme
