// "Peek" in the developer tools (F12): a tab of ours beside the engine's own, to pretend things for testing. No internet, a slow PC, another screen, another clock, and Peek's own pages for when something fails.
// The panel is a small extension that is only loaded once the user opens the developer tools. It reads state.json and gives its orders to a page of the same extension that Peek keeps open out of sight (ear.html). Never by opening an address: with the developer tools in front the engine makes a window of its own for that.
#pragma once
#include "browser/engine.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct Shared; struct Tab; class Window;
struct Pretend {   // what one tab pretends
    int net = -1, cpu = 1; long long clock = 0; bool cache = false, motion = false, contrast = false, print = false, touch = false, js = false, edit = false, outline = false, paint = false, shift = false, fps = false; std::wstring size, theme, zone, lang, script;   // script: the engine's name for the clock's
    bool any() const { return net >= 0 || cpu != 1 || clock || cache || motion || contrast || print || touch || js || edit || outline || paint || shift || fps || !size.empty() || !theme.empty() || !zone.empty() || !lang.empty(); }
};
class Tools {
public:
    explicit Tools(Shared& s) : s_(s) {}
    void begin(); void open(const std::shared_ptr<Tab>& t);                              // begin: the user has used them before, so they are loaded ahead
    void hello(const std::shared_ptr<Tab>& t, const std::wstring& me); void lost();   // lost: the engine went away
    void loaded(const std::shared_ptr<Tab>& t); void made(const std::shared_ptr<Tab>& t);  // a page is there; a tab has a new view
    bool on(int tab) const;
private:
    Shared& s_; ComPtr<ICoreWebView2Controller> ear_; ULONGLONG heard_ = 0; bool listens_ = false, began_ = false, ready_ = false, asked_ = false, cut_ = false, ticking_ = false; int net_ = 0; std::map<int, Pretend> all_; std::map<std::wstring, std::weak_ptr<Tab>> who_; std::vector<std::function<void()>> then_;
    void listen(); void rest(); void order(const std::wstring& query); std::wstring folder() const; void load(std::function<void()> then); void write(); void net(const std::shared_ptr<Tab>& t); void apply(const std::shared_ptr<Tab>& t, const std::wstring& what); void act(const std::shared_ptr<Tab>& t, const std::wstring& what); void normal(const std::shared_ptr<Tab>& t); void tick(); std::vector<std::wstring> says(int tab) const; void everyNet();
};
