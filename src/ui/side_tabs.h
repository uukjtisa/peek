// The tabs in a list on the left instead of along the top. It draws the same model as the bar and reports what was pressed.
#pragma once
#include "ui/bar.h"

class SideTabs {
public:
    static constexpr float kWide = 236, kNarrow = 52;
    std::function<void(int)> pick, close, sound; std::function<void(int, POINT)> menu; std::function<void(int, POINT)> groupMenu; std::function<void(int id)> fold; std::function<void()> add, resize;   // resize: wide or narrow
    std::function<void(int from, int to, int group)> move;                                 // to: before which tab; group: the one it lands in
    std::function<bool(int tab, POINT screen, bool drop)> away;                             // held outside the list. True: the page shows where it would go
    std::function<void()> cancelled;
    HWND create(HWND parent); HWND hwnd() const { return h_; } void set(const BarModel& m, bool narrow); void show(int tab);   // show: scrolls to it
private:
    struct Line { enum Kind { Pin, Tab, Group, Add } kind; int at; float x, y, w, h; };
    HWND h_ = nullptr; BarModel m_; bool narrow_ = false, tracking_ = false, moving_ = false; std::vector<Line> lines_; float all_ = 0, scroll_ = 0; int hot_ = -1, part_ = 0, down_ = -1, drop_ = -1, dropGroup_ = 0; POINT from_{}; float dropY_ = 0;
    HWND tip_ = nullptr; std::wstring said_;
    void place(); int hit(float x, float y, int* part = nullptr) const; void paint(); void find(float y); void end(bool drop, POINT screen); void tell(int i); LRESULT on(UINT, WPARAM, LPARAM); static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
};
