// What a tab shows while its page isn't there yet: the site's own icon in a turning ring of its own colour. A small window over
// the page's place, so only the ring is drawn again. The page gets ready beside the window, out of sight.
#pragma once
#include "ui/canvas.h"
#include <functional>

struct WaitLook {
    std::wstring name, letter; Picture icon, ghost;   // name: the site. letter: only when it has no icon yet. ghost: its last picture, for a tab that is waking up
    D2D1_COLOR_F color{}; ULONGLONG since = 0; bool operator==(const WaitLook& o) const { return name == o.name && icon == o.icon && ghost == o.ghost && since == o.since; }
};
class WaitPane {
public:
    ~WaitPane() { hide(); }
    void show(HWND parent, HWND under, const RECT& r, const WaitLook& look); void hide();
    bool on() const { return h_ != nullptr; }
    std::function<void(bool again)> pressed;          // Try again, or Stop
private:
    HWND h_ = nullptr; WaitLook k_; float turn_ = 0; int hot_ = 0, told_ = -1; bool calm_ = false;
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l); LRESULT on(UINT m, WPARAM w, LPARAM l);
    void paint(); int seconds() const; int hit(float x, float y) const; RECT ringAt(float grow) const; D2D1_POINT_2F middle() const;
};
D2D1_COLOR_F colorOf(const Picture& icon, const D2D1_COLOR_F& other);   // the strongest colour in a site's icon, light enough to see
