// What every Peek window shares: one engine, one set of extensions, one memory of tabs and pages.
#pragma once
#include "app/timers.h"
#include <set>
#include "app/ear.h"
#include "app/google.h"
#include "app/icons.h"
#include "app/launch.h"
#include "app/decoder.h"
#include "app/viewer.h"
#include "app/store.h"
#include "browser/engine.h"
#include "browser/extensions.h"
#include "app/keeper.h"
#include "app/memory.h"
#include "app/permissions.h"
#include "app/pilot.h"
#include "app/shield.h"
#include "app/monitor.h"
#include "app/optimizer.h"
#include "app/extras.h"
#include "app/import.h"
#include "app/parts.h"
#include "app/priority.h"
#include "app/private_room.h"
#include "app/shortcuts.h"
#include "app/print_box.h"
#include "app/private_tabs.h"
#include "app/call.h"
#include "app/teach_pane.h"
#include "app/makeover.h"
#include "app/tools.h"
#include "app/saving.h"
#include "browser/zoom.h"
#include "app/tab_drag.h"
#include "app/updater.h"
#include <map>
#include <memory>
#include <vector>

class Window; struct Tab;
// Other launches and other profiles send this to the hub window (WM_COPYDATA). Lines: "profiles" (their list changed), "quit", "phone", "reload", "ext <folder>", "open <url>".
constexpr ULONG_PTR kOpenMessage = 0x5045454B;

struct OwnFile { std::wstring file, kind, name; };   // a background of the user's: pic, moves (a GIF) or film
// Why a tab is left alone. Freezing it, letting it go and squeezing its memory all ask Shared::hold, so a new reason is added there once.
enum class Hold { None, Loading, Leaving, Fetching, Player, Sound, Priority, Agent, Game };
std::wstring typedScript(bool searchToo);   // a page's own answer to "is something typed here?", also inside its components. A search box only counts when asked: losing one costs nothing
const wchar_t* holdSays(Hold h);   // for the user, when they asked for it themselves
struct Shared {
    HWND hub = nullptr;                    // never shown: takes messages from other launches and outlives any window
    std::wstring windowClass, data, root, me;   // root: where Peek keeps everything. data: this profile's part of it, `me`
    Profiles people; bool guest() const { return me == kGuest; } const Profile* mine() const { return people.find(me); }   // null for a guest
    Picture mark() const; Picture face(); std::wstring pictureFor; void usePicture(const std::wstring& who, const std::wstring& url); void peopleChanged(bool tell); void wearAll();
    std::wstring peopleJson(); void lookForLinks(std::function<void()> first = {}); std::map<std::wstring, std::pair<bool, bool>> links; ULONGLONG linksAt = 0;   /* links: which profiles have a shortcut on the desktop and in the Start menu. Looking means opening every shortcut there, so a thread does it */ void peopleAsked(Tab* from, const std::wstring& what, const std::wstring& id); void lookForPicture(const std::shared_ptr<Tab>& t); bool pageShortcut(const std::wstring& name, const std::wstring& url);
    bool opensDark() const;   // a new tab begins with a scene's intro, out of black
    ULONGLONG showUntil = 0;   // an intro plays: heavy work, such as making the next tab ready, waits for its end
    int intros = 0;   // new tabs shown since the start, see Window::playIntro
    Engine engine; Extensions ext; Store store; Icons icons; TabDrag drag; Decoder decoder{ *this }; Monitor monitor{ *this }; Optimizer optimizer{ *this }; Updater updater{ *this }; Keeper keeper{ *this }; Memory memory{ *this }; Permissions permissions{ *this }; Shield shield{ *this }; Viewer viewer{ *this }; Google google{ *this }; Pilot pilot{ *this }; Parts parts{ *this }; Importer importer{ *this }; Saving saving{ *this }; Zooms zooms; Extras extras{ *this }; Priority priority{ *this }; void googleChanged(); bool locked = false; Picture startPicture; bool waking = true; std::wstring startFile() const; void forgetStart();   // the home screen as it last looked, shown at the next start until the real one is there   // locked: Windows shows its lock screen
    Ear ear{ *this };   // where extensions tell Peek something
    PrivateRoom room{ *this }; PrivateTabs priv{ *this }; Shortcuts shortcuts{ *this }; PrintBox printBox{ *this }; Call call{ *this }; TeachPane teach{ *this }; Makeovers looks{ *this }; Tools tools{ *this }; Engine& engineFor(const Tab& t); Extensions& extFor(const Tab& t);   // private tabs have an engine and extensions of their own
    bool quiet = false;   // an agent is moving things: no window comes to the front
    std::vector<std::unique_ptr<Window>> windows; Window* last = nullptr, *main = nullptr;   // last: the one used most recently. main: closing it closes Peek; the others are side windows
    std::vector<Closed> closed; std::vector<std::wstring> pendingExt;
    bool starting = false; bool redDotAsked = false; int downloads = 0;
    int engineRun = 0;                     // every tab reports a dead engine; only the first report for a run counts
    ULONGLONG sleepMs = 5 * 60 * 1000, dropMs = 10 * 60 * 1000;

