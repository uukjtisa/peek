// The Optimizer: squeezes the memory of pages that are quiet (rules in optimize/squeeze), packs Peek's own folder on the disk, and the panel under the gauge.
#pragma once
#include "app/monitor.h"
#include "app/ceiling.h"
#include "optimize/limit.h"
#include "optimize/squeeze.h"
#include "ui/optimizer_panel.h"
#include <atomic>

struct Shared; class Window;
class Optimizer {
public:
    explicit Optimizer(Shared& s) : s_(s) {}
    ~Optimizer() { *stop_ = true; }
    void tick();                                       // every ten seconds
    void squeeze();                                    // the button: every page that isn't busy, at once
    void press(Window* w); int fill() const;           // the gauge: its panel, and how full it is. -1: the user took it out of the bar
    void hide(bool on); void pack();                   // packs, or stops packing
    double saved() const;
    void read(const Reading& r); void now(double mb, double cpu);   // every reading of Monitor's comes through here. now: only the sums are new
    void set(const std::wstring& what, int v); std::wstring json() const;   // limit: MB, 0 off. hard: 1 or 0. cpu: percent of the PC, 0 off. timer: seconds, 0 off
    void arm(); void onTimer();                                    // the user's own timer: squeezes every page that isn't busy, like the button
    void shown(const Tab& t);                                      // the user goes to that tab: nothing holds its page back from that moment
    void careful();                                                // the last run ended badly: nothing that holds pages back this time
private:
    struct Was { Pressed last; double before = 0, now = 0; };
    Shared& s_; std::map<DWORD, Was> was_; double mb_ = 0, cpu_ = 0, disk_ = -1, won_ = 0; ULONGLONG doneAt_ = 0; int shown_ = -2;
    std::shared_ptr<std::atomic<bool>> stop_ = std::make_shared<std::atomic<bool>>(false); int packing_ = -1;
    std::vector<OptTab> tabs_; int more_ = 0; bool known_ = false;
        struct Grown { ULONGLONG of = 0; double base = 0; bool told = false; }; std::map<int, Grown> grown_; Ceiling ceiling_; std::map<int, std::vector<DWORD>> runs_; std::map<int, ULONGLONG> asked_, freed_; bool want_ = false, due_ = false, stuck_ = false;
    bool quietly_ = false; int limit() const, cpuLimit() const, every() const; bool hard() const; void ease(const Reading& r, bool canSqueeze); void hold(const Reading& r); void listen(); void offer(Tab* t, double mb, double base); OptView view(); void show(); void weigh(); void act(OptAct a); bool on(const wchar_t* off) const;
};
