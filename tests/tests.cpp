#include "net/standards.h"
#include "shield/rules.h"
#include "shield/hosts.h"
#include "pilot/rules.h"
#include "app/store.h"
#include "places/places.h"
#include "vault/accounts.h"
#include "vault/crypto.h"
#include "vault/sync.h"
#include "net/release.h"
#include "app/command_line.h"
#include "profile/profiles.h"
#include "browser/address.h"
#include "browser/crx.h"
#include "browser/site_access.h"
#include "common/readings.h"
#include "common/log.h"
#include "net/verdict.h"
#include "common/text.h"
#include "ui/bar_layout.h"
#include <windows.h>
#include <bcrypt.h>
#include <atomic>
#include <cstdio>
#include <thread>
static int failed, ran;
static void check(bool ok, const char* what, int line) { ran++; if (!ok) { failed++; printf("FAIL line %d: %s\n", line, what); } }
#define CHECK(x) check(!!(x), #x, __LINE__)
static void is(const std::wstring& a, const std::wstring& b, int line) { ran++; if (a != b) { failed++; printf("FAIL line %d: got \"%ls\", want \"%ls\"\n", line, a.c_str(), b.c_str()); } }
#define IS(a, b) is(a, b, __LINE__)

static void placeTests() {
    // ---- history, bookmarks and what the address box offers ----
    wchar_t d[MAX_PATH]; GetTempPathW(MAX_PATH, d); std::wstring f = std::wstring(d) + L"peek-tests-history.txt", g = std::wstring(d) + L"peek-tests-marks.json"; DeleteFileW(f.c_str()); DeleteFileW(g.c_str()); long long now = 1800000000, day = 86400;
    { History h; h.load(f, 90, now); h.add(L"https://old.example/", L"Old", false, now - 100 * day); h.add(L"https://birds.example/field-guide", L"River birds: a field guide", true, now - 2 * day); h.add(L"https://birds.example/field-guide", L"River birds: a field guide", false, now - day); h.add(L"https://github.com/uukjtisa/peek", L"uukjtisa/peek\tbrowser\n", false, now - 50);
      h.add(L"https://github.com/uukjtisa/peek", L"", false, now - 20); h.add(L"peek://settings/", L"Settings", true, now); h.add(L"data:text/html,x", L"x", false, now); CHECK(h.find(L"", 0, 99).size() == 4);   // a reload within a minute is one visit
      IS(h.find(L"", 0, 9)[0].title, L"uukjtisa/peek browser"); CHECK(h.places().at(L"https://birds.example/field-guide").count == 2 && h.places().at(L"https://birds.example/field-guide").typed == 1); h.flush(); h.add(L"https://later.example/", L"\u00d1and\u00fa \u65e5\u672c", false, now); h.flush(); }
    { History h; h.load(f, 90, now); CHECK(h.find(L"", 0, 99).size() == 4 && h.places().count(L"https://old.example/") == 0); IS(h.find(L"\u65e5\u672c", 0, 9)[0].url, L"https://later.example/"); CHECK(h.places().at(L"https://birds.example/field-guide").typed == 1); CHECK(h.find(L"birds guide", 0, 9).size() == 2 && h.find(L"birds nothing", 0, 9).empty() && h.find(L"", now - day, 9).size() == 1);
      { History k; k.load(L"", 0, now); std::vector<Visit> in; for (int n = 0; n < 5; n++) in.push_back({ now - n * 60, L"https://many.example/" + std::to_wstring(n), L"Many", false }); CHECK(k.put(in) == 5); CHECK(k.put(in) == 0); CHECK(k.find(L"", 0, 9).front().url == L"https://many.example/0");
        CHECK(k.removeMany({ { now, L"https://many.example/0" }, { now - 60, L"https://many.example/1" }, { now, L"https://not.example/" } }) == 2); CHECK(k.find(L"", 0, 9).size() == 3); CHECK(k.undo() == 2); CHECK(k.undo() == 0); CHECK(k.find(L"many", 0, 9).size() == 5); CHECK(k.places().size() == 5);
        CHECK(k.find(L"", now - 100, 9).size() == 3); CHECK(k.removeSince(0) == 5); CHECK(k.undo() == 0); }
      h.retitle(L"https://later.example/", L"Named late"); CHECK(h.removeAt(now - day, L"https://birds.example/field-guide") == 1); h.add(L"https://gone.example/a/", L"Gone", false, now); h.add(L"http://www.gone.example/a", L"Gone", false, now); CHECK(h.removeUrl(L"https://gone.example/a") == 2 && h.find(L"gone", 0, 9).empty()); CHECK(h.removeSite(L"GitHub.com") == 1); h.flush(); }
    { std::string s; readFile(f, s); writeFile(f, s + "1799999999\t0\thttps://cut.exa"); History h; h.load(f, 0, now); CHECK(h.find(L"", 0, 99).size() == 2); IS(h.find(L"", 0, 9)[0].title, L"Named late"); CHECK(h.removeSince(now - 10) == 1); h.setDays(-1, now); h.add(L"https://x.example/", L"x", false, now); CHECK(h.find(L"", 0, 9).empty()); h.flush(); readFile(f, s); CHECK(s.empty()); }
    { Bookmarks b; b.load(g); int a = b.add(L"https://photos.example/river/", L"River trip photos", L"Trips", now), c = b.add(L"https://math.example/", L"", L"", now); CHECK(b.add(L"http://www.photos.example/river", L"again", L"", now) == a && b.all().size() == 2); IS(b.byId(c)->title, L"math.example"); b.move(c, a); CHECK(b.all()[0].id == c); CHECK(!b.addFolder(L"trips") && b.addFolder(L"School")); b.byId(c)->folder = L"School"; b.renameFolder(L"School", L"College"); IS(b.byId(c)->folder, L"College"); CHECK(b.save()); Bookmarks k; k.load(g); CHECK(k.all().size() == 2 && k.folders().size() == 2); IS(k.all()[0].folder, L"College");
      auto page = readMarksPage(writeMarksPage(k)); CHECK(page.size() == 2); IS(page[0].folder, L"Trips"); IS(page[0].title, L"River trip photos"); k.removeFolder(L"Trips", false); CHECK(k.all().size() == 2 && k.folders().size() == 1); k.removeFolder(L"College", true); CHECK(k.all().size() == 1);
      auto chrome = readChromeMarks("{\"roots\":{\"bookmark_bar\":{\"children\":[{\"type\":\"url\",\"name\":\"A & B\",\"url\":\"https://a.example/\",\"date_added\":\"13300000000000000\"},{\"type\":\"folder\",\"name\":\"Deep\",\"children\":[{\"type\":\"url\",\"name\":\"C\",\"url\":\"https://c.example/\"},{\"type\":\"url\",\"name\":\"js\",\"url\":\"javascript:alert(1)\"}]}]},\"other\":{\"children\":[]}}}");
      CHECK(chrome.size() == 3 && chrome[0].at == 1655526400); IS(chrome[1].folder, L"Deep"); CHECK(k.take(chrome, now) == 2 && k.take(chrome, now) == 0); auto two = readMarksPage("<DL><p><DT><H3 PERSONAL_TOOLBAR_FOLDER=\"true\">Bar</H3><DL><p><DT><A HREF=\"https://e.example/?a=1&amp;b=2\">E &lt;3</A><DT><H3>In</H3><DL><p><DT><A HREF=\"https://f.example/\">F</A></DL><p><DT><A HREF=\"https://g.example/\">G</A></DL><p></DL>"); CHECK(two.size() == 3); IS(two[0].url, L"https://e.example/?a=1&b=2"); IS(two[0].title, L"E <3"); IS(two[1].folder, L"In"); IS(two[2].folder, L""); }
    { History h; h.load(f, 90, now); Bookmarks b; b.load(g); for (int i = 0; i < 6; i++) h.add(L"https://github.com/uukjtisa/peek", L"Peek on GitHub", i == 0, now - i * day - 100); h.add(L"https://github.com/other", L"Other", false, now - 5000); h.add(L"https://gitea.example/", L"Gitea", false, now - 300); h.add(L"https://birds.example/field-guide", L"River birds: a field guide", false, now - 400);
      auto o = offersFor(L"git", h, b, { { 7, L"https://github.com/uukjtisa/peek", L"Peek on GitHub" }, { 8, L"https://news.example/", L"Digit news" } }, now); IS(o.fill, L"hub.com"); CHECK(!o.list.empty() && o.list[0].url == L"https://github.com/uukjtisa/peek" && o.list.size() == 4);   // one page is offered once
      o = offersFor(L"river", h, b, {}, now); CHECK(o.fill.empty() && o.list.size() == 2); IS(o.list[0].title, L"River trip photos"); IS(o.list[0].note, L"Trips"); CHECK(offersFor(L"photos riv", h, b, {}, now).list.size() == 1); CHECK(offersFor(L"zzz", h, b, {}, now).list.empty() && offersFor(L"  ", h, b, {}, now).list.empty()); IS(offersFor(L"https://github.com/u", h, b, {}, now).fill, L"ukjtisa/peek"); IS(offersFor(L"GITHUB.com", h, b, {}, now).fill, L""); h.add(L"http://localhost:8080/x", L"x", false, now); IS(offersFor(L"loc", h, b, {}, now).fill, L"alhost:8080"); }
    { History h; h.load(f, 0, now); for (int i = 0; i < 40000; i++) h.add(L"https://site" + std::to_wstring(i % 9000) + L".example/page", L"Some page number " + std::to_wstring(i), false, now + i * 61); Bookmarks b; auto t = GetTickCount64(); for (int i = 0; i < 20; i++) offersFor(L"page 88", h, b, {}, now); auto ms = (GetTickCount64() - t) / 20; if (ms > 25) printf("address offers take %llu ms\n", ms); CHECK(ms < 60); }
    DeleteFileW(f.c_str()); DeleteFileW(g.c_str());
}

