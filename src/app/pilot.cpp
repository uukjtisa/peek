#include "app/pilot.h"
#include "app/skills.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "ui/agent_mark.h"
#include "ui/agent_pill.h"
#include "ui/flyout.h"
#include "ui/flyout_tags.h"
#include <algorithm>
#include <ctime>
#include <sddl.h>
#include <thread>
#include <tlhelp32.h>
#include <wincrypt.h>

// ---- the rules file ----
static bool seal(const std::string& in, std::string& out, bool open) {
    static char tag[] = "Peek agents 1"; DATA_BLOB a{ (DWORD)in.size(), (BYTE*)in.data() }, t{ sizeof tag - 1, (BYTE*)tag }, o{}; if (!(open ? CryptUnprotectData(&a, nullptr, &t, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o) : CryptProtectData(&a, L"Peek agents", &t, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o))) return false;
    out.assign((char*)o.pbData, o.cbData); LocalFree(o.pbData); return true;
}
AgentRules loadAgentRules(const std::wstring& root) { std::string a, b; return readFile(root + L"\\agents.dat", a) && seal(a, b, true) ? readAgentRules(b) : AgentRules{}; }
bool saveAgentRules(const std::wstring& root, const AgentRules& r) { std::string b; return seal(writeAgentRules(r), b, false) && writeFile(root + L"\\agents.dat", b); }
std::wstring agentPipe(const std::wstring& data) { return L"\\\\.\\pipe\\" + hubClass(data) + L".agent"; }

static std::wstring madeAt(DWORD pid) { FILETIME a{}, x; if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { GetProcessTimes(p, &a, &x, &x, &x); CloseHandle(p); } return std::to_wstring((unsigned long long)a.dwHighDateTime << 32 | a.dwLowDateTime); }
// A program that ended still has a start time for as long as anyone keeps a handle to it, so this asks whether it is running.
static bool running(DWORD pid) { DWORD c = 0; HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); bool on = p && GetExitCodeProcess(p, &c) && c == STILL_ACTIVE; if (p) CloseHandle(p); return on; }
Caller callerOf(DWORD pid) {
    std::map<DWORD, std::pair<DWORD, std::wstring>> all; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e{ sizeof e }; if (s != INVALID_HANDLE_VALUE) { for (BOOL ok = Process32FirstW(s, &e); ok; ok = Process32NextW(s, &e)) all[e.th32ProcessID] = { e.th32ParentProcessID, lower(e.szExeFile) }; CloseHandle(s); }
    static const wchar_t* const shells[] = { L"peek.exe", L"cmd.exe", L"powershell.exe", L"pwsh.exe", L"bash.exe", L"sh.exe", L"env.exe", L"timeout.exe", L"conhost.exe", L"winpty.exe", L"xargs.exe" };
    DWORD at = pid; std::wstring born = madeAt(pid); for (int i = 0; i < 24; i++) { auto k = all.find(at); if (k == all.end()) break; auto n = k->second.second; bool shell = startsWith(n, L"peek"); for (auto x : shells) shell = shell || n == x;
        if (!shell) return { n + L":" + std::to_wstring(at) + L":" + madeAt(at), n }; DWORD up = k->second.first; if (!up || !all.count(up) || std::stoull(madeAt(up)) > std::stoull(madeAt(at))) return { n + L":" + std::to_wstring(at) + L":" + madeAt(at), n, true }; at = up; }   // a parent that ended leaves its number to someone younger
    return { L"unknown", L"an unknown program", true };
}

