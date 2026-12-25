// Which programs keep a folder from being moved, and ending them when the user says so. Windows' own programs are named, never ended.
#pragma once
#include <string>
#include <vector>
#include <windows.h>

struct Holder { DWORD pid = 0; ULONGLONG born = 0; std::wstring name, why; bool admin = false, windows = false, asked = false; };   // admin: only an administrator may end it. asked: it was told to close and is still there
std::vector<Holder> holdersOf(const std::wstring& folder);
bool endHolder(Holder& h, bool force);                        // asks it to close, and ends it when it has no window or force is set. True when it is gone
bool endAsAdmin(HWND owner, std::vector<Holder>& all, bool force);   // Windows asks the user first. False: they said no
int runEnd(const std::vector<std::wstring>& args);            // what the administrator's copy does: --end pid:born ... [--force]
