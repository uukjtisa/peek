// The one bar: tabs, address and buttons. It draws a BarModel and reports what was pressed.
#pragma once
#include "ui/bar_layout.h"
#include "ui/canvas.h"
#include <functional>

enum class Part { None, Drag, Group, Back, Forward, Reload, Tab, CloseTab, Star, Sound, AllTabs, Add, Extension, Agent, AgentStop, Gauge, Lead, Face, More, Minimise, Maximise, Close };
struct BarTab { const void* id = nullptr; std::wstring title, address, url; bool asleep = false, loading = false, insecure = false; int sound = 0;   /* 1 playing, 2 muted */ bool pinned = false, priv = false, bolt = false, canStar = false, starred = false, beside = false, secret = false; bool apart = false;   /* split with a tab elsewhere in the row */ int join = 0;   /* a split: 1 its left half, 2 its right */ Picture icon; };
struct BarGroup { int id = 0, color = 0, first = 0, count = 0; std::wstring name; bool folded = false; };   // `first` and `count`: its tabs, side by side
struct BarExtension { std::wstring name, badge; Picture icon; wchar_t glyph = 0; bool on = false; float ring = -1; };   // a glyph replaces the picture
struct BarModel {
    std::vector<BarTab> tabs; std::vector<BarGroup> groups; int active = 0; std::vector<BarExtension> extensions;
    bool canBack = false, canForward = false, phone = false, pinned = false, maximised = false;
    int gauge = -1;   // how much memory Peek uses, 0 to 100. -1: not in the bar
    int lead = 0;   // 1: the main window, 2: a side window, 0: the only one
    std::wstring agentShort; bool agentLeft = false;   // the small pill: only a name and a square. agentLeft: beside Reload
    std::wstring agent; int agentState = 0, agents = 0;   // who is at work, and how: 1 working, 2 waiting, 3 full control
    Picture mark, face; std::wstring who; bool line = false; D2D1_COLOR_F color{};   // whose window this is
};
inline std::function<std::wstring(const wchar_t*)> keysOf;                 // which keys start an act now: the user can change them
std::wstring withKeys(const std::wstring& tip, const wchar_t* act);          // "New tab (Ctrl+T)"
class Bar {
public:
    bool has(Part p) const { auto* s = span(p, 0); return s && s->w > 0; }
    bool covers = false;                                   // it is drawn over the page (bar hidden, or full screen)
    bool carries = false;                                  // a floating window: its tab is the handle that moves it
    std::function<void(Part, int)> press;             // int: tab or extension index
    std::function<void(int, POINT, bool)> grab;       // a tab was pressed: index, screen point, was it already open
    std::function<void(POINT)> dragMove, dragDrop;    // while the mouse is held; screen points
    std::function<void(HWND)> dragLost;
    std::function<void()> dragCancel;                 // Esc
    std::function<void(int)> closeTab;                // middle click
    std::function<void(int)> extensionMenu;           // right click
    std::function<void(int, POINT)> tabMenu;          // right click on a tab; screen point
    std::function<void(bool)> agentSide;              // the pill was dragged to the other half of the bar
    std::function<void(int, POINT)> groupMenu;        // right click on a group's name; the group's id
    std::function<void(int, float)> groupMove;        // its name is being dragged; id, and where its left edge is in the row
    std::function<void(const std::wstring&)> go;      // Enter in the address
    std::function<void(const std::wstring&)> typing;  // the address, at every keystroke
    std::function<bool(UINT vk)> listKey;             // Up, Down and Enter, when a list is open under it
    std::function<bool(UINT vk)> key;                 // shortcuts while the address has focus
    std::function<void()> left;                       // editing ended

    HWND create(HWND parent);
    HWND hwnd() const { return hwnd_; }
    void set(BarModel m);
    bool tight() const { return !carries && l_.forward.w <= 0; }   // Forward and the pin are in the menu
    const BarModel& model() const { return m_; }
    void edit(const std::wstring& text);
    void stopEdit(); void retype(const std::wstring& text); void fill(const std::wstring& rest);   // the rest of the address, selected, so the next letter replaces it
    bool editing() const { return edit_ != nullptr; }
    std::wstring typed() const;
    void flash(int tab);
    Part hit(POINT client, int* index = nullptr) const;   // physical pixels
    POINT below(Part p, int index = 0, bool rightEdge = false) const;   // screen point under a button
    void hoverMaximise(bool on);
    void relayout(bool keepActive = true);
    bool fits(int tab) const { return l_.fits(tab); } int hidden() const;   // tabs that don't fit are only in the list
    std::vector<bar::Chip> chips() const { return shape().chips; } void listOpen(bool on) { list_ = on; relayout(); }

