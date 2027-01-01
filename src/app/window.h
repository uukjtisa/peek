// One Peek window: its bar, its tabs and the page area. What windows share is in shared.h.
#pragma once
#include "ui/wait_pane.h"
#include "app/shield.h"
#include "app/shared.h"
#include "ui/bar.h"
#include "ui/marks_bar.h"
#include "ui/side_tabs.h"
#include "ui/flyout.h"
#include <memory>

struct Tab : std::enable_shared_from_this<Tab> {
    int id = ++count; static inline int count = 0;   // for the log
    ULONGLONG turn = 0; static inline ULONGLONG turns = 0;   // the order tabs were looked at, for closing one
    ULONGLONG twinAt = 0; std::weak_ptr<Tab> twin;   // it just opened a page of its own site in a new tab: see the click trap in wire()
    bool aside = false;   // a small window of Peek's own, not a page's player
    bool again = false;   // only here to fetch a file once more
    std::wstring pdfAt, plainAt; std::shared_ptr<ViewDoc> doc, next;    // the file Peek's own viewer shows here, and the one on its way in
    std::shared_ptr<Caught> caught; std::wstring picking, clicked, trickSite, staySite; int clickKind = 0; std::set<std::wstring> goOk; ULONGLONG clickedAt = 0; int stopped = 0;   // trickSite: a site that tried something in this tab. staySite: where the user chose to stay. goOk: where that site may lead
   // the shield: a click being watched, the last link clicked, tricks stopped on this page
    std::wstring asks, before, pageScript; std::weak_ptr<Tab> popped; std::wstring thumb; std::weak_ptr<Tab> instead;   // thumb: its picture in the split list. instead: on that list, the page it stands in for
      // the shield: the name its watcher answers to, what the page kept before the last click, its script here, and what that click opened
    bool room = false;                     // a private tab in the engine of its own (app/private_room). Without it a private tab lives in the engine's memory-only mode
    bool secret = false;                   // a private tab: its own logins, and nothing of it is written down
    bool typed = false; std::wstring kept;   // typed: its address was typed in the bar. kept: the address history has for it last
    std::weak_ptr<Tab> mate; int away = -1, awayGroup = 0; std::weak_ptr<Tab> after;   // split with a tab from the other side of the pins: the place, group and neighbour it goes back to
    bool right = false; float part = .5f;   // split view: the tab beside it, its side, and how much of the window the left one has
    double zoom = 1; std::wstring zoomSite;   // the size it is set to; Ctrl+0 of the engine goes back to that, so Peek does that key itself
    bool returns = false, hushed = false; std::wstring hush, playPath, songFrom, songNow; double playAt = 0;   // returns: Peek itself loads it again (let go, after a restart, reopened), so nothing in it may start playing by itself. playAt: where a song or video of this tab was
    int cover = 0, tries = 0; ULONGLONG since = 0, checking = 0, wokeAt = 0; bool drew = false, failed = false, stands = false, plays = false, gaming = false;   // the wait for a page: cover 1 soon, 2 showing. checking: since when it only says "Please wait". drew: there is a page to look at. failed: Peek's error page is on it. plays: a game was opened from there
    std::shared_ptr<class SiteBox> box; ULONGLONG askQuiet = 0, askFrom = 0; int asked = 0; bool out = false;   // box: what its page asks (page_asks). askQuiet: this page may not ask again. out: the address it goes to is another program's
    std::wstring cameFrom;                 // the page that opened it
    ULONGLONG settled = 0;                 // when its page last finished loading
    ULONGLONG went = 0;                    // when the current page began to load
    Window* win = nullptr;                 // the window it is in now; tabs move between windows
    std::wstring url, title; Picture icon;
    ComPtr<ICoreWebView2Controller> ctl; ComPtr<ICoreWebView2> view;
    bool loading = false, creating = false, suspended = false, loud = false, muted = false, pinned = false; std::wstring loginUser; std::vector<std::wstring> loginSent; ULONGLONG loginAt = 0;   // a login just typed on the page: address, name, password. Only until it is saved or dropped
    bool priv = false; int touched = 0; ULONGLONG touchedAt = 0;   // priv: kept from agents. touched: how often the user used it while an agent was at work
    bool introd = false;   // its scene's intro has been told to play, once per home page loaded in it
    int homeAsk = 0, homeAnswer = 0, homeTries = 0;   // the home screen is asked whether it has drawn anything, see watchHome
    int group = 0, home = 0; ULONGLONG seen = 0;   // home: 1 its home screen is loading, 2 it shows (then the address is empty)
   