// ---- in and out ----
void Pilot::begin() { if (!s_.guest()) refreshAfterUpdate(s_.root); r_ = loadAgentRules(s_.root); prune(); listen(); if (s_.hub && r_.pill != 1 && !r_.in.empty()) SetTimer(s_.hub, kPilotTimer, 600, nullptr); }
// How an agent is told apart from the others: by its program, and by when it came in if two are the same.
std::wstring Pilot::called(const AgentIn& a, bool when) const {
    for (auto& b : r_.in) when = when || (b.key != a.key && b.name == a.name && b.program == a.program); time_t t = (time_t)a.since; tm at{}; wchar_t s[20]{}; if (localtime_s(&at, &t) == 0) wcsftime(s, 20, L"%H:%M", &at); return a.name + L", " + a.program + (when ? L", in since " + std::wstring(s) : L"");
}
void Pilot::prune() {   // a session whose program has ended is gone
    auto alive = [](const AgentIn& a) { auto p = split(a.key, L':'); return p.size() > 2 && running((DWORD)_wtoi(p[1].c_str())) && madeAt((DWORD)_wtoi(p[1].c_str())) == p[2].substr(0, p[2].find(L'|')); }; size_t n = r_.in.size(); if (!n) return; r_.in.erase(std::remove_if(r_.in.begin(), r_.in.end(), [&](auto& a) { return !alive(a); }), r_.in.end()); if (r_.in.size() == n) return;
    for (auto i = all_.begin(); i != all_.end();) if (!r_.find(i->first)) i = all_.erase(i); else ++i; save();
}
void Pilot::save() { saveAgentRules(s_.root, r_); tellEveryPeek(s_.root, L"agents", s_.hub); listen(); refreshBars(); tell(); }
void Pilot::changed() { r_ = loadAgentRules(s_.root); for (auto i = all_.begin(); i != all_.end();) if (!r_.find(i->first)) i = all_.erase(i); else ++i; listen(); refreshBars(); tell(); }
void Pilot::refreshBars() { s_.call.changed(); if (all_.empty()) { hideAgentMarks(); used_.clear(); for (auto& w : s_.windows) for (int k = 0; k < w->count(); k++) if (auto t = w->tab(k); lit_.count(t->id) && t != w->current() && t->ctl) w->showView(t, false); lit_.clear(); used_.clear(); } for (auto& w : s_.windows) if (!w->floating()) { w->refresh(); w->bar().relayout(); } pill(); if (all_.empty() && r_.pill != 1 && !r_.in.empty()) SetTimer(s_.hub, kPilotTimer, 600, nullptr); }
void Pilot::end(const std::wstring& key, bool byUser) {
    if (auto a = all_.find(key); a != all_.end()) { if (auto u = used_.find(a->second.tab); u != used_.end() && std::none_of(all_.begin(), all_.end(), [&](auto& k) { return k.first != key && k.second.tab == a->second.tab; })) u->second = 0; if (whereTab_ == a->second.tab) where_ = nullptr; }   // its page and its cursor are let go of
    for (auto i = said_.begin(); i != said_.end();) if (i->first.find(L"|" + key) != std::wstring::npos) i = said_.erase(i); else ++i;   // an old yes doesn't count any more
    if (bool front = !asks_.empty() && asks_.front().id.find(L"|" + key) != std::wstring::npos; true) { asks_.erase(std::remove_if(asks_.begin(), asks_.end(), [&](auto& q) { return q.id.find(L"|" + key) != std::wstring::npos; }), asks_.end()); if (front && shown_) { closeCard(); shown_ = nullptr; nextQuestion(); } }
    auto name = r_.find(key) ? r_.find(key)->name : L""; r_.in.erase(std::remove_if(r_.in.begin(), r_.in.end(), [&](auto& a) { return a.key == key; }), r_.in.end()); all_.erase(key); if (byUser && std::find(r_.stopped.begin(), r_.stopped.end(), key) == r_.stopped.end()) r_.stopped.push_back(key); if (r_.stopped.size() > 50) r_.stopped.erase(r_.stopped.begin());
    if (r_.in.empty() && r_.full) { r_.full = r_.read = false; if (s_.last) s_.last->say(L"Full control is off again."); }   // the user's words: until the user turns it off, or tells the agent to disconnect
    paused_ = false; did(name, byUser ? L"Stopped by you" : L"Disconnected", L""); save();
}
void Pilot::stopOne(const std::wstring& key) { auto a = r_.find(key); if (!a) return; auto n = a->name; end(key, true); if (s_.last) s_.last->say(n + L" is stopped. It has to ask before it can come back."); }
void Pilot::stop() { auto in = r_.in; for (auto& a : in) end(a.key, true); if (r_.full) { r_.full = r_.read = false; save(); } asks_.clear(); closeCard(); shown_ = nullptr; if (s_.last) s_.last->say(L"Stopped. An agent has to ask before it can come back."); }
void Pilot::did(const std::wstring& name, const std::wstring& what, const std::wstring& where) {
    auto one = [](std::wstring s) { for (auto& c : s) if (c < 32) c = L' '; return s.substr(0, 160); }; auto line = toUtf8(std::to_wstring(time(nullptr)) + L"\t" + one(name) + L"\t" + one(what) + L"\t" + one(where) + L"\n"); auto f = s_.root + L"\\agents.log";
    HANDLE h = CreateFileW(f.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return; DWORD n; WriteFile(h, line.data(), (DWORD)line.size(), &n, nullptr); LARGE_INTEGER size{}; GetFileSizeEx(h, &size); CloseHandle(h);
    if (size.QuadPart > 400000) { std::string all; if (readFile(f, all) && all.size() > 200000) { auto cut = all.find('\n', all.size() - 200000); writeFile(f, all.substr(cut + 1)); } } tell();
}

// ---- questions: one card at a time ----
void Pilot::ask(Question q) { for (auto& k : asks_) if (k.id == q.id) return; said_.erase(q.id); q.at = GetTickCount64(); asks_.push_back(std::move(q)); nextQuestion(); }
void Pilot::nextQuestion() {
    if (asks_.empty() || shown_ || !s_.last) return; auto& q = asks_.front(); static int run = 0; auto id = q.id; shown_ = (void*)(INT_PTR)++run; HWND h = s_.last->hwnd();
    card(h, q.title, q.body, q.buttons, [this, id](int i) { closeCard(); answered(id, i); }, true, [this, id] { answered(id, -1); }); if (GetForegroundWindow() != h) { FLASHWINFO f{ sizeof f, h, FLASHW_TRAY | FLASHW_TIMERNOFG, 0, 0 }; FlashWindowEx(&f); }
}
void Pilot::answered(const std::wstring& id, int i) { shown_ = nullptr; auto k = std::find_if(asks_.begin(), asks_.end(), [&](auto& q) { return q.id == id; }); if (k == asks_.end()) return; auto q = *k; asks_.erase(k); said_[id] = { i < 0 ? (int)q.buttons.size() - 1 : i, GetTickCount64() }; if (q.then) q.then(said_[id].first); nextQuestion(); }

// ---- the user's hands. Only a press inside the web page an agent is using counts: the user's words, "only when i click in the website itself". Not the bar, another tab, another window or the keyboard.
// Windows tells the hub about every real press while an agent is at work. The clicks an agent makes go straight to the page and never show up there.
void Pilot::listenForPresses(bool on) { if (on == pressesOn_) return; RAWINPUTDEVICE d{ 1, 2, (DWORD)(on ? RIDEV_INPUTSINK : RIDEV_REMOVE), on ? s_.hub : nullptr }; if (RegisterRawInputDevices(&d, 1, sizeof d)) pressesOn_ = on; else if (on) logLine(Level::Warn, "agents", L"the mouse can't be watched, error " + std::to_wstring(GetLastError())); }
void Pilot::input(HRAWINPUT h) { RAWINPUT r; UINT n = sizeof r; if (GetRawInputData(h, RID_INPUT, &r, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1 || r.header.dwType != RIM_TYPEMOUSE || !(r.data.mouse.usButtonFlags & (RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_RIGHT_BUTTON_DOWN | RI_MOUSE_MIDDLE_BUTTON_DOWN))) return; POINT p; if (GetCursorPos(&p)) pressed(p); }
void Pilot::pressed(POINT p) {
    HWND at = WindowFromPoint(p), root = at ? GetAncestor(at, GA_ROOT) : nullptr; for (auto& w : s_.windows) { if (w->hwnd() != root || !w->count() || w->floating()) continue; auto t = w->current(); if (auto o = w->besideNow()) { RECT k = w->viewRect(o); MapWindowPoints(root, nullptr, (POINT*)&k, 2); if (PtInRect(&k, p)) t = o; } RECT r = w->pageRect(); MapWindowPoints(root, nullptr, (POINT*)&r, 2); if (at == w->bar().hwnd() || !PtInRect(&r, p) || !busyWith(t.get())) return;
        bool was = GetTickCount64() - t->touchedAt < 3000; t->touched++; t->touchedAt = GetTickCount64(); if (!was && r_.mine == 0) refreshBars(); return; }
}
void Pilot::watchHands() {
#ifdef PEEK_TESTING
    if (HANDLE v = RemovePropW(s_.hub, L"PeekTouch")) pressed({ (short)LOWORD((DWORD)(DWORD_PTR)v), (short)HIWORD((DWORD)(DWORD_PTR)v) });   // the tests' desktop has no real mouse
#endif
    // Typing after such a click keeps the agent waiting, so it doesn't start again in the middle of a sentence.
    LASTINPUTINFO l{ sizeof l }; GetLastInputInfo(&l); POINT p; GetCursorPos(&p); bool fresh = l.dwTime != lastInput_, still = p.x == lastPos_.x && p.y == lastPos_.y; lastInput_ = l.dwTime; lastPos_ = p; if (!fresh || !still) return;
    HWND front = GetForegroundWindow(); for (auto& w : s_.windows) if (w->hwnd() == front && w->count()) if (auto t = w->current(); GetTickCount64() - t->touchedAt < 3000 && !w->bar().editing()) t->touchedAt = GetTickCount64();
}
std::wstring Pilot::userOf(const Tab* t) const { if (busyWith(t)) for (auto& [k, a] : all_) if (a.tab == t->id) return k; return L""; }
bool Pilot::busyWith(const Tab* t) const { auto k = used_.find(t->id); return k != used_.end() && GetTickCount64() - k->second < 20000; }
void Pilot::tick() {
    if (all_.empty()) { listenForPresses(false); hideAgentMarks(); prune(); pill(); if (r_.pill != 1 && !r_.in.empty()) SetTimer(s_.hub, kPilotTimer, 600, nullptr); else KillTimer(s_.hub, kPilotTimer); return; } watchHands(); settleAgentMarks(); static int beat = 0; auto now = GetTickCount64(); bool idle = used_.empty(); if (!idle && ++beat % 8) return; if (idle || beat % 160 == 0) prune(); if (all_.empty()) { SetTimer(s_.hub, kPilotTimer, 60, nullptr); return; } pill(); listenForPresses(!idle); if (idle) SetTimer(s_.hub, kPilotTimer, r_.pill == 1 ? 5000 : 600, nullptr);   // nothing to watch: hardly ever, until the next command
    // Tabs lit for an agent off the side of their window go dark again once it is done with them.
    for (auto i = used_.begin(); i != used_.end();) { if (now - i->second < 20000) { ++i; continue; } if (lit_.erase(i->first)) for (auto& w : s_.windows) for (int k = 0; k < w->count(); k++) if (auto t = w->tab(k); t->id == i->first && t != w->current() && t->ctl) w->showView(t, false); i = used_.erase(i); }
    std::wstring look; for (auto& w : s_.windows) { BarModel m; dress(w.get(), m); look += m.agent + std::to_wstring(m.agentState) + L"|"; bool here = w.get() == where_ && now - whenThere_ < 8000 && !IsIconic(w->hwnd()) && w->count() && w->current()->id == whereTab_; if (here) markAgentEdge(w->hwnd(), m.agentState); else hideAgentMarks(w->hwnd()); } static std::wstring was; if (look != was) { was = look; refreshBars(); }
}
// The user went to another tab, or minimised the window: the page goes on beside the window, or clicks there would do nothing.
bool Pilot::keepLit(const TabRef& t) { if (!t->ctl || !busyWith(t.get())) return false; RECT r = t->win->pageRect(); if (r.right - r.left < 200 || r.bottom - r.top < 200) r = { 0, 0, 1200, 800 }; t->ctl->put_Bounds(Window::aside(r)); t->ctl->put_IsVisible(TRUE); lit_.insert(t->id); hideAgentMarks(t->win->hwnd()); return true; }
void Pilot::gone(const Window* w) { if (where_ == w) where_ = nullptr; hideAgentMarks(w->hwnd()); }

// ---- the bar ----
void Pilot::dress(const Window* w, BarModel& m) const {
    if (w->floating() || (r_.in.empty() && !r_.full) || (r_.pill == 2 && !r_.in.empty())) return; m.agentLeft = r_.left; m.agents = (int)r_.in.size(); if (!r_.wide) { auto n = r_.in.size() > 1 ? std::to_wstring(r_.in.size()) + L" agents" : r_.in.empty() ? L"Full control" : r_.in.front().name; m.agentShort = n.size() > 14 ? n.substr(0, 13) + L"\u2026" : n; } if (r_.in.empty()) { m.agent = L"Full control is on"; m.agentState = 3; return; } auto now = GetTickCount64(); const AgentSession* on = nullptr; for (auto& [k, a] : all_) if (!on || a.active > on->active) on = &a; std::wstring name = on ? on->name : r_.in.front().name; bool busy = on && now - on->active < 8000; bool touched = w->count() && now - w->current()->touchedAt < 3000 && r_.mine == 0;
    m.agent = paused_ ? name + L", paused" : touched ? name + L", waiting for you" : busy && where_ == w && w->count() && w->current()->id != whereTab_ ? name + L", in another tab" : busy && where_ == w ? name + L" is working" : busy && where_ ? name + L", in another window" : r_.in.size() > 1 ? std::to_wstring(r_.in.size()) + L" agents" : name + L" is connected"; m.agentState = r_.full ? 3 : paused_ || touched ? 2 : 1;
}
std::wstring Pilot::latest() const { const AgentSession* on = nullptr; std::wstring k; for (auto& [n, a] : all_) if (r_.find(n) && (!on || a.active > on->active)) { on = &a; k = n; } return k.empty() && !r_.in.empty() ? r_.in.back().key : k; }
bool Pilot::works(const std::wstring& key) const { auto a = all_.find(key); return a != all_.end() && GetTickCount64() - a->second.active < 8000; }
void Pilot::menu(Window* w) { if (!menuJustClosed(kAgentMenu)) menuAt(w, w->hwnd(), w->bar().below(Part::Agent, 0, !r_.left), !r_.left); }
void Pilot::side(bool left) { if (r_.left == left) return; r_.left = left; save(); }
// Brings the window and the tab an agent is in to the front, wherever that is.
void Pilot::goTo(const std::wstring& key) {
    auto a = all_.find(key); if (a == all_.end()) return; s_.quiet = false;
    for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (w->tab(i)->id == a->second.tab) { if (IsIconic(w->hwnd())) ShowWindow(w->hwnd(), SW_RESTORE); w->select(i); w->raise(); return; }
    if (s_.last) s_.last->say(a->second.name + L" has no page open now.");
}
void Pilot::menuAt(Window* w, HWND owner, POINT at, bool fromRight) {
    std::vector<Row> r; std::vector<std::wstring> keys; int n = 0; for (auto& win : s_.windows) n += !win->floating();
    for (auto& a : r_.in) {   // one row each: its name and where it is, then a button to go there and one to stop it
        auto i = all_.find(a.key); const int own = (int)keys.size(); keys.push_back(a.key); std::wstring there; int no = 0;
        if (i != all_.end()) for (auto& win : s_.windows) { if (win->floating()) continue; no++; for (int q = 0; q < win->count(); q++) if (auto t = win->tab(q); t->id == i->second.tab) { there = t->secret && s_.priv.locked() ? L"Private tab" : t->title.empty() ? shortAddress(t->url) : t->title; if (there.empty()) there = L"New tab"; if (there.size() > 16) there = there.substr(0, 15) + L"\u2026"; if (n > 1) there += L", " + std::to_wstring(no); } }
        Row k; k.id = 100 + own; k.icon = 0xE99A; k.text = a.name; k.right = there.empty() ? L"no page" : there; k.side = 0xE71A; k.says = L"Stop it"; if (!there.empty()) { k.side2 = 0xE72A; k.says2 = L"Go there"; } r.push_back(k);
    }
    if (!r.empty()) r.push_back({}); if (r_.full) { Row k; k.id = 5; k.icon = 0xE7BA; k.text = L"Turn Full control off"; r.push_back(k); } auto behind = [this] { return std::any_of(all_.begin(), all_.end(), [](auto& a) { return a.second.behind; }); }; if (!all_.empty()) r.push_back({ 6, 0xE8A7, L"Work in the background", L"", behind() });
    r.push_back({ 1, 0xE7C9, L"Show its cursor", L"", r_.cursor }); r.push_back({ 2, (wchar_t)(paused_ ? 0xE768 : 0xE769), paused_ ? L"Go on" : L"Pause", L"" }); r.push_back({ 3, 0xE9F9, L"What it did", L"" }); r.push_back({});
    { Row k; k.id = -1; k.text = L"Where its name and Stop show"; r.push_back(k); } r.push_back({ 11, 0xE945, L"In the bar, floating when Peek is hidden", L"", r_.pill == 0 }); r.push_back({ 12, 0xE90E, L"Only in the bar", L"", r_.pill == 1 }); r.push_back({ 13, 0xE8A7, L"Floating, above all windows", L"", r_.pill == 2 }); r.push_back({ 10, 0xE73F, L"Small", L"", !r_.wide }); if (r_.pill != 2) r.push_back({ 14, 0xE8E4, L"On the left of the bar", L"", r_.left }); r.push_back({});
    if (r_.in.size() > 1) r.push_back({ 4, 0xE71A, L"Stop them all", L"" }); else r.pop_back();
    for (auto& k : r) k.stays = k.id == 1 || k.id == 6 || k.id == 10 || k.id == 14 || (k.id >= 11 && k.id <= 13);
    const bool ours = owner != w->hwnd(); showMenu(owner, kAgentMenu, at, fromRight, 330, r, [this, w, owner, at, fromRight, keys, behind, ours](int id) {
        bool again = id == 1 || id == 6 || id == 10 || id == 14 || (id >= 11 && id <= 13);   // ticking one keeps the menu open
        if (id == 1) { r_.cursor = !r_.cursor; if (!r_.cursor) hideAgentMarks(); save(); } else if (id == 2) { paused_ = !paused_; refreshBars(); } else if (id == 3) { s_.openUrl(L"peek://agents/", false); if (s_.last) s_.last->raise(); } else if (id == 4) stop(); else if (id == 5) { r_.full = r_.read = false; save(); }
        else if (id == 6) { bool back = behind(); for (auto& [k, a] : all_) { a.behind = !back; if (!back) a.tab = 0; } } else if (id == 10) { r_.wide = !r_.wide; save(); } else if (id >= 11 && id <= 13) { r_.pill = id - 11; save(); } else if (id == 14) { r_.left = !r_.left; save(); } else if (int one = id % kSide - 100; id >= 100 && one >= 0 && one < (int)keys.size()) { if (id / kSide == 1) { stopOne(keys[one]); again = !r_.in.empty(); } else goTo(keys[one]); }
        if (!again || std::none_of(s_.windows.begin(), s_.windows.end(), [&](auto& k) { return k.get() == w; })) return; if (!ours) menuAt(w, owner, w->bar().below(Part::Agent, 0, !r_.left), !r_.left); else if (agentPill() == owner) menuAt(w, owner, at, fromRight); else if (!IsIconic(w->hwnd())) menuAt(w, w->hwnd(), w->bar().below(Part::Agent, 0, !r_.left), !r_.left); });
}
// The pill above all windows: always, or while an agent works and no window of Peek can be seen.
void Pilot::pill() {
    const AgentSession* on = nullptr; for (auto& [k, a] : all_) if (!on || a.active > on->active) on = &a; auto now = GetTickCount64(); bool want = !r_.in.empty() && !s_.quitting && r_.pill != 1; static const wchar_t kLone[] = L"PeekPillLone";
    // "In the bar, floating when Peek is hidden": while an agent is in, busy or not, and only when no window of any open profile can be seen.
    if (want && r_.pill == 0) { for (auto& w : s_.windows) if (want && !w->floating() && !w->unseen()) want = false; for (auto& k : s_.people.all) if (HWND other = hubOf(s_.root, k.id); other && other != s_.hub) for (wchar_t c[260]{}; want && !c[0] && GetClassNameW(other, c, 250);) for (HWND h = nullptr; want && (h = FindWindowExW(nullptr, h, (std::wstring(c) + L".w").c_str(), nullptr));) { RECT r; if (GetWindowRect(h, &r) && !Window::outOfSight(h, r)) want = false; } }
    // Several open profiles know the same agents: the one it works in shows the pill, or else just one of them.
    if (want) for (HWND o = nullptr; (o = FindWindowExW(nullptr, o, L"PeekAgentPill", nullptr));) if (o != agentPill() && IsWindowVisible(o)) { bool lone = GetPropW(o, kLone) != nullptr; if (lone == !on ? !agentPill() || o < agentPill() : !on) want = false; }
    if (!want) { hideAgentPill(); return; }
    AgentPill p; const auto who = on ? on->name : r_.in.back().name; auto n = who; if (n.size() > 14) n = n.substr(0, 13) + L"\u2026"; std::wstring many = r_.in.size() > 1 ? std::to_wstring(r_.in.size()) + L" agents" : L""; bool busy = on && now - on->active < 8000; auto does = paused_ ? who + L", paused" : busy && !on->doing.empty() ? who + L", " + on->doing.substr(0, 40) : many.empty() ? who + L" is connected" : many + L" are connected";
    p.brief = !r_.wide; p.name = r_.wide ? does : many.empty() ? n : many; p.full = does; p.state = r_.full ? 3 : paused_ ? 2 : 1; p.x = r_.px; p.y = r_.py; p.stop = [this] { stop(); }; p.moved = [this](int x, int y) { r_.px = x; r_.py = y; saveAgentRules(s_.root, r_); };
    p.call = [this](POINT at) { s_.call.toggle(nullptr, at, true); }; p.menu = [this](POINT at) { if (!menuJustClosed(kAgentMenu) && s_.last) menuAt(s_.last, agentPill(), at, false); }; showAgentPill(std::move(p)); if (auto h = agentPill()) { if (on) RemovePropW(h, kLone); else SetPropW(h, kLone, (HANDLE)1); }
    liftAgentPill([this](HWND h) { DWORD pid = 0; GetWindowThreadProcessId(h, &pid); wchar_t c[40]{}; GetClassNameW(h, c, 40); std::wstring k = c; if (pid == GetCurrentProcessId()) return std::none_of(s_.windows.begin(), s_.windows.end(), [&](auto& w) { return w->hwnd() == h; }); return k == L"#32768" || k == L"tooltips_class32" || k == L"Shell_TrayWnd" || k == L"Xaml_WindowedPopupClass"; });
}

// ---- peek://agents ----
std::wstring Pilot::json() const {
    auto yes = [](bool b) { return b ? L"true" : L"false"; }; std::wstring j = std::wstring(L"{\"agents\":{\"on\":") + yes(r_.on) + L",\"guest\":" + yes(s_.guest()) + L",\"ask\":" + yes(r_.ask) + L",\"pill\":" + std::to_wstring(r_.pill) + L",\"wide\":" + yes(r_.wide) + L",\"mine\":" + std::to_wstring(r_.mine) + L",\"cursor\":" + yes(r_.cursor) + L",\"send\":" + std::to_wstring((int)r_.send) + L",\"remove\":" + std::to_wstring((int)r_.remove) + L",\"full\":" + yes(r_.full) + L",\"read\":" + yes(r_.read) + L",\"paused\":" + yes(paused_) + L",\"sites\":[";
    for (auto& x : r_.sites) j += (&x == &r_.sites[0] ? L"" : L",") + jsonQuote(x); j += L"],\"in\":["; for (auto& a : r_.in) { auto i = all_.find(a.key); j += (&a == &r_.in[0] ? L"" : L",") + std::wstring(L"{\"key\":") + jsonQuote(a.key) + L",\"name\":" + jsonQuote(a.name) + L",\"program\":" + jsonQuote(a.program) + L",\"since\":" + std::to_wstring(a.since) + L",\"doing\":" + jsonQuote(i == all_.end() ? L"" : i->second.doing) + L"}"; }
    j += L"],\"skills\":{"; for (auto n : { L"claude", L"codex" }) { auto k = skillOf(s_.root, n); static const wchar_t* const names[] = { L"none", L"current", L"old", L"changed", L"other" }; j += (n[1] == L'l' ? L"\"" : L",\"") + std::wstring(n) + L"\":[\"" + names[(int)k.is] + L"\"," + jsonQuote(k.version) + L"," + yes(k.byItself) + L"]"; } j += L"},\"kept\":["; std::string t; Json k; bool first = true; if (readFile(s_.data + L"\\agent-edits.json", t) && Json::parse(t, k)) for (auto& [site, v] : k.fields) { j += (first ? L"[" : L",[") + jsonQuote(site) + L"," + std::to_wstring(v.items.size()) + L"]"; first = false; }
    j += L"],\"log\":["; if (readFile(s_.root + L"\\agents.log", t)) { auto l = split(toWide(t), L'\n'); int n = 0; for (auto i = l.rbegin(); i != l.rend() && n < 200; ++i) { auto f = split(*i, L'\t'); if (f.size() < 4) continue; j += (n++ ? L",[" : L"[") + f[0] + L"," + jsonQuote(f[1]) + L"," + jsonQuote(f[2]) + L"," + jsonQuote(f[3]) + L"]"; } } return j + L"]}}";
}
void Pilot::tell() { std::wstring j; for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && startsWith(t->url, L"peek://agents")) { if (j.empty()) j = json(); t->view->PostWebMessageAsJson(j.c_str()); } }
void Pilot::asked(Tab*, const std::wstring& what, const std::wstring& id) {
    auto say = [&](const std::wstring& t) { if (s_.last) s_.last->say(t); }; if (what == L"hello") { tell(); return; } if (s_.guest()) { say(L"Open one of your profiles to change this."); return; } int n = _wtoi(id.c_str());
    if (what == L"on") { r_.on = !r_.on; if (!r_.on) { r_.in.clear(); all_.clear(); r_.full = r_.read = false; } save(); did(L"You", r_.on ? L"Turned agent control on" : L"Turned agent control off", L""); return; }
    else if (what == L"ask") r_.ask = n != 0; else if (what == L"pill") r_.pill = std::clamp(n, 0, 2); else if (what == L"wide") r_.wide = n != 0; else if (what == L"mine") r_.mine = std::clamp(n, 0, 2); else if (what == L"cursor") { r_.cursor = !r_.cursor; if (!r_.cursor) hideAgentMarks(); } else if (what == L"send") r_.send = (Lock)std::clamp(n, 0, 2); else if (what == L"remove") r_.remove = (Lock)std::clamp(n, 0, 2);
    else if (what == L"full" || what == L"read") {
        bool& k = what == L"full" ? r_.full : r_.read; if (k) { if (what == L"full") r_.read = false; k = false; save(); return; } if (what == L"read" && !r_.full) return;
        s_.keeper.ifOwner(what == L"full" ? L"Give agents full control of Peek" : L"Let agents read your saved passwords", [this, what] { (what == L"full" ? r_.full : r_.read) = true; did(L"You", what == L"full" ? L"Turned Full control on" : L"Let agents read saved passwords", L""); save(); }, true); return; }
    else if (what == L"site") { auto h = hostWord(id); if (h.empty()) { say(L"That isn't a site address."); return; } if (std::find(r_.sites.begin(), r_.sites.end(), h) == r_.sites.end()) r_.sites.push_back(h); } else if (what == L"forget-site") r_.sites.erase(std::remove(r_.sites.begin(), r_.sites.end(), id), r_.sites.end());
    else if (what == L"pause") { paused_ = !paused_; refreshBars(); tell(); return; } else if (what == L"stop") { stopOne(id); return; } else if (what == L"clear") { DeleteFileW((s_.root + L"\\agents.log").c_str()); tell(); return; }
    else if (what == L"unkeep") { std::string t; Json k; auto f = s_.data + L"\\agent-edits.json"; if (readFile(f, t) && Json::parse(t, k)) { k.fields.erase(id); writeFile(f, toUtf8(jsonText(k))); } tell(); return; }
    else if (what == L"skill" || what == L"skill-off") { if (id != L"claude" && id != L"codex") return; say(what == L"skill" ? putSkill(s_.root, id) : dropSkill(s_.root, id)); tell(); return; }
    else if (what == L"prompt" || what == L"mcp") { wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH); std::wstring text = what == L"prompt" ? agentPrompt() : L"{\n  \"mcpServers\": {\n    \"peek\": {\n      \"command\": " + jsonQuote(exe) + L",\n      \"args\": [\"agent\", \"mcp\"]\n    }\n  }\n}\n";
        if (OpenClipboard(s_.hub)) { EmptyClipboard(); if (HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, (text.size() + 1) * 2)) { memcpy(GlobalLock(m), text.c_str(), (text.size() + 1) * 2); GlobalUnlock(m); SetClipboardData(CF_UNICODETEXT, m); } CloseClipboard(); say(what == L"prompt" ? L"Copied. Paste it to any agent." : L"Copied. Paste it into that app's settings."); } return; }
    else return; save();
}

