// The list under the button beside the tabs: every tab and group, top to bottom as the bar is left to right.
// It stays open while the window is resized, and marks the tabs that don't fit.
#pragma once
#include "ui/bar.h"

struct TabList {
    std::function<POINT()> corner;                 // where its top right corner goes, on the screen
    std::function<void(int)> pick, close, fold;    // a tab, a tab, a group's id
    std::function<void(int, int, int)> moveTab;    // from, to, and the id of the group it joins (0: none)
    std::function<void(int, int)> moveGroup;       // a group's id, and the place of its first tab among the others
    std::function<void()> closed;
};
void openTabList(HWND owner, const Bar& bar, TabList calls);
void updateTabList(HWND owner);                    // the bar changed or moved
bool tabListOpen(HWND owner);
void closeTabList();
