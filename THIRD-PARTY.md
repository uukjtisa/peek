# Third-party software

## In peek.exe

**Microsoft WebView2 SDK** (static loader), under this licence:

```
Copyright (C) Microsoft Corporation. All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are
met:

   * Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.
   * Redistributions in binary form must reproduce the above
copyright notice, this list of conditions and the following disclaimer
in the documentation and/or other materials provided with the
distribution.
   * The name of Microsoft Corporation, or the names of its contributors 
may not be used to endorse or promote products derived from this
software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.```

## Other parts

**RedDot** by Niccc2007, the maker of Peek. Source: https://github.com/uukjtisa/reddot

**Fraunces**, the typeface on the About page, SIL Open Font License 1.1: see `res/fonts/Fraunces-OFL.txt`.

**Anton, Archivo, Bricolage Grotesque, Instrument Serif and Syne**, the typefaces for song titles, SIL Open Font License 1.1: see the
`-OFL.txt` file beside each in `res/fonts`. Peek carries them in one weight, with Latin letters only.

**Peek-a-boo's detailed soldier** (`res/dlc/boo_kit`), made from models by txyrm70, 00amza, neslihancakmak, jungle_jim and liamch, under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), and by
britdawgmasterfunk (CC0). They were scaled, given joints and recoloured. Every model and its address is in `res/dlc/boo_kit/CREDITS.txt`, which
also ships inside the part.

**Peek-a-boo's detailed robots** (`res/dlc/boo_bots`), made from models by Scarecrow_original, milinam2002, swan.vd, jw202471 and seangorman, under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). They were taken apart into limbs, given joints, repainted and simplified. Every model and its address is in
`res/dlc/boo_bots/CREDITS.txt`, which also ships inside the part.

**Peek-a-boo's mech** (`res/dlc/boo_yard`), made from [military Mech](https://sketchfab.com/3d-models/49c464a639d34c97b20032a5018c6a04) by Doaa Sheha (sketchfab.com/DoaaSheha), under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), changed for the game. `res/dlc/boo_yard/CREDITS.txt` also ships inside the part.

**Speed table** (`res/data/speeds.json`), under
[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/), not Peek's own licence. Worked out by
`scripts/speed-standards.py` from Speedtest® by Ookla® Global Fixed and Mobile Network Performance Maps, July to September
2026, https://github.com/teamookla/ookla-open-data, and from medians Ookla publishes. Ookla has not reviewed it. Country
borders: Natural Earth, public domain.

## Downloaded by Peek on your PC, not part of it

**uBlock Origin Lite** by Raymond Hill, GPL-3.0. Peek gets it from the Chrome Web Store on the first run.
Source: https://github.com/uBlockOrigin/uBOL-home. On your PC, Peek gives it the name Peek Shield and adds a counter
(`js/peek-shield.js`); the rest is unchanged. Its author doesn't make or endorse Peek.

**Material Icons** by Google, [Apache-2.0](https://www.apache.org/licenses/LICENSE-2.0). 22 of them, for Peek's home on phones, where
Windows' icon font doesn't exist. Source: https://github.com/google/material-design-icons

**Stockfish 19** and Stockfish.js, GPL-3.0, by the Stockfish developers, Nathan Rugg and Chess.com, with a net by Chris Bao. The chess
engine in the games part, unchanged (`stockfish-19-lite-single`). Source: https://github.com/nmrugg/stockfish.js and
https://github.com/official-stockfish/Stockfish

**Tracker Radar** by DuckDuckGo, [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/). Peek downloads it
for the shield's Aggressive level. Source: https://github.com/duckduckgo/tracker-blocklists

## Already on your PC

**Microsoft Edge WebView2 Runtime**, under Microsoft's own terms.

**FFmpeg 8.0.1** by the FFmpeg developers, LGPL-2.1 or later. The part "More video and music formats" is a small, unchanged build of it that Peek
starts as a program of its own. Source: https://github.com/FFmpeg/FFmpeg/tree/n8.0.1. How it is built: `tools/media/build.sh`; you can put your
own build in its place. Some formats it reads, HEVC among them, are covered by patents in some countries.

**In the viewers:** CodeMirror and Lezer (the editor), markdown-it with its footnote and emoji plugins, DOMPurify, KaTeX and its fonts (math), Mermaid (diagrams), and PDF.js by Mozilla (PDFs and the print preview, Apache 2.0) with its JBIG2, OpenJPEG and qcms decoders, Adobe's character maps and two Foxit fonts, with the packages they use. Most of the rest are MIT; every licence is in `web/LICENCES.txt`.
