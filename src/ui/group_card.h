// The card for one tab group: its name, its colour and what can be done with it.
#pragma once
#include "ui/flyout.h"

struct GroupCard {
    std::wstring name; int color = 0; std::vector<Row> rows;
    std::function<void(const std::wstring&)> named;   // at every keystroke
    std::function<void(int)> colored, pick;
};
void showGroupCard(HWND owner, POINT at, GroupCard card);   // `at`: its top left corner
