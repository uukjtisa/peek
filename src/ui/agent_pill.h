// The agent's pill as a small window of its own, above every other window: who is at work, and Stop. For when Peek's own bar can't be seen.
#pragma once
#include <windows.h>
#include <functional>
#include <string>
struct AgentPill {
    std::wstring name, full; int state = 1; bool brief = true;   // name: what it shows. full: what it shows under the mouse
    int x = -1, y = -1;                                          // where the user left it, -1 for the usual place
    std::function<void(POINT)> menu, call; std::function<void()> stop; std::function<void(int, int)> moved;
};
void showAgentPill(AgentPill p); void hideAgentPill(); HWND agentPill();
void liftAgentPill(const std::function<bool(HWND)>& leave);   // back on top when another window that stays on top covers it, except those `leave` says to leave
