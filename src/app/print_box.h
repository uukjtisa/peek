// Printing: Peek's own window over the page, with every sheet as it will come out. The page inside is res/view/print.js; the PDF viewer has the same one built in.
#pragma once
#include "browser/engine.h"
#include <functional>
#include <memory>
#include <string>

struct Shared; struct Tab; struct Json; class Window;
class PrintBox {
public:
    using TabRef = std::shared_ptr<Tab>;
    explicit PrintBox(Shared& s) : s_(s) {}
    bool open(const TabRef& t); void shut(bool focus = true); void gone(const Tab* t);     // gone: that tab closed, or went to another page
    void place(const Window* w); bool over(const Tab* t) const { return t && tab_.lock().get() == t; }
    void printers(std::function<void(const std::wstring&)> tell) const;                      // asked on another thread: a printer in the network may be slow
    void go(const TabRef& t, ICoreWebView2* v, const Json& o, std::function<void(const std::wstring&)> tell);
    static bool plain(ICoreWebView2* v);                                                     // the engine's own window, for when this one can't help
private:
    Shared& s_; std::weak_ptr<Tab> tab_; HWND in_ = nullptr, host_ = nullptr; ComPtr<ICoreWebView2Controller> ctl_; ComPtr<ICoreWebView2> view_; std::string back_, doc_; int run_ = 0, docs_ = 0;
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
    void wake(const TabRef& t); void heard(const Json& m); void serve(ICoreWebView2WebResourceRequestedEventArgs* a, ICoreWebView2Environment* env); ComPtr<ICoreWebView2PrintSettings> settings(const Tab& t, const Json& o, bool preview) const;
};
