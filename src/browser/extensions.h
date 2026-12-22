// Chromium extensions. WebView2 runs them but has no toolbar, so Peek supplies the button, popup and badge.
#pragma once
#include "browser/engine.h"
#include "common/text.h"
#include "ui/canvas.h"
#include <memory>
#include <vector>

struct Extension {
    std::wstring id, folder, about, iconFile, name, popup, options, shortcut, version, access; std::wstring badge; Picture icon;
    bool stale = false;                                       // its copy changed since the engine last loaded it
    bool button = false, tabCapture = false, enabled = true, missing = false;
    ComPtr<ICoreWebView2BrowserExtension> live;
};
// uBlock Origin Lite. Peek installs it by itself and gives it a shield button of its own.
inline const wchar_t* const kBlocker = L"ddkjiahejlhfcafbddmgiahcphecmpfh";
// What a Web Store download came to. `folder` is empty when it failed or was already current.
struct Fetched { std::wstring id, folder; bool update = false; };

class Extensions {
public:
    std::function<void()> changed;
    std::function<void(const std::wstring&)> say;             // short message to the user
    std::function<void(const std::wstring&)> open;            // open a URL in a tab

    void load(const std::wstring& dataFolder);
    std::wstring clickless() const;                           // the extension that captures tab sound
    void attach(HWND owner, Engine* engine, ICoreWebView2* anyView);   // after the first view exists
    bool attached() const { return profile_ != nullptr; }
    static bool describe(const std::wstring& folder, Extension& e);    // reads the manifest
    void add(const std::wstring& folder, bool announce);
    void remove(int i);
    void enable(int i, bool on);
    void press(int i, HWND over, ICoreWebView2* page, const std::wstring& url, POINT anchor);
    int byShortcut(UINT vk) const;                            // _execute_action keys
    const std::wstring& bridge() const { return bridge_; }    // the script itself; extension pages get it too
    const std::wstring& bridgeUrl() const { return bridgeUrl_; }   // where its news goes: https://peek.invalid/<secret>/
    void reload(int i) { if (i >= 0 && i < (int)list_.size() && !list_[i].missing && profile_) addLive(std::wstring(list_[i].folder), true); }
    void refreshBadges(ICoreWebView2* page, const std::wstring& url);
    // Posts a new Fetched*. With `have`, it only downloads when the store has another version.
    void fetchFromStore(HWND notify, UINT message, const std::wstring& id, const std::wstring& have = L"");
    void install(const Fetched& f, bool announce);            // moves a download into place and loads it
    bool fromStore(const Extension& e) const;
    int find(const std::wstring& id) const;

    // The ad blocker. `allowed` is the list of sites it leaves alone.
    bool blocking() const { int i = find(kBlocker); return i >= 0 && list_[i].enabled; }
    const std::vector<std::wstring>& allowed() const { return allowed_; }
    std::wstring allowedBy(const std::wstring& host) const;   // the list entry that covers a site, or empty
    void allow(const std::wstring& host, bool on, std::function<void()> done);
    std::function<void()> blockerSetUp;                       // runs once, after its first setup
    void closePopup();
    void idle();                                              // lets the hidden helper page go when nothing needs it
    void release();                                           // before the window goes, or the engine lingers
    const std::vector<Extension>& all() const { return list_; }
    std::vector<int> buttons() const;
private:
    std::wstring data_; std::vector<Extension> list_; ComPtr<ICoreWebView2Profile7> profile_; HWND owner_ = nullptr; Engine* engine_ = nullptr;
    void save(); void addLive(const std::wstring& folder, bool announce, int tries = 0); bool loading_ = false; std::vector<std::function<void()>> loads_; void nextLoad(); void openPopup(HWND over, const Extension& e, const std::wstring& url, POINT anchor);
    void inWorker(ICoreWebView2* page, std::wstring id, std::wstring script, bool wake, std::function<void(const std::wstring&)> done, int tries = 0);
    void wake(const std::wstring& id); void after(UINT ms, std::function<void()> f);
    void click(ComPtr<ICoreWebView2> page, std::wstring id, std::wstring name, std::wstring url, int tries);
    ComPtr<ICoreWebView2Controller> waker_; std::vector<std::wstring> allowed_; std::vector<std::function<void()>> queue_; std::wstring bridge_, bridgeUrl_; void makeBridge(); std::wstring runFolder(const std::wstring& folder) const; bool prepare(const std::wstring& folder, bool& fresh); bool busy_ = false; ULONGLONG wakerUsed_ = 0;
    void helper(std::function<void(ICoreWebView2*)> f);
    void message(const std::wstring& id, const std::wstring& expression, std::function<void(const Json&)> done);
    void readAllowed(std::function<void()> then); void setUpBlocker();
};
