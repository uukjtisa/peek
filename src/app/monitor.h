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
struct Use { double mb = 0, cpu = 0, asked = 0; bool timed = false; };   // mb: only that process uses it, the number that comes back when it ends. cpu: percent of the whole PC. asked: MB it asked Windows for, in memory or not. timed: cpu is known
// One look at everything Peek runs. Monitoring, its graphs, the gauge and the Optimizer's panel all show this one, so they can't disagree.
struct Reading { Use sum, peek; std::map<DWORD, Use> each; std::vector<PageProcess> all; };
class Monitor {
public:
    explicit Monitor(Shared& s) : s_(s) {}
    ~Monitor() { if (job_) job_->stop = true; }
    void asked(Tab* page, const std::wstring& what, const std::wstring& id);   // a button on the page, or its two-second question
    void live(); void watch();   // five times a second while somebody looks: the sums only, the same ones for the page and the panel
    void measure(bool asked = true);   // asked: by the page or an agent. Otherwise a page that is paused leaves it out
    const std::wstring& last() const { return last_; }   // the newest full reading, for agents
    void loaded(const std::wstring& url, int ms);                              // every finished page, for the Speed part
private:
    std::wstring last_; struct Load { std::wstring site; int ms; };
    struct Undo { HWND window; int at; Page page; };
    Shared& s_; std::vector<Load> loads_; int opened_ = -1; std::vector<Undo> undo_;
    Readings past_; long long beatAt_ = 0; std::wstring beats() const;   // this session, in memory only
    struct Spent { std::vector<std::pair<ULONGLONG, ULONGLONG>> past; double cpu = 0; bool timed = false; }; std::vector<DWORD> pids_; bool watching_ = false; ULONGLONG full_ = 0; std::map<DWORD, Spent> spent_; ULONGLONG out_ = 0; bool want_ = false; std::shared_ptr<NetJob> job_;
    void processes(std::function<void(std::vector<PageProcess>)> done); Use one(DWORD pid); void tell(const Reading& r); void disk(); void clearCache(); void close(const std::vector<int>& ids); void bringBack(); void network(const std::wstring& what, const std::wstring& id);
};
