// What a typed address, a file path or a link means, and how the bar shows it.
#pragma once
#include <string>

// Turns typed text or a command-line argument into a URL. Plain words become a search.
// `cwd` lets a relative file path work from a terminal; pass empty for the address bar.
std::wstring toUrl(const std::wstring& typed, const std::wstring& cwd = L"");
// The short form the active tab shows: file name, or host and path without https://.
std::wstring shortAddress(const std::wstring& url);
// True when two addresses are the same page, so opening it again brings it forward.
bool samePage(const std::wstring& a, const std::wstring& b);
// Plain http to anything but this PC.
bool isLocalSite(const std::wstring& url);   // served by this PC
bool notSecure(const std::wstring& url);
// "https://host:port" for web pages, "" for everything else.
std::wstring originOf(const std::wstring& url);
inline constexpr const wchar_t* kHome = L"peek://home/";   // a new tab shows it, with an empty address
bool quietDevTools(std::string& preferences);   // the engine's own settings file: developer tools open on the page, not on a welcome page. True when it changed
void searchWith(int engine);                    // Google, DuckDuckGo, Bing, Brave: the home screen's choice, used by the bar too
// Files a tab can show by itself: pages, PDF, pictures, sound, video and plain text.
// Peek's own name for an address: peek-extension:// for an extension's pages. toUrl turns it back.
std::wstring peekName(const std::wstring& url);
std::wstring searchUrl(const std::wstring& words);
bool canShow(const std::wstring& path);
// The viewer a file on this PC gets: text, markdown, web, picture, video, sound, book, comic; empty for none.
std::wstring viewKind(const std::wstring& url);
std::wstring addressOf(const std::wstring& path);   // the file: address of a full path. Windows' UrlCreateFromPath writes e-acute in the PC's old letters, which no browser understands
std::wstring pathOf(const std::wstring& url);   // the file behind a file: address, without its ?query and #part; empty for any other. Windows' own PathCreateFromUrl garbles every letter outside plain English
std::wstring hostOf(const std::wstring& url);
// The extension ID on a Chrome Web Store page, or empty.
std::wstring storeId(const std::wstring& url);
