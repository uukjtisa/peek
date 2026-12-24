// Moving Peek's whole folder to another drive, and back. A process of its own does it while Peek is closed.
// The old place becomes a signpost (a junction), so every path stays the same: extensions keep their data, and nothing else has to know.
#pragma once
#include <string>
#include <windows.h>

struct DataHome { std::wstring real; bool moved = false, lost = false; };   // real: where the files are. lost: on a drive that isn't there now
DataHome dataHome(const std::wstring& root);
std::wstring moveProblem(const std::wstring& root, const std::wstring& target);   // why it can't go there, or empty. target: a folder, "" for back home
int moveData(const std::wstring& root, const std::wstring& target, DWORD after);   // the helper's whole life; it starts Peek again
void sweepMoved(const std::wstring& root);                                         // deletes the copy left behind, once Peek has been running from the new place
