// What a downloaded file looks like: a small picture of it and how long it plays. Slow, so never on the window's thread.
#pragma once
#include <string>

struct FileLook { std::string png; int seconds = 0; };
struct SongLook { std::string title, artist, jpg; int seconds = 0; };   // UTF-8. jpg: its cover, small enough for a line in a list
FileLook lookAtFile(const std::wstring& path, bool picture);
SongLook lookAtSong(const std::wstring& path);                          // call it with COM started on this thread
