// Where everything on the bar goes, in 96-dpi units. No window code, so it can be tested.
#pragma once
#include <vector>

namespace bar {
constexpr float kHeight = 36, kButton = 32, kButtonH = 28, kCaption = 44, kGap = 2;
constexpr float kActive = 380, kActiveMin = 120, kTab = 136, kTabMin = 34, kDragMin = 40, kPinned = 36, kActiveShare = 200;   // the open tab gives way down to this so the others keep a close button
constexpr float kCloseMin = 58, kCloseHover = 36;   // a close button always shows, or only under the mouse
constexpr float kSoundMin = 84;   // room for a speaker beside the close button; narrower, it takes the icon's place
struct Span { float x = 0, w = 0; bool has(float p) const { return p >= x && p < x + w; } };
struct Layout {
    Span back, forward, reload, strip, all, add, drag, phone, pin, more, minimise, maximise, close;
    std::vector<Span> tabs, extensions;   // tab spans are already scrolled; clip them to `strip`
    bool overflow = false;                // tabs do not fit, so the "all tabs" count shows
    float scroll = 0, scrollMax = 0;
};
// `scroll` < 0 means "keep the active tab in view".
struct Held { float active = 0, tab = 0; };   // widths to keep while the mouse is closing tabs; 0 = none
// Where a held tab belongs: it passes a neighbour once it covers half of it. `left` is within the strip.
int slot(const std::vector<float>& widths, int dragged, float left);
Layout arrange(float width, int tabs, int active, int extensions, float scroll, Held held = {}, int pinned = 0);
}