static void hostTests() {
    HostList h; CHECK(h.add("[{\"action\":{\"type\":\"block\"},\"condition\":{\"requestDomains\":[\"ads.example\",\"t.co.uk\"]}},{\"action\":{\"type\":\"block\"},\"condition\":{\"urlFilter\":\"||bat.bing.com^\"}},{\"action\":{\"type\":\"block\"},\"condition\":{\"urlFilter\":\"||good.example/ad.js\"}},{\"action\":{\"type\":\"allow\"},\"condition\":{\"requestDomains\":[\"fine.example\"]}},{\"action\":{\"type\":\"block\"},\"condition\":{\"requestDomains\":[\"only.example\"],\"initiatorDomains\":[\"a.example\"]}}]") == 3); h.done();
    CHECK(h.has(L"ads.example") && h.has(L"cdn.ads.example") && h.has(L"bat.bing.com") && h.has(L"x.t.co.uk")); CHECK(!h.has(L"bing.com") && !h.has(L"myads.example") && !h.has(L"example") && !h.has(L"good.example") && !h.has(L"fine.example") && !h.has(L"only.example") && !h.has(L"")); CHECK(h.add("not a list") == 0);
}
static void startedTests() {   // what a click left behind, and what is never kept of it
    auto of = [](const char* a, const char* b) { Json x, y; Json::parse(a, x); Json::parse(b, y); return startedState(x, y); }; Json j;
    auto s = of(R"({"u":"https://m.example/film?id=3","s":{"a":"1"},"l":{},"c":"_ga=1; lang=en"})", R"({"u":"https://m.example/film?id=3&go=1#play","s":{"a":"1","ready":"yes"},"l":{"adseen":"1","authToken":"xyz","amplitude_id":"7"},"c":"_ga=2; lang=en; shown=1; PHPSESSION=9"})");
    CHECK(Json::parse(toUtf8(s), j)); IS(j[L"q"][L"go"].text, L"1"); IS(j[L"h"].text, L"play"); IS(j[L"p"].text, L"/film"); IS(j[L"s"][L"ready"].text, L"yes"); IS(j[L"l"][L"adseen"].text, L"1"); IS(j[L"c"][L"shown"].text, L"1");
    CHECK(j[L"q"].fields.size() == 1 && j[L"s"].fields.size() == 1 && j[L"l"].fields.size() == 1 && j[L"c"].fields.size() == 1);
    CHECK(of(R"({"u":"https://m.example/","s":{},"l":{},"c":""})", R"({"u":"https://m.example/","s":{},"l":{},"c":"_ga=1"})").empty() && of("{}", "{}").empty()); CHECK(of(R"({"u":"https://m.example/a","s":{},"l":{},"c":""})", R"({"u":"https://m.example/b?x=1","s":{},"l":{},"c":""})").empty());
    ShieldState t; t.twin = 2; t.gpc = false; learn(t, { L"intro", L"m.example", L"", 0, false, s }); auto back = readShield(writeShield(t)); CHECK(back.twin == 2 && !back.gpc && back.hide && back.learned.size() == 1); IS(back.learned[0].data, s);
}
static void accessTests() {   // an extension narrowed to some sites
    const char* text = R"({"permissions":["storage","tabs","http://old.example/*"],"host_permissions":["<all_urls>","https://*.maps.example/*"],"optional_host_permissions":["*://*/*"],"content_scripts":[{"matches":["*://*/*"],"js":["a.js"]},{"matches":["https://only.example/x*"],"js":["b.js"]},{"matches":["file:///*"],"js":["c.js"]}]})";
    auto read = [&](SiteAccess a) { Json m; Json::parse(text, m); limitManifest(m, a); return m; }; auto list = [](const Json& j) { std::wstring o; for (auto& x : j.items) o += (o.empty() ? L"" : L" ") + x.text; return o; };
    Json whole; Json::parse(text, whole); IS(jsonText(read({})), jsonText(whole)); auto asks = asksFor(whole); CHECK(asks.size() == 3 && asks[0] == L"sites" && asks[2] == L"tabs");
    SiteAccess a; a.mode = SiteAccess::Sites; a.sites = { L"news.example", L"www.maps.example" }; auto m = read(a); IS(list(m[L"host_permissions"]), L"file:///* *://*.news.example/* *://*.www.maps.example/* https://*.www.maps.example/*"); IS(list(m[L"permissions"]), L"storage tabs"); CHECK(m[L"optional_host_permissions"].kind == Json::Null && m[L"content_scripts"].items.size() == 2); IS(list(m[L"content_scripts"].items[0][L"matches"]), L"*://*.news.example/* *://*.www.maps.example/*");
    CHECK(a.reaches(L"news.example") && a.reaches(L"m.news.example") && !a.reaches(L"badnews.example") && !a.reaches(L"example"));
    a.sites = { L"only.example" }; a.files = false; m = read(a); CHECK(m[L"content_scripts"].items.size() == 2); IS(list(m[L"content_scripts"].items[1][L"matches"]), L"https://only.example/x*"); IS(list(m[L"host_permissions"]), L"*://*.only.example/*");
    SiteAccess c; c.mode = SiteAccess::Clicked; m = read(c); IS(list(m[L"host_permissions"]), L"file:///*"); CHECK(!c.reaches(L"news.example")); c.now = L"news.example"; CHECK(c.reaches(L"news.example") && c.narrow()); m = read(c); IS(list(m[L"content_scripts"].items[0][L"matches"]), L"*://*.news.example/*");
    SiteAccess f; f.files = false; m = read(f); IS(list(m[L"host_permissions"]), L"http://*/* https://*/* https://*.maps.example/*"); CHECK(m[L"content_scripts"].items.size() == 2 && m[L"optional_host_permissions"].items.size() == 1);
    CHECK(goodShortcut(L"Alt+Shift+R") && goodShortcut(L"Ctrl+7") && !goodShortcut(L"Shift+R") && !goodShortcut(L"Alt") && !goodShortcut(L"Alt+R+T") && !goodShortcut(L"Alt+r"));
}
static void readingTests() {   // a day of readings: the newest stay whole, a spike long ago is still there, and it never grows past its limit
    Readings h; long long t = 1000000000; for (int i = 0; i < 1200; i++) h.add(t += 1000, i == 30 ? 900 : 100, 1); CHECK(h.fine.size() == 616 && h.old.size() < 62 && h.old.size() > 55); double hi = 0, lo = 1e9; for (auto& b : h.old) { hi = (std::max)(hi, b.mbHi); lo = (std::min)(lo, b.mbLo); } CHECK(hi == 900 && lo == 100);
    int n = 0; for (auto& b : h.old) n += b.n; CHECK(n + (int)h.fine.size() == 1200); for (int i = 0; i < 20000; i++) h.add(t += 10000, 100, i == 5 ? 80 : 2); CHECK(h.old.size() <= Readings::kMost && h.width > 10000); double top = 0; for (auto& b : h.old) top = (std::max)(top, b.cpuHi); CHECK(top == 80);
    for (size_t i = 1; i < h.old.size(); i++) if (h.old[i].at <= h.old[i - 1].at) { CHECK(false); break; } h.add(t - 3600000, 100, 1); CHECK(h.fine.back().at == t - 3600000 && h.fine.size() >= 1 && (h.old.empty() || h.old.back().at <= t - 3600000));
}
static void pairTests() {   // two joined tabs held as one: they pass a neighbour when their middle does, like one wide tab
    std::vector<float> w = { 100, 100, 100, 100 }; auto at = [&](int first, float left, std::vector<bar::Chip> c = {}) { return bar::dropPair(w, c, first, left, -1).at; };
    CHECK(at(0, 0) == 0 && at(0, 30) == 0 && at(0, 90) == 1 && at(0, 210) == 2 && at(0, 900) == 2); CHECK(at(2, 206) == 2 && at(2, 100) == 1 && at(2, 0) == 0 && at(1, 103) == 1);
    bar::Chip g; g.first = 2; g.count = 2; g.w = 50; CHECK(bar::dropPair(w, { g }, 2, 260, 0).at == 2);
}
static void agentTests() {
    // ---- agents: the user's rules, what a click looks like, and how a command is read ----
    { AgentRules r; CHECK(!r.on && r.ask && !r.full && r.send == Lock::Soft); r.on = r.full = r.read = true; r.ask = false; r.send = Lock::Hard; r.remove = Lock::Off; r.mine = 2; r.sites = { L"messenger.com", L"bank.co.uk" }; r.in = { { L"claude.exe:1:2|Claire", L"Claire", L"claude.exe", 5 } }; r.stopped = { L"x" }; auto b = readAgentRules(writeAgentRules(r));
      CHECK(b.on && b.full && b.read && !b.ask && b.send == Lock::Hard && b.remove == Lock::Off && b.mine == 2 && b.sites == r.sites && b.find(L"claude.exe:1:2|Claire") && b.stopped.size() == 1); CHECK(!readAgentRules("{\"on\":true,\"read\":true}").read); CHECK(!readAgentRules("nonsense").on && readAgentRules("{}").ask);
      for (auto u : { L"https://messenger.com/", L"https://www.messenger.com/t/1", L"http://a.MESSENGER.com:80/x", L"https://user:p@messenger.com/", L"view-source:https://messenger.com/", L"https://messenger.com./", L"https://messenger-com.translate.goog/x", L"https://bank.co.uk?x" }) CHECK(privateSite(b, u)); for (auto u : { L"https://notmessenger.com/", L"https://messenger.com.evil.net/", L"https://x.y/?u=messenger.com", L"https://co.uk/", L"peek://home/", L"" }) CHECK(!privateSite(b, u)); }
    IS(hostWord(L" https://WWW.Example.com/a?b "), L"example.com"); IS(hostWord(L"example"), L""); IS(hostWord(L"a b.com"), L""); IS(hostWord(L""), L""); IS(agentName(L" Claire\n\x202E "), L"Claire"); CHECK(agentName(std::wstring(99, L'a')).size() == 32); CHECK(sealedPage(L"peek://agents/") && sealedPage(L"PEEK://accounts/?x") && sealedPage(L"devtools://x") && !sealedPage(L"peek://settings/"));
    { auto k = [](const wchar_t* l, const wchar_t* tag = L"button", bool form = false) { Target t; t.label = l; t.tag = tag; t.form = form; return riskOf(t); };
      for (auto l : { L"Send", L"Post comment", L"Buy now", L"Place order", L"Check out", L"Pay \u20b1500", L"Submit" }) CHECK(k(l) == Risk::Send); for (auto l : { L"Delete", L"Sign out", L"Log out", L"Clear all", L"Remove item", L"Burahin" }) CHECK(k(l) == Risk::Remove); for (auto l : { L"Search", L"Next", L"Open the post", L"Show comments", L"Postal code", L"Cancel", L"" }) CHECK(k(l) == Risk::None);
      CHECK(k(L"Continue", L"button", true) == Risk::Send); Target t; t.label = L"Post office"; t.tag = L"a"; t.href = L"/x"; CHECK(riskOf(t) == Risk::None); t.label = L"Log out"; CHECK(riskOf(t) == Risk::Remove); t.label = L"Buy"; t.href = L"javascript:x()"; CHECK(riskOf(t) == Risk::Send); t = {}; t.label = L"Submit"; t.form = t.search = true; CHECK(riskOf(t) == Risk::None); }
    { auto w = agentWords(L"type \"Your name\" 'it''s' a\\\"b \"\" C:\\x\\y"); CHECK(w.size() == 6 && w[1] == L"Your name" && w[2] == L"its" && w[3] == L"a\"b" && w[4].empty() && w[5] == L"C:\\x\\y"); AgentCall c; std::wstring why; CHECK(readAgentCall({ L"grab", L".it", L"--pages", L"3", L"--csv", L"--", L"--x" }, c, why) && c.words.size() == 3 && c.number(L"pages", 1) == 3 && c.has(L"csv") && c.word(2) == L"--x"); AgentCall d; CHECK(!readAgentCall({ L"x", L"--nope" }, d, why) && !readAgentCall({ L"x", L"--tab" }, d, why)); IS(c.rest(1), L".it --x"); }
    { AgentRules r; CHECK(r.pill == 0 && !r.wide && !r.left && r.px == -1); r.pill = 2; r.wide = r.left = true; r.px = -900; r.py = 40; auto b = readAgentRules(writeAgentRules(r)); CHECK(b.pill == 2 && b.wide && b.left && b.px == -900 && b.py == 40); CHECK(readAgentRules("{\"pill\":9}").pill == 2 && readAgentRules("{\"on\":true}").px == -1); }   // a second screen to the left has negative places
    { std::wstring why; AgentCall c; CHECK(readAgentCall({ L"save", L"--last", L"--new", L"--min", L"400", L"--out", L"a.png" }, c, why) && c.words.size() == 1 && c.has(L"last") && c.has(L"new") && c.number(L"min", 0) == 400 && c.get(L"out") == L"a.png"); AgentCall d; CHECK(readAgentCall({ L"wait", L"--js", L"a && b" }, d, why) && d.get(L"js") == L"a && b" && d.rest(1).empty()); }
    for (bool left : { false, true }) { bar::Shape s; s.agent = 90; s.stop = 28; s.agentLeft = left; for (float w : { 500.f, 700.f, 1100.f, 1900.f }) { auto l = bar::arrange(w, 6, 2, 3, -1, {}, 1, s); CHECK(l.agent.w == 90 && l.stop.x == l.agent.x + l.agent.w && l.close.x + l.close.w <= w + .5f); CHECK(left ? l.agent.x >= l.reload.x + l.reload.w && l.stop.x + l.stop.w <= l.strip.x : l.agent.x >= l.add.x + l.add.w && l.stop.x + l.stop.w <= l.more.x); } }
}
#include "parts/pack.h"
static void packs() {
    auto b = writePack({ { "a.html", "hello" }, { "b.gz", std::string("\n\n\0x", 4) }, { "empty", "" } }); Pack p; CHECK(p.open(b)); CHECK(p.read("a.html") == "hello" && p.read("b.gz").size() == 4 && p.has("empty") && !p.has("c") && p.names().size() == 3);
    for (size_t i = 0; i < b.size(); i++) { Pack k; CHECK(!k.open(b.substr(0, i))); } Pack k; CHECK(!k.open(b + "x")); CHECK(!k.open("PEEKPART1\na\t99999999999\n\nx")); CHECK(printOf("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const std::string home = "https://github.com/uukjtisa/peek/releases/", d(64, 'a'); auto news = [&](const std::string& parts) { return "{\"tag_name\":\"v9.0.0\",\"html_url\":\"" + home + "tag/v9.0.0\",\"assets\":[{\"name\":\"peek.exe\",\"size\":5000000,\"digest\":\"sha256:" + d + "\",\"browser_download_url\":\"" + home + "download/v9.0.0/peek.exe\"}]" + parts + "}"; };
    auto part = [&](const std::string& n, const std::string& u, const std::string& f) { return "{\"name\":\"" + n + "\",\"size\":4000,\"digest\":\"sha256:" + f + "\",\"url\":\"" + u + "\"}"; };
    Release r; CHECK(readRelease(news(""), r) && r.parts.empty()); CHECK(readRelease(news(",\"parts\":[" + part("games", home + "download/v9.0.0/games.pack", d) + "," + part("../x", home + "x", d) + "," + part("evil", "https://evil.example/x", d) + "," + part("short", home + "x", "aa") + "]"), r) && r.parts.size() == 1 && r.parts[0].name == L"games" && r.parts[0].size == 4000);
}
int main() { packs();
    wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); std::wstring dir = std::wstring(t) + L"peek tests"; CreateDirectoryW(dir.c_str(), nullptr);
    writeFile(dir + L"\\a mock #1.html", "x"); writeFile(dir + L"\\plain.html", "x");
    // a save must land while something else keeps opening the file without sharing
    { std::wstring f = dir + L"\\busy.txt"; writeFile(f, "0"); std::atomic<bool> stop = false; int lost = 0;
      std::thread hog([&] { while (!stop) { HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); Sleep(3); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); Sleep(2); } });
      for (int i = 1; i <= 60; i++) { std::string got; if (!writeFile(f, std::to_string(i))) lost++; }
      stop = true; hog.join(); std::string got; readFile(f, got); CHECK(lost == 0 && got == "60"); }
    // addresses
    IS(toUrl(L"  "), L""); IS(toUrl(L"github.com"), L"https://github.com"); IS(toUrl(L"localhost:3000/x"), L"http://localhost:3000/x");
    IS(toUrl(L"127.0.0.1:8788/filet-bundles-mock"), L"http://127.0.0.1:8788/filet-bundles-mock"); IS(toUrl(L"[::1]:80"), L"http://[::1]:80");
    IS(toUrl(L"192.168.1.5"), L"http://192.168.1.5"); IS(toUrl(L"mypc:8080"), L"http://mypc:8080");
    IS(toUrl(L"http://x.y/z w"), L"http://x.y/z w"); IS(toUrl(L"about:blank"), L"about:blank"); IS(toUrl(L"chrome-extension://abc/p.html"), L"chrome-extension://abc/p.html");
    IS(toUrl(L"hello world"), L"https://www.google.com/search?q=hello+world"); IS(toUrl(L"3.14"), L"https://www.google.com/search?q=3.14");
    IS(toUrl(L"javascript:alert(1)"), L"https://www.google.com/search?q=javascript%3Aalert%281%29"); IS(toUrl(L"c++"), L"https://www.google.com/search?q=c%2B%2B");
    IS(toUrl(L"what is node.js?"), L"https://www.google.com/search?q=what+is+node.js%3F"); IS(toUrl(L":"), L"https://www.google.com/search?q=%3A");
    IS(toUrl(L"caf\u00e9"), L"https://www.google.com/search?q=caf%C3%A9");
    auto u = toUrl(L"plain.html", dir); CHECK(startsWith(u, L"file:///") && u.find(L"peek%20tests/plain.html") != std::wstring::npos);
    CHECK(toUrl(L"plain.html?x=1#y", dir).find(L"plain.html?x=1#y") != std::wstring::npos);
    auto odd = toUrl(L"\"" + dir + L"\\a mock #1.html\""); CHECK(odd.find(L"%231.html") != std::wstring::npos); IS(shortAddress(odd), L"a mock #1.html");
    IS(shortAddress(L"https://www.example.com/"), L"example.com"); IS(shortAddress(L"http://127.0.0.1:8788/m"), L"127.0.0.1:8788/m"); IS(shortAddress(L"https://a.b/c/"), L"a.b/c/");
    CHECK(samePage(L"file:///D:/A/b.html", L"file:///d:/a/B.html")); CHECK(!samePage(L"file:///D:/a.html#1", L"file:///D:/a.html#2"));
    CHECK(samePage(L"http://X.com", L"http://x.com/")); CHECK(!samePage(L"http://x.com/A", L"http://x.com/a"));
    CHECK(notSecure(L"http://example.com")); CHECK(!notSecure(L"http://localhost:1/")); CHECK(!notSecure(L"https://example.com")); CHECK(notSecure(L"http://127.0.0.1.evil.com/")); CHECK(notSecure(L"http://localhost@evil.com/"));
    IS(storeId(L"https://chromewebstore.google.com/detail/ublock-origin-lite/ddkjiahejlhfcafbddmgiahcphecmpfh?hl=en"), L"ddkjiahejlhfcafbddmgiahcphecmpfh"); IS(storeId(L"https://evil.com/detail/x/ddkjiahejlhfcafbddmgiahcphecmpfh"), L"");
    // a file's address and back, whatever its letters
    IS(pathOf(L"file:///X:/Music/%23a%20%EF%BD%9C%20b%25.m4a?x#y"), L"X:\\Music\\#a \xFF5C b%.m4a"); IS(pathOf(L"file:///D:/\x00F1/\x65E5.txt"), L"D:\\\x00F1\\\x65E5.txt"); IS(pathOf(L"FILE://server/share/a%20b.txt"), L"\\\\server\\share\\a b.txt"); IS(pathOf(L"file://localhost/C:/x"), L"C:\\x"); IS(pathOf(L"file:///C:"), L"C:\\"); IS(pathOf(L"https://a.b/C:/x"), L""); IS(pathOf(L"file:///"), L""); IS(pathOf(L"file:///D:/50%/a%zz.txt"), L"D:\\50%\\a%zz.txt");
    for (auto f : { L"C:\\a b\\\xFF5C #1 100%.m4a", L"C:\\\x00E9\x00F1\\\x65E5\x672C.txt", L"C:\\\xD83D\xDE00.png" }) IS(pathOf(toUrl(f)), f); IS(shortAddress(L"file:///D:/a/x%EF%BD%9Cy.mp3"), L"x\xFF5Cy.mp3");
    IS(addressOf(L"C:\\\x00E9 #%.txt"), L"file:///C:/%C3%A9%20%23%25.txt"); IS(addressOf(L"\\\\srv\\a b\\c.txt"), L"file://srv/a%20b/c.txt"); IS(addressOf(L"x.txt"), L"");
    IS(originOf(L"HTTPS://u@Ex.com:8/a?b"), L"https://ex.com:8"); IS(originOf(L"chrome-extension://abc/x"), L""); IS(originOf(L"file:///D:/a"), L"");
    IS(toUrl(L"chrome://extensions"), L"peek://extensions/"); IS(toUrl(L"peek://downloads"), L"peek://downloads/"); IS(shortAddress(L"peek://extensions/"), L"peek://extensions"); IS(toUrl(L"peek-extension://abc/p.html"), L"chrome-extension://abc/p.html"); IS(shortAddress(L"chrome-extension://abc/p.html"), L"peek-extension://abc/p.html"); IS(peekName(L"https://a.b"), L"https://a.b");
    CHECK(canShow(L"C:\\a.b\\x.PDF")); CHECK(canShow(L"y.webp")); CHECK(!canShow(L"C:\\a.pdf\\setup")); CHECK(!canShow(L"z.exe")); CHECK(canShow(L"z.csv") && !canShow(L"z.docx") && viewKind(L"file:///D:/a%20b/READ.MD?x") == L"markdown" && viewKind(L"file:///D:/a.html") == L"web" && viewKind(L"file:///D:/a.pdf").empty() && viewKind(L"file:///D:/dir.py/") .empty()); CHECK(!canShow(L"z.htm.scr")); CHECK(!canShow(L""));
    CHECK(isLocalSite(L"http://127.0.0.1:8912/")); CHECK(isLocalSite(L"https://localhost/x")); CHECK(!isLocalSite(L"file:///C:/x.html")); CHECK(!isLocalSite(L"http://127.0.0.1.evil.com/"));
    // the log must never carry a login
    IS(logUrl(L"https://accounts.google.com/signin/oauth?code=4/SECRET&state=x#tok"), L"<https://accounts.google.com/signin/oauth>"); IS(logUrl(L"https://bob:pw@a.b/x"), L"<https://a.b/x>");
    IS(logUrl(L"https://a.b/reset/9f8a7b6c5d4e3f2a1b0c9d8e/go"), L"<https://a.b/reset/~/go>"); IS(logUrl(L"data:text/html,secret"), L"<data:>"); IS(logUrl(L"https://a.b"), L"<https://a.b>"); CHECK(logUrl(L"javascript:alert('pw')").find(L"pw") == std::wstring::npos);
    IS(logMask(L"go <https://bank.com/me> then <https://x.org/> and <https://bank.com/you>\n<file:///C:/Users/bob/cv.pdf> <http://127.0.0.1:80/a> <peek://log/>"), L"go <https://site-1> then <https://site-2> and <https://site-1>\n<file-1.pdf> <http://127.0.0.1:80> <peek://log/>"); IS(logMask(L"a < b > c"), L"a < b > c");
    { std::wstring d = dir + L"\\Logs"; logStart(d); note("test", L"one\ntwo " + logUrl(L"https://a.b/?q=hidden")); auto kept = logRead(logName()); CHECK(kept.find("one two <https://a.b/>") != std::string::npos && kept.find("hidden") == std::string::npos); CHECK(logRead(L"..\\busy.txt").empty()); logGoodbye(); logDeleteOld(); CHECK(logRuns().size() == 1); }
    // where a connection breaks
    { auto p = [](int back, double ms) { return Pings{ 10, back, ms, true }; }; PathReading ok{ true, p(10, 2), p(10, 9), p(10, 15), 8 };
      CHECK(judgePath(ok).kind == L"good"); auto r = ok; r.adapter = false; CHECK(judgePath(r).title.find(L"isn't connected") != std::wstring::npos);
      r = ok; r.router = p(0, 0); r.isp = {}; CHECK(judgePath(r).kind == L"good" && judgePath(r).router == L"quiet");          // a router that ignores pings is not a fault
      r = ok; r.isp = p(5, 9); CHECK(judgePath(r).kind == L"good" && judgePath(r).isp == L"quiet"); r = ok; r.dnsMs = -1; CHECK(judgePath(r).kind == L"bad" && judgePath(r).title.find(L"names") != std::wstring::npos);
      r = ok; r.router = p(6, 80); r.internet = p(5, 90); CHECK(judgePath(r).title.find(L"router") != std::wstring::npos); r = ok; r.internet = p(0, 0); CHECK(judgePath(r).title.find(L"ISP") != std::wstring::npos); r = ok; r.router = p(0, 0); r.isp = {}; r.internet = p(0, 0); CHECK(judgePath(r).title.find(L"past this PC") != std::wstring::npos); }
    CHECK(middle({ 3, 1, 2 }) == 2 && middle({ 4, 1, 2, 3 }) == 2.5 && middle({}) == 0);
    { std::vector<double> v(40, 1250000.0); for (int i = 0; i < 6; i++) v[i] = 1000; auto r = judgeSpeed(v, 100); CHECK(r.mbps > 99 && r.mbps < 101 && r.spread < .01); for (size_t i = 0; i < v.size(); i += 2) v[i] = 100000; CHECK(judgeSpeed(v, 100).spread > .5); CHECK(judgeSpeed({}, 100).mbps == 0); }
    CHECK(dnsQuestion(0x1234, "a.bc") == std::string("\x12\x34\x01\x00\x00\x01\x00\x00\x00\x00\x00\x00\x01" "a\x02" "bc\x00\x00\x01\x00\x01", 22)); CHECK(dnsQuestion(1, "a..b").empty());
    // the open tab fits its text; tab groups
    { bar::Shape s; s.active = 170; auto a = bar::arrange(1120, 3, 0, 0, -1, {}, 0, s); CHECK(a.tabs[0].w == 170 && a.tabs[1].w == bar::kTab); a = bar::arrange(1120, 7, 0, 0, -1, {}, 0, s); CHECK(a.tabs[0].w == 170 && a.tabs[1].w < bar::kTab && a.tabs[1].w > bar::kCloseMin); }
    { bar::Shape s; s.chips = { { 1, 2, 60, false }, { 4, 3, 50, true } }; auto a = bar::arrange(1600, 8, 0, 0, -1, {}, 0, s); CHECK(a.chips.size() == 2 && a.tabs[1].x == a.chips[0].x + 60 + bar::kGap); CHECK(a.tabs[4].w == 0 && a.tabs[6].w == 0 && a.tabs[7].x == a.chips[1].x + 50 + bar::kGap);
      for (float w = 574; w < 2400; w += 53) for (int n = 7; n < 30; n += 4) { auto q = bar::arrange(w, n, 0, 2, -1, {}, 0, s); CHECK(q.close.x + q.close.w <= w + .5f && q.drag.w >= (w < bar::kTight ? bar::kDragTight : bar::kDragMin) - .5f && q.tabs[0].x >= q.strip.x - .5f); } }
    { std::vector<float> w(6, 100.f); std::vector<bar::Chip> g = { { 1, 3, 60, false } };   // a, [name] b c d, e, f
      auto is = [&](int d, float x, int was, int at, int group) { auto r = bar::dropTab(w, g, d, x, was); return r.at == at && r.group == group; };
      CHECK(is(0, 0, -1, 0, -1)); CHECK(is(5, 230, -1, 2, 0));               // f into the middle joins
      CHECK(is(5, 440, -1, 4, 0)); CHECK(is(5, 470, -1, 4, -1));            // over the last member joins, just past it doesn't
      CHECK(is(3, 372, 0, 3, 0)); CHECK(is(3, 400, 0, 3, -1)); CHECK(is(3, 424, 0, 4, -1));              // the last member pulled right leaves
      CHECK(is(1, 98, 0, 1, 0)); CHECK(bar::dropTab(w, g, 1, 60, 0).group == -1);   // the first one pulled left of the name leaves
      g = { { 1, 3, 60, true } }; auto r = bar::dropTab({ 100, 0, 0, 0, 100, 100 }, g, 5, 150, -1); CHECK(r.group == -1 && (r.at == 1 || r.at == 4));   // never into a folded group
      g = { { 1, 1, 60, false } }; CHECK(bar::dropTab(w, g, 1, 170, 0).group == 0); CHECK(bar::dropTab(w, g, 1, 400, 0).group == -1); }
    { std::vector<float> w(6, 100.f); std::vector<bar::Chip> g = { { 0, 2, 60, false }, { 3, 2, 60, false } };   // [A] a b, c, [B] d e, f
      CHECK(bar::dropGroup(w, g, 0, 0) == 0); CHECK(bar::dropGroup(w, g, 0, 70) == 1); CHECK(bar::dropGroup(w, g, 0, 200) == 1); CHECK(bar::dropGroup(w, g, 0, 260) == 3); CHECK(bar::dropGroup(w, g, 0, 900) == 4); CHECK(bar::dropGroup(w, g, 1, 0) == 0); CHECK(bar::dropGroup(w, g, 1, 150) == 2); }
    // the developer tools' welcome page
    { std::string s = R"({"a":1,"devtools":{"preferences":{"closeable-tabs":"{\"security\":true,\"welcome\":true}","panel-selected-tab":"\"welcome\""}},"welcome":true})"; Json j; CHECK(quietDevTools(s) && Json::parse(s, j) && j[L"welcome"].flag);
      auto& p = j[L"devtools"][L"preferences"]; CHECK(p[L"closeable-tabs"].text == L"{\"security\":true,\"welcome\":false}" && p[L"panel-selected-tab"].text == L"\"elements\""); CHECK(!quietDevTools(s)); }
    { std::string s = R"({"a":1})"; Json j; CHECK(quietDevTools(s) && Json::parse(s, j) && j[L"a"].number == 1 && !j[L"devtools"][L"preferences"][L"closeable-tabs"].text.empty()); CHECK(!quietDevTools(s)); s = "not json"; CHECK(!quietDevTools(s) && s == "not json"); }
    { auto f = bar::floating(300); CHECK(f.tabs.size() == 1 && f.tabs[0].w > 200 && !f.tabs[0].has(f.close.x) && f.close.x + f.close.w == 300 && f.add.w == 32 && f.add.x + f.add.w == f.close.x && f.more.w == 0); }
    CHECK(sameOwner(L"https://a.shop.com/x", L"https://b.shop.com") && sameOwner(L"https://shop.com", L"https://www.shop.com/2") && !sameOwner(L"https://shop.com", L"https://ad.com") && !sameOwner(L"https://a.github.io", L"https://b.github.io") && !sameOwner(L"https://a.co.uk", L"https://b.co.uk"));
    // only whole tabs show, the open one always, and the row moves as little as it can
    { bar::Shape s; s.active = 170; s.chips = { { 3, 3, 50, false }, { 6, 2, 60, false }, { 9, 2, 55, true } }; int nr = 0; for (int go = 0; go < 2; go++) for (float w = go ? 560.f : 1500.f; go ? w < 1500 : w > 560; w += go ? 7 : -7) for (int on : { 0, 4, 8, 11 }) {
        s.start = nr; auto q = bar::arrange(w, 12, on, 3, -1, {}, 0, s); bool whole = q.fits(on); for (int i = q.first; i < q.last; i++) if (q.tabs[i].w > 0 && (q.tabs[i].x < q.strip.x - .6f || q.tabs[i].x + q.tabs[i].w > q.strip.x + q.strip.w + .6f)) whole = false; for (auto& c : q.chips) if (c.w > 0 && (c.x < q.strip.x - .6f || c.x + c.w > q.strip.x + q.strip.w + .6f)) whole = false; CHECK(whole && q.drag.w >= (w < bar::kTight ? bar::kDragTight : bar::kDragMin) - .5f && q.close.x + q.close.w <= w + .5f && (q.last - q.first == 12 || q.all.w > 0)); nr = q.first; }
      auto q = bar::arrange(620, 12, 4, 3, 2, {}, 0, s); CHECK(q.first <= 2); s.list = true; CHECK(bar::arrange(2400, 12, 4, 3, -1, {}, 0, s).all.w > 0); }
    // the list of tabs: a b [c d] e (f g folded) h
    { std::vector<bar::Chip> g = { { 2, 2, 50, false }, { 5, 2, 50, true } }; auto L = bar::listLines(8, g); CHECK(L.size() == 8 && L[2].head && L[3].tab == 2 && L[6].head && L[7].tab == 7); auto at = [&](bar::Line h, float line) { return bar::dropLine(8, g, h, line * bar::kLine); };
      auto d = at({ 0, -1 }, 2.f); CHECK(d.at == 1 && d.group == 0); d = at({ 0, -1 }, 0); CHECK(d.at == 0 && d.group < 0); d = at({ 7, -1 }, 6.f); CHECK(d.at == 7 && d.group < 0 || d.at == 5); d = at({ 7, -1 }, 0); CHECK(d.at == 0);
      d = at({ 3, 0 }, 4.f); CHECK(d.at == 3 && d.group == 0); d = at({ 3, 0 }, 4.45f); CHECK(d.group < 0 || d.at == 3); d = at({ 4, -1 }, 7.f); CHECK(d.at == 7 && d.group < 0);
      d = at({ -1, 0, true }, 0); CHECK(d.at == 0); d = at({ -1, 0, true }, 5); CHECK(d.at == 6); CHECK(bar::stepGroup(8, g, 0, 1) == 3 && bar::stepGroup(8, g, 0, -1) == 1 && bar::stepGroup(8, g, 1, 1) == 6); }
    // the shield: levels, and the orders that follow from them
    { ShieldState s = readShield(""); CHECK(s.start == Guard::Strong && levelFor(s, L"http://localhost:8080/x") == Guard::Off && levelFor(s, L"https://www.site.org/a") == Guard::Strong && levelFor(s, L"peek://home/") == Guard::Off);
      std::wstring by; setLevel(s, L"site.org", Guard::Aggressive); CHECK(levelFor(s, L"https://news.site.org/", &by) == Guard::Aggressive && by == L"site.org"); setLevel(s, L"news.site.org", Guard::Light); CHECK(levelFor(s, L"https://news.site.org/") == Guard::Light && levelFor(s, L"https://www.site.org/") == Guard::Aggressive); CHECK(levelFor(s, L"https://notsite.org/") == Guard::Strong);
      setLevel(s, L"news.site.org", Guard::Aggressive); CHECK(!s.sites.count(L"news.site.org")); setLevel(s, L"bad host/\"", Guard::Off); CHECK(s.sites.size() == 3);
      learn(s, { L"trap", L"site.org", L"ad.example", 2, true }); learn(s, { L"trap", L"site.org", L"ad.example", 0, false }); CHECK(s.learned.size() == 1 && learned(s, L"trap", L"site.org") && !learned(s, L"trap", L"other.org") && !learned(s, L"popup", L"site.org")); s.regions = { L"idn-0" }; s.lists = { L"https://lists.example/a.txt" }; s.cookies = true;
      auto back = readShield(writeShield(s)); CHECK(back.sites == s.sites && back.learned.size() == 1 && back.learned[0].ad == L"ad.example" && back.learned[0].stopped == 2 && back.cookies && !back.social && back.lists == s.lists && back.regions == s.regions);
      CHECK(engineModes(s) == L"{\"none\":[\"127.0.0.1\",\"localhost\"],\"basic\":[],\"optimal\":[],\"complete\":[\"all-urls\",\"site.org\"]}"); CHECK(engineRulesets(s).find(L"annoyances-cookies") != std::wstring::npos && engineRulesets(s).find(L"annoyances-social") == std::wstring::npos);
      Radar r; std::string d = "{\"trackers\":{\"track.me\":{\"owner\":{\"name\":\"Me Inc\",\"displayName\":\"Me Ads (Me)\",\"ownedBy\":\"Me Holding\"},\"default\":\"block\"}"; for (int i = 0; i < 120; i++) d += ",\"t" + std::to_string(i) + ".net\":{\"owner\":{\"name\":\"T\"},\"default\":\"ignore\"}"; d += "},\"entities\":{\"Me Holding\":{\"domains\":[\"me.com\",\"track.me\"],\"displayName\":\"Me\"}},\"domains\":{\"me.com\":\"Me Holding\"}}";
      CHECK(readRadar(d, r) && r.block.size() == 1 && companyOf(r, L"a.b.track.me") == L"Me Ads" && companyOf(r, L"cdn.me.com") == L"Me" && companyOf(r, L"x.y.other.org") == L"other.org" && !readRadar("{}", r));
      Json j; CHECK(Json::parse(toUtf8(engineRules(s, r)), j) && j.items.size() == 4); auto& c = j.items[2][L"condition"]; CHECK(c[L"initiatorDomains"].items.size() == 1 && c[L"initiatorDomains"].items[0].text == L"site.org" && c[L"excludedInitiatorDomains"].items.size() == 4); CHECK(j.items[3][L"condition"][L"requestDomains"].items[0].text == L"ad.example"); CHECK(j.items[0][L"action"][L"type"].text == L"modifyHeaders" && j.items[0][L"condition"][L"excludedRequestDomains"].items.size() == 2 && j.items[1][L"action"][L"type"].text == L"redirect");
      ShieldState off; off.sites.clear(); CHECK(Json::parse(toUtf8(engineRules(off, r)), j) && j.items.size() == 2); off.start = Guard::Light; CHECK(Json::parse(toUtf8(engineRules(off, r)), j) && j.items.size() == 1); off.start = Guard::Off; CHECK(engineRules(off, r) == L"[]"); off.gpc = false; off.start = Guard::Aggressive; CHECK(Json::parse(toUtf8(engineRules(off, r)), j) && j.items.size() == 2 && j.items[0][L"condition"][L"requestDomains"].kind == Json::Null);
      CHECK(trustedWindow(L"https://accounts.google.com/o/oauth2") && trustedWindow(L"about:blank") && !trustedWindow(L"https://google.com.ads.net/") && !trustedWindow(L"https://dulyhagglermounting.com/1")); }
    // how a speed compares, from the table Peek ships
    { std::string d; CHECK(readFile(L"res\\data\\speeds.json", d) || readFile(L"..\\res\\data\\speeds.json", d)); auto ph = standing(d, L"PH", Measure::Down, 114); CHECK(ph.known && ph.checked && std::abs(ph.percent - 50) < 2 && ph.word == L"Average" && ph.middle == 114); CHECK(standing(d, L"", Measure::Down, 129.68).word == L"Average");
      CHECK(standing(d, L"PH", Measure::Down, 300).word == L"Very fast" && standing(d, L"PH", Measure::Down, 10).word == L"Very slow" && standing(d, L"PH", Measure::Down, 40).word == L"Slow" && standing(d, L"PH", Measure::Down, 200).word == L"Fast"); CHECK(standing(d, L"SG", Measure::Down, 114).word == L"Very slow");
      CHECK(standing(d, L"PH", Measure::Ping, 3).percent > 90 && standing(d, L"PH", Measure::Ping, 90).word == L"Very slow" && standing(d, L"PH", Measure::Down, 1e6).percent == 99 && !standing(d, L"ZZ", Measure::Down, 50).known && !standing(d, L"PH", Measure::Down, 0).known && !standing("x", L"PH", Measure::Up, 5).known);
      double was = 0; for (double v = 1; v < 900; v *= 1.2) { double k = standing(d, L"PH", Measure::Up, v).percent; CHECK(k >= was); was = k; } Json j; CHECK(Json::parse(toUtf8(standingsJson(d, L"PH", 114, 97, 8.5)), j) && j[L"here"].items.size() == 3 && j[L"world"].items[0].items[1].number > 40); }
    // downloads remember where they came from
    { Saved d{ L"C:\\a b.bin", 1 }; d.cameFrom(L"page", L"https://x.org/p?q=1"); d.cameFrom(L"file", L"https://x.org/p?q=1"); d.cameFrom(L"file", L"blob:https://x.org/1"); d.cameFrom(L"file", L"https://x.org/a\tb"); d.cameFrom(L"file", L"https://cdn.x.org/a.bin"); CHECK(d.from.size() == 2);
      auto r = savedFrom(savedLine(d)); CHECK(r.path == d.path && r.state == 1 && r.from.size() == 2 && r.from[1].kind == L"file" && r.from[1].url == L"https://cdn.x.org/a.bin"); CHECK(savedFrom(L"C:\\old.bin").from.empty() && savedFrom(L"RedDot\\v.mp4").state == 3); }
    // cryptography, against published and independent answers
    { auto h = [](const Bytes& b) { return lower(toWide(hex(b))); }; CHECK(h(sha1("abc")) == L"a9993e364706816aba3e25717850c26c9cd0d89d"); CHECK(h(pbkdf2("password", "salt", 4096)) == L"c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");
      CHECK(h(argon2id("password", "somesalt", 2, 65536, 1)) == L"09316115d5cf24ed5a15a31a3ba326e5cf32edc24702987c02b6566f61913cf7"); CHECK(h(argon2id("correct horse", "0123456789abcdef0123456789abcdef", 3, 1024, 4)) == L"0e61af3cdf123164a0d3ec630d6a6b1e078288211100a21f814685e3e82de5df"); CHECK(h(argon2id("x", "saltsalt", 1, 64, 2)) == L"9c7dcbd72893b499504e4e9cbc4a6edf8da87ccea3efaa87011747ac55b17ecd");
      Bytes k; for (int i = 0; i < 32; i++) k += (char)i; CHECK(h(hkdfExpand(k, "enc")) == L"9c5639fac602366b486253191cb7900d7d8e3a1514676b118d5803a11dd97213"); Bytes b; CHECK(unbase64(base64(k), b) && b == k && unbase64(base64(k, true), b) && b == k && base64("a") == "YQ==" && !unbase64("a*b", b));
      Bytes key = randomBytes(64); std::string p; for (size_t n : { 0, 1, 15, 16, 17, 300 }) { std::string xs(n, 'x'); CHECK(openText(key, lockText(key, xs), p) && p == xs); } auto z = lockText(key, "secret"); z[z.size() - 3] = z[z.size() - 3] == 'A' ? 'B' : 'A'; CHECK(!openText(key, z, p)); CHECK(!openText(key, "2.AAAA|BBBB", p)); }
    // saved accounts: which site gets which
    CHECK(sameSite(L"https://github.com/login", L"https://github.com/session")); CHECK(sameSite(L"https://example.com", L"https://accounts.example.com/x")); CHECK(!sameSite(L"https://accounts.example.com", L"https://example.com")); CHECK(!sameSite(L"https://example.com", L"https://notexample.com")); CHECK(!sameSite(L"https://example.com", L"https://example.com.evil.net"));
    CHECK(!sameSite(L"https://github.io", L"https://evil.github.io")); CHECK(!sameSite(L"https://co.uk", L"https://bank.co.uk")); CHECK(!sameSite(L"", L"")); CHECK(sameSite(L"www.site.org", L"https://site.org/")); CHECK(nameFor(L"bbc.co.uk") == L"Bbc" && nameFor(L"github.com") == L"Github");
    { std::vector<Account> a; CHECK(readCsv("\xEF\xBB\xBFname,url,username,password,note\r\ngithub.com,https://github.com/login,sam,\"p\"\"w,1\",\"two\nlines\"\r\n,android://x@app/,u,p,\r\n,https://b.org/,bob,Correct-Horse-9,\r\n", a)); CHECK(a.size() == 3 && a[0].name == L"Github" && a[0].pass == L"p\"w,1" && a[0].note == L"two\nlines" && a[1].pass.empty() && a[2].user == L"bob");
      Vault v; auto r = mergeAccounts(v, a); CHECK(r.added == 2 && r.skipped == 1); a[2].pass = L"new-One-22x"; auto again = a; r = mergeAccounts(v, again); CHECK(r.already == 1 && r.updated == 1 && v.all.size() == 2 && v.all[1].note.find(L"Correct-Horse-9") != std::wstring::npos); Vault w; CHECK(readVault(writeVault(v), w) && w.all.size() == 2 && w.all[0].pass == v.all[0].pass && w.all[0].dirty);
      std::vector<Account> b; CHECK(readCsv(writeCsv(v), b) && b.size() == 2 && b[0].pass == v.all[0].pass && b[0].note == v.all[0].note); CHECK(!readCsv("a,b,c\n1,2,3\n", b)); CHECK(readCsv("folder,favorite,type,name,notes,fields,reprompt,login_uri,login_username,login_password,login_totp\n,,login,X,,,0,https://x.io,me,pw1,\n,,note,N,secret,,0,,,,\n", b) && b.back().pass == L"pw1"); }
    CHECK(isWeak(L"short1!") && isWeak(L"Password123") && isWeak(L"aaaaaaaaaaaa") && !isWeak(L"Otter-4417-lake") && !isWeak(L"correcthorsebattery"));
    // updates
    CHECK(compareVersions(L"0.8.0", L"v0.8") == 0 && compareVersions(L"0.10.0", L"0.9.9") > 0 && compareVersions(L"0.8.0", L"0.8.1") < 0);
    { std::string good = R"({"tag_name":"v0.9.0","draft":false,"prerelease":false,"html_url":"https://github.com/uukjtisa/peek/releases/tag/v0.9.0","assets":[{"name":"peek.exe","size":2400000,"digest":"sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789ABCDEF","browser_download_url":"https://github.com/uukjtisa/peek/releases/download/v0.9.0/peek.exe"}]})";
      auto with = [&](std::string a, std::string b) { auto s = good; s.replace(s.find(a), a.size(), b); Release r; return readRelease(s, r); }; Release r; CHECK(readRelease(good, r) && r.version == L"0.9.0" && r.size == 2400000 && r.sha256.substr(58) == L"abcdef");
      CHECK(!with("\"draft\":false", "\"draft\":true")); CHECK(!with("sha256:", "md5:")); CHECK(!with("https://github.com/uukjtisa/peek/releases/download", "https://evil.example/uukjtisa/peek/releases/download")); CHECK(!with("peek.exe\",\"size", "other.exe\",\"size")); CHECK(!with("v0.9.0", "v0.9.0-beta")); CHECK(!readRelease("{\"message\":\"rate limit\"}", r)); }
    CHECK(bar::extensionRoom(500) == 2 && bar::extensionRoom(1920) == 10 && bar::extensionRoom(1120) > 5);
    // command line
    auto c = parseCommandLine({ L"--phone", L"plain.html", L"github.com" }, dir); CHECK(c.phone && c.open.size() == 2 && c.error.empty());
    CHECK(!parseCommandLine({ L"--nope" }, dir).error.empty()); CHECK(!parseCommandLine({ L"--add-extension" }, dir).error.empty());
    IS(parseCommandLine({ L"--add-extension", L"x\\..\\y" }, L"C:\\w").addExtension, L"C:\\w\\y"); CHECK(parseCommandLine({ L"--", L"-x" }, dir).open.size() == 1);
    for (auto a : { L"gone.html", L"sub/gone.html", L".\\gone.html", L"C:\\no such\\x.html", L"file:///C:/no%20such/x.html", L"gone.html#a" }) CHECK(parseCommandLine({ a }, dir).missing);
    for (auto a : { L"plain.html", L"plain.html?a=1#b", L"example.com/x.html", L"localhost/x.html", L"127.0.0.1:80/x.html", L"https://a.b/x.html", L"two words" }) CHECK(!parseCommandLine({ a }, dir).missing);
    CHECK(parseCommandLine({ L"--reload", L"plain.html" }, dir).reload);
    // json
    Json j; CHECK(Json::parse("\xEF\xBB\xBF{\"a\":[1,-2.5e1,true,null],\"b\":\"x\\u00e9\\n\\\"\"}", j)); CHECK(j[L"a"].items.size() == 4 && j[L"a"].items[1].number == -25); IS(j[L"b"].text, L"x\u00e9\n\""); IS(j[L"zz"][L"y"].text, L"");
    for (auto bad : { "", "{", "{\"a\":}", "[1,]", "{} x", "\"a", "{\"a\" 1}" }) CHECK(!Json::parse(bad, j));
    CHECK(!Json::parse(std::string(5000, '['), j)); CHECK(Json::parse(toUtf8(jsonQuote(L"a\"\\\n\u2028")), j)); IS(j.text, L"a\"\\\n\u2028");
    CHECK(Json::parse("{\"b\":[1,2.5,null,true],\"a\":{\"x\":\"q\\\"\"}}", j)); IS(jsonText(j), L"{\"a\":{\"x\":\"q\\\"\"},\"b\":[1,2.5,null,true]}");
    // the smallest window: the open tab stays readable, a long group name gives way, and typing gets the row
    for (float w : { 574.f, 620.f, 670.f }) for (int on : { 0, 1, 3 }) { bar::Shape s; s.active = 150; s.chips = { { 0, 3, 120, false } }; auto q = bar::arrange(w, 5, on, 4, -1, {}, 0, s); auto& on_ = q.tabs[on]; CHECK(on_.w >= 140 && on_.x + on_.w <= q.all.x + .5f && on_.x >= q.strip.x - .5f && q.pin.w == 0 && q.forward.w == 0 && q.extensions.size() == 2);
        if (on < 3 && q.first == 0) CHECK(q.chips[0].w >= bar::kDot && q.tabs[0].x >= q.chips[0].x + q.chips[0].w); s.edit = true; s.active = bar::kActive; q = bar::arrange(w, 5, on, 4, -1, {}, 0, s); CHECK(q.tabs[on].w >= 270 && q.fits(on) && q.last - q.first == 1 && q.drag.w >= bar::kDragTight - .5f && q.drag.x + q.drag.w <= q.more.x + .5f && q.close.x + q.close.w <= w + .5f); }
    CHECK(bar::arrange(1120, 3, 0, 2, -1).pin.w > 0); { bar::Shape s; s.edit = true; CHECK(bar::arrange(1120, 3, 0, 2, -1, {}, 0, s).add.w > 0); }
    // a tab that plays keeps room for its icon, mute and close, however many tabs there are
    for (float w = 576; w < 1700; w += 37) for (int n : { 3, 8, 15, 25 }) { bar::Shape s; s.active = 170; s.loud = { 1, 2 }; auto q = bar::arrange(w, n, 0, 2, -1, {}, 0, s); CHECK(q.tabs[1].w >= bar::kSoundMin - .1f && q.tabs[2].w >= bar::kSoundMin - .1f && q.close.x + q.close.w <= w + .5f && q.strip.x + q.strip.w <= q.add.x + .5f && q.fits(0));
        if (q.last == n && q.first == 0) CHECK(q.tabs[n - 1].x + q.tabs[n - 1].w <= q.strip.x + q.strip.w + .5f); }
    // a hand wobbling at the edge of fitting: tabs don't come and go, asking again changes nothing, and the open tab always shows
    { int before = 0, now = 0; for (int n : { 4, 6, 9 }) for (float at = 600; at < 1300; at += 11) for (int mode = 0; mode < 2; mode++) { bar::Shape s; s.active = 170; s.chips = { { 1, 2, 90, false } }; int f = -1, l = -1; for (int step = 0; step < 24; step++) { if (!mode) s.shown = 0; auto q = bar::arrange(at + (step * 5 % 9 - 4), n, n - 1, 3, -1, {}, 0, s); CHECK(q.fits(n - 1)); if (step > 2 && (q.first != f || q.last != l)) (mode ? now : before)++; f = q.first; l = q.last; s.start = f; s.shown = l - f; auto r = bar::arrange(at + (step * 5 % 9 - 4), n, n - 1, 3, f, {}, 0, s); CHECK(r.first == f && r.last == l && r.fits(n - 1)); } }
      CHECK(before > 100 && now * 5 < before); }
    // bar layout
    auto l = bar::arrange(1120, 4, 0, 0, -1); CHECK(l.last == 4 && l.all.w == 0 && l.tabs.size() == 4 && l.tabs[0].w > l.tabs[1].w); CHECK(l.close.x + l.close.w == 1120); CHECK(l.drag.w >= bar::kDragMin);
    l = bar::arrange(1120, 1, 0, 0, -1); CHECK(l.tabs[0].w == bar::kActive);
    l = bar::arrange(560, 12, 7, 0, -1); CHECK(l.last - l.first < 12 && l.all.w > 0); CHECK(l.tabs[7].x >= l.strip.x - .5f && l.tabs[7].x + l.tabs[7].w <= l.strip.x + l.strip.w + .5f);
    for (float w = 574; w < 2600; w += 37) for (int n = 1; n < 40; n += 3) for (int e = 0; e < 5; e++) { l = bar::arrange(w, n, n / 2, e, -1);
        if (!(l.drag.w >= (w < bar::kTight ? bar::kDragTight : bar::kDragMin) - .5f && l.close.x + l.close.w <= w + .5f && l.strip.x + l.strip.w <= l.add.x + .5f)) { CHECK(!"bar pieces overlap"); w = 9999; n = 99; break; } }
    for (float w : { 0.f, 10.f, 300.f }) for (int n : { 0, 1, 9 }) bar::arrange(w, n, 0, 3, -1);   // before the first tab, and mid-resize
    ran++;
    // closing with the mouse: widths hold, so the next close button lands where the last one was
    { auto a = bar::arrange(1120, 9, 8, 0, -1); bar::Held k{ a.tabs[8].w, a.tabs[0].w }; auto b = bar::arrange(1120, 8, 7, 0, -1, k); CHECK(b.tabs[2].x == a.tabs[2].x && b.tabs[2].w == a.tabs[2].w); CHECK(bar::arrange(1120, 8, 7, 0, -1).tabs[2].w > b.tabs[2].w);
      auto d = bar::arrange(560, 9, 8, 0, -1, k); CHECK(d.close.x + d.close.w <= 560.5f); CHECK(a.tabs[0].w >= bar::kCloseMin - .1f); CHECK(bar::arrange(1120, 12, 0, 2, -1).tabs[5].w >= bar::kCloseHover - 2); }   // held widths that no longer fit are dropped
    // pinned tabs: icon-sized unless open, and they leave room for the rest
    { auto a = bar::arrange(1120, 8, 5, 0, -1, {}, 3); CHECK(a.tabs[0].w == bar::kPinned && a.tabs[2].w == bar::kPinned && a.tabs[3].w > bar::kCloseMin); auto b = bar::arrange(1120, 8, 1, 0, -1, {}, 3); CHECK(b.tabs[1].w > 150 && b.tabs[0].w == bar::kPinned);
      for (float w : { 500.f, 700.f, 1500.f }) for (int k = 0; k < 6; k++) { auto q = bar::arrange(w, 6, k, 2, -1, { 200, 60 }, 6 - k); CHECK(q.close.x + q.close.w <= w + .5f && q.drag.w >= (w < bar::kTight ? bar::kDragTight : bar::kDragMin) - .5f); } }
    // dragging: a tab passes a neighbour once it covers half of it, and holding still never flips it back
    { std::vector<float> w{ 380, 136, 136, 136 }; CHECK(bar::dropTab(w, {}, 0, 0, -1).at == 0); CHECK(bar::dropTab(w, {}, 0, 60, -1).at == 0); CHECK(bar::dropTab(w, {}, 0, 80, -1).at == 1); CHECK(bar::dropTab(w, {}, 0, 900, -1).at == 3); CHECK(bar::dropTab(w, {}, 0, -50, -1).at == 0); CHECK(bar::dropTab({ 380 }, {}, -1, 500, -1).at == 1); CHECK(bar::dropTab({}, {}, -1, 5, -1).at == 0);
      std::vector<float> after{ 136, 380, 136, 136 }; for (float x = -20; x < 700; x += 7) { int a = bar::dropTab(w, {}, 0, x, -1).at, b = bar::dropTab(after, {}, 1, x, -1).at; if (a != b) { CHECK(!"slot depends on where the tab already is"); break; } } }
    // store packages: a hand-made CRX3
    std::string key = "not a real key", h(32, 0); BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)key.data(), (ULONG)key.size(), (PUCHAR)h.data(), 32);
    auto field = [](std::string tag, const std::string& v) { return tag + (char)v.size() + v; };
    std::string head = field("\x12", field("\x0a", key) + field("\x12", "sig")) + field("\x82\xf1\x04", field("\x0a", h.substr(0, 16)));
    std::string crx = "Cr24" + std::string("\3\0\0\0", 4) + (char)head.size() + std::string(3, 0) + head + "PK";
    Crx r; CHECK(readCrx(crx, r) && r.publicKey == key && r.id.size() == 32 && crx.substr(r.zipAt) == "PK");
    for (size_t n = 0; n < crx.size() - 2; n++) readCrx(crx.substr(0, n), r);   // must not crash
    crx[20] ^= 1; CHECK(!readCrx(crx, r)); CHECK(base64("ab") == "YWI="); CHECK(base64("abc") == "YWJj");
    CHECK(withKey("{\"name\":\"x\"}", "abc") == "{\"key\":\"YWJj\",\"name\":\"x\"}"); CHECK(withKey("{\"key\":\"k\"}", "abc") == "{\"key\":\"k\"}");
    // profiles: what is read, where a launch goes, and names that become folders
    { auto p = readProfiles(""); CHECK(p.all.size() == 1 && p.all[0].id == L"main" && p.all[0].name == L"Personal"); CHECK(whereTo(p, false, L"", [](auto&) { return false; }) == L"main"); CHECK(whereTo(p, true, L"gone", [](auto&) { return true; }) == L"main");
      p.all.push_back({ newProfileId(p), L"School", L"E7BE", 1, true, true }); auto id = p.all[1].id; CHECK(goodProfileId(id)); p.links = id; p.straight = true; auto q = readProfiles(writeProfiles(p)); CHECK(q.all.size() == 2 && q.all[1].name == L"School" && q.all[1].pic == L"E7BE" && q.all[1].lock && q.all[1].line && q.links == id && q.straight);
      auto none = [](const std::wstring&) { return false; }; auto only = [&](const std::wstring& k) { return k == id; }; p.links.clear(); p.straight = false;
      CHECK(whereTo(p, false, id, only) == L""); CHECK(whereTo(p, true, L"main", none) == L""); CHECK(whereTo(p, true, L"main", only) == id); CHECK(whereTo(p, true, id, [](auto&) { return true; }) == id);
      p.straight = true; CHECK(whereTo(p, false, id, none) == id); CHECK(whereTo(p, false, L"deleted", none) == L"main"); p.links = L"main"; CHECK(whereTo(p, true, id, only) == L"main");
      for (auto bad : { L"", L"..", L"p1234567", L"p123456789", L"P12345678", L"p1234567/", L"p..\\..\\x", L"pABCDEF12" }) CHECK(!goodProfileId(bad)); CHECK(profileFolder(L"R", L"..\\x") == L"R" && profileFolder(L"R", L"guest") == L"R\\Guest" && profileFolder(L"R", id) == L"R\\Profiles\\" + id);
      auto strange = readProfiles("{\"profiles\":[{\"id\":\"../x\",\"name\":\"a\"},{\"id\":\"guest\",\"name\":\"b\"},{\"id\":\"p00000001\",\"name\":\"\",\"pic\":\"@../../x.png\",\"color\":99},{\"id\":\"p00000001\",\"name\":\"twice\"},{\"id\":\"main\",\"name\":\"Me\"}],\"links\":\"p0000dead\"}"); CHECK(strange.all.size() == 2 && strange.all[0].name == L"Me" && strange.all[1].name == L"Unnamed" && strange.all[1].pic.empty() && strange.all[1].color == 7 && strange.links.empty());
      CHECK(cleanName(L"  a\tb  ") == L"a b" && cleanName(std::wstring(80, L'x')).size() == 24 && firstLetter(L"school") == L"S" && firstLetter(L"") == L"?"); CHECK(hubClass(L"C:\\A") == hubClass(L"c:\\a") && hubClass(L"a") != hubClass(L"b"));
      auto line = parseCommandLine({ L"--profile", id, L"--", L"https://a.b/" }, L"C:\\"); CHECK(line.profile == id && line.open.size() == 1); CHECK(parseCommandLine({ L"--guest" }, L"").profile == L"guest"); }
    // which window it is, and whose: the two buttons never cost the bar its other pieces
    for (float w = 574; w < 1700; w += 31) for (int n : { 1, 4, 12, 25 }) for (int e : { 0, 2, 5 }) { bar::Shape s; s.lead = s.face = true; auto q = bar::arrange(w, n, n / 2, e, -1, {}, 0, s); bool ok = q.lead.w == bar::kButton && q.lead.x < q.back.x && q.face.w == bar::kButton && q.face.x + q.face.w <= q.more.x + .5f && q.face.x >= q.drag.x && q.close.x + q.close.w <= w + .5f && q.strip.x + q.strip.w <= q.add.x + .5f && q.fits(n / 2); if (!ok) { CHECK(!"the window and profile buttons overlap"); w = 9999; break; } s.edit = true; q = bar::arrange(w, n, n / 2, e, -1, {}, 0, s); if (q.tabs[n / 2].x + q.tabs[n / 2].w > q.face.x + .5f) { CHECK(!"typing covers the face"); w = 9999; break; } }
    CHECK(bar::arrange(1120, 3, 0, 0, -1).lead.w == 0 && bar::arrange(1120, 3, 0, 0, -1).face.w == 0);
    // the main window is remembered, and side windows that were closed
    { Store s; wchar_t d[MAX_PATH]; GetTempPathW(MAX_PATH, d); s.folder = std::wstring(d) + L"peek-tests-windows"; CreateDirectoryW(s.folder.c_str(), nullptr); SavedWindow a, b; a.tabs = { { L"https://a.b/", L"A" } }; b.tabs = { { L"https://c.d/", L"C", false, 3 }, { L"https://e.f/", L"E", true } }; b.main = true; b.w = 900; s.saveSession({ a, b });
      std::vector<Closed> gone(7); for (auto& g : gone) g.window = std::make_shared<SavedWindow>(b); gone.push_back({ { L"https://x.y/", L"one tab" } }); s.saveClosed(gone); Store back; back.load(s.folder); CHECK(back.session.size() == 2 && !back.session[0].main && back.session[1].main && back.session[1].w == 900 && back.session[1].tabs[0].group == 3 && back.session[1].tabs[1].pinned); CHECK(back.closedWindows().size() == 5 && back.closedWindows()[0].tabs.size() == 2);
      for (auto f : { L"\\session.txt", L"\\closed.txt" }) DeleteFileW((s.folder + f).c_str()); RemoveDirectoryW(s.folder.c_str()); }
    agentTests(); placeTests(); hostTests(); startedTests(); accessTests(); pairTests(); readingTests();
    // pinned tabs stay at the left while the window is squeezed and widened again
    { int bad = 0; for (int pinned : { 1, 3, 5 }) for (int on : { 0, pinned, 9, 15 }) for (int grouped = 0; grouped < 2; grouped++) { bar::Shape s; s.active = 170; s.face = true; if (grouped) s.chips = { { pinned + 1, 3, 60, false } }; auto wide = bar::arrange(1300, 16, on, 3, -1, {}, pinned, s); s.start = wide.first; s.shown = wide.last - wide.first + wide.pins;
        for (int step = 0; step < 300; step++) { float w = step < 150 ? 1300 - step * 5.4f : 495 + (step - 150) * 5.4f; auto q = bar::arrange(w, 16, on, 3, -1, {}, pinned, s); s.start = q.first; s.shown = q.last - q.first + q.pins; bool ok = q.fits(on); float x = q.strip.x - .6f; for (int i = 0; i < 16; i++) if (q.fits(i)) { ok = ok && q.tabs[i].x >= x && q.tabs[i].w > 20; x = q.tabs[i].x + q.tabs[i].w; } ok = ok && x <= q.strip.x + q.strip.w + .6f; if (w > (pinned == 5 ? 900 : 800)) for (int i = 0; i < pinned; i++) ok = ok && q.fits(i);
            if (!ok && bad++ < 4) printf("pinned %d, open %d, width %g, step %d, pins %d, shows %d to %d, tab %g+%g, strip %g+%g, group %g\n", pinned, on, w, step, q.pins, q.first, q.last, q.tabs[on].x, q.tabs[on].w, q.strip.x, q.strip.w, q.chips.empty() ? 0.f : q.chips[0].w); } } CHECK(!bad); }
    // an agent's name in the bar covers nothing, at every width
    for (float w = 400; w < 2000; w += 7) for (int n : { 1, 4, 30 }) { bar::Shape s; s.face = true; s.agent = w < 820 ? 24.f : 180; s.stop = 44; auto q = bar::arrange(w, n, n / 2, 3, -1, {}, 0, s); bool ok = q.agent.w > 0 && q.agent.x >= q.add.x + q.add.w - .5f && q.stop.x + q.stop.w <= (q.extensions.empty() ? q.face.x : q.extensions[0].x) + .5f && q.close.x + q.close.w <= w + .5f && q.fits(n / 2); if (!ok) { printf("width %g, %d tabs\n", w, n); CHECK(!"the agent's name overlaps"); w = 9999; break; } }
    printf("%d checks, %d failed\n", ran, failed); return failed ? 1 : 0;
}
