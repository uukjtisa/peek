// The window that asks who is using Peek, and the one in front of a locked profile. Neither needs the engine, so both are there at once.
#pragma once
#include "profile/profiles.h"
#include <windows.h>
std::wstring startClass(const std::wstring& root);
// Runs until something is picked, then starts that Peek with what was asked for. Later launches add to `open`.
int runStartWindow(const std::wstring& root, std::vector<std::wstring> open, bool phone, bool reload);
std::wstring lockClass(const std::wstring& root, const std::wstring& id);
bool unlockProfile(const std::wstring& root, const Profile& p, std::vector<std::wstring>& open);   // true once Windows says it is the owner
