// When a page's process may be squeezed: plain rules, no Windows, tested.
// Squeezing hands the memory a page isn't touching back to Windows, which keeps it compressed. The page keeps running and gets back what it touches.
#pragma once
#include <map>

struct Pressed { unsigned long long at = 0; double after = 0; bool settled = false; };          // when last, what was left of it, and whether `after` was read since
struct ProcessNow { double mb = 0, cpu = 0; bool front = false, held = false; int idle = 0; unsigned long long loaded = 0; };   // cpu: percent of one core. held: sound, download, loading. idle: seconds since the user touched anything. loaded: when its page last finished

constexpr double kQuiet = 2.5, kWorth = 24;                     // above this a page is busy: a video, a game, a call. Below this many MB there is nothing to win
constexpr unsigned long long kSettle = 12000, kAgain = 5 * 60 * 1000, kAgainTight = 60 * 1000;
constexpr int kLeftAlone = 45;

bool maySqueeze(const ProcessNow& p, const Pressed* last, unsigned long long now, bool quietTabs, bool openTab, bool tight = false);   // tight: over the memory limit, so sooner again
