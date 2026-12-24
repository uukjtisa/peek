// History and bookmarks at work: keeps them for this profile, answers their pages and the address box, and makes the star's menu.
#pragma once
#include "places/places.h"
#include <memory>
#include <windows.h>

struct Shared; struct Tab; class Window;
using TabRef = std::shared_ptr<Tab>;
class Memory {
public:
    explicit Memory(Shared& s) : s_(s) {}
    void begin(); void flush();
    void visited(const TabRef& t);                    // its page loaded, or a page changed its address by itself
    void named(const TabRef& t);                      // it has another title now
    Offers offers(const std::wstring& typed) const; void forget(const std::wstring& url);   // one address, from the list under the address box
    bool marked(const std::wstring& url) { return marks_.find(url) != nullptr; } static bool canMark(const std::wstring& url) { return worthKeeping(url); }
    void star(Window* w, const TabRef& t, POINT at);  // saves the page, and shows where it went
    const History& history() const { return past_; } Bookmarks& marks() { return marks_; }
    void rename(int id, const std::wstring& folder);   // opens the bookmarks page with this name ready to be typed over
    void changedMarks();                              // saves them and tells everything that shows them
    void asked(Tab* page, const std::wstring& what, const std::wstring& id);   // from peek://history and peek://bookmarks
    void tell(const Tab* only = nullptr); std::wstring homeMarks() const;
    bool bar() const; void clearAll(); int bring(std::vector<Visit> visits); int bringMarks(const std::vector<Mark>& marks);   // from another browser
private:
    Shared& s_; History past_; Bookmarks marks_; std::wstring words_; std::wstring name_; int shown_ = 200; long long before_ = 0;
    std::wstring historyJson() const; std::wstring marksJson() const; void import(Window* w, const std::wstring& from);
};
