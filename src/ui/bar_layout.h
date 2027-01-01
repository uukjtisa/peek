// Where everything on the bar goes, in 96-dpi units. No window code, so it can be tested.
#pragma once
#include <vector>

namespace bar {
constexpr float kHeight = 36, kButton = 32, kButtonH = 28, kCaption = 44, kGap = 3, kAll = 48, kLine = 33;
constexpr float kActive = 380, kActiveMin = 150, kTab = 136, kTabMin = 34, kDragMin = 40, kPinned = 36, kActiveShare = 200;   // the open tab gives way down to this so the others keep a close button
constexpr float kActivePins = 112;   // and to this when pinned tabs would have to go otherwise
constexpr float kCloseMin = 58, kCloseHover = 40;   // a close button always shows, or only under the mouse. It never takes more than half a tab
constexpr float kSoundMin = 82;   // a tab that plays never gets thinner: its icon, a mute button and a close button
// A narrow window: Forward and the gauge go into the menu, and the open tab gets their room.
constexpr float kTight = 680, kDragTight = 28, kActiveTight = 170, kDot = 20, kTypeAlone = 900, kTypeRoom = 300, kSpare = 18;   // below kTypeAlone wide, an address with less than kTypeRoom to type in gets the row to itself
struct Span { float x = 0, w = 0; bool has(float p) const { return p >= x && p < x + w; } };
struct Layout {
    Span agent, stop;                     // an agent at work: its name, and Stop
    Span lead, face;                      // which window this is (nothing when there is only one), and whose
    Span back, forward, reload, strip, all, add, drag, gauge, more, minimise, maximise, close;
    std::vector<Span> chips;              // the coloured names in front of tab groups
    std::vector<Span> tabs, extensions;   // tab spans are already scrolled; clip them to `strip`
    int first = 0, last = 0;              // the tabs that show, whole ones only: [first, last), and `pins`. The rest are in the list
    int pins = 0; float pinsW = 0;        // so many pinned tabs stay at the left while the others move past them, and the room they take
    float scroll = 0;                     // where the strip starts in the full row
    bool fits(int i) const { return (i >= 0 && i < pins) || (i >= first && i < last); }
    float inRow(float x) const { x -= strip.x; return x < pinsW ? x : x + scroll; }   // from a place on the bar to one in the full row
};
struct Held { float active = 0, tab = 0; };   // widths to keep while the mouse is closing tabs; 0 = none
// A tab group: its first tab, how many, how wide its name is. Folded, only the name shows.
struct Chip { int first = 0, count = 0; float w = 0; bool folded = false; };
struct Shape { float active = kActive; std::vector<Chip> chips; int start = 0; bool list = false, edit = false; std::vector<int> loud; int shown = 0; bool lead = false, face = false, gauge = true; float agent = 0, stop = 0; bool agentLeft = false; };   // `active`: what the open tab's text needs
// How many extension buttons fit: the list and the shield always, others while the tabs keep a fair share.
int extensionRoom(float width);
// `from`: the first tab to show; -1 keeps the open tab in view and otherwise stays near `shape.start`. `shape.list`: the list is open, so its button stays. `shape.edit`: an address is being typed. `loud`: tabs that play sound. `shown`: how many tabs show now; one more needs kSpare of extra room, so a hand resizing at the edge doesn't make tabs come and go.
Layout arrange(float width, int tabs, int active, int extensions, int from, Held held = {}, int pinned = 0, const Shape& shape = {});
Layout floating(float width);   // a floating player: its name, which moves the window, back to its tab (in `add`), and close
// Where a held tab lands: its place among the others, and the group it joins (an index into `chips`, -1 for none).
// `was` is the group it is in now; it takes a little more to leave a group than to stay.
struct Drop { int at = 0, group = -1; };
Drop dropTab(const std::vector<float>& widths, const std::vector<Chip>& chips, int dragged, float left, int was);
Drop dropPair(std::vector<float> widths, std::vector<Chip> chips, int first, float left, int group);   // two joined tabs held as one, `first` and the one after it. `at` is where the first of them goes
// The list of all tabs: one line per tab and per group name, top to bottom as the row is left to right. A folded group is only its name.
struct Line { int tab = -1, group = -1; bool head = false; };
std::vector<Line> listLines(int tabs, const std::vector<Chip>& chips);
// Where a held line belongs when its top is at `top`: its place among the other tabs, and for a tab the group it joins.
Drop dropLine(int tabs, const std::vector<Chip>& chips, Line held, float top);
int stepGroup(int tabs, const std::vector<Chip>& chips, int group, int way);   // one block up (-1) or down (1)
// Where a whole group lands: the index its first tab takes once the group is out of the row. Never inside another group.
int dropGroup(const std::vector<float>& widths, const std::vector<Chip>& chips, int group, float left);
}
