// What a downloaded file looks like: a small picture of it and how long it plays. Slow, so never on the window's thread.
#pragma once
#include <string>

struct FileLook { std::string png; int seconds = 0; };
FileLook lookAtFile(const std::wstring& path, bool picture);
