// The bookmarks bar: a second row under the tabs, off until it is switched on. Folders come first and open a list.
#pragma once
#include "ui/canvas.h"
#include <functional>
#include <string>
#include <vector>

struct MarkItem { int id = 0; std::wstring title, url; bool folder = false; Picture icon; bool off = false; };   // off: only behind the dots
class MarksBar {
public:
    static constexpr float kHeight = 30;
    std::function<void(int item, bool newTab)> open; std::function<void(int item, POINT at)> folder, menu; std::function<void(std::vector<int> hidden, POINT at)> rest;
    HWND create(HWND parent); HWND hwnd() const { return h_; } void set(std::vector<MarkItem> items); const std::vector<MarkItem>& items() const { return items_; } size_t shown() const { return spots_.size(); }
private:
    HWND h_ = nullptr; std::vector<MarkItem> items_; int hot_ = -1, down_ = -1; bool tracking_ = false; struct Spot { float x, w; }; std::vector<Spot> spots_; float restAt_ = 0;   // restAt_: where the button for the others is, 0 when all fit
    void place(); int at(float x) const; POINT under(int i) const; void paint(); LRESULT on(UINT, WPARAM, LPARAM); static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
};
