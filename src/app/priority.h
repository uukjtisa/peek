// Tabs that are never slowed down, and, if the user wants, tabs whose page never notices that they left.
#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <windows.h>

struct Shared; struct Tab; class Window;
struct Prior {
    int kind = 0, life = 0, often = 60, vary = 30, quit = 0; bool scroll = true, pan = true, clicks = false; std::wstring rec;   // kind: 1 full speed, 2 the page also thinks the user is there. life: 0 until Peek closes, 1 after a restart too, 2 always for this site. rec: a recording's name
                                                                                                                                   // often: seconds between two signs. vary: how far from it, in percent. quit: minutes after the user left, 0 never
};
constexpr UINT_PTR kPriorityTimer = 7741;
class Priority {
public:
    using TabRef = std::shared_ptr<Tab>;
    explicit Priority(Shared& s) : s_(s) {}
    void begin(); void settle();                                   // settle: a while after the start, wakes the ones that are kept
    Prior of(const Tab& t) const; bool on(const Tab& t) const { return of(t).kind > 0; }
    void set(const TabRef& t, Prior p); void menu(Window* w, const TabRef& t, POINT at);
    bool keep(const TabRef& t);                                    // out of sight: stays awake beside the window. False: not a priority tab
    void fresh(const TabRef& t); void remember();                  // fresh: its page has a new view. remember: the addresses, for the next start
    void restored(const TabRef& t); void closing(const Tab& t);    // from the last session, by its address
    void tick();                                                   // twice a second
    void here(const TabRef& t);                                    // the user is on that tab now: whatever plays there ends at once
    void record(const TabRef& t); void play(const TabRef& t); void heard(const TabRef& t, const std::wstring& what, const std::wstring& json);
    void asked(Tab* page, const std::wstring& what, const std::wstring& id); std::wstring json() const;
private:
    struct Life { ULONGLONG next = 0; bool lit = false, focus = false; int busy = 0, turn = 0; ULONGLONG left = 0; }; struct Take { std::wstring name, site; int sec = 0; long long at = 0; };
    Shared& s_; Prior first_{ 1, 0 }; bool wake_ = true, front_ = false; std::map<int, Prior> tabs_; std::map<std::wstring, Prior> sites_; std::vector<std::pair<std::wstring, Prior>> kept_; std::vector<Take> takes_; std::map<int, Life> life_; std::set<DWORD> raised_; int recording_ = 0; ULONGLONG ranked_ = 0, moved_ = 0; POINT mouse_{};
    void save(); std::wstring folder() const; void alive(const TabRef& t, const Prior& p); void walk(const TabRef& t, std::vector<std::vector<double>> steps, bool clicks, bool show); void focus(const TabRef& t, bool on); void rank(); void changed(); TabRef tab(int id) const; bool away(const TabRef& t); void look();
};
