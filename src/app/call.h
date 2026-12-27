// Calling an agent: a small window to write to one, with pictures, a cropped piece of the page, or a thing on it the user points at. It floats, or docks at the side of a window.
// What the user writes waits here until the agent takes it: at once when it listens (`peek agent listen`), otherwise with its next command.
#pragma once
#include "browser/engine.h"
#include "ui/canvas.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct Shared; struct Tab; struct Json; class Window;
struct CallPic { int id = 0; std::wstring what, place, element; std::string png; };                    // what: "button “Buy”", a cropped piece, or a picture of the user's
struct CallMsg { bool mine = true, seen = false, told = false; unsigned long long put = 0; std::wstring text; std::vector<CallPic> pics; long long at = 0; };
struct CallMail { std::wstring text; std::vector<std::pair<std::wstring, std::string>> files; };
class Call {
public:
    explicit Call(Shared& s) : s_(s) {}
    void toggle(Window* w, POINT at, bool lone); void shut();                      // lone: from the pill above all windows, so it belongs to no window of Peek
    bool waits(const std::wstring& key) const; CallMail take(const std::wstring& key); void listens(const std::wstring& key, int by); bool calls(const std::wstring& key);   // calls: something is waiting that it wasn't woken for yet   // an agent's side of it
    bool write(const std::wstring& key, const std::wstring& text);   // the user's words from another part of Peek
    bool said(const std::wstring& key, const std::wstring& name, const std::wstring& text);   // true: the user can see it here
    void changed(); void gone(const Window* w); void end();                        // the agents changed; a window closed; the engine or Peek ends
    float dock(const Window* w) const; void place(Window* w); std::string picture(int id) const;
private:
    Shared& s_; HWND h_ = nullptr; ComPtr<ICoreWebView2Controller> ctl_; ComPtr<ICoreWebView2> view_; Window* in_ = nullptr; bool docked_ = false, asked_ = false, lone_ = false, ready_ = false; std::wstring who_, told_; int pics_ = 0; POINT at_{ -1, -1 };
    std::map<std::wstring, std::vector<CallMsg>> talk_; std::map<std::wstring, std::wstring> names_; std::map<std::wstring, int> listens_; std::weak_ptr<Tab> pointing_;
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l); void wake(); void seat(); void heard(const Json& m); std::wstring json() const; void tell(bool all = false); void crop(); void point(); void cancel(); void offer(const CallPic& p); void mode(const wchar_t* m);
    void shoot(const std::shared_ptr<Tab>& t, std::function<void(Picture)> done); Window* window() const; bool shows() const; void choose();
};
