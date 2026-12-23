// Dragging a tab: along its bar, out into a window of its own, and into another window's bar.
#pragma once
#include <windows.h>
#include <memory>
struct Tab; struct Shared; class Window;

class TabDrag {
public:
    explicit TabDrag(Shared& s) : s_(s) {}
    void press(Window* w, int tab, POINT screen, bool wasActive);
    void move(POINT screen);
    void drop(POINT screen);
    void cancel();                         // Esc: back to where it started
    void captureLost(HWND now);
    bool active() const { return moving_; }
    bool pressed() const { return tab_ != nullptr; }
private:
    Shared& s_; std::shared_ptr<Tab> tab_; Window* holder_ = nullptr; Window* from_ = nullptr;
    int fromIndex_ = 0, fromGroup_ = 0; int landing(Window* w, POINT p); POINT start_{}, grip_{}; RECT fromRect_{}; float inTab_ = 0;   // where on the tab it was taken, 96-dpi units
    bool moving_ = false, floating_ = false, wasActive_ = false, switching_ = false, alone_ = false;
    void bring(Window* from, Window* to, int at);   // the held tab, and the other half of its split
    void hold(Window* w); void finish(); void tearOff(POINT p); Window* barUnder(POINT p, bool page = false) const; Window* over_ = nullptr;   // page: the window whose page is there instead. over_: it lights up where the tab would go
    void follow(POINT p);
};
