// Marks a part of the page: a still picture of it covers the page, a box is dragged on it, and `done` gets the box in the picture's pixels.
#pragma once
#include "ui/canvas.h"
#include <functional>
struct Snipping { std::wstring verb, say = L"Drag over what you want to search. Esc cancels"; bool now = false; std::function<void(RECT)> done; std::function<void()> closed; };   // now: no button, letting go is enough. closed: it is gone, with or without a box
void showSnip(HWND owner, RECT screen, Picture shot, Snipping how);
void showSnip(HWND owner, RECT screen, Picture shot, const std::wstring& verb, std::function<void(RECT)> done);
void closeSnip();
