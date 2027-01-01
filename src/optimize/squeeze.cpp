#include "optimize/squeeze.h"
#include <algorithm>

unsigned long long waitAfter(int tries, bool tight) { return (std::min)(kFirstWait << (std::min)(tries, 10), tight ? kLongestTight : kLongestWait); }
Pressed pressedAgain(const Pressed* last, unsigned long long loaded, unsigned long long now) {
    Pressed n; n.at = now; if (!last || loaded > last->at) return n;
    n.tries = now - last->at > 4 * waitAfter(last->tries, false) ? 0 : last->tries + 1; return n;   // it held for long, so what came since is new
}
bool maySqueeze(const ProcessNow& p, const Pressed* last, unsigned long long now, bool quietTabs, bool openTab, bool tight) {
    if (p.held || p.cpu > (p.front ? kQuiet : kQuietBehind) || p.mb < kWorth || !(p.front ? openTab : quietTabs)) return false;
    if (p.loaded && now - p.loaded < kSettle) return false;     // still settling
    // The open tab: once when its page has settled, or while nobody touches the PC. Never under somebody's hands.
    if (p.front && p.idle < (last && last->at > p.loaded ? (tight ? kLeftAloneTight : kLeftAlone) : 3)) return false;
    if (!last || p.loaded > last->at) return true;              // never yet, or another page since
    return last->settled && now - last->at + 500 >= waitAfter(last->tries, tight) && p.mb > last->after * kGrewBy + 8;
}
