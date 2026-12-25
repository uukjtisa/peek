// peek.exe is its own installer. Setting up, changing, repairing, moving and removing Peek, for this Windows user only, so Windows never asks for an administrator.
// Nothing is ever half there: the program goes in under another name, is compared, and only then takes its place. Windows' list of apps hears about it last, and is told first when it goes.
#pragma once
#include "app/holders.h"
#include "app/move.h"
#include "setup/plan.h"
#include <windows.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

struct SetupStep { std::wstring name; int state = 0; };                         // 0 waits, 1 now, 2 done
struct SetupView { bool running = false, done = false, failed = false, offline = false; int percent = 0; std::wstring why; std::vector<SetupStep> steps; CopyNow now; double speed = 0; int left = -1; std::vector<Holder> held; };   // now: what is copied or fetched this moment, speed in bytes a second, left in seconds. held: programs that keep the data from moving
std::vector<SetupPart> setupParts(); Installed installedNow(); std::wstring usualDir(); SetupWish wishNow(const std::wstring& root);   // wishNow: what is on this PC already
bool engineHere(); bool windows10(); bool usedHere(const std::wstring& root);
int wirePeek(const std::wstring& root, const std::vector<std::wstring>& flags);  // run by the installed peek.exe itself, so everything Windows keeps points at it
int runSetup(const std::wstring& root, const std::vector<std::wstring>& args, SetupCase as, const std::wstring& cwd);   // the window, or nothing when silent. -1: the user only wants to run Peek, so go on as usual

std::wstring handOver();   // the installed peek.exe, when this one is only what a move left behind

class Setup {
public:
    explicit Setup(std::wstring root) : root_(std::move(root)) {}
    ~Setup();
    void install(const SetupWish& w); void remove(bool keep); void bring(const std::wstring& dir); void cancel() { stop_ = true; } SetupView view(); int wait();
    std::wstring exe() const { return exe_; }
private:
    struct Job { std::wstring name; int weight; bool must; std::function<bool()> run; };
    std::wstring root_, exe_; std::thread* on_ = nullptr; std::mutex m_; SetupView v_; std::atomic<bool> stop_ = false; int base_ = 0, share_ = 0, all_ = 1; std::vector<std::pair<ULONGLONG, unsigned long long>> pace_;
    void go(std::vector<Job> jobs); void part(double k); void going(const CopyNow& n); bool fail(const std::wstring& why, bool offline = false);
    bool engine(); bool program(const std::wstring& dir); bool parts(const SetupWish& w); bool shield(); bool first(); bool wire(const SetupWish& w); bool list(const SetupWish& w); bool close(); void takeData(std::vector<Job>& j, const std::wstring& dir);
};
