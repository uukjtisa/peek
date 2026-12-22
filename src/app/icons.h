// Site icons, kept small on this PC, so tabs and recent pages have theirs before any page has loaded.
#pragma once
#include "ui/canvas.h"
#include <map>

class Icons {
public:
    void open(const std::wstring& folder);                     // forgets the oldest when there are too many
    Picture of(const std::wstring& url);                       // null when the site has none yet
    std::string png(const std::wstring& url) const;            // as it was kept
    std::wstring shortcutIcon(const std::wstring& url) const;  // the same in an .ico file, for a desktop shortcut; empty when there is none
    void keep(const std::wstring& url, const std::vector<BYTE>& png);
private:
    std::wstring folder_; std::map<std::wstring, Picture> known_; std::map<std::wstring, size_t> size_;
    std::wstring file(const std::wstring& url) const;          // one per site; empty for anything but a web page
};
