// Where the user lets an extension work. The engine has no such setting, so Peek narrows the manifest of the copy it loads.
#pragma once
#include "common/text.h"

struct SiteAccess {
    enum Mode { Every = 0, Sites = 1, Clicked = 2 } mode = Every;   // Every: all it asks for
    std::vector<std::wstring> sites;       // for Sites, hosts like "example.com"; each covers what is below it
    std::wstring now;                      // for Clicked: the site its button was last pressed on, never saved
    bool files = true, guest = false, priv = false;   // files: pages of this PC. guest: guest windows get it too. priv: private tabs do
    std::wstring key;                      // the user's own shortcut, "none" for no shortcut, empty for the extension's
    bool narrow() const { return mode != Every || !files; }
    bool reaches(const std::wstring& host) const;   // may it work there now?
};
void limitManifest(Json& manifest, const SiteAccess& a);
std::vector<std::wstring> asksFor(const Json& manifest);   // what it can do, by the permission's name; "sites" when it reaches web pages
bool goodShortcut(const std::wstring& keys);               // Alt or Ctrl with a letter or a number
