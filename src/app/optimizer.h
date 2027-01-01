// The Optimizer: squeezes the memory of pages that are quiet (rules in optimize/squeeze), packs Peek's own folder on the disk, and the panel under the gauge.
#pragma once
#include "app/monitor.h"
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
private:
    struct Was { Pressed last; double before = 0, now = 0; };
    Shared& s_; std::map<DWORD, Was> was_; std::map<DWORD, std::pair<ULONGLONG, ULONGLONG>> spent_; std::map<DWORD, double> cpu_; double mb_ = 0, disk_ = -1, won_ = 0; ULONGLONG doneAt_ = 0; int shown_ = -2;
    std::shared_ptr<std::atomic<bool>> stop_ = std::make_shared<std::atomic<bool>>(false); int packing_ = -1;
    std::vector<OptTab> tabs_; int more_ = 0; bool known_ = false;
    void look(bool now); void read(const std::vector<PageProcess>& all, bool now); OptView view(); void show(); void weigh(); void act(OptAct a); bool on(const wchar_t* off) const; void flip(const wchar_t* off);
};
