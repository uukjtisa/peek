#include "optimize/squeeze.h"

bool maySqueeze(const ProcessNow& p, const Pressed* last, unsigned long long now, bool quietTabs, bool openTab, bool tight) {
    if (p.held || p.cpu > kQuiet || p.mb < kWorth || !(p.front ? openTab : quietTabs)) return false;
    if (p.loaded && now - p.loaded < kSettle) return false;     // still settling
    // The open tab: once when its page has settled, or while nobody touches the PC. Never under somebody's hands.
    if (p.front && p.idle < (last && last->at > p.loaded ? kLeftAlone : 3)) return false;
    if (!last) return true;
    if (p.loaded > last->at) return true;                       // another page since
    // What it took back it needed. Only a page that grew well past that is worth another go, and never often.
    return now - last->at >= (tight ? kAgainTight : kAgain) && p.mb > last->after * (tight ? 1.25 : 1.5) && p.mb - last->after > kWorth;
}