    // A page asked for a floating player: when, how big, and the tab that became it.
    ULONGLONG floatAsked = 0; int floatW = 0, floatH = 0; std::weak_ptr<Tab> child; ULONGLONG childAt = 0;
    std::vector<std::function<void()>> onView;
    // What is left of a tab that was let go: a picture, where it was scrolled to, and its back/forward list.
    std::vector<BYTE> ghost; Picture shown; double scroll = 0; std::wstring resume;   // resume: where a page was, for after a refresh Peek offered (Optimizer::offer)
    std::vector<std::wstring> past, future; bool waking = false, leaving = false;
};
using TabPtr = std::shared_ptr<Tab>;

class Window {
public:
    explicit Window(Shared& s) : s_(s), engine_(s.engine), ext_(s.ext), store_(s.store) {}
    bool create(const RECT* at, bool floating = false);
    void fill(const SavedWindow& saved);                   // its tabs from last time, asleep
    void start(bool front);                                // shows it once it has tabs
    bool translate(MSG& m);
    HWND hwnd() const { return h_; }
    Bar& bar() { return bar_; }
    int count() const { return (int)tabs_.size(); }
    TabPtr tab(int i) const { return tabs_[i]; }
    int indexOf(const Tab* t) const;
    bool phone() const { return phone_; }
    bool fullScreen() const { return full_; }
    void setFull(bool on);
    static const wchar_t* hushScript(); static void unhush(const TabPtr& t); static const wchar_t* drawnScript(); void waits(const TabPtr& t, const std::wstring& url, bool fresh, bool sentOn); void coverUp(const TabPtr& t); void uncover(const TabPtr& t); void drawn(const TabPtr& t, bool check); void placeWaits(); bool behind(const TabPtr& t) const;
    void oops(const TabPtr& t, int why, int code); void oopsSaid(const TabPtr& t, const std::wstring& what, const std::wstring& id); WaitPane wait_[2];
    static bool outOfSight(HWND h, RECT area);           // minimised, on another desktop, or `area` (on the screen) is all behind other windows
    bool unseen() const { return covered(); }             // nothing of its page can be seen now
    bool floating() const { return float_; }               // a page's small player: on top, no bar, never saved

    // Moving tabs between windows. The page keeps running throughout.
    void release(const TabPtr& t);
    void adopt(const TabPtr& t, int at);
    void reorder(int from, int to);
    bool inPins(const TabPtr& t) const;                    // where it sits, which a split between a pinned tab and another one can change: Settings, "pinsplit"
    bool together(const TabPtr& t) const;                  // it has another half, and that sits beside it
    void visit(const TabPtr& t); bool comeBack(const TabPtr& t); static void splitPins(Shared& s, int how);
    int slotFor(const TabPtr& t, int want) const;          // pinned tabs stay together on the left
    void regroup(const TabPtr& t, int group);              // joins it (0: leaves). The tab stays where it is.
    void fixGroups();                                      // a group's tabs stay side by side
    TabPtr current() const { return tabs_[cur_]; }
    void closeWhere(const TabPtr& keep, const std::function<bool(int)>& which, bool sure = false); void pin(const TabPtr& t, bool on); void rest(const TabPtr& t, bool drop, std::function<void(const wchar_t*)> kept = {}); void letGoNow(const TabPtr& t);   // `kept`: the user asked for it, so say why it can't be done; pinned tabs and pages of this PC may go then
    bool homeShows() const { return !tabs_.empty() && current()->home == 2; }
    RECT onScreen(RECT page) const;                         // a box on the page, in page pixels
    void signOutEverywhere(); void settingsAsked(const TabPtr& t, const std::wstring& what, const std::wstring& id);
    void after(UINT ms, std::function<void()> f);
    void watchScene(bool again = false);                   // the home screen moves while any pixel of it can be seen
    void showTab(int i) { select(i); } void fillGroup(const Group& g); void dropGroupTabs(int id);
    void settle();                                         // after a drag: focus the page, save
    void closeEmpty();
    bool overBar(POINT screen, float margin) const;
    bool side() const;                                     // closing it leaves Peek open
    void bringHome(); void leadMenu(); void profileMenu(); void openAs(const TabPtr& t, POINT at); void wear();   // wear: the taskbar icon of its profile

