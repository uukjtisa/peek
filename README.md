# Peek

A small Windows browser for looking at pages and HTML mockups without starting a big one.
It is one exe (about 900 KB) drawn with Win32 and Direct2D, around the WebView2 engine that Windows already has.

- One thin bar. The open tab is the address. F9 hides the bar; the window's top edge brings it back.
- Tabs you haven't looked at for a while go to sleep and give their memory back.
- Ad blocking with uBlock Origin Lite, with a list of sites to leave alone.
- Tabs work like Chrome's: drag to rearrange, pull one out into its own window, drop it back in. Every tab has a close button, and a speaker to mute it.
- Chromium extensions, from a folder or the Chrome Web Store, managed at `peek://extensions`.
- Opens PDF, pictures, sound, video and text too. Downloads are listed at `peek://downloads`.
- Phone-size view, stay on top, full screen, developer tools.

## Use it from a terminal

```
peek mock.html              open a file, or bring its tab forward if it is open
peek 127.0.0.1:8788/mock    open an address
peek --phone mock.html      open it at phone width
peek --reload mock.html     the same, and load it again if it was already open
peek --add-extension DIR    add an unpacked extension
```

The command returns at once; the window stays open.
Exit codes: 0 opened, 1 Peek couldn't start, 2 bad option, 3 file not found.

## Keys

| Key | Does |
|---|---|
| Ctrl+T, Ctrl+W, Ctrl+Shift+T | new tab, close tab, reopen closed tab |
| Ctrl+Tab, Ctrl+1 to 9 | switch tabs |
| Ctrl+L | edit the address |
| Ctrl+N, Ctrl+O, Ctrl+J | new window, open a file, downloads |
| F7, F8, F9 | stay on top, phone size, hide the bar |
| F11, F12 | full screen, developer tools |
| Ctrl+Shift+Del | forget logins |

## Build

Needs Visual Studio 2022 or its Build Tools with C++, a Windows SDK, and CMake.

```
powershell -File scripts/get-webview2.ps1
scripts\build.bat
```

## Limits

WebView2 has no browser toolbar and ignores some extension calls, so Peek stands in for it: a button, a popup and a
badge, and switching to another tab, opening one in the background, and window types. To do that it runs its own copy
of each extension with a small script in front; your folder is never changed. To an extension, every tab is still a
window of its own. Only one extension can capture tab sound.

## Credits

[WebView2](https://developer.microsoft.com/microsoft-edge/webview2/) by Microsoft.
[uBlock Origin Lite](https://github.com/uBlockOrigin/uBOL-home) by Raymond Hill (GPL-3.0), downloaded from the Chrome Web Store on the first run.
