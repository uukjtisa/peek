// Where the user has been, what they saved, and what the address box offers for a few typed letters. No browser and no window here.
#pragma once
#include <functional>
#include <set>
#include <map>
#include <string>
#include <vector>

struct Visit { long long at = 0; std::wstring url, title; bool typed = false; };   // at: seconds since 1970
struct Place { std::wstring url, title; int count = 0, typed = 0; long long last = 0; };   // one address, all its visits together
bool worthKeeping(const std::wstring& url);                                      // web pages and files; never Peek's own pages, data: or extension pages

class History {
public:
    void load(const std::wstring& file, int days, long long now);                // older visits are dropped. days 0: kept for ever, -1: nothing is kept
    void add(const std::wstring& url, const std::wstring& title, bool typed, long long now);
    void retitle(const std::wstring& url, const std::wstring& title);            // pages often name themselves after they load
    void setDays(int days, long long now); int days() const { return days_; }
    int removeAt(long long at, const std::wstring& url);                         // one visit
    int removeMany(const std::set<std::pair<long long, std::wstring>>& these); int undo(); int put(std::vector<Visit> more);   // undo: brings back what the last removal took, except after clearing. put: from another browser
    int removeUrl(const std::wstring& url);                                      // all visits to one address
    int removeSite(const std::wstring& host); int removeSince(long long from);    // everything from then on
    std::vector<Visit> find(const std::wstring& words, long long before, int most) const;   // newest first, older than `before` (0: from now)
    std::vector<Place> top(int most, long long now) const;
    const std::map<std::wstring, Place>& places() const { return places_; }
    void flush();                                                                // writes what is new
private:
    std::wstring file_; int days_ = 90; std::vector<Visit> all_, gone_; std::map<std::wstring, Place> places_; size_t written_ = 0; bool rewrite_ = false;
    void count(const Visit& v); void recount(); int cut(const std::function<bool(const Visit&)>& bad);
};

struct Mark { int id = 0; std::wstring url, title, folder; long long at = 0; bool off = false; };   // folder: empty when it is in none. off: not shown on the bar
class Bookmarks {
public:
    void load(const std::wstring& file); bool save() const;
    const std::vector<Mark>& all() const { return all_; } const std::vector<std::wstring>& folders() const { return folders_; }
    Mark* find(const std::wstring& url); Mark* byId(int id);
    int add(const std::wstring& url, const std::wstring& title, const std::wstring& folder, long long now); void remove(int id); void move(int id, int before);   // before: another's id, 0 for the end
    bool addFolder(const std::wstring& name); void renameFolder(const std::wstring& from, const std::wstring& to); void removeFolder(const std::wstring& name, bool withMarks);
    int take(const std::vector<Mark>& others, long long now);                    // from another browser; what is here already is skipped
private:
    std::wstring file_; std::vector<Mark> all_; std::vector<std::wstring> folders_; int next_ = 1;
};
std::vector<Mark> readChromeMarks(const std::string& json);                      // the Bookmarks file of Chrome, Edge, Brave and Vivaldi
std::vector<Mark> readMarksPage(const std::string& html);                        // the page every browser can export them to
std::string writeMarksPage(const Bookmarks& b);

struct OpenTab { int id = 0; std::wstring url, title; };
struct Offer { enum Kind { Page, Marked, Tab, Search } kind = Page; std::wstring url, title, note; int tab = 0; };   // note: the bookmark's folder
struct Offers { std::vector<Offer> list; std::wstring fill; };                   // fill: the rest of an address that starts with what was typed
Offers offersFor(const std::wstring& typed, const History& h, const Bookmarks& b, const std::vector<OpenTab>& tabs, long long now, int most = 6);
std::wstring plainAddress(const std::wstring& url);                              // without https://, www. and a last slash
