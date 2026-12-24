// How big the page is shown, under the bar while it changes: the percentage, smaller, bigger, and back to 100%. Never takes the keyboard.
#pragma once
#include <functional>
#include <windows.h>

void showZoomPill(HWND owner, POINT corner, double zoom, bool stay, std::function<void(int)> press);   // corner: its top right. stay: opened from the menu, so it waits longer. press: -1, 1, or 0 for 100%
void closeZoomPill(HWND owner = nullptr);                            // null: whoever has it
