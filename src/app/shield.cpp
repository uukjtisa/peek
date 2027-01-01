#include "app/shield.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "net/http.h"
#include "ui/shield_panel.h"
#include "ui/theme.h"
#include "vault/accounts.h"
#include "vault/crypto.h"
#include <algorithm>
#include <ctime>
#include <thread>

static std::wstring file(const Shared& s, const wchar_t* n) { return s.data + L"\\" + n; }
void Shield::begin() { std::string t; readFile(file(s_, L"shield.json"), t); st_ = readShield(t); 
    loading_ = std::async(std::launch::async, [f = file(s_, L"tracker-radar.json")] { Radar r; std::string t; if (readFile(f, t)) readRadar(t, r); return r; }); }   // 1.5 MB, so beside the start and not in its way
void Shield::readHosts() {
    int i = s_.ext.find(kBlocker); if (hosts_.size() || hostsLoading_.valid() || i < 0) return;
    hostsLoading_ = std::async(std::launch::async, [dir = s_.ext.all()[i].folder + L"\\rulesets\\main\\"] { HostList h; std::string t; for (auto n : { L"ublock-filters", L"easylist", L"easyprivacy", L"pgl" }) if (readFile(dir + n + L".json", t)) h.add(t); h.done(); return h; });
}
bool Shield::blocks(const TabRef& t, const std::wstring& url, int context) {
    if (url == t->url || !s_.ext.blocking() || off(t->url)) return false;
    static const std::map<int, const wchar_t*> kind = { { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_DOCUMENT, L"sub_frame" }, { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_STYLESHEET, L"stylesheet" }, { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_IMAGE, L"image" }, { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_MEDIA, L"media" }, { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_FONT, L"font" }, { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_SCRIPT, L"script" }, { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_XML_HTTP_REQUEST, L"xmlhttprequest" }, { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_FETCH, L"xmlhttprequest" }, { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_WEBSOCKET, L"websocket" }, { COREWEBVIEW2_WEB_RESOURCE_CONTEXT_PING, L"ping" } };
    auto k = kind.find(context); int said = 0; for (auto& f : st_.fixes) if ((f.kind == L"block" || f.kind == L"let") && (!f.tab || f.tab == t->id || (f.tab < 0 && t->secret))) { int v = fixSays(f, url, k == kind.end() ? L"other" : k->second, t->url); if (v < 0) return false; said |= v; }
    if (said) return true; if (sameOwner(url, t->url)) return false; if (hostsLoading_.valid()) { hosts_ = hostsLoading_.get(); note("shield", L"private tabs know " + std::to_wstring(hosts_.size()) + L" ad and tracker servers"); } return hosts_.has(lower(hostOf(url)));
}
const Radar& Shield::radar() const { if (loading_.valid()) radar_ = loading_.get(); return radar_; }
void Shield::restore(const std::string& t) { st_ = readShield(t); st_.moved = true; change({}); }
void Shield::save() { saveLater(file(s_, L"shield.json"), writeShield(st_)); }
void Shield::tick() {   // DuckDuckGo's list, once a week and only while it is on
    if (!st_.radar || fetching_ || !s_.ext.blocking()) return; WIN32_FILE_ATTRIBUTE_DATA d; if (GetFileAttributesExW(file(s_, L"tracker-radar.json").c_str(), GetFileExInfoStandard, &d)) { FILETIME n; GetSystemTimeAsFileTime(&n); ULONGLONG a = (ULONGLONG)n.dwHighDateTime << 32 | n.dwLowDateTime, b = (ULONGLONG)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime; if (a - b < 7ull * 864000000000ull) return; }
    fetching_ = true; std::thread([hub = s_.hub, this] { auto a = webCall("GET", L"https://staticcdn.duckduckgo.com/trackerblocking/v6/current/extension-tds.json", {}, "", 16 << 20); auto* go = new std::function<void()>([this, body = a.status == 200 ? std::move(a.body) : std::string()]() mutable { radarDone(std::move(body)); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach();
}
void Shield::radarDone(std::string body) { fetching_ = false; Radar r; if (!readRadar(body, r)) { logLine(Level::Warn, "shield", L"the tracker list couldn't be read"); return; } writeFile(file(s_, L"tracker-radar.json"), body); radar(); radar_ = std::move(r); note("shield", L"tracker list updated"); push({}); }

// ---- the engine ----
void Shield::engineReady(bool first) {
    if (first) { s_.store.number[L"blocker"] = 1; s_.store.saveNumbers(); }
    if (!st_.moved) {   // an older Peek kept the sites where ads are allowed inside the blocker
        s_.ext.message(kBlocker, L"(async()=>{for(let i=0;i<60;i++){const r=await chrome.runtime.sendMessage({what:'getFilteringModeDetails'}).catch(()=>0);if(r&&r.none)return r;await new Promise(r=>setTimeout(r,250))}})()", [this, first](const Json& r) { if (r.kind != Json::Object) { logLine(Level::Warn, "shield", L"the engine didn't answer; asking again next time"); return; } for (auto& h : r[L"none"].items) if (h.text != L"all-urls" && !st_.sites.count(h.text)) setLevel(st_, h.text, Guard::Off); st_.moved = true; save(); push([this, first] { if (first && s_.last) s_.last->blockerReady(); }); tick(); }); return; }
    push([this, first] { if (first && s_.last) s_.last->blockerReady(); }); tick();
}
// Peek's own rules are for this session only there: nothing on the disk, and writing them into a brand-new engine folder stopped its extension process (2026-12-25, half of all starts).
// The rules for one of the two engines. What was taught in private tabs never reaches the other one, and what is only being tried holds in its own tab: the engine knows tabs by numbers of its own, so the script looks them up by address.
TabRef Shield::tabOf(int id) const { for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (w->tab(i)->id == id) return w->tab(i); return nullptr; }
std::wstring Shield::rulesFor(bool priv) const {
    auto s = st_; std::wstring at = L"{"; std::erase_if(s.fixes, [&](auto& f) { if (f.tab < 0) return !priv; if (!f.tab) return false; auto t = tabOf(f.tab); if (!t || t->secret != priv) return true; at += (at.size() > 1 ? L"," : L"") + std::wstring(L"\"") + std::to_wstring(f.tab) + L"\":" + jsonQuote(t->url); return false; });
    auto rules = engineRules(s, radar()); if (at.size() < 2) return rules; return L"await(async()=>{const A=" + at + L"},T=await chrome.tabs.query({});return " + rules + L".filter(r=>{if(r.peekTab===undefined)return true;const ids=T.filter(t=>t.url===A[r.peekTab]||t.pendingUrl===A[r.peekTab]).map(t=>t.id);delete r.peekTab;r.condition.tabIds=ids;return ids.length>0})})()";
}
std::wstring Shield::orders(int part) const {   // everything the blocking engine has to know, as one script that runs inside it. part 1: only what takes no time, the user's sites and Peek's own rules. 2: the lists, which it has to work through
    auto modes = engineModes(st_), sets = engineRulesets(st_), rules = rulesFor(part != 0), lists = std::wstring(L"["); for (auto& l : st_.lists) lists += (lists.size() > 1 ? L"," : L"") + jsonQuote(l);
    std::wstring wait = L"const s=m=>chrome.runtime.sendMessage(m),N=chrome.declarativeNetRequest;for(let i=0;i<60;i++){if(await Promise.race([s({what:'getDefaultFilteringMode'}).catch(()=>undefined),new Promise(r=>setTimeout(r,1500))])!==undefined)break;await new Promise(r=>setTimeout(r,100))}";
    std::wstring big = L"const have=(await s({what:'getImportedLists'}).catch(()=>[])||[]).map(l=>l.id||l.url||l),want=" + lists + L"];for(const u of want)if(!have.includes(u))await s({what:'importFilterList',url:u}).catch(()=>0);"
        L"await s({what:'applyRulesets',enabledRulesets:" + sets + L",toRemove:have.filter(u=>typeof u=='string'&&!want.includes(u))});await s({what:'setStrictBlockMode',state:" + (st_.scam ? L"true" : L"false") + L"});await s({what:'setPopupBlockMode',state:true});";
    std::wstring quick = L"await s({what:'setFilteringModeDetails',modes:" + modes + L"});const old=(await N.getSessionRules()).map(r=>r.id).filter(i=>i>=" + std::to_wstring(kFirstRule) + L"&&i<=" + std::to_wstring(kLastRule) + L");await N.updateSessionRules({removeRuleIds:old,addRules:" + rules + L"});";
    return L"(async()=>{" + wait + (part == 1 ? L"" : big) + (part == 2 ? L"" : quick) + L"return (await N.getEnabledRulesets()).length})()";
}
// The engine of private tabs: always the full orders, since it starts from nothing. What the user hid on pages themselves comes along afterwards.
std::vector<std::wstring> Shield::listsOn() const { Json j; std::vector<std::wstring> o; if (Json::parse(toUtf8(engineRulesets(st_)), j)) for (auto& x : j.items) o.push_back(x.text); return o; }
void Shield::arm(Extensions& x, std::function<void()> then, int tries) {   // right after it was loaded the engine may not answer yet. Pages may load after the quick part: its usual lists block from the first moment
    x.message(kBlocker, orders(1), [this, &x, then, tries](const Json& r) {
        if (r.kind != Json::Number && tries > 0 && s_.last && s_.room.on()) { s_.last->after(150, [this, then, tries] { if (s_.room.on()) arm(s_.room.ext, then, tries - 1); }); return; }
        if (r.kind != Json::Number) logLine(Level::Warn, "shield", L"the engine of private tabs didn't take its orders"); if (then) then(); if (r.kind != Json::Number) return;
        x.message(kBlocker, orders(2), [this](const Json& k) { if (k.kind == Json::Number) note("shield", L"private tabs have their orders, " + std::to_wstring((int)k.number) + L" lists on"); else logLine(Level::Warn, "shield", L"private tabs go without some lists"); });
        s_.ext.message(kBlocker, L"chrome.runtime.sendMessage({what:'getAllCustomFilters'}).then(r=>JSON.stringify(r||[]))", [this](const Json& h) { if (h.text.size() < 5 || !s_.room.on()) return; s_.room.ext.message(kBlocker, L"(async()=>{for(const [h,s] of " + h.text + L")await chrome.runtime.sendMessage({what:'addCustomFilters',hostname:h,selectors:s});return 1})()", {}); }); });
}
void Shield::push(std::function<void()> then) {
    if (!s_.ext.blocking()) { if (then) then(); return; } auto modes = engineModes(st_), sets = engineRulesets(st_), rules = rulesFor(false), lists = std::wstring(L"["); for (auto& l : st_.lists) lists += (lists.size() > 1 ? L"," : L"") + jsonQuote(l);
    bool room = false; if (s_.room.on()) if (auto now = orders(1) + sets + lists; now != roomSent_) { roomSent_ = now; room = true; }   // the engine of private tabs has orders of its own
    int i = s_.ext.find(kBlocker); auto all = toUtf8(s_.ext.all()[i].version + modes + sets + rules + lists + (st_.scam ? L"1" : L"0")); auto print = hex(sha256(all)); std::string was; if (readFile(file(s_, L"shield-sent.txt"), was) && was == print) { if (room) arm(s_.room.ext, then); else if (then) then(); return; } int run = ++run_;
    if (room) arm(s_.room.ext, {}); auto js = orders();
    s_.ext.message(kBlocker, js, [this, then, print, run](const Json& r) { bool ok = r.kind == Json::Number; if (ok && run == run_) saveLater(file(s_, L"shield-sent.txt"), print); if (ok) note("shield", L"the engine has its orders, " + std::to_wstring((int)r.number) + L" lists on"); else logLine(Level::Warn, "shield", L"the engine didn't take its orders"); tell(); if (then) then(); });
}
void Shield::change(const TabRef& reload) { save(); dressAll(); s_.refreshAll(); tell(); std::weak_ptr<Tab> w = reload; push([w] { if (auto t = w.lock(); t && t->view && t->win) t->view->Reload(); }); }
void Shield::setStart(Guard l) { auto was = st_.start; st_.start = l; for (auto i = st_.sites.begin(); i != st_.sites.end();) if (i->second == l && was != l) i = st_.sites.erase(i); else ++i; change({}); }

// ---- the panel and the page ----
void Shield::panel(Window* w) {
    if (shieldPanelClosedJustNow()) return; auto t = w->current(); auto host = shieldHost(t->url); std::weak_ptr<Tab> weak = t; ShieldView v; v.host = host; v.level = level(t->url); v.start = st_.start; int trap = 0; for (auto& l : st_.learned) if (l.site == host) trap += l.stopped; v.traps = t->stopped;
    v.set = [this, weak](Guard l) { auto t = weak.lock(); if (!t) return; std::wstring by; levelFor(st_, t->url, &by); setLevel(st_, by.empty() ? shieldHost(t->url) : by, l); change(t); };
    v.act = [this, weak](ShieldAct a) { auto t = weak.lock(); if (!t || !t->win) return;
        if (a == ShieldAct::Hide) pick(t, false); else if (a == ShieldAct::Catch) pick(t, true); else if (a == ShieldAct::Teach) s_.teach.open(t->win); else if (a == ShieldAct::Home) s_.openUrl(L"peek://shield/", false);
        else { std::wstring by; auto now = levelFor(st_, t->url, &by); if (now == Guard::Off) return; auto to = (Guard)((int)now - 1); setLevel(st_, by.empty() ? shieldHost(t->url) : by, to); t->win->say(L"This site is on " + std::wstring(levelName(to)) + L" now. Reloading."); change(t); } };
    showShieldPanel(w->hwnd(), w->shieldCorner(), v); if (!host.empty()) tally(t);
}
void Shield::blockedBy(const TabRef& t, std::function<void(std::map<std::wstring, int>)> done) {
    s_.extFor(*t).message(kBlocker, L"(async()=>{const u=" + jsonQuote(t->url) + L",d=await chrome.storage.session.get('peekTabs'),T=d.peekTabs||{};for(const k in T)if(T[k].u===u)return T[k];const h=new URL(u);for(const t of await chrome.tabs.query({}))if(t.url===u&&T[t.id])return T[t.id];return {n:0,by:{}}})()", [done](const Json& r) { std::map<std::wstring, int> by; int more = (int)r[L"n"].number; for (auto& [h, n] : r[L"by"].fields) { by[h] = (int)n.number; more -= by[h]; } if (more > 0) by[L""] = more; done(by); });
}
void Shield::tally(const TabRef& t) {
    blockedBy(t, [this](std::map<std::wstring, int> all) { std::map<std::wstring, int> by; int n = 0; for (auto& [h, k] : all) { if (!h.empty()) by[companyOf(radar(), h)] += k; n += k; } std::vector<std::pair<std::wstring, int>> top(by.begin(), by.end()); std::sort(top.begin(), top.end(), [](auto& a, auto& b) { return a.second > b.second; }); updateShieldPanel(n, top); });
}
std::wstring Shield::json() const {
    auto yes = [](bool b) { return b ? L"true" : L"false"; }; std::wstring o = toWide(writeShield(st_)); o.pop_back(); int all = 0; for (auto& l : st_.learned) all += l.stopped;
    return L"{\"shield\":" + o + L",\"on\":" + yes(s_.ext.blocking()) + L",\"stopped\":" + std::to_wstring(s_.store.number[L"traps"]) + L",\"haveRadar\":" + yes(!radar().owner.empty()) + L",\"taught\":" + [&] { std::wstring q = L"["; for (size_t i = 0; i < st_.fixes.size(); i++) if (auto& f = st_.fixes[i]; !f.tab) q += (q.size() > 1 ? L",[" : L"[") + std::to_wstring(i) + L"," + jsonQuote(sayFix(f)) + L"," + jsonQuote(f.site) + L"," + jsonQuote(f.by) + L"," + jsonQuote(f.kind == L"free" || f.kind == L"skip" || f.kind == L"scroll" || f.kind == L"time" ? L"" : f.what) + L"]"; return q + L"]"; }() + L",\"engine\":" + jsonQuote(s_.ext.find(kBlocker) < 0 ? L"" : s_.ext.all()[s_.ext.find(kBlocker)].version) + L"}}";
}
void Shield::tell() { s_.teach.tell(); auto j = json(); for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && (startsWith(t->url, L"peek://shield") || startsWith(t->url, L"peek://settings"))) t->view->PostWebMessageAsJson(j.c_str()); }
void Shield::asked(Tab* page, const std::wstring& what, const std::wstring& id) {
    if (what == L"hello") {
        page->view->PostWebMessageAsJson(json().c_str()); std::weak_ptr<Tab> me; for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (w->tab(i).get() == page) me = w->tab(i);
        s_.ext.message(kBlocker, L"(async()=>{const d=(await chrome.storage.local.get('peekDays')).peekDays||{},R=await chrome.runtime.sendMessage({what:'getRulesetDetails'}),f=await chrome.runtime.sendMessage({what:'getAllCustomFilters'});return {days:d,regions:R.filter(r=>r.group==='regions').map(r=>[r.id,r.name]),hidden:f||[]}})()", [me](const Json& r) { if (auto t = me.lock(); t && t->view && r.kind == Json::Object) t->view->PostWebMessageAsJson((L"{\"more\":" + jsonText(r) + L"}").c_str()); }); return; }
    static const std::map<std::wstring, bool ShieldState::*> on = { { L"links", &ShieldState::links }, { L"scam", &ShieldState::scam }, { L"cookies", &ShieldState::cookies }, { L"social", &ShieldState::social }, { L"traps", &ShieldState::traps }, { L"stay", &ShieldState::stay }, { L"nag", &ShieldState::nag }, { L"ads", &ShieldState::ads }, { L"trackers", &ShieldState::trackers }, { L"radar", &ShieldState::radar }, { L"malware", &ShieldState::malware }, { L"notice", &ShieldState::notice }, { L"intro", &ShieldState::intro }, { L"strict", &ShieldState::strict }, { L"gpc", &ShieldState::gpc }, { L"hide", &ShieldState::hide } };
    Json j; auto two = [&](std::wstring& a, std::wstring& b) { if (!Json::parse(toUtf8(id), j) || j.items.size() != 2) return false; a = j.items[0].text; b = j.items[1].text; return true; }; std::wstring a, b;
    if (what == L"toggle") { auto k = on.find(id); if (k == on.end()) return; st_.*(k->second) = !(st_.*(k->second)); change({}); tick(); }
    else if (what == L"twin") { st_.twin = _wtoi(id.c_str()) == 2 ? 2 : 1; change({}); }
    else if (what == L"start") setStart(levelOf(id, st_.start));
    else if (what == L"site") { if (two(a, b)) { auto h = shieldHost(a.find(L"://") == std::wstring::npos ? L"https://" + a : a); if (h.empty()) { if (s_.last) s_.last->say(L"That isn't a site address."); return; } st_.sites[h] = levelOf(b, Guard::Strong); change({}); } }
    else if (what == L"forget-site") { st_.sites.erase(id); change({}); }
    else if (what == L"region") { auto& r = st_.regions; if (auto k = std::find(r.begin(), r.end(), id); k != r.end()) r.erase(k); else if (id.size() < 12) r.push_back(id); change({}); }
    else if (what == L"list") { if (!startsWith(id, L"https://") || id.size() > 500) { if (s_.last) s_.last->say(L"A list needs an address that starts with https://"); return; } if (std::find(st_.lists.begin(), st_.lists.end(), id) == st_.lists.end()) st_.lists.push_back(id); change({}); }
    else if (what == L"forget-list") { auto& l = st_.lists; l.erase(std::remove(l.begin(), l.end(), id), l.end()); change({}); }
    else if (what == L"forget-lesson") { size_t i = (size_t)_wtoi(id.c_str()); if (i < st_.learned.size()) { st_.learned.erase(st_.learned.begin() + i); change({}); } }
    else if (what == L"unteach") unteach((size_t)_wtoi(id.c_str()));
    else if (what == L"unhide") { if (two(a, b)) { std::weak_ptr<Tab> me; for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (w->tab(i).get() == page) me = w->tab(i); s_.ext.message(kBlocker, L"chrome.runtime.sendMessage({what:'removeCustomFilters',hostname:" + jsonQuote(a) + L",selectors:[" + jsonQuote(b) + L"]}).then(()=>1)", [this, me](const Json&) { if (auto t = me.lock(); t && t->view) asked(t.get(), L"hello", L""); }); } }
}

// ---- tricks on a click ----
bool Shield::isAd(const std::wstring& url, std::wstring* host) const { auto h = shieldHost(url); if (h.empty()) return false; for (auto& l : st_.learned) if (blocksAd(l) && (h == l.ad || (h.size() > l.ad.size() && h.compare(h.size() - l.ad.size() - 1, std::wstring::npos, L"." + l.ad) == 0))) { if (host) *host = l.ad; return true; } return false; }
void Shield::count(const std::wstring& kind, const std::wstring& site) { s_.store.number[L"traps"]++; s_.store.saveNumbers(); Lesson* best = nullptr; for (auto& l : st_.learned) if (l.kind == kind && (l.site == site || (!best && l.everywhere))) best = &l; if (best) { best->stopped++; save(); } tell(); }
bool Shield::opens(const TabRef& t, const std::wstring& url, bool user, const std::wstring& from) {
    if (t->caught && (t->caught->clicked || user)) { if (t->caught->opened.empty() || (sameOwner(t->caught->opened, t->url) && !sameOwner(url, t->url))) t->caught->opened = url; caughtOne(t); return true; }
    auto l = level(t->url); if (l <= Guard::Light || !s_.ext.blocking()) return false; auto site = shieldHost(t->url);
    if (isAd(url)) { t->stopped++; count(L"popup", site); return true; }
    if (!user || (GetAsyncKeyState(VK_CONTROL) < 0) || (GetAsyncKeyState(VK_MBUTTON) & 1) || sameOwner(url, t->url) || trustedWindow(url) || !startsWith(url, L"http")) return false;
    if (GetTickCount64() - t->clickedAt < 2500 && !t->clicked.empty() && (samePage(t->clicked, url) || sameOwner(t->clicked, url))) return false;   // it was a link to there
    if (knows(t, L"fine", site, shieldHost(url))) return false;
    if (!learned(st_, L"popup", site) && !knows(t, L"popup", site) && holds(t, url, user, true, false)) return true;
    if (l != Guard::Aggressive && !learned(st_, L"popup", site) && !knows(t, L"popup", site)) { offerStop(t, url, from); return false; }
    t->stopped++; count(L"popup", site); if (t->win) t->win->say(L"Peek stopped a pop-up to " + shieldHost(url) + L". Hold Ctrl and click to allow it."); return true;
}
// A click that wasn't on a link to there wants to leave the site. It is held, and the reader is asked.
bool Shield::holds(const TabRef& t, const std::wstring& url, bool user, bool window, bool redirected) {
    auto site = shieldHost(t->url), goal = shieldHost(url); if (!st_.stay || site.empty() || goal.empty() || !t->win || t->win->floating()) return false; if (t->goOk.count(site + L" " + goal)) return false; if (knows(t, L"fine", site, goal)) return false;
    if (!strays((ClickOn)t->clickKind, t->clicked, t->url, url, user, GetTickCount64() - t->clickedAt, t->trickSite == site)) return false; t->stopped++; count(window ? L"popup" : L"redirect", site); note("shield", window ? L"held a new tab that no link asked for" : L"held a jump that no link asked for");
    if (redirected) t->win->after(0, [t] { if (!t->win || !t->view) return; CoText s; t->view->get_Source(&s); t->url = s.str(); t->loading = false; t->win->uncover(t); t->win->refresh(); });   // the page is still there
    if (t->staySite == site) { t->win->say(L"Stopped another jump to " + goal + L"."); return true; } t->trickSite = site; std::weak_ptr<Tab> w = t; auto from = t->url;
    t->win->after(0, [this, w, url, site, goal, window, from] { auto t = w.lock(); if (!t || !t->win) return; card(t->win->hwnd(), L"Peek kept you on this page", L"Your click wasn\u2019t on a link, but it wanted to open " + goal + L".", { L"Stay here", L"Go there" }, [this, w, url, site, goal, window](int i) {
        closeCard(); auto t = w.lock(); if (!t || !t->win) return; if (i == 0) { t->staySite = site; return; } t->goOk.insert(site + L" " + goal); remember(t, { L"fine", site, goal, 0, false }); if (!window) { t->win->navigate(t, url); return; } int at = t->win->indexOf(t.get()) + 1; if (t->secret) t->win->addSecret(url, at); else t->win->addTab(url, L"", true, at); }, true); });
    return true;
}
bool Shield::moves(const TabRef& t, const std::wstring& url, bool redirected, bool user) {
    if (!startsWith(t->url, L"http") || !startsWith(url, L"http")) return false; bool away = !sameOwner(url, t->url);
    if (t->caught && (t->caught->clicked || away)) { if (away && t->caught->moved.empty()) t->caught->moved = url; if (away) caughtOne(t); return true; }
    auto l = level(t->url); if (l <= Guard::Light || !s_.ext.blocking() || !away) return false; auto site = shieldHost(t->url);
    if (st_.traps && t->twinAt && GetTickCount64() - t->twinAt < 3000) {   // it opened itself in a new tab, and now sends this one away. The address changes daily, so no list has it
        t->twinAt = GetTickCount64(); t->stopped++; count(L"trap", site); note("shield", L"stopped a click trap on " + Window::logged(*t, t->url)); auto n = t->twin.lock(); if (n && n->win && n->win == t->win) t->win->after(0, [this, a = std::weak_ptr<Tab>(t), w = t->twin] { auto o = a.lock(), n = w.lock(); if (o && n && o->win && n->win == o->win) twins(o, n); }); else if (t->win) t->win->say(L"Peek stopped an ad from taking over this tab."); t->twin.reset();   // only once
        return true; }
    if (isAd(url)) { t->stopped++; count(L"redirect", site); if (t->win) t->win->say(L"Peek stopped an ad from taking over this tab."); return true; }
    if (holds(t, url, user, false, redirected)) return true;
    if (redirected || !(learned(st_, L"redirect", site) || knows(t, L"redirect", site)) || GetTickCount64() - t->clickedAt > 1200 || trustedWindow(url) || (!t->clicked.empty() && sameOwner(t->clicked, url))) return false;
    t->stopped++; count(L"redirect", site); if (t->win) t->win->say(L"Peek stopped this page from going to " + shieldHost(url) + L"."); return true;
}
void Shield::loaded(const TabRef& t) {
    if (auto h = shieldHost(t->url); std::any_of(st_.fixes.begin(), st_.fixes.end(), [&](auto& f) { return f.tab == t->id && !f.site.empty() && !fixFor(f, h); })) dropTried(t, false);   // it went on to another site: what was only being tried ends
    s_.teach.loaded(t);
    if (shieldPanelOpen() && t->win && t == t->win->current()) t->win->after(900, [this, w = std::weak_ptr<Tab>(t)] { if (auto k = w.lock(); k && shieldPanelOpen()) tally(k); });
    auto site = shieldHost(t->url); auto l = level(t->url); if (!t->view || site.empty() || l <= Guard::Light || !s_.ext.blocking()) return;
    t->view->ExecuteScript(watcher(t).c_str(), nullptr);
}
// Points at something on the page. `click`: the click goes through, and what it tries is written down instead of done.
void Shield::pick(const TabRef& t, bool click) {
    if (!t->view || !startsWith(t->url, L"http")) return; stopPicking(t); t->picking = L"p" + toWide(hex(randomBytes(12))); t->caught = click ? std::make_shared<Caught>() : nullptr; if (click) { t->caught->since = GetTickCount64(); std::weak_ptr<Tab> w = t; auto mine = t->caught; t->win->after(45000, [this, w, mine] { if (auto k = w.lock(); k && k->win && k->caught && k->caught->since == mine->since) judge(k); }); }
    std::wstring js = LR"JS(((token,trap,dark,pane)=>{const w=chrome.webview,post=w.postMessage.bind(w),say=(d,o)=>post({do:d,id:o?JSON.stringify(o):''}),E=(t,c)=>{const e=document.createElement(t);e.style.cssText=c;return e};
const H=E('div','all:initial;position:fixed;inset:0;z-index:2147483647;pointer-events:'+(trap?'none':'auto')+';cursor:crosshair');H.id=token;const R=H.attachShadow({mode:'open'}),box=E('div','position:fixed;border:3px solid #ff6b5e;border-radius:4px;box-shadow:0 0 0 1px #0008;pointer-events:none;display:none;box-sizing:border-box'),tip=E('div','position:fixed;left:50%;top:16px;transform:translateX(-50%);max-width:min(560px,92vw);box-sizing:border-box;padding:12px 16px;border-radius:10px;pointer-events:none;font:14px/1.4 "Segoe UI",sans-serif;box-shadow:0 12px 40px #0006;border:1px solid '+(dark?'#454545;background:#2b2b2b;color:#f5f5f5':'#d0d0d0;background:#fff;color:#1b1b1b')),b=E('b','display:block;font-weight:600');b.textContent=trap?'Click what annoys you, more than once if you need to':'Point at what should go';
tip.append(b,trap?'Every jump and pop-up is held while this is on, also ones a script makes later. Esc ends this.':'The red outline is what will be hidden. Esc ends this.');R.append(box,tip);document.documentElement.append(H);
const at=(x,y)=>document.elementsFromPoint(x,y).find(e=>e!==H&&e!==document.documentElement&&e!==document.body),show=e=>{if(!e){box.style.display='none';return}const r=e.getBoundingClientRect();Object.assign(box.style,{display:'block',left:r.left+'px',top:r.top+'px',width:r.width+'px',height:r.height+'px'})};
const n=s=>{try{return document.querySelectorAll(s).length}catch{return 0}},one=e=>{const t=e.tagName.toLowerCase();if(e.id&&e.id.length<50&&!/\d{3,}|^\d/.test(e.id))return'#'+CSS.escape(e.id);const c=[...e.classList].filter(c=>c.length<40&&!/\d{3,}/.test(c)).slice(0,3).map(c=>'.'+CSS.escape(c)).join('');return t+c};
const path=e=>{let s='',p=e;while(p&&p!==document.documentElement){let k=one(p);const up=p.parentElement;if(k[0]!='#'&&up){const same=[...up.children].filter(c=>c.tagName===p.tagName);if(same.length>1&&[...up.children].filter(c=>c.matches(k)).length>1)k+=':nth-of-type('+(same.indexOf(p)+1)+')'}s=s?k+' > '+s:k;if(n(s)===1||s.length>500)break;p=up}return s};
const name=e=>{const t=(e.getAttribute('aria-label')||e.innerText||e.alt||e.title||'').trim().replace(/\s+/g,' ').slice(0,40);return t||({IMG:'Picture',IFRAME:'Embedded box',VIDEO:'Video',CANVAS:'Picture'})[e.tagName]||'This box'};
const about=e=>{const r=e.getBoundingClientRect(),c=getComputedStyle(e),a=e.closest('a[href]');return{sel:path(e),name:name(e),link:a?a.href.slice(0,3000):'',cover:r.width>innerWidth*.7&&r.height>innerHeight*.7&&/fixed|absolute/.test(c.position)&&!(e.innerText||'').trim()&&!e.querySelector('img,video,canvas,iframe')}};
const S=new AbortController,o={capture:true,signal:S.signal};H.peekStop=()=>{S.abort();H.remove()};let now=null,held=0,turned=0;
const name1=E('div','position:fixed;background:#ff6b5e;color:#2b0500;font:600 12px/21px "Segoe UI",sans-serif;padding:0 8px;border-radius:4px;pointer-events:none;display:none;white-space:nowrap;max-width:60vw;overflow:hidden;text-overflow:ellipsis');R.append(name1);H.peekShow=(r,n)=>{Object.assign(box.style,{display:'block',left:r[0]+'px',top:r[1]+'px',width:r[2]+'px',height:r[3]+'px'});name1.textContent=n;Object.assign(name1.style,{display:'block',left:Math.max(4,r[0])+'px',top:(r[1]>27?r[1]-24:r[1]+4)+'px'})};
addEventListener('pointermove',e=>{if(!trap){if(!held)say('pick-at',[e.clientX,e.clientY]);return}now=at(e.clientX,e.clientY);show(now)},o);addEventListener('keydown',e=>{if(e.key=='Escape'){e.preventDefault();e.stopImmediatePropagation();H.peekStop();say('pick-off')}},o);
if(trap)addEventListener('pointerdown',e=>{if(!e.isTrusted)return;const t=at(e.clientX,e.clientY);if(t){say('caught',about(t));b.textContent='Watching. Click it again if nothing happens'}},o);
else{for(const k of['pointerdown','mousedown','pointerup','mouseup','contextmenu'])H.addEventListener(k,e=>{e.preventDefault();e.stopImmediatePropagation()},o);H.addEventListener('click',e=>{e.preventDefault();e.stopImmediatePropagation();held=1;say('pick-here',[e.clientX,e.clientY]);tip.remove();if(pane)box.style.boxShadow='0 0 0 1px #0009,0 0 0 9999px #0006'},o);if(pane)H.addEventListener('wheel',e=>{if(!held)return;e.preventDefault();e.stopImmediatePropagation();if(Date.now()-turned<90)return;turned=Date.now();say('pick-size',e.deltaY<0?[1]:[-1])},{...o,passive:false})}}))JS";
    js += L"(" + jsonQuote(t->picking) + L"," + (click ? L"true" : L"false") + L"," + (theme().dark ? L"true" : L"false") + (s_.teach.on(t) ? L",true)" : L",false)"); t->view->ExecuteScript(js.c_str(), nullptr); if (!click) watch(t); if (t->win) t->win->focusPage();
}
void Shield::stopPicking(const TabRef& t) { if (!t->picking.empty() && t->view) t->view->ExecuteScript((L"document.getElementById(" + jsonQuote(t->picking) + L")?.peekStop?.()").c_str(), nullptr); t->picking.clear(); t->caught.reset(); unwatch(); }
void Shield::heard(const TabRef& t, const std::wstring& what, const std::wstring& id) {
    if (what == L"before") { t->before = id == L"null" ? L"" : id; return; }
    if (what == L"clicked") { auto c = id.find(L'|'); t->clickKind = (int)clickOn(id.substr(0, c)); t->clicked = c == std::wstring::npos ? L"" : id.substr(c + 1, 3000); t->clickedAt = GetTickCount64(); return; }
    if (t->picking.empty() || !t->win) return; if (what == L"pick-off") { t->picking.clear(); t->caught.reset(); unwatch(); s_.teach.pointing(t, false); return; }
    Json j; if (!Json::parse(toUtf8(id), j)) return; if (what == L"pick-size") { if (j.items.size() == 1) s_.teach.size(t, j.items[0].number > 0 ? 1 : -1); return; } if (what == L"pick-at" || what == L"pick-here") { if (j.items.size() == 2) pointed(j.items[0].number, j.items[1].number, what == L"pick-here"); return; } auto sel = j[L"sel"].text; if (sel.empty() || sel.size() > 1500) return; auto c = std::make_shared<Caught>(); c->clicked = true; c->selector = sel; c->name = j[L"name"].text.substr(0, 40); c->link = j[L"link"].text; c->cover = j[L"cover"].flag;
    if (what == L"caught" && t->caught) { c->clicks = t->caught->clicks + 1; c->since = t->caught->since; c->opened = t->caught->opened; c->moved = t->caught->moved; t->caught = c; std::weak_ptr<Tab> w = t; t->win->after(1300, [this, w, n = c->clicks, since = c->since] { if (auto k = w.lock(); k && k->win && k->caught && k->caught->since == since && k->caught->clicks == n && (k->caught->cover || n >= 4) && k->caught->opened.empty() && k->caught->moved.empty()) judge(k); }); return; }
}
// Something tried to leave. A moment more, since a trap often does two things at once.
void Shield::caughtOne(const TabRef& t) { std::weak_ptr<Tab> w = t; auto since = t->caught->since; if (t->caught->name.empty()) t->caught->name = L"That click"; t->win->after(450, [this, w, since] { if (auto k = w.lock(); k && k->win && k->caught && k->caught->since == since) judge(k); }); }
// What the click did, in words, and what to remember of it.
void Shield::judge(const TabRef& t) {
    auto c = *t->caught; auto site = shieldHost(t->url), page = t->url; auto away = [&](const std::wstring& u) { return !u.empty() && !sameOwner(u, page); };
    Lesson l; l.site = site; auto ad = away(c.moved) ? c.moved : away(c.opened) ? c.opened : L""; l.ad = shieldHost(ad); auto name = c.selector.empty() ? std::wstring(L"Something on this page") : !c.host.empty() ? c.name : L"\u201c" + c.name + L"\u201d"; const bool none = !away(c.moved) && !away(c.opened) && !c.cover && c.since; bool honest = !ad.empty() && !c.link.empty() && sameOwner(c.link, ad); std::wstring text, title = L"That click was a trap";
    if (!ad.empty() && trustedWindow(ad)) { l.ad.clear(); ad.clear(); }
    if (away(c.moved) && !c.opened.empty() && !away(c.opened)) { l.kind = L"trap"; text = name + L" opened a copy of this page and sent this tab to " + l.ad + L". Peek stopped both."; }
    else if (!ad.empty() && honest) { l.kind = L"popup"; title = L"That was a link to another site"; text = name + L" leads to " + l.ad + L". If that's an ad, Peek can block it."; }
    else if (away(c.opened)) { l.kind = L"popup"; text = name + L" isn't a link, but it opened " + l.ad + L" in a new tab. Peek stopped it."; }
    else if (away(c.moved)) { l.kind = L"redirect"; text = name + L" isn't a link, but it sent this tab to " + l.ad + L". Peek stopped it."; }
    else if (none) { title = L"Nothing tried to leave this time"; text = L"Some sites do it only now and then. Peek can stop every jump and pop-up on " + site + L" that isn't from a link."; }
    else { l.kind = c.cover ? L"cover" : L""; title = c.cover ? L"A clear layer took that click" : L"Hide this?"; text = c.cover ? L"It lies over the page and catches clicks meant for something else. Peek can remove it here." : name + L" will stay hidden on " + site + L"."; }
    ShieldAsk a; a.title = title; a.text = text; bool bad = !l.kind.empty() && l.kind != L"cover"; if (none) { a.options = { { L"Guard this site from now on", true }, { L"Hide what I clicked", false } }; if (c.selector.empty()) a.options.pop_back(); } if (bad) { a.options = { { L"Block " + l.ad + L" on every site", true }, { L"Watch for the same trick on other sites", !honest }, { L"Hide what I clicked too", false } }; if (c.selector.empty()) a.options.pop_back(); if (honest) a.options.erase(a.options.begin() + 1); } a.yes = none ? L"Do it" : bad ? L"Remember it" : L"Hide it"; a.no = none ? L"Close" : bad ? L"It was fine" : L"Keep it"; std::weak_ptr<Tab> w = t;
    a.done = [this, w, l, c, site, bad, honest, none](bool yes, std::vector<bool> on) mutable {
        auto t = w.lock(); if (!t) return; stopPicking(t); if (!yes) return; if (none) { if (!on.empty() && on[0]) { auto& to = t->secret ? quiet_ : st_.learned; to.push_back({ L"popup", site, L"", 0, false }); remember(t, { L"redirect", site, L"", 0, false }); loaded(t); } if (on.size() < 2 || !on[1]) return; } bool hide = none || (!bad && !c.selector.empty()) || (bad && !c.selector.empty() && on.size() > (honest ? 1u : 2u) && on.back()), save = false;
        if (hide) { Fix f; f.kind = L"hide"; f.site = c.host.empty() ? site : c.host; if (f.site != site) f.in = { site }; f.what = c.selector; f.name = c.name; if (auto no = teach(t, f, true); !no.empty() && t->win) { t->win->say(no); return; } }
        if (!l.kind.empty()) { l.everywhere = bad && !honest && on.size() > 1 && on[1]; if (bad && !on[0]) l.ad.clear(); if (bad) remember(t, l); else if (!t->secret) { learn(st_, l); save = true; } } if (save) change({}); if (t->win && !bad) t->win->say(hide && !bad ? L"Hidden on " + site + L". The shield's page can bring it back." : L"Peek will remember that.");
        if (bad) loaded(t); };
    showShieldAsk(t->win->hwnd(), a); t->caught.reset();
}