    bool begin(const std::wstring& cls, const std::wstring& data, const std::vector<std::wstring>& open, bool phone, const std::wstring& extension, bool behind = false);
    bool translate(MSG& m);
    Window* open(const RECT* at, bool floating = false);          // a new, empty, hidden window
    void startEngine(); void nameDevTools(ICoreWebView2* v);      // the engine opens that window itself; it gets Peek's name and icon
    void attachExtensions(ICoreWebView2* v);
    void hookExtensions();
    void lookForUpdates(bool now = false);
    void receive(const std::wstring& message);
    Window* openUrl(const std::wstring& url, bool reload, bool outside = false);   // brings an open page forward instead of opening it twice
    void syncGroups();                     // copies the open groups' tabs into the store; a group whose tabs are gone keeps the last copy
    void openGroup(int id); void deleteGroup(int id);
    int realWindows() const;               // floating players don't count
    void refreshAll();
    // Something failed: logs it with Peek's state and shows a card. The same kind shows once a minute at most.
    void failed(const std::string& kind, const std::wstring& title, const std::wstring& body, const std::wstring& detail);
    std::wstring state() const;                                  // versions, tabs and memory, no site names
    void copyReport(const std::wstring& run, bool names);
    void showLog(const std::wstring& run, const Tab* to);
    std::map<std::string, ULONGLONG> failedAt;
    void serve(ICoreWebView2WebResourceRequestedEventArgs* a, ComPtr<ICoreWebView2Environment> env);   // peek:// pages
    std::wstring homeState(bool first) const; void tellHome(); void homeLook(const std::wstring& skyAndStyle);       // what the home screen shows
    std::wstring ownFolder() const; void ownOpen(ICoreWebView2* v) const; void ownPick(); void ownTake(const std::vector<std::wstring>& paths); void ownTakeBytes(const std::string& b); void ownAdded(const std::vector<OwnFile>& got, const std::wstring& why); void ownDrop(const std::wstring& file);   // see backgrounds.cpp
    void updateAsked(const std::wstring& what); void homeAsked(Tab* from, const std::wstring& what, const std::wstring& id); void addToHome(const std::wstring& title, const std::wstring& url);
    std::set<std::wstring> trusted; void tellGames(const std::shared_ptr<Tab>& t);   // trusted: sites let through despite their certificate, until Peek closes. tellGames: the page a game was opened from is there now
    int bringDownloads(std::vector<Saved> more); std::set<std::wstring> agreed;   // agreed: extensions the user ticked on the import page, so they aren't asked about again
    std::wstring dlWords; int dlShown = 150;   // what the downloads page shows of a long list
    void tellParts(); void tellSettingsPages(const std::wstring& json); void weighStorage(); void storageAsked(Window* w, const std::wstring& what); void moveTo(Window* w, const std::wstring& to); void redDot();   // redDot: puts it in, or its new version, once its part is here
    void tellUpdate(); bool quitting = false; void quit();           // closes every window at once, all of them saved
    void firstPage(const wchar_t* what); bool came = false;     // what the user was waiting for at the start is there: the home screen or the page in front, never the spare
    void tellMonitor(const std::wstring& json);                  // only peek://monitoring
    std::wstring downloadFolder() const; void downloadAsked(const std::wstring& what); void savedBy(const std::wstring& news, bool secret); void fetchAgain(const std::wstring& path); std::wstring againUrl; std::vector<Source> againFrom;   // a download being started again, and where the first one came from
    void keptBy(const std::wstring& news, bool secret); void keep(std::wstring path, const std::wstring& link, bool folder, long long at, bool secret); void missedBy(const std::string& list, bool secret);   // missedBy: what RedDot saved while Peek didn't hear it
    // Tabs RedDot is downloading on, by the number the engine gives a tab. They stay awake, and closing one asks first
    struct Fetching { std::weak_ptr<Tab> tab; std::wstring name; ULONGLONG at = 0; }; std::map<int, Fetching> fetching[2]; void fetchesNow(const std::string& list, bool secret); const std::wstring* fetchesOn(const Tab& t) const; Hold hold(const Tab& t) const; static bool stays(const Tab& t); static bool sounds(const Tab& t); bool fetchesAny() const { return downloads > 0 || !fetching[0].empty() || !fetching[1].empty(); } bool sureFetch = false;   // the name of what it gets there, or null
    void tellPages(const Tab* only = nullptr); std::wstring extensionMore(const Extension& e) const;
    std::wstring settingsJson() const; void tellSettings(); void applyTheme(); bool customize = false; int wantEngine = -1;   // customize: the next home screen opens its Customize panel                   // their current data
    void extensionSays(const std::wstring& news, bool secret = false, const std::string& body = "");                // "tab?u=..." or "behind?u=...", see Extensions::bridge
    bool testing = GetEnvironmentVariableW(L"PEEK_TEST_MENU", nullptr, 0) != 0;   // the tests ask for more in the log
    void extensionTells(const std::wstring& url, bool secret, const std::string& body = "");   // heard once, also if it is said again
    bool takeBehind(const std::wstring& url);                    // should this new tab open behind the current one?
    std::vector<std::pair<std::wstring, ULONGLONG>> behind;
    void saveAll();
    void closed_(Window* w);               // its HWND is gone
    static LRESULT CALLBACK hubProc(HWND, UINT, WPARAM, LPARAM);
};
bool missing(const std::wstring& path);   // is that file gone? Never asks a drive on the network
enum HubMessage { kStoreDone = WM_APP + 1, kEngineGone, kWindowGone, kPageNews, kUpdateNews, kKeeperNews, kLater };
void copyText(HWND h, const std::wstring& s);
