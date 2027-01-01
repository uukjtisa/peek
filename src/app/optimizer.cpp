#include "app/optimizer.h"
#include "app/press.h"
#include "ui/flyout.h"
#include "browser/address.h"
#include "app/shared.h"
#include "app/window.h"
#include "common/log.h"
#include <psapi.h>
#include <algorithm>
#include <ctime>
#include <thread>

static int idleSeconds() { LASTINPUTINFO i{ sizeof i }; return GetLastInputInfo(&i) ? (int)((GetTickCount() - i.dwTime) / 1000) : 0; }
static int today() { return (int)(time(nullptr) / 86400); }
bool Optimizer::on(const wchar_t* off) const { auto& n = s_.store.number; auto i = n.find(off); return i == n.end() || i->second != 1; }
double Optimizer::saved() const { double v = 0; for (auto& [pid, w] : was_) v += (std::max)(0., w.before - w.now); return v; }
static int part(double mb, int limit) { return std::clamp((int)(mb * 100 / (limit ? limit : 1500)), 0, 100); }
int Optimizer::fill() const { return on(L"nogauge") ? part(mb_, limit()) : -1; }   // full at the limit, or at 1.5 GB without one
void Optimizer::hide(bool h) { s_.store.number[L"nogauge"] = h ? 1 : 0; s_.store.saveNumbers(); for (auto& w : s_.windows) w->refresh(); }

