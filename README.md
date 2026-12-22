<div align="center">

<img src="docs/screenshots/icon.png" width="96" alt="Peek's icon: an eye looking over the edge of a page">

# Peek

[![Licence](https://img.shields.io/badge/Licence-GPL--3.0-4E7382?style=for-the-badge)](LICENSE)
[![Windows](https://img.shields.io/badge/Windows-11-4E7382?style=for-the-badge)](#installing-it)
[![Release](https://img.shields.io/github/v/release/uukjtisa/peek?style=for-the-badge&color=4E7382&label=release)](https://github.com/uukjtisa/peek/releases/latest)
[![Status](https://img.shields.io/badge/early%20development-C25E3A?style=for-the-badge)](https://github.com/uukjtisa/peek/issues)
[![Support](https://img.shields.io/badge/Support-Ko--fi-C25E3A?style=for-the-badge&logo=kofi&logoColor=white)](https://ko-fi.com/thethirdy2007)

### A free, lightweight browser for Windows. One small exe, ads blocked from the start.

Built by **[Niccc2007](https://github.com/uukjtisa)**. Free and open source, always.

</div>

![Peek showing a GitHub page, with four tabs in its one thin bar](docs/screenshots/main.png)

---

<div align="center">

## Support Peek

**Peek is made by one person.** I'm a student, not a professional developer. I build it in the
hours around school and give every line of it away. There's no company behind it, no ads, and no
paid tier coming. Nothing is locked, and nothing ever will be.

<a href="https://ko-fi.com/thethirdy2007"><img src="https://img.shields.io/badge/Support%20Peek%20on%20Ko--fi-C25E3A?style=for-the-badge&logo=kofi&logoColor=white" height="44" alt="Support Peek on Ko-fi"></a>

<sub>Can't donate right now? That's completely okay 💛 Peek stays exactly the same 🤗</sub>

</div>

---

> [!WARNING]
> **Early development.** There are no bookmarks and no import from other browsers yet. [Releases](https://github.com/uukjtisa/peek/releases) is the only place it comes from.

## What it does

Peek started as a quick way to look at an HTML page without starting a big browser. It is about 1 MB, because it
draws only its own window and uses WebView2, the Chromium engine that Windows 11 already has.

- **One thin bar.** The open tab is the address. F9 hides the bar, and the window's top edge brings it back.
- **Tabs you can throw around.** Drag to rearrange, pull one out into its own window, drop it back in. Every tab has a
  close button and a speaker to mute it. Right-click one to pin, duplicate, move or close several.
- **Ad blocking** with uBlock Origin Lite, and a list of sites to leave alone.
- **Chromium extensions,** from the Chrome Web Store or a folder, managed at `peek://extensions`.
- **PDF, pictures, sound, video and text** open in a tab. Downloads are listed at `peek://downloads`.
- **For people who build pages:** phone-size view, developer tools, stay on top, and a command that opens a file or
  brings its tab forward.

| Right-click a tab | Extensions |
|---|---|
| ![The menu on a tab](docs/screenshots/tab-menu.png) | ![The Extensions page](docs/screenshots/extensions.png) |

## How light it is

The same 8 pages open in each browser, fresh from install with nothing changed:

| | RAM | Processes |
|---|---|---|
| **Peek 0.4.1** | **491 MB** | 15 |
| Brave 159 | 641 MB | 15 |
| Edge 159 | 1,025 MB | 40 |
| Chrome 150 | 1,172 MB | 44 |

Peek and Brave block ads from the start, which is much of the difference: ads bring their own processes. Chrome and
Edge don't until you add a blocker.

<details><summary>How this was measured</summary>

One Windows 11 PC with 16 GB, December 2026. New profile, default settings, the middle of three rounds with the order
changed each time. Pages: Wikipedia, GitHub, BBC News, Hacker News, python.org, MDN, The Guardian and Stack Overflow,
read 20 seconds after the last one opened. RAM is the memory only that browser is using, added up over all its
processes. Counting memory that is reserved but not in use, Brave was lowest at 849 MB, then Peek at 952, Edge at 1,486
and Chrome at 1,669. Your pages and PC will differ.
</details>

With 12 tabs and one in use, **Save memory** takes Peek from 513 MB to 188 MB.

A tab out of sight is frozen after 5 minutes. With **Save memory** on (it's off at first, in the ⋯ menu), web tabs are
let go after 10. A picture stays and shows the moment you come back, while the page loads behind it at the same scroll
place. The catch is that a page can lose what it never saved, like a half-played web game. Pinned tabs, local
servers, and tabs that are playing or have something typed in them are never let go.

## Installing it

1. Download `peek.exe` from [the latest release](https://github.com/uukjtisa/peek/releases/latest).
2. Put it where you want it to live, and open it. There is no installer.

Windows may warn you, because the exe isn't signed: choose **More info**, then **Run anyway**. The release lists its
SHA-256 if you want to check the file. Peek is built and tested on Windows 11, 64-bit. Windows 10 should work with the
[WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/) installed, but nobody has tried it yet.

To open web files with Peek, use **⋯ > Open files with Peek…**. To remove Peek, delete the exe and the folder
`%LOCALAPPDATA%\Peek`.

## From a terminal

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

## When something fails

Peek shows a card with **See log**, **Copy report** and **Open folder**. The log is also at `peek://log`, in the ⋯ menu.
It stays on your PC, one file per run, for the last 10 runs. It holds the sites you visited and when, what loaded or
failed, and memory use. It never holds what you typed, passwords, page contents, or the part of an address after `?`.
**Copy report** hides site and file names unless you tick the box on the Log page. Paste it into an
[issue](https://github.com/uukjtisa/peek/issues) if you want help.

## What it keeps, and what it contacts

Your tabs, recent pages, logins and extensions stay in `%LOCALAPPDATA%\Peek` on your PC. Peek has no account and sends
nothing to its maker. On its own it contacts the Chrome Web Store, for the ad blocker and for extension updates every
two days. Words typed in the bar are searched on Google. The WebView2 engine is Microsoft's, and has its own
[privacy terms](https://learn.microsoft.com/microsoft-edge/webview2/concepts/data-privacy).

## Limits

WebView2 has no browser toolbar and ignores some extension calls, so Peek stands in for it: a button, a popup and a
badge, and switching to another tab, opening one in the background, and window types. To do that it runs its own copy
of each extension with a small script in front; your folder is never changed. To an extension, every tab is still a
window of its own, so some extensions won't work fully. Only one extension can capture tab sound.

Peek doesn't save passwords. In engine version 159, a sign-in window that closes while a password is being saved stops
the whole engine, so saving is off.

Sites can't turn your password into a passkey by themselves in Peek. That request crashes the engine (seen in version 159),
so Peek declines it. Passkeys you ask for are left alone.

The ad blocker can't catch trackers disguised as part of the site itself.

## Building it

Needs Visual Studio 2022 or its Build Tools with C++, a Windows SDK, and CMake.

```
powershell -File scripts/get-webview2.ps1
scripts\build.bat
```

## Credits

- [WebView2](https://developer.microsoft.com/microsoft-edge/webview2/) by Microsoft.
- [uBlock Origin Lite](https://github.com/uBlockOrigin/uBOL-home) by Raymond Hill (GPL-3.0).

Licences are in [THIRD-PARTY.md](THIRD-PARTY.md).

## Licence

[GPL-3.0](LICENSE). You can use, change and share Peek, and anything built from it stays open too.
