// "Teach the shield": a panel at the right side of a window that shows what is on the page in front, and what to do about it.
// It draws nothing itself: peek://teach/ does. What it finds comes from Xray, what is tried and kept is the shield's (shield_teach).
#pragma once
#include "app/xray.h"
#include "browser/engine.h"
#include "shield/fixes.h"
#include <map>

class Window; using TabRef = std::shared_ptr<Tab>;
class TeachPane {
public:
    explicit TeachPane(Shared& s) : s_(s) {}
    void open(Window* w); void shut(); void end(); void gone(const Window* w);
    float dock(const Window* w) const; void place(Window* w);
    bool on(const TabRef& t) const; void picked(const TabRef& t, const Under& u); void size(const TabRef& t, int by); void pointing(const TabRef& t, bool on);   // from the page the user points at
    void turned(Window* w); void loaded(const TabRef& t); void tell();        // another tab came to the front, a page is there, something was taught
private:
    Shared& s_; HWND h_ = nullptr; ComPtr<ICoreWebView2Controller> ctl_; ComPtr<ICoreWebView2> view_; Window* in_ = nullptr; std::weak_ptr<Tab> tab_; bool asked_ = false, ready_ = false, looking_ = false, points_ = false, seen_ = false; int run_ = 0; Survey found_; Under under_; std::map<std::wstring, int> stopped_; std::wstring note_;
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l); void wake(); void look(int wait); void heard(const Json& m); std::wstring json() const; TabRef front() const; bool shows() const { return h_ && IsWindowVisible(h_); } void mark(const TabRef& t, const Thing* k);
};
