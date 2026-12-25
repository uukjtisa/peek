// Downloads while they run: how far they are, pausing, stopping and going on, and Peek's own list of them under the bar.
#pragma once
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>
#include "app/store.h"
#include <functional>
#include <memory>
#include <vector>

struct Shared; struct Tab; class Window; struct SaveRow; enum class SaveAct;
constexpr UINT_PTR kSavingTimer = 7742;
class Saving {
public: unsigned long long reviewed = 0;   // when the engine's own list was last asked for

    explicit Saving(Shared& s) : s_(s) {}
    void add(ICoreWebView2DownloadOperation* op, const std::shared_ptr<Saved>& file, const std::shared_ptr<Tab>& tab, std::function<void()> over);
    bool busy(const std::shared_ptr<Tab>& t) const; bool hold(const std::shared_ptr<Tab>& t);   // busy: a file from this tab is still coming. hold: the tab closes; its page lives on out of sight until then
    void lost();                                                      // the engine ended, and the downloads with it
    void pop(Window* w); void press(Window* w); void tick();          // pop: one started, so the list opens by itself. press: the button in the bar
    bool button() const { return !live_.empty(); } bool asks() const; float share() const; std::wstring tip() const;   // share: how much of everything is here, 0 to 1; -2 when a size is unknown
private:
    struct Live { Microsoft::WRL::ComPtr<ICoreWebView2DownloadOperation> op; std::shared_ptr<Saved> file; std::weak_ptr<Tab> tab; std::function<void()> over; long long got = 0, total = -1; double speed = 0; ULONGLONG at = 0, whole = 0, ended = 0, grew = 0, told = 0; int want = 0; Microsoft::WRL::ComPtr<ICoreWebView2Controller> ctl; Microsoft::WRL::ComPtr<ICoreWebView2> view; bool paused = false, counted = true; };
    Shared& s_; std::vector<std::shared_ptr<Live>> live_; Window* on_ = nullptr; std::wstring said_;
    // grew: when bytes last came. told, want: a button was pressed, 1 pause, 2 cancel, 3 go on. ctl, view: the page of a closed tab
    Live* of(const std::wstring& path) const; void finish(const std::shared_ptr<Live>& l, int state); void changed(const std::shared_ptr<Live>& l); std::vector<SaveRow> rows(); void act(SaveAct a, const std::wstring& path); POINT corner(Window* w) const; void read(Live& l); bool held(const Live& l) const;
};
