# Peek's design standard

## A new surface in ten lines
1. Draw with `Canvas` (`src/ui/canvas.h`), in 96-dpi units.
2. Take every colour from `theme()`. `[M]` No colour value outside `src/ui/theme.cpp`.
3. A list of choices is `showMenu`. A yes/no question is `ask`. A short message is `hint`. Something that failed is `card`. Don't make a fifth kind.
4. Text is Segoe UI Variable: 13 for everything, 14 semibold for a heading, 18 semibold for a question's title.
5. Icons are Segoe Fluent Icons at 14, or 10 for the window buttons.
6. Corners: 4 for controls, 3 for the small squares. Windows rounds the floating windows.
7. Bar 36, buttons 32 by 28, menu rows 32, new-tab rows 34.
8. Accent means "on" or "focused". Red is only for Close and "Not secure".
9. Motion: only the bar slides (160 ms, ease out), and not when Windows animations are off.
10. Words: sentence case, a verb on the button, and a destructive question says what it leaves alone.

The approved picture is `design/peek-bar-mock.html`. `scripts/check-design.py` holds the `[M]` rule.

## Added after the mock
- Right of the tabs: extensions kept in the bar, the extension list, the ad blocker's shield (accent when blocking, grey when the site is allowed), the Optimizer's gauge, the profile, the menu. Stay on top (F7) and phone size (F8) are only in the menu.
- Close button: on every tab of 58 or wider, and under the mouse from 40. The open tab gives up width (down to 200) before the others lose theirs. After closing with the mouse, tabs keep their width until it leaves the bar.
- Speaker: a mute button left of the close button. A playing tab is never thinner than 82, so its icon, the speaker and the close button all fit. On a pinned tab the speaker is only a small mark on the icon. Grey when muted.
- The failure card: 360 wide, in the window's lower right corner, a red edge, up to three buttons with the main one first. It stays until closed and never takes the keyboard.
- Pinned tabs come first, 36 wide with only an icon, and full width while open.
- A menu choice that doesn't apply right now is shown faint, not hidden, so the others keep their place.
- A dragged tab follows the mouse and is drawn on top; the others ease into place.
- Peek's own pages (`res/pages`) share `page.css`, which repeats the theme's colours. Cards have 8 corners, controls 4.
- The open tab is as long as its address needs, from 136 to 380, and 380 while typing.
- Tab groups: a name in the group's colour before its tabs (20 high, corners 6), and a 2 px line under them. Eight colours in `theme.cpp`. Folded, only the name and the number of tabs show. The group card is 268 wide.
- Closed groups: rounded names on the home screen, above Recent.
- Floating player: no bar, on top, lower right corner.
- A menu row can have a small button at its right end (`Row::side`), for a switch that belongs to that row.
- Peek's pages share one sidebar in one order (`nav.js`, `page.css`). Below 680 wide the bar puts Forward and the gauge in the menu, and a group's name shrinks to a dot before the open tab gets unreadable.
- A card can also carry good news: accent edge instead of red. Same size, same place.
- Left end of the bar, only while a side window is open: Peek's mark on the main window, a move-back button on side windows. Same place, so one glance tells which it is.
- An agent at work has one colour, `agentColor`: orange while it works, grey while it waits, red with full control. It is used for its cursor, the 2 px edge of the window, the pill in the bar (26 high, corners 13, always with Stop) and the lock on a private tab, and for nothing else.
- A profile's face is a 20 px circle left of the menu, always there. Its colour comes from `faceColor`; the line under the bar in that colour is a choice, off at first.
- The start window and the lock window are Peek's own (`app/start_window`), drawn with the same `Canvas` and theme. They are the only windows that open before the engine.
- Google's rows and buttons are not shown at all without a Google login. A choice that is only impossible on this page is faint instead.
- Marking a part of the page (`ui/snip`): the page freezes under a dim, the box is clear with an accent edge, and its one action sits just below it.
- Zoom: a pill of 246 by 42 under the bar, right, where the downloads list also opens. Percentage in 14 semibold, smaller, bigger, Reset. It leaves 1.9 s after the last change, stays while pointed at, and never takes the keyboard.
- Starting: never an empty window. The home screen's last picture, or Peek's mark at 56 px with one dim line under it once it takes longer than about half a second.
- The Optimizer's panel (`ui/optimizer_panel`) is 344 wide like the shield's: one big number, one filled button, switches of 38 by 20, two of them with a slider under them, then the tabs that use the most (fewer on a low screen). The gauge has no number and no colour; it only fills.
- **Private is a shape and a darkness, never a colour.** Groups own the colours and the solid lines. A private tab is near-black in both themes, has a
  dashed edge and the mask in front, everywhere a tab is drawn: bar, side tabs, tab list, split. The mask never gives way to a speaker or a spinner.
- **The call window** (`peek://call`) and the setup window use the same cards, radius 10 to 14, and one filled button at most.
- **Two small buttons at the end of a menu row** (`Row::side`, `side2`) stand for things to do to what the row names. The row's own click does the main one.
- **Full screen is one thing** (`restful` in `core.js`): Peek's own, F or F11, the bars leave after 2.8 s of rest, Esc ends it, and the next file stays in it.
