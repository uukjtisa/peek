// What the user sees of an agent at work: its cursor with its name, and an edge around the window it is in. Clicks go straight through both.
#pragma once
#include <windows.h>
#include <string>
int moveAgentCursor(HWND window, POINT screen, const std::wstring& name, bool press);   // how many milliseconds until it is there
void glanceAgentCursor(HWND window, RECT page, const std::wstring& name, int how);        // 0: reads over the page. 1, -1: goes along with a scroll down or up
void tapAgentCursor(HWND window, int ms);                                                 // types for that long
void markAgentEdge(HWND window, int state);   // 1 working, 2 waiting, 3 full control
void hideAgentMarks(HWND window = nullptr);   // null: all of them
void shieldFromUser(HWND window, RECT screen);   // takes the user's clicks on that part, while the rule says so; an empty rectangle ends it
void settleAgentMarks();   // after windows changed places