    TabPtr addTab(const std::wstring& url, const std::wstring& title, bool front, int at = -1);
    bool show(const std::wstring& url, bool reload, bool secret = false);       // true if a tab here already has it
    void open(const std::wstring& url);
    void setPhone(bool on);
    void raise();
    void refresh();
    void say(const std::wstring& s);
    void navigate(const TabPtr& t, const std::wstring& url);
    void countTabs(int& all, int& awake, int& frozen, int& ghosts) const { for (auto& t : tabs_) { all++; if (t->suspended) frozen++; else if (t->ctl) awake++; else if (!t->ghost.empty()) ghosts++; } }
    void editAddress();
    void engineReady();
    void dropViews() { dropSpare(); for (auto& t : tabs_) { dropView(t); t->returns = true; } }
    ICoreWebView2* anyView() const { for (auto& t : tabs_) if (t->view && !t->secret) return t->view.Get(); return nullptr; }
    void eachUrl(const std::function<void(const std::wstring&)>& f) const { for (auto& t : tabs_) f(t->url); }
    SavedWindow saved() const;
    void tellPages(const std::wstring& json, const Tab* only) const;   // Peek's own pages in this window
    bool extensionMuted(const std::wstring& url, bool on, bool secret); // the engine raises no event for this, and reports it wrongly
    void storeDone(std::unique_ptr<Fetched> f);
    void blockerReady(); void askPrivate(int ext); RECT lockButton(const TabPtr& t) const; POINT gaugeCorner() const { return bar_.below(bar_.has(Part::Gauge) ? Part::Gauge : Part::More, 0, true); } void gaugeMenu(); POINT shieldCorner() const { return bar_.below(Part::Extension, barPlace(ext_.find(kBlocker)), true); }
    void confirmExtension(const std::wstring& folder, const Fetched& got = {});
    // Split view and the tabs on the left: see split.cpp
    TabPtr mateOf(const TabPtr& t) const; TabPtr besideNow() const; bool shows(const TabPtr& t) const; TabPtr lastLooked(const TabPtr& but) const; RECT viewRect(const TabPtr& t) const; void pair(const TabPtr& a, const TabPtr& b, bool bRight); void unpair(const TabPtr& t, bool show = true); void openBeside(const TabPtr& t, const std::wstring& url); void swapSides();
    bool holdOver(const TabPtr& t, POINT screen, bool drop); void holdEnd(); void setUpright(bool on); TabPtr addSecret(const std::wstring& url, int at = -1, bool front = true); static std::wstring logged(const Tab& t, const std::wstring& url); void secretGone(); bool upright() const;
    void focusPage(); void closeTab(int i); void closeByHand(int i); bool guards(const std::vector<TabPtr>& go, const wchar_t* what, const wchar_t* yes, std::function<void()> then); void marksChanged(); void reopenAt(int i); void starMenu();   // closeByHand: the user pressed it. guards: RedDot is downloading there, so it asked first
    void ensureView(const TabPtr& t); void openPath(const std::wstring& path, bool reveal); POINT saveCorner() const; void openExtras(); void openAmbient(); void zoomed(const TabPtr& t); void zoomTo(const TabPtr& t, double z); void zoomFor(const TabPtr& t); void showZoom(const TabPtr& t, double z, bool stay);
    void pageMenu(const TabPtr& t, ICoreWebView2ContextMenuRequestedEventArgs* a);   // right click on a PDF or on a web page on this PC
private:
    friend struct AgentJob; friend class Pilot; friend class Priority; friend class TeachPane;
    friend class PrivateRoom; friend class Shortcuts; friend class PrivateTabs; friend class Viewer; friend class Call; friend class Tools; Shared& s_; Engine& engine_; Extensions& ext_; Store& store_;
    std::vector<std::weak_ptr<Tab>> on_; HWND hands_[2]{}; ULONGLONG handsUntil_ = 0, splitAt_ = 0; bool splitHeld_ = false; int splitFrom_ = 0, heldSide_ = 0; std::weak_ptr<Tab> heldWith_; std::vector<BarGroup> groupsNow_; SideTabs side_;
    void showNow(); void splitPick(); void splitMenu(POINT screen); void pairUp(const TabPtr& t); friend class TabDrag; void carry(const TabPtr& t, int to);   // carry: like reorder, but the other half of its split comes too
    void chooseFor(const TabPtr& side); static bool picker(const TabPtr& t); void pickAsked(const TabPtr& p, const std::wstring& what, const std::wstring& id); void nextShot(std::weak_ptr<Tab> page, std::shared_ptr<std::vector<std::weak_ptr<Tab>>> left); RECT splitBar() const; void paintSplit(Canvas& c); bool splitMouse(UINT m, POINT p); void setPart(float k); void paneButtons(); static LRESULT CALLBACK paneProc(HWND, UINT, WPARAM, LPARAM); float rail() const; void sideSetUp(); void extensionAsked(const TabPtr& t, const std::wstring& what, const std::wstring& id); int inBar() const { return upright() ? 0 : cur_; }
    HWND h_ = nullptr; Bar bar_; MarksBar marks_; void marksBarSetUp(); bool marksShow() const; std::vector<TabPtr> tabs_; int cur_ = 0;
    bool float_ = false, closing_ = false; void becomeFloat(int w, int h, HWND beside); void backToTab(); void floatOut(const TabPtr& t, int w, int h); void closeChild(const TabPtr& t);
    bool phone_ = false, land_ = false, pinned_ = false, hidden_ = false, revealed_ = false, full_ = false, pageFull_ = false, dirty_ = false;
    int width_ = 0, hot_ = -1, engineTries_ = 0; float slide_ = 1; ULONGLONG slideAt_ = 0, awaySince_ = 0; WINDOWPLACEMENT before_{ sizeof(WINDOWPLACEMENT) };
    enum { kReveal = 1, kSlide, kSleep, kSave, kBadge, kEngine, kSpare, kScene, kHands };
    const Tab* scene_ = nullptr; int moving_ = -1; bool covered() const;   // the home screen on show, and what it was told
    int words_ = 0; void typing(const std::wstring& text); void showWords(const std::wstring& text, const std::vector<std::wstring>& more);
    void awake();   // the first page is there
    void watchHome(const TabPtr& t); void playIntro(const TabPtr& t); void remakeHome(const TabPtr& t, const wchar_t* why); void backdrop(const TabPtr& t, bool home);
    ULONGLONG pictureAt_ = 0; void keepPicture(); public: void pictureSoon() { pictureAt_ = 0; } private:   // of the home screen, for the next start
    bool print(const TabPtr& t); void searchPart(); void translateBit(const std::wstring& text); void googleMenu(const TabPtr& t, ICoreWebView2ContextMenuRequestedEventArgs* a);
    TabPtr spare_;                                         // a home screen kept ready out of sight: the next new tab, so it opens at once. One for all of Peek
    void makeSpare(); void dropSpare();

    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT on(UINT, WPARAM, LPARAM);
        void select(int i, bool focus = true); void closeAll(bool sure = false); void moveOn(int step); void reopen();
     void viewReady(const TabPtr& t, HRESULT hr, ICoreWebView2Controller* c); void wire(const TabPtr& t); void showView(const TabPtr& t, bool on);
    void sleepTabs(); void letGo(const TabPtr& t); void wake(const TabPtr& t); bool jump(const TabPtr& t, bool back); static RECT aside(RECT r) { OffsetRect(&r, -20000, 0); return r; } void dropView(const TabPtr& t, bool closing = false); /* closing: the tab goes for good */ void layout(); RECT pageRect() const; void later();
    void press(Part p, int i); void mute(const TabPtr& t, bool on); void moreMenu(); void looksMenu(); void tabMenu(); void tabActions(int i, POINT at); std::vector<Row> groupRows(); bool shutGroups_ = false; void groupsMenu(const POINT* here = nullptr); void rowMenu(POINT at); static bool outside(const std::wstring& url); void placeBoxes(); void askOn(const TabPtr& t, struct SiteAsk a, std::function<void(int, std::vector<std::wstring>)> done); void wireAsks(const TabPtr& t); void openPicture(const TabPtr& t, const std::wstring& url); void webMenu(const TabPtr& t, ICoreWebView2ContextMenuRequestedEventArgs* a); void askDeleteGroup(int id); void groupActions(int id, POINT at); void newGroup(const TabPtr& t, POINT at); void joinGroup(const TabPtr& t, int id); void leaveGroup(const TabPtr& t); void foldGroup(int id, bool on); void closeGroup(int id); void moveGroup(int id, float left); void moveGroupTo(int id, int at); void groupToWindow(int id); void goHome(const TabPtr& t); int barPlace(int ext) const; void runExtension(int ext); void extensionList(); void restFocus(); void moveTo(const TabPtr& t, Window* w, bool alone = false);   // the other half of its split comes too, unless alone
    struct Tie { TabPtr left, right; float part; }; std::vector<Tie> ties(const std::vector<TabPtr>& of) const; void retie(const std::vector<Tie>& all);   // splits, kept through a move to another window
    int clearOf(const TabPtr& t, int to) const;   // a place in the row that isn't between the two halves of a split
    int pins() const; void extensionMenu(int i, POINT at); void shieldMenu(); void askRemove(const std::wstring& id); void pageAsked(const TabPtr& t, const std::wstring& what, const std::wstring& id); void openFile();
    void setPin(bool on); void setHidden(bool on); void reveal(bool on); void pollEdge();
    void setDefault(); void addFolder(); std::vector<int> barExtensions() const; void newWindow();
    void paint(); float top() const; bool blank() const { return tabs_.empty() || current()->url.empty(); }
    void askThen(const std::wstring& t, const std::wstring& b, const std::wstring& v, std::function<void()> f);
    void onNewWindow(const TabPtr& k, ICoreWebView2NewWindowRequestedEventArgs* a);
};
