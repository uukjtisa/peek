// The shield's panel under its button, and the question after a click was watched.
#pragma once
#include "shield/rules.h"
#include <windows.h>
#include <functional>

enum class ShieldAct { Hide, Catch, Broken, Home, Teach };
struct ShieldView { std::wstring host; Guard level = Guard::Strong, start = Guard::Strong; int traps = 0; std::function<void(Guard)> set; std::function<void(ShieldAct)> act; };
void showShieldPanel(HWND owner, POINT corner, ShieldView v);   // `corner`: its top right
void updateShieldPanel(int blocked, std::vector<std::pair<std::wstring, int>> by);   // the count arrives a moment later
bool shieldPanelOpen(); bool shieldPanelClosedJustNow();                                // a second press on the button closes it
struct ShieldAsk { std::wstring title, text, yes, no; std::vector<std::pair<std::wstring, bool>> options; std::function<void(bool, std::vector<bool>)> done; };
void showShieldAsk(HWND owner, ShieldAsk a);
