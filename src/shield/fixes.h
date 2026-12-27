// What people and agents teach the shield about one site, beyond what it learns from clicks: what to hide, what to press, what to stop.
// Text in, text out. The network part becomes rules for the blocking engine, the rest runs in the page (Shield::pageScript).
#pragma once
#include <string>
#include <vector>

// kind    what                 value
//   hide    a CSS selector                             kept by the engine, in every frame of `site`
//   out     a CSS selector                             taken out of the page whenever it turns up
//   press   a CSS selector                             pressed once, as soon as it can be seen
//   free    (empty)                                    whatever lies over a video and leads away is hidden
//   skip    (empty)                                    "Skip" buttons are pressed
//   scroll  (empty)                                    a locked page scrolls again
//   time    (empty)                                    countdowns run out at once
//   set     a name such as `player.ads`   true, 0 ...  that value never changes
//   deaf    part of a script's address, or empty       such scripts don't hear clicks made anywhere on the page
//   timer   part of a function's text                  timers that hold it never run
//   block   a server or an address pattern   options   isn't loaded; `site` empty: nowhere
//   let     the same                                    is loaded, whatever a list says
struct Fix { std::wstring kind, site, what, value; std::vector<std::wstring> in; std::wstring by, name; long long at = 0; int tab = 0; };   // in: the other hosts of that page, such as its player. by: who taught it, empty for the user. tab: only being tried there
struct Json;
bool goodFix(const Fix& f, std::wstring* why = nullptr);
bool sameFix(const Fix& a, const Fix& b);
bool fixFor(const Fix& f, const std::wstring& host);                      // does it belong to this site?
std::wstring sayFix(const Fix& f);                                        // for people: "Ad over the player hidden"
bool readRule(const std::wstring& line, const std::wstring& site, std::vector<Fix>& out, std::wstring& why);   // one line as uBlock and Adblock write it
std::wstring writeFixes(const std::vector<Fix>& l); std::vector<Fix> readFixes(const Json& j);
std::vector<std::wstring> fixRules(const std::vector<Fix>& l);            // for the engine: {"priority":..,"action":..,"condition":..} without a number. "peekTab" marks one that is only being tried in that tab
int fixSays(const Fix& f, const std::wstring& url, const std::wstring& type, const std::wstring& page);   // where Peek blocks by itself: 1 not loaded, -1 loaded whatever a list says, 0 nothing. `type` as the engine names it, `page` the address the tab shows
std::wstring fixWords(const std::vector<Fix>& l);                         // for the page: [[hosts, kind, what, value], ...]
