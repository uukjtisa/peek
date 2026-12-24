// Profiles on this PC: their files, icons and shortcuts, and starting Peek for one of them. Each open profile is a Peek of its own.
#pragma once
#include "profile/profiles.h"
#include "ui/face.h"
#include <windows.h>

std::wstring defaultRoot();                                    // %LOCALAPPDATA%\Peek
Profiles loadProfiles(const std::wstring& root); bool saveProfiles(const std::wstring& root, const Profiles& p);
std::wstring lastProfile(const std::wstring& root); void rememberLast(const std::wstring& root, const std::wstring& id);
HWND hubOf(const std::wstring& root, const std::wstring& id);  // null while that profile isn't open
void tellPeek(HWND hub, const std::wstring& lines);            // doesn't wait for long
void tellEveryPeek(const std::wstring& root, const std::wstring& lines, HWND but = nullptr);
// `id` empty: decided like a launch from outside. Returns the new process, which only hands over and ends.
bool openPeek(const std::wstring& root, const std::wstring& id, const std::vector<std::wstring>& open = {}, bool phone = false, bool reload = false, bool behind = false);   // behind: its window opens under the others
std::wstring quoted(std::wstring s);                           // one argument, with a space in front

Face faceOf(const std::wstring& root, const Profile& p); Face guestFace();
std::wstring profileIcon(const std::wstring& root, const Profile& p);   // an .ico: Peek with this face on it, made when it is missing
void wearProfile(HWND h, const std::wstring& root, const Profile* p, bool guest);   // the window's icon and its own place on the taskbar; null puts Peek's back

struct Link { std::wstring name, args, icon, about, app; };
std::wstring desktopFolder(); std::wstring startFolder();      // the tests' own when PEEK_TEST_DESKTOP is set
bool makeShortcut(const std::wstring& folder, const Link& l);
bool hasShortcut(const std::wstring& root, const std::wstring& id, bool startMenu);
void setShortcut(const std::wstring& root, const Profile& p, bool startMenu, bool on);
void freshShortcuts(const std::wstring& root, const Profile& p);   // after a new name or face
std::wstring profileArgs(const std::wstring& root, const std::wstring& id);

// A brand-new engine folder takes about half a minute before its first page. An empty one that has been through that is kept, and new profiles and guests start from a copy. It never holds anyone's data.
void prepareSeed(const std::wstring& root); int makeSeed(const std::wstring& root); bool plantSeed(const std::wstring& root, const std::wstring& folder);
void fillProfile(const std::wstring& root, const std::wstring& from, const std::wstring& to, bool settings);   // the shield and RedDot always; `settings`: also settings, look and extensions. Never logins, tabs or history
bool dropProfile(const std::wstring& root, const std::wstring& id);   // deletes its folder for good
void forgetLater(const std::wstring& root, const std::wstring& folder); int forgetFolder(const std::wstring& root, const std::wstring& folder, DWORD after);   // private tabs' folder, erased by a helper once this Peek is gone, however it went
bool startGuest(const std::wstring& root); int forgetGuest(const std::wstring& root, DWORD after);
