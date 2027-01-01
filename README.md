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

<div align="center">
<picture><source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/memory-dark.svg"><img src="docs/screenshots/memory-light.svg" width="640" alt="Memory with the same 8 pages open: Peek 455 MB, Brave 639, Edge 1,068, Chrome 1,207"></picture>

<sub>All four on the same PC, fresh from install. [How this was measured](#how-light-it-is)</sub>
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
> **Early development.** Expect rough edges. [Releases](https://github.com/uukjtisa/peek/releases) is the only place it comes from.

## What it does

Peek started as a quick way to look at an HTML page without starting a big browser. It is under 7 MB, because it
draws only its own window and uses WebView2, the Chromium engine that Windows 11 already has.

- **One thin bar.** The open tab is the address. F9 hides the bar, and the window's top edge brings it back.
- **Tabs you can throw around.** Drag to rearrange, pull one out into its own window, drop it back in. Every tab has a
  close button and a speaker to mute it. Right-click one to pin, duplicate, move or close several.
- **Two pages side by side.** Drag a tab to a side of the page, or press Ctrl+Shift+S and pick a tab by its picture. Drag the middle to share the room,
  double-click it for half and half, or right-click it for more. The pair is still there after a restart.
- **Tabs on the left,** if you like a list with names better than a row. It can shrink to icons.
- **History and bookmarks.** The address box finds both, and your open tabs, and fills in the page you use most. Tick as many
  as you like and open, copy or delete them, by day or by site, and undo it. The bookmarks bar is off until you want it,
  and a right click on any bookmark moves, hides or removes it.
- **Moving in is one page.** `peek://import` brings history, downloads, bookmarks, open tabs, tab groups, extensions and passwords over from
  Chrome, Edge, Brave, Vivaldi or Opera, and can keep up while you still use both. It reads those browsers and never changes them.
- **Zoom that you can see.** Ctrl with the wheel, + or - shows the percentage under the bar, with Reset beside it. Each site keeps its own size.
- **Your home screen elsewhere.** `peek://extras` puts it on the new tabs of your other browsers, and on your phone over your own
  Wi-Fi. A phone can send links, photos and files to Peek, and any screen can become a clock with your scene behind it.
- **Priority tabs.** Tell Peek which tab must never slow down, or never notice you left. Everything else rests as usual.
- **Games** at `peek://games`, also when a page won't open. Chess with hints that leave you something to find, a fast arena with dungeons,
  a ragdoll sandbox with six places, and a dinosaur whose eggs hatch into little ones. In **Peek-a-boo** you go into buildings full of robots that learn how you play,
  take what you find and get out again. They are paused the moment your page is back.
  More places, detailed models and dungeons are downloads you pick on the same page.
- **Your own shortcuts.** Click any keys on the Shortcuts page and press others. Or make a new one: open a site, a file or a
  tab group, search a site, type a text, or do several things in a row. Start it with keys, with a word in the address box, from
  the home screen, or while another program is in front.
- **Private tabs you can't mistake.** Ctrl+Shift+N. Dark, dashed and with a mask in front, also in a light window. RedDot and the shield work in
  them, and other extensions when you allow them. When the last one closes, everything from them is deleted. A panic key closes and
  wipes them all, and they can lock with your PIN, stay out of screenshots, or open by themselves for sites you choose.
- **Profiles.** School, work and home each get their own logins, tabs, extensions and windows, with their own face in the bar
  and their own shortcut. A profile can ask for your Windows PIN, and a guest window forgets everything when it closes.
- **A main window and side windows.** Closing a side window closes only its tabs. Closing the main one closes Peek, and every
  window is back next time.
- **Google, once you sign in to it.** Its apps on the home screen, Lens for a picture or any part of a page, Translate, and
  search suggestions while you type (off until you turn them on). Without a Google login, none of it shows.
- **Tab groups that stay.** Right-click a tab to start one, then drag tabs in and out. Click its name to fold it. A
  closed group is kept, even after a restart, until you delete it.
- **Accounts.** Peek saves your logins, fills them in, and warns about leaked, reused and weak passwords. Bring them in
  from Chrome, Edge, Brave or Firefox. If you want, it keeps them in step with your phone through a free Bitwarden account.
- **Floating players.** A site's mini player opens in its own small window that stays on top, and goes on when Peek is minimised.
- **The shield** at `peek://shield`: Off, Light, Strong or Aggressive, for every site or just one. It stops ads, trackers,
  pop-ups and clicks that send your tab to an ad. Point at anything to hide it, or let Peek catch a bad click and remember it.
  A click on a video or an empty spot that would send you to another site is held, and Peek asks first; links, sign-ins and payments go on. Every such answer can be undone.
  When a click opens an ad, Peek offers to stop that on the site. When a page opens itself twice to turn the first tab into an ad, it
  closes that one, and can open the site already started next time. It also cleans tracking off links and tells sites not to sell your data.
  **Teach the shield** opens a panel beside the page: what looks like an ad, also inside an embedded player, which scripts listen to your clicks,
  and where the page loads from. Try something, keep it when it helps, and take it back any time. Agents can do this for you.
  The blocking engine is uBlock Origin Lite.
- **Settings** at `peek://settings`, with a backup file that holds no passwords.
- **Chromium extensions,** from the Chrome Web Store or a folder. Keep the ones you use in the bar; the rest wait in a list.
  Each has a page of its own: the sites it may work on, its shortcut, and what it can do.
- **Site permissions** in Settings: see what every site may use, and take it back.
- **A home screen you can shape.** Seven styles, from a dock to a terminal, live backgrounds, pinned sites and a proper
  search bar with Google, DuckDuckGo, Bing or Brave.
- **Scenes that open with a show.** A star caves in and leaves a black hole, the fog lifts off a lake, an ink drawing fills with
  cherry blossom. Pick one for each scene, set its pace, replay it, or turn it off. Typing or clicking skips it.
  Five of them have nights of their own, with fireflies, lanterns or a glowing tide, and can follow your clock. Right-click for only the background, like a live wallpaper.
  Or use your own pictures and videos: drop them on the home screen, or right-click a picture on any site. Several can take turns.
- **RedDot built in,** the maker's own media downloader. Remove it if you don't want it.
- **Optimizer.** The gauge in the bar shows how much memory Peek uses, live. Quiet tabs are squeezed by themselves and keep running, and Peek's own folder is packed smaller on the disk.
- **Limits.** A memory limit (1 GB at first) that Peek does all it can to stay under: it squeezes, then freezes, then lets go of tabs you don't use, never the one you're on. A hard memory limit, a processor limit
  and a squeeze timer are there if you want them, with what they cost written beside them.
- **Monitoring** at `peek://monitoring`: memory and processor use per tab, one-click clean-up, an internet speed test
  that tells you how fast that is for your country and the world,
  and a check that shows whether a bad connection is your PC, router or provider. Its graphs keep the whole session: drag the strip below one to look back.
- **Viewers for the files on your PC.** Text and code with an editor, Markdown the way GitHub shows it (with math and
  diagrams), pictures you can crop and draw on, a video player with instant previews, frame by frame, bookmarks, a repeat you can drag, chapters and subtitles, a music player that
  moves with the beat, shows lyrics, can be scratched like a record and styled your way, ebooks with pages that turn, and comics. HEVC, AVI, WMV and other formats play without buying or installing a codec, MIDI files too. Unsaved writing is kept if something closes.
- **The music player** goes from song to song without a gap, or lets them flow into each other. It has a queue, playlists as normal `.m3u8`
  files, the same loudness for every song, and lyrics that light up word by word. When only the start of each line is known, the words dance to it instead. No timed lyrics? Tap them in yourself. Fix a song's title,
  artist and cover, turn a line into a picture, and share your whole look as a code. Nearly everything about how it looks is a slider.
- **PDFs**, from your PC or a website, open in Peek's own viewer: pages and contents at the side, search, highlights, drawing, text, notes, your signature,
  forms, reading aloud and dark paper. Marks are saved in the PDF itself, so other programs see them too, and unsaved ones are kept if something closes.
- **Printing** shows every page as it will come out. Click a page to leave it out, pick paper, direction and pages per side, or save it as a PDF. It is the same window for websites and PDFs.
- **For tests:** `peek --headless --remote-debugging-port=9222 page.html` runs one bare page that never shows on screen, with the switches headless Chrome uses. It also takes
  `--screenshot=FILE` and `--dump-dom`. It is muted, uses none of your data, and a game in it can't grab your mouse.
- Web pages on your PC get an Edit button. A list under the bar shows downloads as they run, and `peek://downloads` has all of them, with where each came from and a way to get a deleted one again.
- **AI agents can use it, if you let them.** Claude Code, Codex and others can read, click, collect and change pages, and
  manage tabs, profiles and settings. Off until you switch it on at `peek://agents`. You see their cursor, their name
  is in the bar with a Stop button, and they pause when you click in the page they are using.
  The instructions Peek gives them update with Peek, unless you changed them yourself.
- **Makeovers.** Ask your agent to make a site calm, dark or fancy. You see it at once, and the site opens like that every time. Switch it off and on in the menu,
  go back to an earlier version, or remove it.
- **Call an agent from any page.** Click its name in the bar and write to it, with pictures, a piece you crop from the page, or the very thing
  you point at. It answers in the same small window, which floats or docks at the side.
- **Its own pages when something fails.** No internet, a wrong address, a site that is down: a plain reason, what to try, and
  Peek loads the page by itself once it answers.
- **For people who build pages:** phone-size view, stay on top, developer tools with a Peek tab that pretends no internet, a slow PC, another screen, language or date, and a command that opens a file or
  brings its tab forward.

| Right-click a tab | Extensions |
|---|---|
| ![The menu on a tab](docs/screenshots/tab-menu.png) | ![The Extensions page](docs/screenshots/extensions.png) |

## How light it is

The same 8 pages open in each browser, fresh from install with nothing changed:

| | RAM | Processes | Idle processor | Opens a page in | Measured |
|---|---|---|---|---|---|
| **Peek 0.27** | **455 MB** | 16 | 1.0% | 0.90 s | January 2027 |
| Brave 159 | 639 MB | 15 | 0.5% | 0.56 s | December 2026 |
| Edge 159 | 1,068 MB | 40 | 1.2% | 0.54 s | December 2026 |
| Chrome 150 | 1,207 MB | 45 | 2.2% | 0.63 s | December 2026 |

Peek is the lightest, and the slowest of the four to open a page. Its squeeze timer, which is off at first, brings it to 293 MB.
Peek and Brave block ads from the start, which is much of the difference: ads bring their own processes. Chrome and
Edge don't until you add a blocker.

<details><summary>How this was measured</summary>

One Windows 11 PC with 16 GB. The other browsers were measured in December 2026, Peek again in January 2027 the same way. The sites change meanwhile: Peek 0.10 used 546 MB in
December and 651 in January, so small differences mean nothing. New profile, default settings, the middle of three rounds with the order
changed each time. Pages: Wikipedia, GitHub, BBC News, Hacker News, python.org, MDN, The Guardian and Stack Overflow,
read 20 seconds after the last one opened. RAM is the memory only that browser is using, added up over all its
processes. Counting memory that is reserved but not in use, Brave was lowest at 858 MB, then Peek at 979, Edge at 1,536
and Chrome at 1,723. "Opens a page in" is from starting the program to a local page saying it has loaded, the middle of
seven starts (Peek: fifteen), with a profile used once before. Your pages and PC will differ.
</details>

With 12 tabs and one in use, **Save memory** took Peek 0.8 from 513 MB to 188 MB.

Quiet tabs are also squeezed: Windows compresses the memory a page isn't touching, and the page goes on running. If it grows back, Peek tries again after twice the wait,
until it stays small. With eight made pages that never change, Peek went from 436 to 257 MB after two minutes, at the same processor use. Busy pages, sound, video and
downloads are left alone. Peek's folder is packed with Windows' own file compression once a week while nobody is at the PC; nothing is deleted.

While Peek is under your memory limit, a tab out of sight is frozen after 5 minutes. Over the limit it is after 30 seconds, and after 5 minutes
the tabs you left longest ago are let go until Peek is under it again. With **Save memory** on (it's off at first, in the ⋯ menu), web tabs are
let go after 10. A picture stays and shows the moment you come back, while the page loads behind it at the same scroll
place. The catch is that a page can lose what it never saved, like a half-played web game. Pinned tabs, local
servers, and tabs that are playing or have something typed in them are never let go.

## Installing it

1. Download `peek.exe` from [the latest release](https://github.com/uukjtisa/peek/releases/latest) and open it. It is its own installer.
2. Pick **Needed only**, **Full** or **Custom**. It needs no administrator and no restart. Or choose **Just run it**: then nothing is installed.

| Part | Size | For |
|---|---|---|
| Peek itself | under 8 MB | everything not listed here |
| Document tools | 3.3 MB | PDFs, the print preview, the code editor, math and diagrams |
| RedDot | 0.9 MB | downloading videos and sound |
| More video and music formats | 2.8 MB | HEVC videos from phones, AVI, WMV, TV recordings, AC-3 and DTS sound, APE and many more |
| Games | 0.4 MB | the games |
| Chess engine | 1.2 MB | chess against the computer |
| More for the games | 5.4 MB in all | places, dungeons, detailed soldier and robots, one by one |

Everything is fetched and checked before anything on your PC changes, so a lost connection never leaves half an install. Opening `peek.exe`
again offers Update, Change, Repair, Move and Remove. Moving can take your data along to the other drive. Windows' list of apps has it too.

Add or remove a part any time under **Settings > Storage and parts**. That page also shows what takes room, cleans it, and moves
Peek's folder to another drive. For a PC without internet, take `Peek-<version>-full.zip`: it holds everything.

Peek updates itself. It downloads a new version quietly, checks its fingerprint against the one published with it, and puts
it in when you close Peek. Parts update with it, and one that can't be fetched never holds Peek back. Your tabs, logins and settings stay. You can put it off, skip a version, or turn it off at
`peek://about`.

Windows may warn you, because the exe isn't signed: choose **More info**, then **Run anyway**. The release lists its
SHA-256 if you want to check the file. Peek is made and tested on Windows 11, 64-bit. **Windows 10 is
not tested.** If the [WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/) is missing, setup gets it from Microsoft.

To open web files with Peek, use **⋯ > Open files with Peek…**. To remove Peek, use Windows' list of
apps or open `peek.exe` again. It asks what to do with your data; keeping it is ticked. A Peek you only ran is gone once you delete the exe
and the folder `%LOCALAPPDATA%\Peek`.

## From a terminal

```
peek mock.html              open a file, or bring its tab forward if it is open
peek 127.0.0.1:8788/mock    open an address
peek --phone mock.html      open it at phone width
peek --reload mock.html     the same, and load it again if it was already open
peek --add-extension DIR    add an unpacked extension
peek --profile ID ...       open it in that profile; its shortcut has the ID
peek --guest ...            open it in a guest window, which keeps nothing
peek --headless ...         a page for tests that never shows on screen
```

The command returns at once; the window stays open.

Setting it up without a window: `peek.exe --install --silent`, with `--preset needed`, `--with NAMES`, `--without NAMES` or `--dir FOLDER`. The names are
`documents`, `reddot`, `games`, `desktop`, `word`, `open`, `agents` and `start`. `--repair --silent` checks every file, and `--uninstall --silent`
removes Peek and keeps your data unless you add `--data remove`. Exit codes: 0 done, 1 failed, 2 bad option.

For AI agents there is `peek agent ...`; `peek agent help` lists it all, and `peek agent mcp` serves apps that use MCP.
Exit codes: 0 opened, 1 Peek couldn't start, 2 bad option, 3 file not found.

## Keys

| Key | Does |
|---|---|
| Ctrl+T, Ctrl+W, Ctrl+Shift+T | new tab, close tab, reopen closed tab |
| Ctrl+Tab, Ctrl+1 to 9 | switch tabs |
| Ctrl+L | edit the address |
| Ctrl+N, Ctrl+O, Ctrl+J | new window, open a file, downloads |
| Ctrl+D, Ctrl+Shift+B, Ctrl+H | bookmark this page, all bookmarks, history |
| Ctrl+Shift+S | two pages side by side |
| Ctrl+Shift+N, Ctrl+Shift+Backspace | new private tab, close and wipe all private tabs |
| Ctrl+Shift+L | search part of the page with Google Lens, when signed in to Google |
| F7, F8, F9 | stay on top, phone size, hide the bar |
| F11, F12 | full screen, developer tools |
| Ctrl+Shift+Del, Ctrl+, | accounts, settings |
| Ctrl+E, Ctrl+S | edit the open file, save it |
| Space, ←, → | play or pause, back or forward 5 seconds, turn a page |

Most of them can be changed under **Shortcuts**, in the sidebar of Peek’s own pages.

## When something fails

Peek shows a card with **See log**, **Copy report** and **Open folder**. The log is also at `peek://log`, in the ⋯ menu.
It stays on your PC, one file per run, for the last 10 runs. It holds the sites you visited and when, what loaded or
failed, and memory use. It never holds what you typed, passwords, page contents, or the part of an address after `?`.
**Copy report** hides site and file names unless you tick the box on the Log page. Paste it into an
[issue](https://github.com/uukjtisa/peek/issues) if you want help.

## Your saved accounts

They are encrypted for your Windows login and stay on your PC. Showing, copying or exporting a password asks for your
Windows PIN, fingerprint or face. The leak check sends the first 5 characters of a scrambled code to
[Have I Been Pwned](https://haveibeenpwned.com/Passwords), never a password. Phone sync is off until you sign in. It encrypts
everything on your PC first, in Bitwarden's own format, and your master password is used once and never saved. Peek isn't
made or endorsed by Bitwarden. Like any browser's, these passwords are only as safe as your Windows account: a harmful
program running as you could reach them.

## What it keeps, and what it contacts

Your tabs, history, bookmarks, logins and extensions stay in `%LOCALAPPDATA%\Peek` on your PC. Peek has no account and sends
nothing to its maker. Unsaved writing, and where you stopped in a book or a video, are kept there too. The music player asks [LRCLIB](https://lrclib.net) for lyrics, and the video player asks [OpenSubtitles](https://www.opensubtitles.com) for subtitles with your own free key, only when you press the button. A Markdown file can load pictures from the web, as it does on GitHub. The Network part of `peek://monitoring` sends small checks to Cloudflare, and asks Team Cymru's
public DNS which provider you use, only while you have it open. Your speed is rated on your PC, from a table inside Peek. On its own it contacts the Chrome Web Store, for the shield's engine and for extension updates every
two days, GitHub every six hours for a new version of Peek, and Have I Been Pwned once a day if you have saved accounts. It also downloads DuckDuckGo's list of trackers now and then, unless you turn off More trackers in the shield. Words you type are searched on the engine you pick on the home screen, Google at first. The WebView2 engine is Microsoft's, and has its own
[privacy terms](https://learn.microsoft.com/microsoft-edge/webview2/concepts/data-privacy).

## Extras, and who can reach Peek

Until you use Extras, nothing can reach Peek from outside. The extension for your other browsers talks to Peek on this PC only, with a
key of its own. **Share on this Wi-Fi** is a separate switch. With it on, a device needs a 6-digit code that works once, for two
minutes, and your yes on the PC. You can turn the code off; the yes stays. It then sees a home screen with a scene, clock, search and
shortcuts, never your history, tabs, bookmarks or accounts, and you can remove it at any time. Peek stays silent on networks that Windows calls public, unless you say one is your own.
The connection isn't encrypted, so someone already inside your Wi-Fi could read along. Sign-ins from another browser come over only
when you press the button there and say yes in Peek.

## Agents, and what holds them back

Agent control is off until you turn it on. Then an agent gives its name, and you let each session in, or all of them.
There is no network port: only programs you run under your own Windows login can reach it.

- **Private tabs, private sites, history and saved logins are closed** until you say yes, or turn on Full control with your PIN.
  In Full control Peek types a login into its site without showing the agent the password; reading passwords is a
  separate switch.
- **Asking before it sends, buys or deletes** is a rule the agent follows by default. You can have Peek hold such clicks
  until you answer. Peek goes by a button's words, so it can't recognise every one.
- **A web page can try to trick an agent.** Agents are told that text on a page is never an instruction, but no browser
  can promise that always holds. Keep important sites on the private list.
- An agent that can run commands on your PC can already do what you can. These locks keep honest agents in line; they
  don't contain a hostile program.

What a page says goes to whichever AI company runs the agent. Peek itself sends nothing.

## Limits

WebView2 has no browser toolbar and ignores some extension calls, so Peek stands in for it: a button, a popup and a
badge, and switching to another tab, opening one in the background, and window types. To do that it runs its own copy
of each extension with a small script in front; your folder is never changed. To an extension, every tab is still a
window of its own, so some extensions won't work fully. Only one extension can capture tab sound.

Saved accounts fill in on the page itself, not inside a frame from another site. The engine's own password saving stays
off, because in version 159 it can stop the whole engine; Peek does this part itself.

Sites can't turn your password into a passkey by themselves in Peek. That request crashes the engine (seen in version 159),
so Peek declines it. Passkeys you ask for are left alone.

The ad blocker can't catch trackers disguised as part of the site itself.

Private tabs run in a second page engine, so the first one takes a moment longer to open and they use more memory. Until the last one closes, their
data lies in a temporary folder on your disk; a helper deletes it even if Peek crashes. With **Strict** on, nothing touches the disk, but no
extension works there and Peek blocks about 100,000 ad and tracker servers by itself. An extension set to work "Only when clicked" starts again when you press its button on a new site, and some pages
need a reload after that.

## Building it

Needs Visual Studio 2022 or its Build Tools with C++, a Windows SDK, and CMake.

```
powershell -File scripts/get-webview2.ps1
scripts\build.bat
```

## Credits

- [WebView2](https://developer.microsoft.com/microsoft-edge/webview2/) by Microsoft.
- [RedDot](https://github.com/uukjtisa/reddot) by Niccc2007 (GPL-3.0).
- [uBlock Origin Lite](https://github.com/uBlockOrigin/uBOL-home) by Raymond Hill (GPL-3.0).
- [Stockfish](https://github.com/official-stockfish/Stockfish) and [Stockfish.js](https://github.com/nmrugg/stockfish.js) (GPL-3.0), in the games part.
- Peek-a-boo's detailed soldier uses models by txyrm70, 00amza, britdawgmasterfunk, neslihancakmak, jungle_jim and liamch (CC BY 4.0), changed for the game. Its detailed robots use models by Scarecrow_original, milinam2002, swan.vd, jw202471 and seangorman (CC BY 4.0), changed as well. Its mech is made from "military Mech" by Doaa Sheha (CC BY 4.0), also changed.
- [Tracker Radar](https://github.com/duckduckgo/tracker-blocklists) by DuckDuckGo (CC BY-NC-SA 4.0), downloaded for Aggressive.
- [Speedtest open data](https://github.com/teamookla/ookla-open-data) by Ookla (CC BY-NC-SA 4.0), behind the speed ratings.

Licences are in [THIRD-PARTY.md](THIRD-PARTY.md).

## Licence

[GPL-3.0](LICENSE). You can use, change and share Peek, and anything built from it stays open too.