    // Tab dragging. Lefts are in 96-dpi units, points are on the screen.
    void drag(int tab, float left);                   // draw this tab there; -1 lets it slide home
    float insideTab(int tab, POINT screen) const;     // how far into the tab a point is
    float tabLeft(POINT screen, float inTab) const;
    float leftOf(int tab) const { return tab >= 0 && tab < (int)l_.tabs.size() ? l_.tabs[tab].x : l_.strip.x; }
    float stripStart() const { return l_.strip.x; }
    bar::Drop dropFor(POINT screen, float inTab, int dragged, int was) const;   // where a tab held here belongs; groups are indexes into the model's
    int groupSlot(int group, float left) const;
    void remember();                                  // tabs slide from where they are now to where the next change puts them
private:
    HWND hwnd_ = nullptr, edit_ = nullptr, tip_ = nullptr; HFONT font_ = nullptr; HBRUSH tabBrush_ = nullptr;
    BarModel m_; bar::Layout l_; Part hot_ = Part::None, down_ = Part::None; bool agentHeld_ = false, agentMoved_ = false; POINT agentAt_{}; int hotI_ = 0, downI_ = 0, flash_ = -1; float turn_ = 0; bool tracking_ = false;
    bool list_ = false; int dragged_ = -1; float dragLeft_ = 0; struct Spot { const void* id; float x, w; }; std::vector<Spot> shown_; int near_ = 0; int shownNow_ = 0;   // where each piece is drawn while it slides: tabs, group names, and the two buttons after them
    std::vector<Spot> spots() const; Spot drawn(const void* id, float x, float w) const; void slide(); float shownLeft(int i) const; float chipLeft(int g) const; float chipWidth(const BarGroup& g) const; bar::Shape shape() const;
    int heldGroup_ = 0; float inGroup_ = 0; POINT groupAt_{}; bool groupMoves_ = false; std::vector<float> rowWidths() const; std::vector<bar::Chip> chipsNow() const;
    bar::Held held_; void hold(); void letGo();   // tabs keep their width while the mouse is closing them, so the next close button comes to it
    bool closable(int i) const { return carries ? false : i == m_.active || (l_.tabs[i].w >= bar::kCloseHover && !(i < (int)m_.tabs.size() && m_.tabs[i].pinned)); }
    int other() const { if (dragged_ < 0 || dragged_ >= (int)m_.tabs.size() || !m_.tabs[dragged_].join) return -1; int o = dragged_ + (m_.tabs[dragged_].join == 1 ? 1 : -1); return o >= 0 && o < (int)m_.tabs.size() ? o : -1; }   // the half that travels with the held one
    bool held(int i) const { return i >= 0 && (i == dragged_ || i == other()); }
    bool joined(int i) const { if (i < 0 || i >= (int)m_.tabs.size() || i >= (int)l_.tabs.size() || !m_.tabs[i].join || carries) return false; int o = i + (m_.tabs[i].join == 1 ? 1 : -1); return o >= 0 && o < (int)m_.tabs.size() && o < (int)l_.tabs.size() && m_.tabs[o].join && ((l_.fits(i) && l_.fits(o)) || held(i)); }   // drawn as one with its other half
    bool starAt(int i) const { return i == m_.active && i < (int)m_.tabs.size() && m_.tabs[i].canStar && !edit_ && !carries && l_.tabs[i].w >= 170; }
    float starLeft(int i) const { auto& t = m_.tabs[i]; return closeLeft(i) - (t.sound || (t.priv && !t.secret) ? 44 : 22); }
    float soundLeft(int i) const { return closeLeft(i) - 22; }
    bool soundButton(int i) const { return i == m_.active || l_.tabs[i].w >= bar::kSoundMin; }   // narrower (a pinned tab), a small speaker sits on the icon and a click opens the tab
    float closeLeft(int i) const { auto& t = l_.tabs[i]; return t.w - (i == m_.active || t.w >= bar::kCloseMin ? 25 : 20); }
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK editProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    LRESULT on(UINT, WPARAM, LPARAM);
    bool quiet_ = false, erased_ = false; void paint(); void placeEdit(); void hover(Part p, int i); std::wstring tipFor(Part p, int i) const;
    const bar::Span* span(Part p, int i) const;
};
