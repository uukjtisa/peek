#include "app/optimizer.h"
#include "app/press.h"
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
void Optimizer::flip(const wchar_t* off) { s_.store.number[off] = on(off) ? 1 : 0; s_.store.saveNumbers(); }
double Optimizer::saved() const { double v = 0; for (auto& [pid, w] : was_) v += (std::max)(0., w.before - w.now); return v; }
int Optimizer::fill() const { return on(L"nogauge") ? std::clamp((int)(mb_ / 15), 0, 100) : -1; }   // full at 1.5 GB
void Optimizer::hide(bool h) { s_.store.number[L"nogauge"] = h ? 1 : 0; s_.store.saveNumbers(); for (auto& w : s_.windows) w->refresh(); }

void Optimizer::tick() {
    look(false);
    if (packing_ < 0 && today() - s_.store.number[L"packed"] >= 7 && on(L"nosqueeze") && !s_.waking && !s_.guest() && idleSeconds() > 120) pack();   // once a week, while nobody is there: folders that came later get their mark, and files that were in use
}
void Optimizer::squeeze() { doneAt_ = GetTickCount64(); look(true); if (s_.last) s_.last->after(4200, [this] { show(); }); }
void Optimizer::look(bool now) { s_.monitor.processes([this, now](const std::vector<PageProcess>& all) { read(all, now); }); }
void Optimizer::read(const std::vector<PageProcess>& all, bool now) {
    const ULONGLONG tick = GetTickCount64(); const int idle = idleSeconds(); double sum = ownMemory(GetCurrentProcess()); std::map<Tab*, double> by; std::map<Tab*, bool> squeezed, busy; std::map<DWORD, Was> still; decltype(spent_) spent; cpu_.clear(); int done = 0; double won = 0;
    for (auto& p : all) {
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | (p.page ? PROCESS_SET_QUOTA | PROCESS_QUERY_INFORMATION : 0), FALSE, p.pid); if (!h) continue; ProcessNow n; n.mb = ownMemory(h);
        if (p.page) {
            FILETIME a, b, k, u; auto num = [](FILETIME f) { return (ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime; }; bool counted = false;
            if (GetProcessTimes(h, &a, &b, &k, &u)) { ULONGLONG c = num(k) + num(u); if (auto i = spent_.find(p.pid); i != spent_.end() && tick > i->second.first + 900) { n.cpu = (double)(c - i->second.second) / 100.0 / (double)(tick - i->second.first); counted = true; spent[p.pid] = { tick, c }; } else if (i != spent_.end()) { spent[p.pid] = i->second; } else spent[p.pid] = { tick, c }; }
            n.idle = idle; n.held = !counted && !now;       // the first look at a process says nothing about how busy it is
            for (auto* t : p.tabs) {
                BOOL loud = FALSE; ComPtr<ICoreWebView2_8> v8; if (t->view && SUCCEEDED(t->view.As(&v8))) v8->get_IsDocumentPlayingAudio(&loud); bool front = t->win && t->win->shows(TabPtr(t->shared_from_this())); auto self = t->shared_from_this();
                if (front) n.front = true; if (loud || t->loading || t->creating || t->gaming || s_.priority.on(*t) || s_.fetchesOn(*t) || s_.pilot.keepLit(self)) n.held = true; n.loaded = (std::max)(n.loaded, (unsigned long long)t->settled); if (loud || n.cpu > kQuiet) busy[t] = true; }
            auto w = was_.find(p.pid); const Pressed* last = w == was_.end() ? nullptr : &w->second.last; bool go = now ? !n.held && n.cpu <= kQuiet * 4 && n.mb >= kWorth / 2 : maySqueeze(n, last, tick, on(L"nosqueeze"), on(L"noopensqueeze"));
            if (w != was_.end()) { auto& k = w->second; if (!k.last.settled && tick - k.last.at > 8000) { k.last.after = n.mb; k.last.settled = true; } k.now = n.mb; still[p.pid] = k; }
            if (go && EmptyWorkingSet(h)) { const double had = n.mb; n.mb = ownMemory(h); auto& k = still[p.pid]; k.before = (std::max)(had, k.before * .5); k.now = n.mb; k.last = { tick, n.mb, false }; done++; won += had - n.mb; }
            for (auto* t : p.tabs) { by[t] += n.mb / p.tabs.size(); if (auto k = still.find(p.pid); k != still.end() && k->second.now < k->second.before * .8) squeezed[t] = true; }
        }
        sum += n.mb; CloseHandle(h);
    }
    was_ = std::move(still); spent_ = std::move(spent); mb_ = sum; known_ = true; if (done) note("optimizer", (now ? L"squeezed on request " : L"squeezed ") + std::to_wstring(done) + L" processes, " + std::to_wstring((int)won) + L" MB");
    std::vector<std::pair<double, Tab*>> order; for (auto& [t, mb] : by) if (t->win) order.push_back({ mb, t }); std::sort(order.begin(), order.end(), [](auto& a, auto& b) { return a.first > b.first; }); tabs_.clear(); more_ = (int)(std::max)((size_t)4, order.size()) - 4;
    for (size_t i = 0; i < order.size() && i < 4; i++) { auto* t = order[i].second; BOOL loud = FALSE; ComPtr<ICoreWebView2_8> v8; if (t->view && SUCCEEDED(t->view.As(&v8))) v8->get_IsDocumentPlayingAudio(&loud); OptTab o; o.mb = order[i].first; o.icon = t->secret ? Picture() : t->icon; o.name = t->secret ? L"Private tab" : t->url.empty() ? L"New tab" : t->title.empty() ? shortAddress(t->url) : t->title;
        o.state = loud ? L"Playing" : t->win->current().get() == t ? L"Open now" : t->suspended ? L"Frozen" : busy[t] ? L"Busy" : squeezed[t] ? L"Squeezed" : L"Awake"; tabs_.push_back(std::move(o)); }
    if (int f = fill(); f / 4 != shown_ / 4 || shown_ < -1) { shown_ = f; for (auto& w : s_.windows) w->refresh(); } show();
}
OptView Optimizer::view() {
    OptView v; v.mb = mb_; v.saved = saved(); v.known = known_; v.done = doneAt_ && GetTickCount64() - doneAt_ < 4000; v.quiet = on(L"nosqueeze"); v.open = on(L"noopensqueeze"); v.saver = s_.store.number[L"saver"] == 1; v.tabs = tabs_; v.more = more_;
    v.disk = disk_; v.won = won_; v.packing = packing_; v.packed = s_.store.number[L"packed"] > 0; v.act = [this](OptAct a) { act(a); }; return v;
}
void Optimizer::show() { if (optimizerOpen()) updateOptimizer(view()); }
void Optimizer::act(OptAct a) {
    if (a == OptAct::Squeeze) squeeze(); else if (a == OptAct::Quiet) flip(L"nosqueeze"); else if (a == OptAct::Open) flip(L"noopensqueeze"); else if (a == OptAct::Saver) { auto& n = s_.store.number[L"saver"]; n = n != 1; s_.store.saveNumbers(); } else if (a == OptAct::Pack) pack(); else if (s_.last) s_.openUrl(L"peek://monitoring/", false); show();
}
void Optimizer::press(Window* w) {
    if (optimizerClosedJustNow()) return; showOptimizer(w->hwnd(), w->gaugeCorner(), view()); weigh(); look(false);
    struct Loop { static void go(Optimizer* o, Window* w, int n) { w->after(2000, [o, w, n] { if (!optimizerOpen() || n > 900) return; o->look(false); go(o, w, n + 1); }); } }; Loop::go(this, w, 0);
}
// ---- the disk ----
static std::function<void(std::function<void()>)> laterOn(HWND hub) { return [hub](std::function<void()> f) { auto* go = new std::function<void()>(std::move(f)); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }; }
void Optimizer::weigh() { std::thread([this, root = s_.root, later = laterOn(s_.hub), stop = stop_] { SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN); auto [size, room] = folderRoom(root); later([this, size = size, room = room] { disk_ = room / 1048576.0; won_ = (size - room) / 1048576.0; show(); }); }).detach(); }
void Optimizer::pack() {
    if (packing_ >= 0) { *stop_ = true; return; } stop_ = std::make_shared<std::atomic<bool>>(false); packing_ = 0; note("optimizer", L"packing the folder"); show();
    std::thread([this, root = s_.root, data = s_.data, later = laterOn(s_.hub), stop = stop_] {
        SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN); const auto web = data + L"\\Profile\\EBWebView\\"; int said = 0;
        // Only what gains by it. Pictures and videos the engine keeps (Cache) are compressed already, and its databases are written all the time.
        std::vector<std::wstring> dirs = { web + L"Default\\Code Cache", web + L"Default\\Service Worker", web + L"Subresource Filter", data + L"\\Extensions", root + L"\\Backup", data + L"\\App icons", data + L"\\Logs" };
        long long won = packFolders(dirs, *stop, [&](int percent) { if (percent == said) return; said = percent; later([this, percent, stop] { if (stop == stop_ && packing_ >= 0) { packing_ = percent; show(); } }); });
        later([this, won, stop] { packing_ = -1; if (!*stop) { s_.store.number[L"packed"] = today(); s_.store.saveNumbers(); } note("optimizer", (*stop ? L"packing stopped, " : L"packed, ") + std::to_wstring(won >> 20) + L" MB less"); weigh(); show(); });
    }).detach();
}
