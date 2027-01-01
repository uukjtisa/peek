// What Peek remembers between runs: open tabs, recent pages, window place.
#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
struct Source { std::wstring kind, url; };   // page: open at the time. link: what linked to it. file: its own address. video: the page RedDot took it from
struct Saved { std::wstring path; int state = 0; std::vector<Source> from = {}; long long at = 0; bool secret = false; std::wstring by; void cameFrom(const std::wstring& kind, const std::wstring& url); };   // a download: 0 running, 1 done, 2 stopped, 3 kept by an extension in a folder Peek can't see. at: when it was started, 0 if older than 0.10.8
std::wstring savedLine(const Saved& d); Saved savedFrom(const std::wstring& line);   // one line of downloads.txt
struct Page { std::wstring url, title; bool pinned = false; int group = 0; bool priv = false; int beside = 0; bool right = false; float part = .5f; int away = -1, awayGroup = 0; };   // beside: a number it shares with the page it is split with, 0 for none
                                                                                                                    // priv: kept from agents
// A tab group. It is kept until it is deleted: `tabs` is what it holds, also while it is closed.
struct Group { int id = 0; std::wstring name; int color = 0; bool folded = false, open = false; std::vector<Page> tabs; };
struct SavedWindow { std::vector<Page> tabs; int active = 0, x = 0, y = 0, w = 0, h = 0; bool max = false, main = false; };
struct Closed { Page page; std::shared_ptr<SavedWindow> window; };   // for Ctrl+Shift+T: one tab, or a whole side window
struct Store {
    std::wstring folder; std::vector<Page> recent; std::vector<std::shared_ptr<Saved>> downloads;   // newest first
    std::vector<std::shared_ptr<Group>> groups; Group* group(int id) const; Group* addGroup(); void saveGroups();
    void saveDownloads(); std::vector<SavedWindow> session; std::map<std::wstring, int> number;
    void load(const std::wstring& dir);
    std::set<std::wstring> origins;   // sites that may hold a login, so "Forget logins" can clear each one
    void flip(const wchar_t* key) { auto& n = number[key]; n = n == 1 ? 0 : 1; saveNumbers(); }   // every switch is turned here
    bool sawOrigin(const std::wstring& url);
    void saveOrigins();
    void visited(const Page& p);
    void saveSession(const std::vector<SavedWindow>& windows); void saveClosed(const std::vector<Closed>& all); std::vector<SavedWindow> closedWindows() const;
    void saveRecent(); void saveNumbers();
};
