// peek --headless: one bare page for tests and pictures, on a desktop of its own that nobody sees. No window, no tabs, no shield, none of the user's data.
#pragma once
#include <string>
#include <vector>
int runHeadless(const std::vector<std::wstring>& args);       // starts the one below on the hidden desktop, waits for it, cleans up after it
int headlessHost(const std::vector<std::wstring>& args);
