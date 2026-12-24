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
public:
    explicit Saving(Shared& s) : s_(s) {}
    void add(ICoreWebView2DownloadOperation* op, const std::shared_ptr<Saved>& file, const std::shared_ptr<Tab>& tab, std::function<void()> over);
    void pop(Window* w); void press(Window* w); void tick();          // pop: one started, so the list opens by itself. press: the button in the bar
    bool button() const { return !live_.empty(); } std::wstring badge() const, tip() const;
private:
    struct Live { Microsoft::WRL::ComPtr<ICoreWebView2DownloadOperation> op; std::shared_ptr<Saved> file; std::weak_ptr<Tab> tab; std::function<void()> over; long long got = 0, total = -1; double speed = 0; ULONGLONG at = 0, whole = 0, ended = 0; bool paused = false, counted = true; };
    Shared& s_; std::vector<std::shared_ptr<Live>> live_; Window* on_ = nullptr; std::wstring said_;
    Live* of(const std::wstring& path) const; void changed(const std::shared_ptr<Live>& l); std::vector<SaveRow> rows(); void act(SaveAct a, const std::wstring& path); POINT corner(Window* w) const; void read(Live& l); bool held(const Live& l) const;
};
