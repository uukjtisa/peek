// "Is it you?": the Windows PIN, fingerprint or face, or the password on a PC without them.
#pragma once
#include <windows.h>
#include <functional>
#include <string>
// Answers later, through `to`: a window that runs the std::function<void()>* it gets with `message`.
void askOwner(HWND over, HWND to, UINT message, const std::wstring& why, std::function<void(bool)> done);
