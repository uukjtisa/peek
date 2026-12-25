// Moving Peek's whole folder to another drive, and back. A process of its own does it while Peek is closed.
// The old place becomes a signpost (a junction), so every path stays the same: extensions keep their data, and nothing else has to know.
#pragma once
#include <functional>
#include <string>
#include <windows.h>

struct DataHome { std::wstring real; bool moved = false, lost = false; };   // real: where the files are. lost: on a drive that isn't there now
DataHome dataHome(const std::wstring& root);
std::wstring moveProblem(const std::wstring& root, const std::wstring& target);   // why it can't go there, or empty. target: a folder, "" for back home
struct CopyNow { std::wstring file; unsigned long long bytes = 0, all = 0; int files = 0, of = 0; };   // file: inside the folder. of: how many files in all
using CopyTell = std::function<bool(const CopyNow&)>;                                // false: stop, and take back what was copied
std::wstring moveNow(const std::wstring& root, const std::wstring& target, const CopyTell& tell = {});   // Peek is closed already. Why it failed, or empty. tell: no window of Windows' own, this hears how far it is
std::wstring dataGoal(const std::wstring& root, const std::wstring& dir);   // where the data goes when the program lives in dir: a folder, "" for back home, "-" when it is on that drive already
unsigned long long dataSize(const std::wstring& root);
int moveData(const std::wstring& root, const std::wstring& target, DWORD after);   // the helper's whole life; it starts Peek again
void sweepMoved(const std::wstring& root);                                         // deletes the copy left behind, once Peek has been running from the new place
