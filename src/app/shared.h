// What every Peek window shares: one engine, one set of extensions, one memory of tabs and pages.
#pragma once
#include "app/store.h"
#include "browser/engine.h"
#include "browser/extensions.h"
#include "app/tab_drag.h"
#include <memory>
#include <vector>

class Window;
// Other launches send this to the hub window (WM_COPYDATA). Lines: "phone", "reload", "ext <folder>", "open <url>".
constexpr ULONG_PTR kOpenMessage = 0x5045454B;

struct Shared {
    HWND hub = nullptr;                    // never shown: takes messages from other launches and outlives any window
    std::wstring windowClass, data;
    Engine engine; Extensions ext; Store store; TabDrag drag;
    std::vector<std::unique_ptr<Window>> windows; Window* last = nullptr;   // last: the one used most recently
    std::vector<Page> closed; std::vector<std::wstring> pendingExt;
    bool starting = false; int downloads = 0;
    int engineRun = 0;                     // every tab reports a dead engine; only the first report for a run counts
    ULONGLONG sleepMs = 5 * 60 * 1000, dropMs = 10 * 60 * 1000;

    bool begin(const std::wstring& cls, const std::wstring& data, const std::vector<std::wstring>& open, bool phone, const std::wstring& extension);
    bool translate(MSG& m);
    Window* open(const RECT* at);          // a new, empty, hidden window
    void startEngine();
    void attachExtensions(ICoreWebView2* v);
    void hookExtensions();
    void lookForUpdates(bool now = false);
    void receive(const std::wstring& message);
    Window* openUrl(const std::wstring& url, bool reload);   // brings an open page forward instead of opening it twice
    void refreshAll();
    // Something failed: logs it with Peek's state and shows a card. The same kind shows once a minute at most.
    void failed(const std::string& kind, const std::wstring& title, const std::wstring& body, const std::wstring& detail);
    std::wstring state() const;                                  // versions, tabs and memory, no site names
    void copyReport(const std::wstring& run, bool names);
    void showLog(const std::wstring& run, const Tab* to);
    std::map<std::string, ULONGLONG> failedAt;
    void serve(ICoreWebView2WebResourceRequestedEventArgs* a);   // peek:// pages
    void tellPages(const Tab* only = nullptr);                   // their current data
    void extensionSays(const std::wstring& news);                // "tab?u=..." or "behind?u=...", see Extensions::bridge
    bool takeBehind(const std::wstring& url);                    // should this new tab open behind the current one?
    std::vector<std::pair<std::wstring, ULONGLONG>> behind;
    void saveAll();
    void closed_(Window* w);               // its HWND is gone
    static LRESULT CALLBACK hubProc(HWND, UINT, WPARAM, LPARAM);
};
enum HubMessage { kStoreDone = WM_APP + 1, kEngineGone, kWindowGone };
