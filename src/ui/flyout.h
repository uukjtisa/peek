// What floats above the page: a menu, a yes/no question, a short message, and a card for something that failed.
#pragma once
#include "ui/canvas.h"
#include <functional>

struct Row {
    int id = 0;                 // 0 = separator, -1 = heading
    wchar_t icon = 0;
    std::wstring text, right;
    bool on = false, dim = false, current = false, off = false;   // off: shown, but can't be picked now
    Picture picture;
    wchar_t letter = 0;         // drawn on a coloured square when there is no picture
    std::wstring colorKey;
};
// `at` is a screen point: the menu's top right corner when `fromRight`, else its top left.
// The menu closes before `pick` runs. `tag` lets a second press on the same button close it.
void showMenu(HWND owner, int tag, POINT at, bool fromRight, float width, std::vector<Row> rows, std::function<void(int)> pick);
bool menuOpen();
bool menuJustClosed(int tag);
void closeMenu();
void ask(HWND owner, const std::wstring& title, const std::wstring& body, const std::wstring& verb, std::function<void()> yes);
// Stays until it is closed, in the window's lower right corner, and never takes the keyboard. `pick` gets the button.
void card(HWND owner, const std::wstring& title, const std::wstring& body, std::vector<std::wstring> buttons, std::function<void(int)> pick);
void placeCard(HWND owner);   // after its window moved
void hint(HWND owner, const std::wstring& text, float top);
