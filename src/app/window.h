// One Peek window: its bar, its tabs and the page area. What windows share is in shared.h.
#pragma once
#include "app/shared.h"
#include "ui/bar.h"
#include "ui/flyout.h"
#include <memory>

struct Tab {
    int id = ++count; static inline int count = 0;   // for the log
    ULONGLONG went = 0;                    // when the current page began to load
    Window* win = nullptr;                 // the window it is in now; tabs move between windows
    std::wstring url, title; Picture icon;
    ComPtr<ICoreWebView2Controller> ctl; ComPtr<ICoreWebView2> view;
    bool loading = false, creating = false, suspended = false, loud = false, muted = false, pinned = false; ULONGLONG seen = 0;
    std::vector<std::function<void()>> onView;
    // What is left of a tab that was let go: a picture, where it was scrolled to, and its back/forward list.
    std::vector<BYTE> ghost; Picture shown; double scroll = 0; std::vector<std::wstring> past, future; bool waking = false, leaving = false;
};
using TabPtr = std::shared_ptr<Tab>;

class Window {
public:
    explicit Window(Shared& s) : s_(s), engine_(s.engine), ext_(s.ext), store_(s.store) {}
    bool create(const RECT* at);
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

    // Moving tabs between windows. The page keeps running throughout.
    void release(const TabPtr& t);
    void adopt(const TabPtr& t, int at);
    void reorder(int from, int to);
    int slotFor(const TabPtr& t, int want) const;          // pinned tabs stay together on the left
    void settle();                                         // after a drag: focus the page, save
    void closeEmpty();
    bool overBar(POINT screen, float margin) const;

    TabPtr addTab(const std::wstring& url, const std::wstring& title, bool front, int at = -1);
    bool show(const std::wstring& url, bool reload);       // true if a tab here already has it
    void open(const std::wstring& url);
    void setPhone(bool on);
    void raise();
    void refresh();
    void say(const std::wstring& s);
    void countTabs(int& all, int& awake, int& frozen, int& ghosts) const { for (auto& t : tabs_) { all++; if (t->suspended) frozen++; else if (t->ctl) awake++; else if (!t->ghost.empty()) ghosts++; } }
    void editAddress();
    void engineReady();
    void dropViews() { for (auto& t : tabs_) dropView(t); }
    ICoreWebView2* anyView() const { for (auto& t : tabs_) if (t->view) return t->view.Get(); return nullptr; }
    void eachUrl(const std::function<void(const std::wstring&)>& f) const { for (auto& t : tabs_) f(t->url); }
    SavedWindow saved() const;
    void tellPages(const std::wstring& json, const Tab* only) const;   // Peek's own pages in this window
    bool extensionMuted(const std::wstring& url, bool on); // the engine raises no event for this, and reports it wrongly
    void storeDone(std::unique_ptr<Fetched> f);
    void blockerReady();
    void confirmExtension(const std::wstring& folder, const Fetched& got = {});
private:
    Shared& s_; Engine& engine_; Extensions& ext_; Store& store_;
    HWND h_ = nullptr; Bar bar_; std::vector<TabPtr> tabs_; int cur_ = 0;
    bool phone_ = false, land_ = false, pinned_ = false, hidden_ = false, revealed_ = false, full_ = false, pageFull_ = false, dirty_ = false;
    int width_ = 0, hot_ = -1, engineTries_ = 0; float slide_ = 1; ULONGLONG slideAt_ = 0, awaySince_ = 0; WINDOWPLACEMENT before_{ sizeof(WINDOWPLACEMENT) };
    enum { kReveal = 1, kSlide, kSleep, kSave, kBadge, kEngine };

    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT on(UINT, WPARAM, LPARAM);
    TabPtr current() const { return tabs_[cur_]; }
    void select(int i, bool focus = true); void closeTab(int i); void closeAll(); void moveOn(int step); void reopen();
    void navigate(const TabPtr& t, const std::wstring& url);
    void ensureView(const TabPtr& t); void viewReady(const TabPtr& t, HRESULT hr, ICoreWebView2Controller* c); void wire(const TabPtr& t); void showView(const TabPtr& t, bool on);
    void sleepTabs(); void letGo(const TabPtr& t); void wake(const TabPtr& t); bool jump(const TabPtr& t, bool back); static RECT aside(RECT r) { OffsetRect(&r, -20000, 0); return r; } void dropView(const TabPtr& t); void after(UINT ms, std::function<void()> f);
    void layout(); RECT pageRect() const; void later();
    void press(Part p, int i); void mute(const TabPtr& t, bool on); bool key(UINT vk); void moreMenu(); void tabMenu(); void tabActions(int i, POINT at); void pin(const TabPtr& t, bool on); void closeWhere(const TabPtr& keep, const std::function<bool(int)>& which); void moveTo(const TabPtr& t, Window* w); int pins() const; void extensionMenu(int i, POINT at); void shieldMenu(); void askRemove(const std::wstring& id); void pageAsked(const TabPtr& t, const std::wstring& what, const std::wstring& id); void openFile(); void openPath(const std::wstring& path, bool reveal);
    void setPin(bool on); void setHidden(bool on); void setFull(bool on); void reveal(bool on); void pollEdge();
    void forgetLogins(); void setDefault(); void addFolder(); std::vector<int> barExtensions() const; void newWindow();
    void paint(); int recentAt(POINT p) const; float top() const; bool blank() const { return tabs_.empty() || current()->url.empty(); }
    void askThen(const std::wstring& t, const std::wstring& b, const std::wstring& v, std::function<void()> f);
    void focusPage(); void onNewWindow(const TabPtr& k, ICoreWebView2NewWindowRequestedEventArgs* a);
};
