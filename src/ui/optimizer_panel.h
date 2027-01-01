// The Optimizer's gauge in the bar and the panel under it.
#pragma once
#include "ui/canvas.h"
#include <functional>

enum class OptAct { Squeeze, Limit, Hard, Cpu, Timer, Quiet, Open, Saver, Pack, Monitoring };
struct OptTab { std::wstring name, state; double mb = 0; Picture icon; };
struct OptView {
    double mb = 0, cpu = 0, saved = 0; int fill = 0, limit = 1000, most = 8000, cpuLimit = 50; bool limited = true, hard = false, cpuLimited = false, stuck = false, timed = false; int every = 60;   // every: seconds between two squeezes, while `timed`. limit: MB, used while `limited`. stuck: over it, and all that is left is in use
    bool known = false, done = false, quiet = true, open = true, saver = false; std::vector<OptTab> tabs; int more = 0;   // done: just squeezed
    double disk = -1, won = 0; int packing = -1; bool packed = false;                                                                                 // packing: percent, -1 when it isn't
    std::function<void(OptAct)> act; std::function<void(const wchar_t* what, int v)> set;   // what: limit, hard or cpu, see Optimizer::set
};
void drawGauge(Canvas& c, float x, float y, float size, int fill, const D2D1_COLOR_F& ink);   // fill: 0 to 100
void showOptimizer(HWND owner, POINT corner, OptView v);                                      // `corner`: its top right
void updateOptimizer(OptView v); void updateOptimizer(double mb, double cpu, int fill); bool optimizerOpen(); bool optimizerClosedJustNow();
