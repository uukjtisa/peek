// What floats above the page: a menu, a yes/no question, a short message, and a card for something that failed.
#pragma once
#include "ui/canvas.h"
#include <functional>

constexpr int kSide = 1000000;
struct Row {
    int id = 0;                 // 0 = separator, -1 = heading
    wchar_t icon = 0;
    std::wstring text, right;
    bool on = false, dim = false, current = false, off = false;   // off: shown, but can't be picked now
    Picture picture;
    wchar_t letter = 0;         // drawn on a coloured square when there is no picture
    std::wstring colorKey;
    wchar_t side = 0; bool sideOn = false;   // a small button at the right end; picking it gives id + kSide
    wchar_t side2 = 0; std::wstring says, says2;   // a second one left of it (id + 2 * kSide), and what each says while the mouse is on it
    int group = -1;             // a tab group's colour, drawn as a dot
};
// `at` is a screen point: the menu's top right corner when `fromRight`, else its top left.
// The menu closes before `pick` runs. `tag` lets a second press on the same button close it.
void showMenu(HWND owner, int tag, POINT at, bool fromRight, float width, std::vector<Row> rows, std::function<void(int)> pick, std::function<void()> gone = {});   // gone: closed without picking anything
void menuRight(std::function<void(int, POINT)> f);   // what a right click on a row of the menu that is open does; the menu closes first
bool menuOpen();
bool menuJustClosed(int tag);
void closeMenu();
void ask(HWND owner, const std::wstring& title, const std::wstring& body, const std::wstring& verb, std::function<void()> yes);
// Stays until it is closed, in the window's lower right corner, and never takes the keyboard. `pick` gets the button.
void card(HWND owner, const std::wstring& title, const std::wstring& body, std::vector<std::wstring> buttons, std::function<void(int)> pick, bool good = false, std::function<void()> gone = {});   // good: news, not a failure. gone: closed without an answer, by the user or by another card
void suggest(HWND owner, RECT box, std::vector<Row> rows, std::function<void(int)> pick, float most = 420); void endSuggest(); bool suggestKey(UINT vk);   // Up, Down and Enter, while something else has the keyboard. True when the list took it
// under a box on the page; the page keeps the keyboard
void closeCard(); POINT cardCorner();      // its lower right corner
void placeCard(HWND owner);   // after its window moved
void hint(HWND owner, const std::wstring& text, float top);
