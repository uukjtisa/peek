// What Peek remembers between runs: open tabs, recent pages, window place.
#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
struct Saved { std::wstring path; int state = 0; };   // a download: 0 running, 1 done, 2 stopped
struct Page { std::wstring url, title; bool pinned = false; };
struct SavedWindow { std::vector<Page> tabs; int active = 0, x = 0, y = 0, w = 0, h = 0; bool max = false; };
struct Store {
    std::wstring folder; std::vector<Page> recent; std::vector<std::shared_ptr<Saved>> downloads;   // newest first
    void saveDownloads(); std::vector<SavedWindow> session; std::map<std::wstring, int> number;
    void load(const std::wstring& dir);
    std::set<std::wstring> origins;   // sites that may hold a login, so "Forget logins" can clear each one
    bool sawOrigin(const std::wstring& url);
    void saveOrigins();
    void visited(const Page& p);
    void saveSession(const std::vector<SavedWindow>& windows);
    void saveRecent(); void saveNumbers();
};
