// The list of downloads under the bar. It opens by itself when one starts, without taking the keyboard, and goes when all are done.
#pragma once
#include "ui/canvas.h"
#include <functional>
#include <windows.h>

enum class SaveAct { Open, Folder, Pause, Resume, Cancel, Again, Review, All };
struct SaveRow {
    std::wstring key, name, line; Picture icon; float share = -1;    // share: how much is here, 0 to 1. -1: no line under it, -2: running, size unknown
    std::vector<SaveAct> acts; bool faint = false;                   // acts: the buttons at its right. Pressing the row itself opens the file
};
void showSavePanel(HWND owner, POINT corner, bool byItself, std::vector<SaveRow> rows, std::function<void(SaveAct, const std::wstring&)> act);   // `corner`: its top right
void updateSavePanel(POINT corner, std::vector<SaveRow> rows, bool busy);
HWND savePanelOwner(); void closeSavePanel(); bool savePanelClosedJustNow();   // owner: null when it is closed
