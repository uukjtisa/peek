// peek://monitoring: what Peek uses, the optimizers, and the network tools.
// Nothing here runs unless that page asks, so it costs nothing while the page is closed.
#pragma once
#include "app/store.h"
#include "net/network.h"
#include <windows.h>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct Shared; struct Tab;
class Monitor {
public:
    explicit Monitor(Shared& s) : s_(s) {}
    ~Monitor() { if (job_) job_->stop = true; }
    void asked(Tab* page, const std::wstring& what, const std::wstring& id);   // a button on the page, or its two-second question
    void loaded(const std::wstring& url, int ms);                              // every finished page, for the Speed part
private:
    struct Load { std::wstring site; int ms; };
    struct Undo { HWND window; int at; Page page; };
    Shared& s_; std::vector<Load> loads_; int opened_ = -1; std::vector<Undo> undo_;
    std::map<DWORD, ULONGLONG> spent_; ULONGLONG when_ = 0; std::shared_ptr<NetJob> job_;
    void measure(); void disk(); void clearCache(); void close(const std::vector<int>& ids); void bringBack(); void network(const std::wstring& what, const std::wstring& id);
};