void Optimizer::tick() {
    due_ = true;   // the reading that follows also looks at the limit
    if (packing_ < 0 && today() - s_.store.number[L"packed"] >= 7 && on(L"nosqueeze") && !s_.waking && !s_.guest() && idleSeconds() > 120) pack();   // once a week, while nobody is there: folders that came later get their mark, and files that were in use
}
void Optimizer::squeeze() { doneAt_ = GetTickCount64(); want_ = true; s_.monitor.measure(false); if (s_.last) s_.last->after(4200, [this] { show(); }); }
static bool growTest() { static const bool on = GetEnvironmentVariableW(L"PEEK_TEST_GROWN", nullptr, 0) > 0; return on; }
static int mostLimit() { static const int most = [] { MEMORYSTATUSEX m{ sizeof m }; GlobalMemoryStatusEx(&m); return std::clamp((int)(m.ullTotalPhys / 1048576 / 2 / 100 * 100), 2000, kMemoryRange.most); }(); return most; }   // half of the PC's memory
int Optimizer::limit() const { auto& n = s_.store.number; return on(L"nolimit") ? (std::min)(snap(n.count(L"limit") ? n.at(L"limit") : 0, kMemoryRange), mostLimit()) : 0; }
int Optimizer::cpuLimit() const { auto& n = s_.store.number; auto i = n.find(L"cpulimited"); if (i == n.end() || i->second != 1) return 0; i = n.find(L"cpulimit"); return snap(i == n.end() ? 0 : i->second, kCpuRange); }
int Optimizer::every() const { auto& n = s_.store.number; auto i = n.find(L"squeezetimer"); return snap(i == n.end() ? 0 : i->second, kTimerRange); }
bool Optimizer::hard() const { auto& n = s_.store.number; auto i = n.find(L"hardlimit"); return limit() && i != n.end() && i->second == 1; }
void Optimizer::set(const std::wstring& what, int v) {   // above 0 a new limit, 0 off, -1 on again as it was
    auto& n = s_.store.number; if (what == L"limit") { n[L"nolimit"] = v == 0; if (v > 0) n[L"limit"] = (std::min)(snap(v, kMemoryRange), mostLimit()); } else if (what == L"hard") { n[L"hardlimit"] = v ? 1 : 0; if (v) n[L"nolimit"] = 0; } else if (what == L"cpu") { n[L"cpulimited"] = v != 0; if (v > 0) n[L"cpulimit"] = snap(v, kCpuRange); } else if (what == L"timer") { n[L"squeezetimed"] = v != 0; if (v > 0) n[L"squeezetimer"] = snap(v, kTimerRange); arm(); } else return;
    s_.store.saveNumbers(); stuck_ = false; due_ = true; freed_.clear(); for (auto& w : s_.windows) w->refresh();
}
void Optimizer::arm() { if (s_.store.number[L"squeezetimed"] == 1) SetTimer(s_.hub, kSqueezeTimer, every() * 1000, nullptr); else KillTimer(s_.hub, kSqueezeTimer); }
void Optimizer::onTimer() { if (s_.waking) return; want_ = quietly_ = true; s_.monitor.measure(false); }
void Optimizer::careful() {
    if (!hard() && !cpuLimit()) return; auto& n = s_.store.number; n[L"hardlimit"] = n[L"cpulimited"] = 0; s_.store.saveNumbers();
    if (s_.last) s_.last->after(6000, [this] { if (s_.last) s_.last->say(L"Peek stopped unexpectedly, so the hard limit and the processor limit are off."); });
}
std::wstring Optimizer::json() const { auto& n = s_.store.number; auto at = [&](const wchar_t* k, const Range& r) { auto i = n.find(k); return std::to_wstring(snap(i == n.end() ? 0 : i->second, r)); }; auto range = [](const Range& r) { return L"[" + std::to_wstring(r.least) + L"," + std::to_wstring(r.most) + L"," + std::to_wstring(r.step) + L"]"; }; return L",\"limit\":{\"on\":" + std::wstring(limit() ? L"true" : L"false") + L",\"mb\":" + at(L"limit", kMemoryRange) + L",\"range\":[" + range({ kMemoryRange.least, mostLimit(), kMemoryRange.step, 0 }) + L"," + range(kCpuRange) + L"]" + L",\"hard\":" + (hard() ? L"true" : L"false") + L",\"cpu\":" + at(L"cpulimit", kCpuRange) + L",\"cpuOn\":" + (cpuLimit() ? L"true" : L"false") + L",\"every\":" + std::to_wstring(every()) + L",\"timed\":" + (n.count(L"squeezetimed") && n.at(L"squeezetimed") == 1 ? L"true" : L"false") + L",\"stuck\":" + (stuck_ ? L"true" : L"false") + L"}"; }
void Optimizer::now(double mb, double cpu) { mb_ = mb; cpu_ = cpu; if (optimizerOpen()) updateOptimizer(mb, cpu, part(mb, limit())); }
// Over the limit: one kind of help a round, the gentlest that is left. The next reading says whether it was enough.
void Optimizer::ease(const Reading& r, bool canSqueeze) {
    const ULONGLONG t = GetTickCount64(); std::map<Tab*, double> by; for (auto& p : r.all) for (auto* k : p.tabs) by[k] += r.each.at(p.pid).mb / p.tabs.size();
    std::vector<TabNow> tabs; std::map<int, TabRef> of; const bool fetches = s_.fetchesAny();
    for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto k = w->tab(i); k->ctl) { TabNow n; n.id = k->id; n.mb = by[k.get()]; n.busy = fetches || w->shows(k) || w->floating() || s_.hold(*k) != Hold::None; n.keep = Shared::stays(*k); n.frozen = k->suspended; n.away = k->seen ? t - (std::min)(t, k->seen) : 0; tabs.push_back(n); of[k->id] = k; }
    auto help = relieve(r.sum.mb, limit(), canSqueeze, std::move(tabs)); stuck_ = help.what == Ease::Stuck; if (help.what == Ease::Freeze || help.what == Ease::LetGo) for (int id : help.tabs) if (auto k = of[id]; k && k->win) k->win->rest(k, help.what == Ease::LetGo);
    if (help.what == Ease::Freeze || help.what == Ease::LetGo) note("optimizer", std::wstring(help.what == Ease::Freeze ? L"over the limit, freezes " : L"over the limit, lets go of ") + std::to_wstring(help.tabs.size()) + L" tabs");
}
// The hard limit and the processor limit: pages only, never before the start is finished, and never on one that stopped answering.
void Optimizer::hold(const Reading& r) {
    const int mb = hard() ? limit() : 0, cpu = cpuLimit(); if ((!mb && !cpu) || s_.waking || sinceLaunch() < 20000) { ceiling_.lift(); asked_.clear(); runs_.clear(); return; }
    const ULONGLONG t = GetTickCount64(); double others = r.peek.mb; std::vector<PageNow> pages; std::map<DWORD, bool> alive, free; runs_.clear();
    for (auto& p : r.all) { alive[p.pid] = true; auto& u = r.each.at(p.pid); if (!p.page || p.tabs.empty()) { others += u.mb; ceiling_.lift(p.pid); continue; }   // it may have held a tab before
        PageNow n; n.pid = p.pid; n.mb = u.mb; for (auto* k : p.tabs) { runs_[k->id].push_back(p.pid); n.front |= (k->win && k->win->shows(k->shared_from_this())) || s_.hold(*k) != Hold::None; if (auto i = freed_.find(k->id); i != freed_.end()) { if (t < i->second) free[p.pid] = true; else freed_.erase(i); } } pages.push_back(n); }
    for (auto& s : shares(mb, others, cpu, pages)) if (free.count(s.pid)) ceiling_.lift(s.pid); else if (HANDLE h = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, s.pid)) { ceiling_.hold(s.pid, h, s.mb, s.cpu); CloseHandle(h); }
    ceiling_.gone(alive); listen();
}
void Optimizer::shown(const Tab& t) { auto i = runs_.find(t.id); if (i == runs_.end()) return; for (DWORD pid : i->second) ceiling_.lift(pid); if (s_.last) s_.last->after(1500, [this] { s_.monitor.measure(false); }); }   // the next reading shares anew, with this one in front
// Does the page in front still answer? After five seconds of silence its limits go for ten minutes.
void Optimizer::listen() {
    for (auto& w : s_.windows) { if (w->floating() || !w->count()) continue; auto k = w->current(); if (!k->view || k->loading || k->box || freed_.count(k->id) || asked_.count(k->id)) continue; const ULONGLONG at = asked_[k->id] = GetTickCount64();
        k->view->ExecuteScript(L"1", Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this, id = k->id](HRESULT, LPCWSTR) { asked_.erase(id); return S_OK; }).Get());
        w->after(5000, [this, k, at] { auto i = asked_.find(k->id); if (i == asked_.end() || i->second != at) return; asked_.erase(i); if (!k->win || k->box) return; freed_[k->id] = GetTickCount64() + 600000; for (DWORD pid : runs_[k->id]) ceiling_.lift(pid); note("optimizer", L"tab " + std::to_wstring(k->id) + L" stopped answering, its limits are lifted"); k->win->say(L"This page stopped answering, so Peek lifted your limits for it."); s_.monitor.measure(false); }); }
}
// Typed text or a page in full screen is never interrupted. A video goes on where it was: the new page waits for the one of the same length, so an ad in front of it is left alone.
void Optimizer::offer(Tab* tab, double mb, double base) {
    auto t = tab->shared_from_this(); if (!t->view || !t->win || t->win->fullScreen() || (GetForegroundWindow() != t->win->hwnd() && !growTest()) || t->box) { grown_[t->id].told = false; return; }
    static const std::wstring kLook = L"(()=>{if(" + typedScript(false) + L")return 0;const v=[...document.querySelectorAll('video')].filter(v=>isFinite(v.duration)&&v.duration>0).sort((a,b)=>b.clientWidth-a.clientWidth)[0];return{t:v?v.currentTime:0,d:v?v.duration:0,p:!!v&&!v.paused,y:scrollY,u:location.href}})()";
    auto gb = [](double v) { wchar_t b[32]; v >= 1000 ? swprintf_s(b, L"%.1f GB", v / 1000) : swprintf_s(b, L"%.0f MB", v); return std::wstring(b); };
    t->view->ExecuteScript(kLook.c_str(), Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this, t, now = gb(mb), was = gb(base)](HRESULT, LPCWSTR j) { if (!j || *j != L'{' || !t->win) return S_OK; note("optimizer", L"tab " + std::to_wstring(t->id) + L" grew to " + now + L", offers a refresh");
        t->win->after(0, [t, now, was] { if (!t->win) return; card(t->win->hwnd(), L"This page keeps growing", L"It has asked Windows for " + now + L", and began with " + was + L". A refresh clears what piled up, and a video goes on where it was.", { L"Refresh", L"Not now" }, [t](int i) { closeCard(); if (i || !t->view) return;
            t->view->ExecuteScript(kLook.c_str(), Callback<ICoreWebView2ExecuteScriptCompletedHandler>([t](HRESULT, LPCWSTR j) { if (!t->win || !t->view) return S_OK; if (!j || *j != L'{') { t->win->say(L"Something is typed on that page, so it stays."); return S_OK; } t->resume = j; t->view->Reload(); return S_OK; }).Get()); }, true); }); return S_OK; }).Get());
}
void Optimizer::read(const Reading& r) {
    const ULONGLONG tick = GetTickCount64(); const int idle = idleSeconds(); const bool now = want_, over = limit() && r.sum.mb > limit(); const bool quietly = quietly_; want_ = quietly_ = false; static const double cores = [] { SYSTEM_INFO si; GetSystemInfo(&si); return (double)si.dwNumberOfProcessors; }();
    std::map<Tab*, double> by; std::map<Tab*, bool> squeezed, busy; std::map<DWORD, Was> still; int done = 0; mb_ = r.sum.mb; cpu_ = r.sum.cpu; known_ = true;
    for (auto& p : r.all) {
        if (!p.page) continue; const Use& u = r.each.at(p.pid); ProcessNow n; n.mb = u.mb; n.cpu = u.cpu * cores; n.idle = idle; n.held = !u.timed || (p.tabs.empty() && s_.fetchesAny());   // the first look says nothing about how busy it is; an extension may be the one that downloads
        for (auto* t : p.tabs) {
            const Hold why = s_.hold(*t); const bool stays = why != Hold::None && why != Hold::Priority;   // a priority tab keeps running, so its quiet memory may go. Freezing it may not
            if (t->win && t->win->shows(t->shared_from_this())) n.front = true; if (stays) n.held = true; n.loaded = (std::max)(n.loaded, (unsigned long long)t->settled); if (stays || n.cpu > kQuiet) busy[t] = true;
            if (p.tabs.size() == 1 && !t->loading && t->settled && startsWith(t->url, L"http")) { auto& g = grown_[t->id]; if (g.of != t->settled) g = { t->settled }; const ULONGLONG age = tick - t->settled; if (!g.base && age > 20000) g.base = u.asked; const bool test = growTest(); if (!g.told && n.front && outgrown({ g.base, test ? u.asked * 10 : u.asked, test ? age * 60 : age })) { g.told = true; offer(t, u.asked, g.base); } } }
        auto w = was_.find(p.pid); const Pressed* last = w == was_.end() ? nullptr : &w->second.last; bool go = now ? !n.held && n.cpu <= kQuiet * 4 && n.mb >= kWorth / 2 : maySqueeze(n, last, tick, over || on(L"nosqueeze"), on(L"noopensqueeze"), over);
        if (w != was_.end()) { auto& k = w->second; if (!k.last.settled && tick - k.last.at > 300) { k.last.after = n.mb; k.last.settled = true; } k.now = n.mb; still[p.pid] = k; }
        if (go) if (HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_SET_QUOTA, FALSE, p.pid)) { if (EmptyWorkingSet(h)) { auto& k = still[p.pid]; k.before = (std::max)(n.mb, k.before * .5); k.last = pressedAgain(last, n.loaded, tick); done++; } CloseHandle(h); }
        for (auto* t : p.tabs) { by[t] += n.mb / p.tabs.size(); if (auto k = still.find(p.pid); k != still.end() && k->second.now < k->second.before * .8) squeezed[t] = true; }
    }
    was_ = std::move(still); if (done) { if (!quietly) note("optimizer", (now ? L"squeezed on request " : L"squeezed ") + std::to_wstring(done) + L" processes, at " + std::to_wstring((int)r.sum.mb) + L" MB"); if (s_.last) s_.last->after(400, [this] { s_.monitor.measure(false); }); }
    std::erase_if(grown_, [&](auto& g) { for (auto& p : r.all) for (auto* t : p.tabs) if (t->id == g.first) return false; return true; });
    if (!over) stuck_ = false; else if (due_) ease(r, done > 0); due_ = false; hold(r);
    std::vector<std::pair<double, Tab*>> order; for (auto& [t, mb] : by) if (t->win) order.push_back({ mb, t }); std::sort(order.begin(), order.end(), [](auto& a, auto& b) { return a.first > b.first; }); tabs_.clear(); more_ = (int)(std::max)((size_t)4, order.size()) - 4;
    for (size_t i = 0; i < order.size() && i < 4; i++) { auto* t = order[i].second; const bool loud = Shared::sounds(*t); OptTab o; o.mb = order[i].first; o.icon = t->secret ? Picture() : t->icon; o.name = t->secret ? L"Private tab" : t->url.empty() ? L"New tab" : t->title.empty() ? shortAddress(t->url) : t->title;
        o.state = loud ? L"Playing" : t->win->current().get() == t ? L"Open now" : t->suspended ? L"Frozen" : busy[t] ? L"Busy" : squeezed[t] ? L"Squeezed" : L"Awake"; tabs_.push_back(std::move(o)); }
    if (int f = fill(); f / 4 != shown_ / 4 || shown_ < -1) { shown_ = f; for (auto& w : s_.windows) w->refresh(); } show();
}
OptView Optimizer::view() {
    OptView v; v.mb = mb_; v.cpu = cpu_; v.fill = part(mb_, limit()); { auto& n = s_.store.number; v.limit = (std::min)(snap(n[L"limit"], kMemoryRange), mostLimit()); v.limited = limit() > 0; v.hard = hard(); v.cpuLimit = snap(n[L"cpulimit"], kCpuRange); v.cpuLimited = cpuLimit() > 0; v.most = mostLimit(); v.every = every(); v.timed = n[L"squeezetimed"] == 1; v.stuck = stuck_; v.set = [this](const wchar_t* k, int x) { set(k, x); show(); s_.monitor.measure(false); }; } v.saved = saved(); v.known = known_; v.done = doneAt_ && GetTickCount64() - doneAt_ < 4000; v.quiet = on(L"nosqueeze"); v.open = on(L"noopensqueeze"); v.saver = s_.store.number[L"saver"] == 1; v.tabs = tabs_; v.more = more_;
    v.disk = disk_; v.won = won_; v.packing = packing_; v.packed = s_.store.number[L"packed"] > 0; v.act = [this](OptAct a) { act(a); }; return v;
}
void Optimizer::show() { if (optimizerOpen()) updateOptimizer(view()); }
void Optimizer::act(OptAct a) {
    if (a == OptAct::Squeeze) squeeze(); else if (a == OptAct::Quiet) s_.store.flip(L"nosqueeze"); else if (a == OptAct::Open) s_.store.flip(L"noopensqueeze"); else if (a == OptAct::Saver) s_.store.flip(L"saver"); else if (a == OptAct::Pack) pack(); else if (s_.last) s_.openUrl(L"peek://monitoring/", false); show();
}
void Optimizer::press(Window* w) {
    if (optimizerClosedJustNow()) return; showOptimizer(w->hwnd(), w->gaugeCorner(), view()); weigh(); s_.monitor.watch(); s_.monitor.measure(false);
}
// ---- the disk ----
static std::function<void(std::function<void()>)> laterOn(HWND hub) { return [hub](std::function<void()> f) { auto* go = new std::function<void()>(std::move(f)); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }; }
void Optimizer::weigh() { std::thread([this, root = s_.root, later = laterOn(s_.hub), stop = stop_] { SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN); auto [size, room] = folderRoom(root); later([this, size = size, room = room] { disk_ = room / 1048576.0; won_ = (size - room) / 1048576.0; show(); }); }).detach(); }
void Optimizer::pack() {
    if (packing_ >= 0) { *stop_ = true; return; } stop_ = std::make_shared<std::atomic<bool>>(false); packing_ = 0; note("optimizer", L"packing the folder"); show();
    std::thread([this, root = s_.root, data = s_.data, later = laterOn(s_.hub), stop = stop_] {
        SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN); const auto web = data + L"\\Profile\\EBWebView\\"; int said = 0;
        // Only what gains by it. Pictures and videos the engine keeps (Cache) are compressed already, and its databases are written all the time. Nothing the start reads is packed: whether that would be slower can't be told without starting the PC again.
        std::vector<std::wstring> dirs = { web + L"Default\\Code Cache", web + L"Default\\Service Worker\\CacheStorage", web + L"Default\\Service Worker\\ScriptCache", root + L"\\Backup", data + L"\\App icons", data + L"\\Logs" };
        long long won = packFolders(dirs, *stop, [&](int percent) { if (percent == said) return; said = percent; later([this, percent, stop] { if (stop == stop_ && packing_ >= 0) { packing_ = percent; show(); } }); });
        later([this, won, stop] { packing_ = -1; if (!*stop) { s_.store.number[L"packed"] = today(); s_.store.saveNumbers(); } note("optimizer", (*stop ? L"packing stopped, " : L"packed, ") + std::to_wstring(won >> 20) + L" MB less"); weigh(); show(); });
    }).detach();
}