// ---- changes kept for a site ----
void Pilot::loaded(const TabRef& t) {
    worlds_.erase(t->id); ran_.erase(t->id); filled_.erase(t->id); ready_.insert(t->id); if (!startsWith(t->url, L"http")) return; std::string s; Json k; if (!readFile(s_.data + L"\\agent-edits.json", s) || !Json::parse(s, k)) return; auto h = hostWord(t->url); if (h.empty()) h = originOf(t->url); auto i = k.fields.find(h); if (i == k.fields.end()) return;
    std::string js; if (HRSRC f = FindResourceW(nullptr, MAKEINTRESOURCEW(26), RT_RCDATA)) js.assign((const char*)LockResource(LoadResource(nullptr, f)), SizeofResource(nullptr, f)); auto run = toWide(js) + L"\n;" + jsonText(i->second) + L".forEach(o=>{try{PK.apply(o)}catch{}});1"; ComPtr<ICoreWebView2> v = t->view;
    Engine::cdp(v.Get(), L"", L"Page.getFrameTree", L"{}", [v, run](bool ok, const std::wstring& r) { Json f; if (!ok || !Json::parse(toUtf8(r), f)) return; Engine::cdp(v.Get(), L"", L"Page.createIsolatedWorld", L"{\"worldName\":\"peek\",\"frameId\":" + jsonQuote(f[L"frameTree"][L"frame"][L"id"].text) + L"}", [v, run](bool ok2, const std::wstring& r2) { Json c; if (ok2 && Json::parse(toUtf8(r2), c)) Engine::cdp(v.Get(), L"", L"Runtime.evaluate", L"{\"contextId\":" + std::to_wstring((int)c[L"executionContextId"].number) + L",\"expression\":" + jsonQuote(run) + L"}"); }); });
}
// The user's own press on the strip of changes: the same command an agent would give, without its limits.
void Pilot::hears(const TabRef& t) {
    if (!t->view || !bound_.insert(t->id).second) return; std::weak_ptr<Tab> weak = t; ComPtr<ICoreWebView2DevToolsProtocolEventReceiver> r;
    if (SUCCEEDED(t->view->GetDevToolsProtocolEventReceiver(L"Runtime.bindingCalled", &r))) r->add_DevToolsProtocolEventReceived(Callback<ICoreWebView2DevToolsProtocolEventReceivedEventHandler>([this, weak](ICoreWebView2*, ICoreWebView2DevToolsProtocolEventReceivedEventArgs* a) { CoText x; a->get_ParameterObjectAsJson(&x); Json j; auto k = weak.lock(); if (k && Json::parse(toUtf8(x.str()), j) && j[L"name"].text == L"peekAgentSays") byHand(k, { L"keep", j[L"payload"].text == L"file" ? L"--file" : L"--site" }); return S_OK; }).Get(), nullptr);
    Engine::cdp(t->view.Get(), L"", L"Runtime.enable", L"{}"); Engine::cdp(t->view.Get(), L"", L"Runtime.addBinding", L"{\"name\":\"peekAgentSays\",\"executionContextName\":\"peek\"}");
}
