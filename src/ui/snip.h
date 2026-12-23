// Marks a part of the page: a still picture of it covers the page, a box is dragged on it, and `done` gets the box in the picture's pixels.
#pragma once
#include "ui/canvas.h"
#include <functional>
void showSnip(HWND owner, RECT screen, Picture shot, const std::wstring& verb, std::function<void(RECT)> done);
void closeSnip();
