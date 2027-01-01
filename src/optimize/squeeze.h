// When a page's process may be squeezed: plain rules, no Windows, tested.
// Squeezing hands the memory a page isn't touching back to Windows, which keeps it compressed. The page keeps running and gets back what it touches.
// Squeeze until it sticks: a page cleans up after itself some seconds after it loaded, and that brings everything back once. So a page that grew again is
// squeezed again, each time after twice the wait. One that stays small is left alone, and one that really uses its memory is soon hardly ever asked.
// Measured with eight pages: 654 MB became 182, the PC had 343 MB more, and it stayed that way without another squeeze.
#pragma once
#include <map>

struct Pressed { unsigned long long at = 0; double after = 0; bool settled = false; int tries = 0; };   // when last, what was left of it, whether `after` was read since, and how often it grew back
struct ProcessNow { double mb = 0, cpu = 0; bool front = false, held = false; int idle = 0; unsigned long long loaded = 0; };   // cpu: percent of one core. held: sound, download, loading. idle: seconds since the user touched anything. loaded: when its page last finished

constexpr double kQuiet = 2.5, kQuietBehind = 10, kWorth = 24, kGrewBy = 1.3;   // above this much processor a page is busy: a video, a game, a call. Behind another tab, news and ads may go on. Below kWorth MB there is nothing to win
constexpr unsigned long long kSettle = 12000, kFirstWait = 10000, kLongestWait = 5 * 60 * 1000, kLongestTight = 20000;
constexpr int kLeftAlone = 45, kLeftAloneTight = 5;

unsigned long long waitAfter(int tries, bool tight);
Pressed pressedAgain(const Pressed* last, unsigned long long loaded, unsigned long long now);   // what to remember of the squeeze that happens now
bool maySqueeze(const ProcessNow& p, const Pressed* last, unsigned long long now, bool quietTabs, bool openTab, bool tight = false);   // tight: over the memory limit, so sooner again
