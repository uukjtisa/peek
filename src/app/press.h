// Files that take less room on the disk. Windows keeps them compressed (what "compact /exe" does) and hands them out as if they weren't: same names, same contents, no program notices.
#pragma once
#include <string>
bool pressFile(const std::wstring& path, bool tight);                 // tight: smallest, for what is read now and then. Else quick to open, for the program itself
long long pressFolder(const std::wstring& dir);                       // everything in it that gains by it; how many bytes the disk got back
long long roomOf(const std::wstring& path);                           // what a file really takes
