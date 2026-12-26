// Chromium extensions. WebView2 runs them but has no toolbar, so Peek supplies the button, popup and badge.
#pragma once
#include "browser/engine.h"
#include "browser/site_access.h"
#include "common/text.h"
#include "ui/canvas.h"
#include <memory>
#include <vector>

struct Extension {
    std::wstring id, folder, about, iconFile, name, popup, options, shortcut, version, access, trouble; std::vector<std::wstring> asks; std::wstring badge;   // trouble: why the engine refused it. asks: see asksFor
    Picture icon;
    bool stale = false, lent = false;                         // stale: its copy changed since the engine last loaded it. lent: the folder is another set's, already prepared, and stays as it is
    bool button = false, tabCapture = false, enabled = true, missing = false, pinned = true;   // pinned: has its own button in the bar
    ComPtr<ICoreWebView2BrowserExtension> live;
};
// uBlock Origin Lite. Peek installs it by itself and gives it a shield button of its own.
inline const wchar_t* const kBlocker = L"ddkjiahejlhfcafbddmgiahcphecmpfh";
inline constexpr const wchar_t* kRedDot = L"boecagggcndmfbnfibehpbapanhmgojg";   // Peek's maker's own downloader, a part of its own
inline constexpr const wchar_t* kRedDotVersion = L"1.4.4";
// What a Web Store download came to. `folder` is empty when it failed or was already current.
struct Fetched { std::wstring id, folder; bool update = false; };

class Extensions {
public:
    std::function<void()> changed;
    std::function<void(const std::wstring&)> say;             // short message to the user
    std::function<void(const std::wstring&)> open;            // open a URL in a tab

    void load(const std::wstring& dataFolder);
    std::vector<std::wstring> onlyLists;                       // private tabs: the shield's copy carries just these lists. The engine works through every list it is given, also those that are off
    void borrow(const std::wstring& dataFolder, const Extensions& from, const std::vector<std::wstring>& ids);   // private tabs: some of the other set's, in an engine of their own. Nothing is written down
    void lend(const Extensions& from, const std::wstring& id); void giveBack(int i);   // one more, or one less, while it runs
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
    std::wstring bridgeMark() const { auto i = bridgeUrl_.find(L'/', 8); return i == std::wstring::npos ? L"" : bridgeUrl_.substr(i); }   // where its news goes on Peek's own door (app/ear): /<secret>/
    int door = 0;                                              // that door's number, set before load()
    void reload(int i) { if (i >= 0 && i < (int)list_.size() && !list_[i].missing && profile_) addLive(std::wstring(list_[i].folder), true); }
    void refreshBadges(ICoreWebView2* page, const std::wstring& url);
    // Posts a new Fetched*. With `have`, it only downloads when the store has another version.
    void fetchBuiltIn(HWND notify, UINT message, const std::wstring& id, std::string packed, bool update);   // unpacks one that comes with Peek
    void fetchFromStore(HWND notify, UINT message, const std::wstring& id, const std::wstring& have = L"");
    void install(const Fetched& f, bool announce);            // moves a download into place and loads it
    bool fromStore(const Extension& e) const;
    int find(const std::wstring& id) const; void keepInBar(int i, bool on);
    const SiteAccess& how(const Extension& e) const { static const SiteAccess any; auto i = how_.find(lower(e.folder)); return i == how_.end() ? any : i->second; }
    void allow(int i, const SiteAccess& a);   // allow: where it may work; it loads again when that changes
    std::wstring shortcutOf(const Extension& e) const { auto& k = how(e).key; return k == L"none" ? L"" : k.empty() ? e.shortcut : k; }
    void askFirst(bool on); void saveTo(const std::wstring& folder);   // for the downloads extensions start: ask where each goes, and the folder they go under

    // The blocking engine behind the shield. `message` runs a line inside an extension and hands back its answer.
    void message(const std::wstring& id, const std::wstring& expression, std::function<void(const Json&)> done);
    bool blocking() const { int i = find(kBlocker); return i >= 0 && list_[i].enabled; }
    std::function<void(bool first)> blockerReady;            // the blocking engine is loaded
    void closePopup();
    void idle();                                              // lets the hidden helper page go when nothing needs it
    void release();                                           // before the window goes, or the engine lingers
    const std::vector<Extension>& all() const { return list_; }
    std::vector<int> buttons() const;
private:
    std::map<std::wstring, SiteAccess> how_; void saveHow(); void loadHow(); std::function<void()> then_; std::wstring thenFor_;
    std::wstring data_; std::vector<Extension> list_; ComPtr<ICoreWebView2Profile7> profile_; HWND owner_ = nullptr; Engine* engine_ = nullptr;
    bool askFirst_ = false, lent_ = false; Extension lentOne(const Extensions& from, const Extension& e); void save(); void addLive(const std::wstring& folder, bool announce, int tries = 0); bool loading_ = false; std::vector<std::function<void()>> loads_; void nextLoad(); void openPopup(HWND over, const Extension& e, const std::wstring& url, POINT anchor);
    void inWorker(ICoreWebView2* page, std::wstring id, std::wstring script, bool wake, std::function<void(const std::wstring&)> done, int tries = 0);
    void wake(const std::wstring& id); void after(UINT ms, std::function<void()> f);
    void click(ComPtr<ICoreWebView2> page, std::wstring id, std::wstring name, std::wstring url, int tries);
    ComPtr<ICoreWebView2Controller> waker_; std::vector<std::function<void()>> queue_; std::wstring bridge_, bridgeUrl_; void makeBridge(); std::wstring runFolder(const std::wstring& folder) const; bool prepare(const std::wstring& folder, bool& fresh); bool busy_ = false, retried_ = false; ULONGLONG wakerUsed_ = 0; long long turn_ = 0; std::function<void(bool)> broke_; void watch(ICoreWebView2Controller* c);
    void helper(std::function<void(ICoreWebView2*)> f);
    void dress(const std::wstring& folder, bool& fresh);
};
