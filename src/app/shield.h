// Peek's shield: keeps its settings, tells the blocking engine what to do, and stops what a list can't: tricks played on a click.
#pragma once
#include <future>
#include "shield/hosts.h"
#include "shield/rules.h"
#include <windows.h>
#include <functional>
#include <memory>
#include <set>
#include <string>

struct ICoreWebView2; class Extensions; struct Shared; struct Tab; class Window; struct Json;
using TabRef = std::shared_ptr<Tab>;
// A click being watched ("Catch a bad click"): what was clicked, and what it then tried.
struct Caught { bool clicked = false; int clicks = 0; unsigned long long since = 0; std::wstring selector, name, link, opened, moved, host; bool cover = false; };
class Shield {
public:
    void privateGone() { quiet_.clear(); roomSent_.clear(); std::erase_if(st_.fixes, [](auto& f) { return f.tab < 0; }); }   // what private tabs taught it goes with the last of them
    explicit Shield(Shared& s) : s_(s) {}
    void begin(); void tick(); void radarDone(std::string body);
    void arm(Extensions& x, std::function<void()> then, int tries = 14); std::wstring orders(int part = 0) const;   // the same orders for the engine of private tabs
    void engineReady(bool first);                                         // the engine is loaded: hand over the orders if they changed
    std::vector<std::wstring> listsOn() const;                 // the engine's names of the lists in use
    Guard level(const std::wstring& url) const { return levelFor(st_, url); }
    bool off(const std::wstring& url) const { return level(url) == Guard::Off; }
    void restore(const std::string& saved);
    void panel(Window* w); void asked(Tab* page, const std::wstring& what, const std::wstring& id); std::wstring json() const; Guard start() const { return st_.start; } void setStart(Guard l);
    // Clicks. `opens` and `moves` say whether to stop it.
    bool opens(const TabRef& t, const std::wstring& url, bool user, const std::wstring& from); bool holds(const std::shared_ptr<struct Tab>& t, const std::wstring& url, bool user, bool window, bool redirected); bool moves(const TabRef& t, const std::wstring& url, bool redirected, bool user);
    void loaded(const TabRef& t);                                         // the page is there: put the watcher in if this site needs one
    void heard(const TabRef& t, const std::wstring& what, const std::wstring& id);   // from a page Peek is pointing at
    void stopPicking(const TabRef& t);
    // Teaching (shield_teach): `keep` false tries it in that tab only. Gives back why not, or nothing.
    std::wstring teach(const TabRef& t, Fix f, bool keep); std::vector<Fix> tried(const Tab& t) const; int keepTried(const TabRef& t, const std::wstring& by); int dropTried(const TabRef& t, bool show); void untry(const TabRef& t, const Fix& f); void pointAt(const TabRef& t) { pick(t, false); } void outline(const TabRef& t, const struct Thing& k); const std::vector<Fix>& fixes() const { return st_.fixes; } bool unteach(size_t i, const TabRef& reload = nullptr); void taught(const TabRef& t, const std::wstring& who, std::vector<Fix> l); void closing(const Tab& t); bool adHost(const std::wstring& h);
    void blockedBy(const TabRef& t, std::function<void(std::map<std::wstring, int>)> done);   // what was stopped on that page, by server
    void readHosts(); bool blocks(const TabRef& t, const std::wstring& url, int context);   // for private tabs, where the engine runs no extensions
private:
    friend class Shortcuts; struct Eye; std::shared_ptr<Eye> eye_; void watch(const TabRef& t); void unwatch(); void pointed(double x, double y, bool click); void picked(const TabRef& t, const struct Under& u); void apply(const TabRef& t, const std::vector<Fix>& fresh); void engineHides(const TabRef& t, const Fix& f, bool on); std::wstring rulesFor(bool priv) const; TabRef tabOf(int id) const; std::wstring roomSent_;
    void remember(const TabRef& t, const Lesson& l); bool knows(const TabRef& t, const wchar_t* kind, const std::wstring& site, const std::wstring& ad = L"") const; void caughtOne(const TabRef& t); std::vector<Lesson> quiet_; std::wstring watcher(const TabRef& t); void offerStop(const TabRef& t, const std::wstring& url, const std::wstring& from); void twins(const TabRef& old, const TabRef& now); void offerIntro(const TabRef& t, int tries = 0); std::wstring pageScript(const Tab& t) const; std::set<std::wstring> told_;
public:
    void dress(const TabRef& t); void dressAll(); void strictness(ICoreWebView2* v) const;   // the lines Peek runs in every page, and the engine's own tracking level
private:
    HostList hosts_; std::future<HostList> hostsLoading_;
    Shared& s_; ShieldState st_; mutable Radar radar_; mutable std::future<Radar> loading_; const Radar& radar() const; bool fetching_ = false; int run_ = 0;
    void save(); void tally(const TabRef& t); void push(std::function<void()> then); void change(const TabRef& reload); void tell(); void pick(const TabRef& t, bool click); void judge(const TabRef& t); void count(const std::wstring& kind, const std::wstring& site); bool isAd(const std::wstring& url, std::wstring* host = nullptr) const;
};
