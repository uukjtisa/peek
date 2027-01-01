// The memory limit: what to do when Peek uses more than the user allows. Plain rules, no Windows, tested.
// The gentlest thing first, one kind at a time, and it ends as soon as Peek is under the limit again.
#pragma once
#include <vector>

constexpr int kLimitAtFirst = 1000, kLimitLeast = 300;          // MB
constexpr unsigned long long kFreezeAfter = 2 * 60 * 1000, kLetGoAfter = 10 * 60 * 1000;
constexpr size_t kAtOnce = 3;                                   // tabs let go in one round: the next reading says whether more must go

struct TabNow { int id = 0; double mb = 0; bool busy = false, keep = false, frozen = false; unsigned long long away = 0; };   // busy: on screen, or held for any reason. keep: may be frozen, never let go. away: ms since it was looked at
enum class Ease { None, Squeeze, Freeze, LetGo, Stuck };        // Stuck: what is left is in use
struct Relief { Ease what = Ease::None; std::vector<int> tabs; };
Relief relieve(double mb, double limit, bool canSqueeze, std::vector<TabNow> tabs);

// A page that grew far past what it was after it loaded. Squeezing doesn't help there, loading it again does.
struct Growth { double base = 0, now = 0; unsigned long long age = 0; };   // MB the page asked Windows for, in memory or not. age: ms since it loaded
bool outgrown(const Growth& g);

// The hard limit and the processor limit hold page processes only, never Peek itself, the engine's own process or the graphics: Peek's window and its switches must always answer.
constexpr double kFrontFloor = 250, kBackFloor = 30, kCpuFloor = 2;   // MB, MB, percent of the PC
struct PageNow { unsigned long pid = 0; double mb = 0; bool front = false; };   // front: on screen, or working for the user
struct Share { unsigned long pid = 0; double mb = 0, cpu = 0; };                // 0: not limited
std::vector<Share> shares(double limitMb, double othersMb, double limitCpu, const std::vector<PageNow>& pages);   // othersMb: everything that isn't a page
