// What the shield does where: levels, extras, what it learned, and the orders that follow for the blocking engine.
// Text in, text out: no browser here. The engine is uBlock Origin Lite's; see app/shield for how it is told.
#pragma once
#include "shield/fixes.h"
#include <map>
#include <string>
#include <vector>

enum class Guard { Off, Light, Strong, Aggressive };
const wchar_t* levelName(Guard l);
Guard levelOf(const std::wstring& name, Guard otherwise);

// Something a click did that nobody asked for.
//   trap:     opened a copy of the page and sent this tab to an ad
//   popup:    opened another site in a new tab, though the click wasn't on a link to it
//   redirect: sent this tab to another site, though the click wasn't on a link to it
//   cover:    a clear layer over the page took the click
// And what the user answered:
//   fine:     pop-ups from there to `ad` are wanted
//   twin, twinkeep:   it opens itself in a new tab: close the old one, or leave both
//   intro, introkeep: set up what its first click does (`data`), or leave it
struct Lesson { std::wstring kind, site, ad; int stopped = 0; bool everywhere = true; std::wstring data = {}; };
struct ShieldState {
    Guard start = Guard::Strong; std::map<std::wstring, Guard> sites;      // hosts without "www."; a site covers what is below it
    bool links = true, scam = true, cookies = false, social = false, traps = true, nag = true, notice = true, intro = true, stay = true, strict = true, gpc = true, hide = true; int twin = 1;   // twin: 1 close the old tab right away, 2 ask first on each site
    bool ads = true, trackers = true, radar = true, malware = true; std::vector<std::wstring> regions, lists;   // `lists`: addresses of the user's own
    std::vector<Lesson> learned; std::vector<Fix> fixes; bool moved = false;                       // `moved`: the old blocker's exceptions were taken over
};
ShieldState readShield(const std::string& json); std::string writeShield(const ShieldState& s);
std::wstring shieldHost(const std::wstring& url);                          // the site a level belongs to, or empty: only web pages have one
Guard levelFor(const ShieldState& s, const std::wstring& url, std::wstring* by = nullptr);   // `by`: the site whose own level applies, empty for the start level
void setLevel(ShieldState& s, const std::wstring& host, Guard l);          // the start level again removes the site's own
bool blocksAd(const Lesson& l); void learn(ShieldState& s, const Lesson& l); bool learned(const ShieldState& s, const std::wstring& kind, const std::wstring& site);

// Trackers from DuckDuckGo's list: who owns them, and which to block. Peek downloads it; its licence doesn't allow shipping it.
struct Radar { std::map<std::wstring, std::wstring> owner; std::map<std::wstring, std::vector<std::wstring>> sites, block; };   // host -> company; company -> its own sites; company -> hosts to block
struct Json; std::wstring startedState(const Json& before, const Json& after);   // what a click left behind, as JSON; empty when there is nothing worth keeping
bool readRadar(const std::string& json, Radar& out);
std::wstring companyOf(const Radar& r, const std::wstring& host);          // the company behind a host, or the host's own site

std::wstring engineModes(const ShieldState& s);                            // {none, basic, optimal, complete}
std::wstring engineRulesets(const ShieldState& s);                         // the lists that are on
std::wstring engineRules(const ShieldState& s, const Radar& r);            // Peek's own rules: links, trackers, learned addresses
constexpr int kFirstRule = 7500000, kLastRule = 7599999;                   // a range the engine leaves alone

// A click opened or went to another site. Sign-in and payment windows are what they look like.
// What a click landed on, as far as the page shows it. Bare: a video, empty space, a clear layer. Named: something with words on it, or a key.
enum class ClickOn { Nothing, Link, Named, Bare, Frame };
ClickOn clickOn(const std::wstring& word);
// Does this click lead somewhere it never said? user: the engine ties it to something the reader did. ms: since the click. tricked: this page already tried something in this tab.
bool strays(ClickOn on, const std::wstring& link, const std::wstring& page, const std::wstring& goal, bool user, unsigned long long ms, bool tricked);
bool trustedWindow(const std::wstring& url);
