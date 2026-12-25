// The keys Peek answers to: which act they start, the user's own shortcuts (sites, groups, text, several steps), and peek://shortcuts. The rules are in keys/keys.
#pragma once
#include "keys/keys.h"
#include <functional>
#include <memory>
#include <set>
#include <windows.h>

struct Shared; struct Tab; class Window;
constexpr int kHotKeys = 9000;
class Shortcuts {
public:
    using TabRef = std::shared_ptr<Tab>;
    explicit Shortcuts(Shared& s) : s_(s) {}
    void begin(); void end();                                            // end: gives back the keys that work everywhere
    enum Did { No, Yes, Off };                                           // Off: the page may have these keys, the engine may not
    Did pressed(Window* w, UINT vk, bool page);                          // page: they were pressed in a web page, so the engine comes after Peek
    bool records(const TabRef& t, UINT vk);                              // that page is waiting for new keys, and got these
    void left(const Tab* t);                                             // it went to another page
    void hot(int id);                                                    // pressed while any program was in front
    bool typed(Window* w, const std::wstring& text);                     // a word in the address box
    const Own* offered(const std::wstring& text, std::wstring& rest) const { return keys_.byWord(text, rest); }
    std::wstring named(const std::wstring& act) const;                   // the same inside a sentence: the act's name when it has no keys
    std::wstring label(const std::wstring& act) const;                   // for menus and tips: the first keys it has
    bool act(Window* w, const std::wstring& id); void start(Window* w, int own, const std::wstring& rest = L"");
    void asked(Tab* page, const std::wstring& what, const std::wstring& id); void wipeKeys(int code); void restore(const std::string& json); std::string text() const { return keys_.text(); }
private:
    Shared& s_; Keys keys_; std::weak_ptr<Tab> rec_; int recMode_ = 0; std::set<int> hot_, failed_;
    void save(); void tell(Tab* only = nullptr); std::wstring json() const; void hotKeys(bool on); bool engineAct(Window* w, const std::wstring& id, bool first, bool page); bool step(Window* w, const OwnStep& s, TabRef& opened); void steps(Window* w, std::vector<OwnStep> list, size_t at); void type(const std::wstring& text); void home(const Own& o, bool on);
};
