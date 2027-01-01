// Files that take less room on the disk. Windows keeps them compressed (what "compact /exe" does) and hands them out as if they weren't: same names, same contents, no program notices.
#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <utility>
#include <vector>
bool pressFile(const std::wstring& path, bool tight);                 // tight: smallest, for what is read now and then. Else quick to open, for the program itself
long long pressFolder(const std::wstring& dir);                       // everything in it that gains by it; how many bytes the disk got back
// Folders the engine keeps writing into: Windows compresses what is there and, by the folder's own mark, whatever comes later. Nothing changes for who reads them.
long long packFolders(const std::vector<std::wstring>& dirs, const std::atomic<bool>& stop, std::function<void(int)> percent);   // bytes the disk got back
std::pair<long long, long long> folderRoom(const std::wstring& dir);  // its size, and what it takes on the disk
long long roomOf(const std::wstring& path);                           // what a file really takes
