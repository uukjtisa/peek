// What setting Peek up means: the choices, what to show, and how Windows' search path changes. No Windows calls, so it can be tested.
#pragma once
#include <string>
#include <vector>

enum class Preset { Needed, Full, Custom };
struct SetupPart { std::wstring id, name, about; long long size = 0; bool game = false; };                  // game: more for the games, so not in Full
struct SetupWish {
    Preset preset = Preset::Full; std::vector<std::wstring> parts; bool desktop = true, word = true, open = true, agents = false, start = false;
    std::wstring dir; bool silent = false, remove = false, repair = false, keep = true, window = false, data = false;     // keep: the user's data stays when Peek goes. window: show it, whatever is installed. data: the user's data goes to the new place too
};
SetupWish wishFor(Preset p, const std::vector<SetupPart>& all);
bool isSetup(const std::vector<std::wstring>& args);
bool readSetup(const std::vector<std::wstring>& args, const std::vector<SetupPart>& all, SetupWish& w, std::wstring& trouble);
struct Installed { std::wstring exe, version; bool listed = false; };                                       // listed: Windows' list of apps knows it
enum class SetupCase { Off, New, Newer, Same };                                                             // Newer: this file is a newer Peek than the installed one
// Only a peek.exe the user opened by itself, somewhere else than where Peek is installed, and not one the user already uses without installing.
SetupCase setupCase(bool bare, const std::wstring& self, const std::wstring& version, const Installed& now, bool usedHere);
std::wstring pathWith(const std::wstring& path, const std::wstring& dir); std::wstring pathWithout(const std::wstring& path, const std::wstring& dir);   // %...% parts and their order stay
std::wstring dirTrouble(const std::wstring& dir);                                                           // why Peek can't live there, or empty
