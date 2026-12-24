// What Windows knows about Peek: the files it can open, each kind with its own icon. Windows only lets the person make Peek the default.
#pragma once
#include <string>
#include <vector>

void registerFileTypes();                    // lists Peek with Windows
bool refreshFileTypes();                     // brings an older listing of this same program up to date; false when there is none, or it is another copy's
void moveFileTypes(const std::wstring& from);   // Peek was at `from` and is here now
bool fileTypesOf(const std::wstring& exe); void dropFileTypes();   // is it this peek.exe that Windows lists? And taking the whole listing away
std::vector<std::wstring> oldIconTypes();    // types this person gave to Peek before each kind had its own icon. Windows keeps those on the web page icon until they are chosen again
