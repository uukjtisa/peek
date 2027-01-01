// peek://monitoring: what Peek uses, the optimizers, and the network tools.
// While that page is closed only `pulse` runs: one light reading every 10 seconds, so its graphs have a past to show.
#pragma once
#include "app/store.h"
#include "common/readings.h"
#include "net/network.h"
#include <windows.h>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

struct Shared; struct Tab;
// One process of the engine, and the tabs whose pages (or frames of theirs) live in it. page: it draws pages; without tabs it is an extension or a spare.
struct PageProcess { DWORD pid = 0; bool page = false; std::set<Tab*> tabs; };
double ownMemory(HANDLE process);   // MB only that process uses, the number that comes back when it ends
class Monitor {
public:
    explicit Monitor(Shared& s) : s_(s) {}
    ~Monitor() { if (job_) job_->stop = true; }
    void asked(Tab* page, const std::wstring& what, const std::wstring& id);   // a button on the page, or its two-second question
    void processes(std::function<void(const std::vector<PageProcess>&)> done);   // the private engine's too
    void pulse(); const std::wstring& last() const { return last_; }   // the newest full reading, for agents
    void loaded(const std::wstring& url, int ms);                              // every finished page, for the Speed part
private:
    std::wstring last_; struct Load { std::wstring site; int ms; };
    struct Undo { HWND window; int at; Page page; };
    Shared& s_; std::vector<Load> loads_; int opened_ = -1; std::vector<Undo> undo_;
    Readings past_; std::map<DWORD, ULONGLONG> beatSpent_; ULONGLONG beatWhen_ = 0; void beat(double mb, double cpu); std::wstring beats() const;   // this session, in memory only
    std::map<DWORD, ULONGLONG> spent_; ULONGLONG when_ = 0; std::shared_ptr<NetJob> job_;
    void measure(); void disk(); void clearCache(); void close(const std::vector<int>& ids); void bringBack(); void network(const std::wstring& what, const std::wstring& id);
};
