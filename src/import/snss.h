// The tabs another browser has open, from its session file. No Windows calls, so it can be tested.
#pragma once
#include <string>
#include <vector>
struct OtherTab { std::wstring url, title; bool pinned = false; };
std::vector<OtherTab> readSession(const std::string& bytes);   // of Chrome, Edge, Brave, Vivaldi and Opera: windows in turn, tabs in their order
