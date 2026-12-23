// The people who use this Peek, each with a folder, logins and windows of their own. No window code, so it can be tested.
#pragma once
#include <functional>
#include <string>
#include <vector>

struct Profile {
    std::wstring id, name, pic;   // pic: empty for the first letter, four hex digits for a symbol, or "@file.png" in the Faces folder
    int color = 0; bool lock = false, line = false;   // lock: Windows asks who it is before it opens. line: a coloured line under the bar
};
inline constexpr const wchar_t* kMain = L"main";      // the first profile. Its data is where Peek's always was, and it can't be deleted
inline constexpr const wchar_t* kGuest = L"guest";    // never on the list. Its folder is gone once its windows are closed
struct Profiles {
    std::vector<Profile> all;     // never empty; the first one is kMain
    std::wstring links;           // where links from other apps open: empty for the window used last, or a profile's id
    bool straight = false;        // opening Peek itself goes to the profile used last, not to the start window
    Profile* find(const std::wstring& id); const Profile* find(const std::wstring& id) const;
    bool many() const { return all.size() > 1; }
};
Profiles readProfiles(const std::string& text);       // anything odd in the file is dropped, never followed
std::string writeProfiles(const Profiles& p);
bool goodProfileId(const std::wstring& id);           // it becomes a folder's name, so only what newProfileId makes, "main" and "guest"
std::wstring newProfileId(const Profiles& p);
std::wstring cleanName(const std::wstring& name);
std::wstring firstLetter(const std::wstring& name);
std::wstring profileFolder(const std::wstring& root, const std::wstring& id);
std::wstring hubClass(const std::wstring& data);      // the window class by which other launches find that profile's Peek
// Where a launch without a profile goes: an id, or empty for the start window. `asked`: it brings something to open.
std::wstring whereTo(const Profiles& p, bool asked, const std::wstring& last, const std::function<bool(const std::wstring&)>& running);
