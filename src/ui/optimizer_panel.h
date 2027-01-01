// The Optimizer's gauge in the bar and the panel under it.
#pragma once
#include "ui/canvas.h"
#include <functional>

enum class OptAct { Squeeze, Quiet, Open, Saver, Pack, Monitoring };
struct OptTab { std::wstring name, state; double mb = 0; Picture icon; };
struct OptView {
    double mb = 0, saved = 0; bool known = false, done = false, quiet = true, open = true, saver = false; std::vector<OptTab> tabs; int more = 0;   // done: just squeezed
    double disk = -1, won = 0; int packing = -1; bool packed = false;                                                                                 // packing: percent, -1 when it isn't
    std::function<void(OptAct)> act;
};
void drawGauge(Canvas& c, float x, float y, float size, int fill, const D2D1_COLOR_F& ink);   // fill: 0 to 100
void showOptimizer(HWND owner, POINT corner, OptView v);                                      // `corner`: its top right
void updateOptimizer(OptView v); bool optimizerOpen(); bool optimizerClosedJustNow();
