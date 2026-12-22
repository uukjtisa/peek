// The one bar: tabs, address and buttons. It draws a BarModel and reports what was pressed.
#pragma once
#include "ui/bar_layout.h"
#include "ui/canvas.h"
#include <functional>

enum class Part { None, Drag, Back, Forward, Reload, Tab, CloseTab, Sound, AllTabs, Add, Extension, Phone, Pin, More, Minimise, Maximise, Close };
struct BarTab { const void* id = nullptr; std::wstring title, address, url; bool asleep = false, loading = false, insecure = false; int sound = 0;   /* 1 playing, 2 muted */ bool pinned = false; Picture icon; };
struct BarExtension { std::wstring name, badge; Picture icon; wchar_t glyph = 0; bool on = false; };   // a glyph replaces the picture
struct BarModel {
    std::vector<BarTab> tabs; int active = 0; std::vector<BarExtension> extensions;
    bool canBack = false, canForward = false, phone = false, pinned = false, maximised = false;
};
class Bar {
public:
    std::function<void(Part, int)> press;             // int: tab or extension index
    std::function<void(int, POINT, bool)> grab;       // a tab was pressed: index, screen point, was it already open
    std::function<void(POINT)> dragMove, dragDrop;    // while the mouse is held; screen points
    std::function<void(HWND)> dragLost;
    std::function<void()> dragCancel;                 // Esc
    std::function<void(int)> closeTab;                // middle click
    std::function<void(int)> extensionMenu;           // right click
    std::function<void(int, POINT)> tabMenu;          // right click on a tab; screen point
    std::function<void(const std::wstring&)> go;      // Enter in the address
    std::function<bool(UINT vk)> key;                 // shortcuts while the address has focus
    std::function<void()> left;                       // editing ended

    HWND create(HWND parent);
    HWND hwnd() const { return hwnd_; }
    void set(BarModel m);
    const BarModel& model() const { return m_; }
    void edit(const std::wstring& text);
    void stopEdit();
    bool editing() const { return edit_ != nullptr; }
    void flash(int tab);
    Part hit(POINT client, int* index = nullptr) const;   // physical pixels
    POINT below(Part p, int index = 0, bool rightEdge = false) const;   // screen point under a button
    void hoverMaximise(bool on);
    void relayout(bool keepActive = true);

    // Tab dragging. Lefts are in 96-dpi units, points are on the screen.
    void drag(int tab, float left);                   // draw this tab there; -1 lets it slide home
    float insideTab(int tab, POINT screen) const;     // how far into the tab a point is
    float tabLeft(POINT screen, float inTab) const;
    float stripStart() const { return l_.strip.x; }
    int slotFor(POINT screen, float inTab, int dragged = -1) const;   // where a tab held here belongs
private:
    HWND hwnd_ = nullptr, edit_ = nullptr, tip_ = nullptr; HFONT font_ = nullptr; HBRUSH tabBrush_ = nullptr;
    BarModel m_; bar::Layout l_; Part hot_ = Part::None, down_ = Part::None; int hotI_ = 0, downI_ = 0, flash_ = -1; float turn_ = 0; bool tracking_ = false;
    int dragged_ = -1; float dragLeft_ = 0; std::vector<std::pair<const void*, float>> shown_;   // where each tab is drawn while they slide
    void slide(); float shownLeft(int i) const;
    bar::Held held_; void hold(); void letGo();   // tabs keep their width while the mouse is closing them, so the next close button comes to it
    bool closable(int i) const { return i == m_.active || (l_.tabs[i].w >= bar::kCloseHover && !(i < (int)m_.tabs.size() && m_.tabs[i].pinned)); }
    float soundLeft(int i) const { auto& t = l_.tabs[i]; return i == m_.active || t.w >= bar::kSoundMin ? closeLeft(i) - 22 : 6; }
    float closeLeft(int i) const { auto& t = l_.tabs[i]; return t.w - (i == m_.active || t.w >= bar::kCloseMin ? 25 : 20); }
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK editProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    LRESULT on(UINT, WPARAM, LPARAM);
    void paint(); void placeEdit(); void hover(Part p, int i); std::wstring tipFor(Part p, int i) const;
    const bar::Span* span(Part p, int i) const;
};
