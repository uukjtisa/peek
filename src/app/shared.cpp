#include "app/move.h"
#include "app/shared.h"
#include "app/press.h"
#include "app/window.h"
#include "app/thumbs.h"
#include "app/file_types.h"
#include <functional>
#include <thread>
#include "ui/theme.h"
#include "app/version.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include <wtsapi32.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <algorithm>
#include <ctime>
#include <shellapi.h>
#include <shlwapi.h>


std::wstring param(const std::wstring& url, const std::wstring& name);
static std::wstring mb(ULONGLONG b) { return std::to_wstring(b >> 20) + L" MB"; }
std::wstring Shared::state() const {
    int tabs = 0, awake = 0, frozen = 0, ghosts = 0; for (auto& w : windows) w->countTabs(tabs, awake, frozen, ghosts);
    std::wstring s = L"Peek " PEEK_VERSION; typedef LONG(WINAPI * Ver)(OSVERSIONINFOW*); OSVERSIONINFOW v{ sizeof v };
    if (auto f = (Ver)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")) { f(&v); s += L" | Windows " + std::to_wstring(v.dwMajorVersion) + L"." + std::to_wstring(v.dwMinorVersion) + L"." + std::to_wstring(v.dwBuildNumber); }
    CoText engineVersion; if (engine.environment()) engine.environment()->get_BrowserVersionString(&engineVersion); s += L" | engine " + (engineVersion.p ? engineVersion.str() : L"not running");
    MEMORYSTATUSEX m{ sizeof m }; GlobalMemoryStatusEx(&m); s += L" | PC memory free " + mb(m.ullAvailPhys) + L" of " + mb(m.ullTotalPhys);
    s += L" | windows " + std::to_wstring(windows.size()) + L", tabs " + std::to_wstring(tabs) + L" (" + std::to_wstring(awake) + L" awake, " + std::to_wstring(frozen) + L" frozen, " + std::to_wstring(ghosts) + L" let go)" + L" | save memory " + (store.number.count(L"saver") && store.number.at(L"saver") == 1 ? L"on" : L"off");
    s += L" | extensions:"; for (auto& e : ext.all()) s += L" " + e.name + L" " + e.version + (e.missing ? L" (missing)" : e.enabled ? L"" : L" (off)") + L";";
    return s;
}
void Shared::failed(const std::string& kind, const std::wstring& title, const std::wstring& body, const std::wstring& detail) {
    logLine(Level::Fail, kind.c_str(), title + L" " + detail); note("state", state());
    ULONGLONG now = GetTickCount64(); auto& at = failedAt[kind]; if (at && now - at < 60000) return; at = now;
    if (last) card(last->hwnd(), title, body, { L"See log", L"Copy report", L"Open folder" }, [this](int i) {
        if (i == 0) openUrl(L"peek://log/", false); else if (i == 1) copyReport(logName(), false); else ShellExecuteW(nullptr, L"explore", logFolder().c_str(), nullptr, nullptr, SW_SHOWNORMAL); });
}
void Shared::copyReport(const std::wstring& run, bool names) {
    std::wstring all = toWide(logRead(run.empty() ? logName() : run)); if (!names) all = logMask(all);
    auto lines = split(all, L'\n'); size_t from = lines.size() > 1500 ? lines.size() - 1500 : 0; std::wstring t = L"Peek report\r\n" + state() + L"\r\n\r\n"; if (from) t += L"(the last 1500 lines)\r\n";
    for (size_t i = from; i < lines.size(); i++) t += lines[i] + (i + 1 < lines.size() ? L"\n" : L"");
    bool ok = false; if (last && OpenClipboard(last->hwnd())) { EmptyClipboard(); if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * 2)) { memcpy(GlobalLock(g), t.c_str(), (t.size() + 1) * 2); GlobalUnlock(g); ok = SetClipboardData(CF_UNICODETEXT, g) != nullptr; if (!ok) GlobalFree(g); } CloseClipboard(); }
    if (last) last->say(!ok ? L"The clipboard is busy. Try again." : names ? L"Report copied, with site names." : L"Report copied. Site names are hidden.");
}
void Shared::showLog(const std::wstring& run, const Tab* to) {
    auto runs = logRuns(); std::wstring n = std::find(runs.begin(), runs.end(), run) == runs.end() ? logName() : run, j = L"{\"name\":" + jsonQuote(n) + L",\"runs\":[";
    for (size_t i = 0; i < runs.size(); i++) j += (i ? L"," : L"") + jsonQuote(runs[i]);
    for (auto& w : windows) w->tellPages(j + L"],\"log\":" + jsonQuote(toWide(logRead(n))) + L"}", to);
}
bool Shared::begin(const std::wstring& cls, const std::wstring& folder, const std::vector<std::wstring>& urls, bool phone, const std::wstring& extension, bool under) {
    windowClass = cls; data = folder; step("process"); store.load(data); step("store"); icons.open(data + L"\\Icons"); step("icons"); { std::string z; if (readFile(data + L"\\zoom.txt", z)) zooms.read(toWide(z)); } { std::string s; Json j; if (readFile(data + L"\\home.json", s) && Json::parse(s, j)) searchWith((int)j[L"S"][L"eng"].number); } ext.askFirst(store.number[L"dlextask"] == 1); ext.door = ear.begin(data); step("ear"); ext.load(data); step("extensions"); if (!extension.empty()) pendingExt.push_back(extension);
    logStart(data + L"\\Logs"); note("peek", L"started " PEEK_VERSION); note("times", L"before this log: running after " + std::to_wstring(early.came) + L" ms, waited " + std::to_wstring(early.waited) + L" ms for the last Peek to end, files read by " + std::to_wstring(sinceLaunch()) + L" ms"); note("state", state());
    // The engine goes first. Everything below is done while it reads its own files, which takes longer than all of it together.
    Engine::ahead(data);   // not sooner: Peek's own few files would have to queue behind it, and the window with them
    startEngine(); for (ULONGLONG to = GetTickCount64() + 250; !engine.ready() && starting && GetTickCount64() < to;) { MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT); MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }
    if (engine.ready()) engine.early(); step("engine");
    wchar_t env[32]; if (GetEnvironmentVariableW(L"PEEK_TEST_SLEEP_MS", env, 32)) { sleepMs = _wtoi(env); dropMs = sleepMs * 2; }
    if (GetEnvironmentVariableW(L"PEEK_TEST_DROP_MS", env, 32)) dropMs = _wtoi(env);
    WNDCLASSW w{}; w.lpszClassName = windowClass.c_str(); w.lpfnWndProc = hubProc; w.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&w);
    hub = CreateWindowExW(WS_EX_TOOLWINDOW, windowClass.c_str(), L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, w.hInstance, this); if (!hub) return false;
    // The engine wakes while the window is being made. Its answer waits for the message loop, so the window is there by then.
    parts.begin(); step("parts"); importer.begin(); step("importer"); extras.begin(); step("extras"); priority.begin(); step("priority"); room.begin(); step("room"); priv.begin(); step("priv"); looks.begin(); step("looks"); shortcuts.begin(); step("shortcuts"); tools.begin(); step("tools"); updater.begin(); step("updater"); keeper.begin(); step("keeper"); shield.begin(); step("shield"); pilot.begin(); step("pilot"); WTSRegisterSessionNotification(hub, NOTIFY_FOR_THIS_SESSION); hookExtensions(); step("hooks"); chooseTheme(store.number[L"theme"]); refreshTheme(); auto session = store.session;
    if (store.number[L"startnew"] == 1) { for (auto& v : session) for (auto& p : v.tabs) if (!p.group && p.url != kHome) closed.push_back({ p }); session.clear(); for (auto& g : store.groups) g->open = false; }   // Ctrl+Shift+T still brings the tabs back, and groups stay saved
    { std::vector<Closed> before; for (auto& v : store.closedWindows()) if (!v.tabs.empty()) before.push_back({ {}, std::make_shared<SavedWindow>(v) }); closed.insert(closed.begin(), before.begin(), before.end()); }
    main = nullptr; Window* chief = nullptr;
    for (auto& v : session) if (!v.tabs.empty()) {
        RECT r{ v.x, v.y, v.x + v.w, v.y + v.h }; bool here = v.w > 200 && MonitorFromRect(&r, MONITOR_DEFAULTTONULL);
        if (Window* x = open(here ? &r : nullptr)) { x->fill(v); if (v.main || !chief) chief = x; if (v.max) SendMessageW(x->hwnd(), WM_SYSCOMMAND, SC_MAXIMIZE, 0); }
    }
    step("windows"); syncGroups(); if (windows.empty() && !open(nullptr)) return false;
    last = windows.back().get(); main = chief ? chief : last; Window* front = last;
    for (auto& u : urls) front = openUrl(u, false);
    // The very first start on this PC: which parts, and bringing things over. Only when nothing was asked for, and never for a folder of its own (tests).
    wchar_t test[4]; const bool own = lower(root) != lower(defaultRoot()) && !GetEnvironmentVariableW(L"PEEK_TEST_WELCOME", test, 4); if (store.number[L"welcomed"] != 1 && me == kMain && !own) { const bool fresh = session.empty() && store.session.empty() && store.recent.empty() && store.downloads.empty(); store.number[L"welcomed"] = 1; store.saveNumbers(); if (fresh && urls.empty()) front = openUrl(L"peek://welcome/", false); }
    if (std::string s; readFile(root + L"\\move-failed.txt", s)) { DeleteFileW((root + L"\\move-failed.txt").c_str()); last->after(2500, [this, why = toWide(s)] { if (last) last->say(L"Peek\u2019s folder stayed where it was. " + why); }); } else if (GetFileAttributesW((root + L"\\moved.txt").c_str()) != INVALID_FILE_ATTRIBUTES) last->after(GetEnvironmentVariableW(L"PEEK_TEST_QUIET", test, 4) ? 6000 : 60000, [this] { if (!waking) std::thread([r = root] { sweepMoved(r); }).detach(); });
    for (auto& x : windows) if (x.get() != front) x->start(false);
    if (phone) front->setPhone(true);
    front->start(!under); if (under) SetWindowPos(front->hwnd(), HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); last = front; SetTimer(hub, kUpdateTimer, 4000, nullptr); SetTimer(hub, kPulse, 10000, nullptr); optimizer.arm(); SetTimer(hub, kPulseSoon, 3000, nullptr); SetTimer(hub, kStateTimer, 5 * 60 * 1000, nullptr);
    if (engine.ready()) { last->engineReady(); for (auto& w : windows) if (w.get() != last) w->engineReady(); } step("show"); memory.begin(); step("memory");   // history can be long, so it is read behind the window, not in front of it
    // Each kind of file has its own icon since 0.10.9. Windows leaves types chosen before that on the web page icon, so say so once.
    if (refreshFileTypes() && me == kMain && store.number[L"iconsaid"] != 1) if (auto old = oldIconTypes(); !old.empty()) { store.number[L"iconsaid"] = 1; store.saveNumbers(); std::wstring list; for (auto& e : old) list += (list.empty() ? L"" : L", ") + e; last->after(5000, [this, list] {
        if (last) card(last->hwnd(), L"Files have their own icons now", L"Windows asks you to choose Peek once more for " + list + L". Until then they show the web page icon.", { L"Open Settings", L"Later" }, [this](int i) { closeCard(); if (i == 0) ShellExecuteW(nullptr, L"open", L"ms-settings:defaultapps?registeredAppUser=Peek", nullptr, nullptr, SW_SHOW); }, true); }); }
    if (logEndedBadly()) { optimizer.careful(); failed("last-run", L"Peek stopped unexpectedly last time", L"Your tabs are back. The log of that run may show why.", L"no goodbye in the run before this one"); }
    return true;
}
Window* Shared::open(const RECT* at, bool floating) { auto w = std::make_unique<Window>(*this); if (!w->create(at, floating)) return nullptr; windows.push_back(std::move(w)); auto* n = windows.back().get(); if (!floating) { if (!main) main = n; for (auto& o : windows) o->refresh(); } return n; }
bool Shared::translate(MSG& m) { for (auto& w : windows) if (w->translate(m)) return true; return false; }
static void CALLBACK renamed(HWINEVENTHOOK, DWORD, HWND h, LONG object, LONG, DWORD, DWORD) {
    if (object != OBJID_WINDOW || !h) return; wchar_t t[300]; if (!GetWindowTextW(h, t, 300)) return;
    if (GetAncestor(h, GA_ROOT) == h && wcsstr(t, L"peek.invalid")) { ShowWindow(h, SW_HIDE); PostMessageW(h, WM_CLOSE, 0, 0); note("engine", L"closed a window of the engine's own"); return; }   // nobody should ever see one
    if (wcsncmp(t, L"DevTools - ", 11)) return;
    SetWindowTextW(h, (std::wstring(L"Developer tools - ") + (t + 11)).c_str()); static HICON icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1)); if (icon) { PostMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)icon); PostMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)icon); }
}
void Shared::nameDevTools(ICoreWebView2* v) {
    static UINT32 watched = 0; UINT32 pid = 0; if (FAILED(v->get_BrowserProcessId(&pid)) || pid == watched) return; watched = pid; static HWINEVENTHOOK hook = nullptr, shows = nullptr; if (hook) UnhookWinEvent(hook); if (shows) UnhookWinEvent(shows);
    shows = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, nullptr, renamed, pid, 0, WINEVENT_OUTOFCONTEXT);
    hook = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, nullptr, renamed, pid, 0, WINEVENT_OUTOFCONTEXT);
}
void Shared::startEngine() {
    if (starting) return; starting = true;
    { auto f = data + L"\\Profile\\EBWebView\\Default\\Preferences"; std::string p; if (readFile(f, p) && quietDevTools(p)) writeFile(f, p); }   // before the engine reads it
    ULONGLONG from = GetTickCount64(); note("engine", L"starting");
    engine.start(data + L"\\Profile", ext.clickless(), [this, from](HRESULT hr) {
        starting = false; wchar_t code[64]; swprintf_s(code, L"%s after %llu ms (%08lX)", SUCCEEDED(hr) ? L"ready" : L"did not start", GetTickCount64() - from, (unsigned long)hr); logLine(SUCCEEDED(hr) ? Level::Info : Level::Fail, "engine", code);
        if (SUCCEEDED(hr)) { ComPtr<ICoreWebView2Environment5> e5; if (SUCCEEDED(engine.environment()->QueryInterface(IID_PPV_ARGS(&e5)))) e5->add_BrowserProcessExited(Callback<ICoreWebView2BrowserProcessExitedEventHandler>([](ICoreWebView2Environment*, ICoreWebView2BrowserProcessExitedEventArgs* a) {
            COREWEBVIEW2_BROWSER_PROCESS_EXIT_KIND k; UINT32 pid = 0; a->get_BrowserProcessExitKind(&k); a->get_BrowserProcessId(&pid); note("engine", L"process " + std::to_wstring(pid) + (k == COREWEBVIEW2_BROWSER_PROCESS_EXIT_KIND_NORMAL ? L" ended normally" : L" ended by a failure")); return S_OK; }).Get(), nullptr); }
        if (FAILED(hr)) { MessageBoxW(last ? last->hwnd() : nullptr, L"Peek needs the Microsoft Edge WebView2 Runtime, and it didn't start.\n\nInstall or repair it from microsoft.com/edge/webview2.", L"Peek", MB_ICONERROR); return; }
        if (last) last->engineReady(); for (auto& w : windows) if (w.get() != last) w->engineReady();
    }, store.number[L"dlsplit"] == 1);
}
void Shared::attachExtensions(ICoreWebView2* v) { if (ext.attached()) return; ext.attach(hub, &engine, v); ext.saveTo(downloadFolder()); if (store.number[L"theme"]) applyTheme(); for (auto& f : pendingExt) ext.add(f, true); pendingExt.clear();
    if (guest()) { std::string t; if (readFile(root + L"\\guest-extensions.txt", t)) for (auto& f : split(toWide(t), L'\n')) if (!f.empty() && GetFileAttributesW((f + L"\\manifest.json").c_str()) != INVALID_FILE_ATTRIBUTES) ext.add(f, false); } }
void Shared::hookExtensions() {
    ext.changed = [this] { refreshAll(); }; ext.say = [this](const std::wstring& t) { if (last) last->say(t); }; ext.open = [this](const std::wstring& u) { if (last) last->addTab(u, L"", true); };
    ext.blockerReady = [this](bool first) { shield.engineReady(first); };
}
// Gets the ad blocker on the first run, then checks the store every two days. Its filter lists
// come with its updates, so an old copy would slowly stop blocking.
void Shared::lookForUpdates(bool now) {
    auto& n = store.number; if (GetEnvironmentVariableW(L"PEEK_TEST_NO_BLOCKER", nullptr, 0)) return;
    // RedDot comes inside Peek. A copy the user loaded from a folder of their own is left alone, and so is their choice to remove it.
    redDot();
    if (ext.find(kBlocker) < 0 && n[L"blocker"] != 2) { ext.fetchFromStore(hub, kStoreDone, kBlocker); return; }   // 2: the user removed it
    int today = (int)(time(nullptr) / 86400); if (!now && today - n[L"checked"] < 2) return; n[L"checked"] = today; store.saveNumbers();
    for (auto& e : ext.all()) if (ext.fromStore(e) && e.enabled && e.id != kRedDot) ext.fetchFromStore(hub, kStoreDone, e.id, e.version);
}
Window* Shared::openUrl(const std::wstring& url, bool reload, bool outside) {
    // Peek's own pages are one place with one sidebar: from any of them the next one opens right there. A new tab isn't one of them, and stays.
    if (!outside && last && last->count() && startsWith(url, L"peek://")) if (auto t = last->current(); !t->secret && startsWith(t->url, L"peek://")) { if (t->url != url) last->navigate(t, url); return last; }
    if (last && last->show(url, reload)) return last;
    for (auto& w : windows) if (w.get() != last && w->show(url, reload)) { last = w.get(); if (IsWindowVisible(last->hwnd())) last->raise(); return last; }
    if (last) last->open(url);
    return last;
}
void Shared::receive(const std::wstring& m) {
    note("command", L"from a terminal or another program");
    bool reload = false, phone = false; Window* at = last;
    for (auto& l : split(m, L'\n')) {
        if (l == L"profiles") { peopleChanged(false); return; } if (l == L"agents") { pilot.changed(); return; } if (l == L"quit") { PostMessageW(hub, kLater, 0, (LPARAM) new std::function<void()>([this] { downloads = 0; quit(); })); return; }
        if (l == L"reload") reload = true; else if (l == L"phone") phone = true;
        else if (startsWith(l, L"open ")) at = openUrl(l.substr(5), reload, true);
        else if (startsWith(l, L"ext ")) { if (Extras::ours(l.substr(4))) { if (last) Extras::refuse(last); } else if (ext.attached()) ext.add(l.substr(4), true); else pendingExt.push_back(l.substr(4)); }
    }
    if (at) { if (phone) at->setPhone(true); at->raise(); }
}
void Shared::refreshAll() { for (auto& w : windows) w->refresh(); tellPages(); }
void Shared::redDot() {
    int i = ext.find(kRedDot); if (redDotAsked || store.number[L"reddot"] == 2 || !parts.wanted(L"reddot") || (i >= 0 && (!ext.fromStore(ext.all()[i]) || ext.all()[i].version == kRedDotVersion))) return; redDotAsked = true;
    parts.get(L"reddot", [this, i](bool ok) { if (ok) ext.fetchBuiltIn(hub, kStoreDone, kRedDot, parts.read(L"reddot", "reddot.zip"), i >= 0); else redDotAsked = false; });
}
void Shared::tellParts() { std::wstring j; for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && (startsWith(t->url, L"peek://settings") || startsWith(t->url, L"peek://welcome") || startsWith(t->url, L"peek://games") || startsWith(t->url, L"peek://welcome"))) { if (j.empty()) j = L"{\"parts\":" + parts.json() + L"}"; t->view->PostWebMessageAsJson(j.c_str()); } }
void Shared::tellUpdate() { auto j = L"{\"update\":" + updater.json() + L"}"; for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && (t->home == 2 || startsWith(t->url, L"peek://about"))) t->view->PostWebMessageAsJson(j.c_str()); }
void Shared::quit() { if (!last) return; saveAll(); quitting = true; PostMessageW(last->hwnd(), WM_CLOSE, 0, 0); }
std::wstring Shared::homeState(bool) const {
    std::string saved; readFile(data + L"\\home.json", saved); std::wstring j = L"{\"customize\":" + std::wstring(customize ? L"true" : L"false") + L",\"engine\":" + std::to_wstring(wantEngine) + L",\"state\":" + jsonQuote(toWide(saved)) + L",\"google\":" + google.json() + L",\"update\":" + updater.json() + L",\"version\":\"" PEEK_VERSION L"\",\"recent\":["; bool first = true; int n = 0;
    for (auto& p : store.recent) { if (n++ == 50) break; j += (first ? L"[" : L",[") + jsonQuote(p.title) + L"," + jsonQuote(p.url) + L"]"; first = false; }
    j += L"],\"marks\":" + memory.homeMarks() + L",\"groups\":["; first = true; for (auto& g : store.groups) if (!g->open) { j += (first ? L"[" : L",[") + std::to_wstring(g->id) + L"," + jsonQuote(g->name) + L"," + std::to_wstring(g->color) + L"," + std::to_wstring(g->tabs.size()) + L"]"; first = false; }
    std::string add; readFile(data + L"\\home-add.txt", add); j += L"],\"add\":["; first = true; for (auto& l : split(toWide(add), L'\n')) { auto f = split(l, L'\t'); if (f.size() < 2) continue; j += (first ? L"[" : L",[") + jsonQuote(f[1]) + L"," + jsonQuote(f[0]) + L"]"; first = false; }
    return j + L"]}";
}
// The view picked in the introduction, before a home screen was ever shown
void Shared::homeLook(const std::wstring& id) {
    auto f = split(id, L'|'); static const wchar_t* const skies[] = { L"aurora", L"hole", L"space", L"sea", L"forest", L"sakura", L"mistlake", L"none" }; static const wchar_t* const styles[] = { L"peek", L"dock", L"task", L"phone", L"focus", L"orbit", L"term" };
    if (f.size() != 2 || std::find(std::begin(skies), std::end(skies), f[0]) == std::end(skies) || std::find(std::begin(styles), std::end(styles), f[1]) == std::end(styles)) return;
    std::string t; Json j; auto file = data + L"\\home.json"; if (!readFile(file, t) || !Json::parse(t, j) || j.kind != Json::Object) { j = Json{}; j.kind = Json::Object; } auto& s = j.fields[L"S"]; s.kind = Json::Object;
    auto put = [&](const wchar_t* k, const std::wstring& v) { auto& x = s.fields[k]; x = Json{}; x.kind = Json::String; x.text = v; }; put(L"sky", f[0]); put(L"style", f[1]); writeFile(file, toUtf8(jsonText(j))); tellHome();
}
void Shared::tellHome() { extras.changed(); auto j = L"{\"home\":" + homeState(false) + L"}"; for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && t->home == 2) t->view->PostWebMessageAsJson(j.c_str()); }
void Shared::addToHome(const std::wstring& title, const std::wstring& url) {   // the home screen keeps its own list; this waits until one is open
    std::string s; auto f = data + L"\\home-add.txt"; readFile(f, s); std::wstring t = title; for (auto& c : t) if (c < 32) c = L' '; writeFile(f, s + toUtf8(url + L"\t" + t + L"\n")); tellHome();
}
bool Shared::pageShortcut(const std::wstring& name, const std::wstring& url) {
    if (url.find(L'"') != std::wstring::npos) return false; auto args = people.many() && !guest() ? profileArgs(root, me) + L" " : L"";
    return makeShortcut(desktopFolder(), { name.empty() ? shortAddress(url) : name, args + L"\"" + url + L"\"", icons.shortcutIcon(url), name.substr(0, 80) + L" in Peek" });
}
bool Shared::opensDark() const {
    static ULONGLONG at = 0; static bool was = false; if (at && GetTickCount64() - at < 1500) return was; at = GetTickCount64(); was = false; std::string t; Json j; if (!readFile(data + L"\\home.json", t) || !Json::parse(t, j)) return false; auto& s = j[L"S"]; auto& sky = s[L"sky"].text; BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0);
    auto& on = s[L"intro"][L"on"]; was = moves && !sky.empty() && sky != L"none" && sky != L"aurora" && sky != L"own" && !(s[L"move"].kind == Json::Bool && !s[L"move"].flag) && !(on.kind == Json::Bool && !on.flag); return was;
}
std::wstring Shared::startFile() const { return data + (theme().dark ? L"\\start-dark.jpg" : L"\\start-light.jpg"); }
void Shared::forgetStart() { for (auto f : { L"\\start-dark.jpg", L"\\start-light.jpg" }) DeleteFileW((data + f).c_str()); }   // it can show recent pages
void Shared::googleChanged() { tellHome(); tellSettings(); }
void Shared::updateAsked(const std::wstring& what) {   // from the home screen or the About page
    if (what == L"restart") updater.restart(); else if (what == L"skip") updater.skip(); else if (startsWith(what, L"rest ")) updater.rest(std::clamp(_wtoi(what.c_str() + 5), 1, 720)); else if (what == L"look") updater.look(true);
    else if (what == L"auto-on" || what == L"auto-off") updater.turn(what == L"auto-on"); else if (what == L"news") { Json j; if (Json::parse(toUtf8(updater.json()), j) && !j[L"page"].text.empty()) openUrl(j[L"page"].text, false); } else if (what == L"hello") tellUpdate();
}
void Shared::homeAsked(Tab* from, const std::wstring& what, const std::wstring& id) {
    Window* w = from->win;
    if ((what == L"open" || what == L"type" || what == L"tab") && startsWith(id, L"peek://run/")) { shortcuts.start(w, _wtoi(id.c_str() + 11)); return; }   // a button of the user's own
    if (what == L"save") { wantEngine = -1; w->pictureSoon();
        if (id.size() > 400000) return; saveLater(data + L"\\home.json", toUtf8(id)); extras.changed(); DeleteFileW((data + L"\\home-add.txt").c_str()); Json j; if (Json::parse(toUtf8(id), j)) searchWith((int)j[L"S"][L"eng"].number);
        auto now = L"{\"home\":" + homeState(false) + L"}"; for (auto& k : windows) for (int i = 0; i < k->count(); i++) if (auto t = k->tab(i); t.get() != from && t->view && t->home == 2) t->view->PostWebMessageAsJson(now.c_str());
    }
    else if (what == L"hello") google.check(), from->view->PostWebMessageAsJson((L"{\"home\":" + homeState(false) + L"}").c_str());
    else if (what == L"open" || what == L"type") { auto u = toUrl(id); if (u.empty()) return; if (what == L"open" && startsWith(u, L"peek://")) openUrl(u, false); else w->navigate(w->tab(w->indexOf(from)), u); }
    else if (what == L"tab") { auto u = toUrl(id); if (!u.empty()) w->addTab(u, L"", false, w->indexOf(from) + 1); }
    else if (what == L"customized") customize = false; else if (what == L"clear") { forgetStart(); w->pictureSoon(); store.recent.clear(); saveAll(); tellHome(); }
    else if (what == L"unrecent") { forgetStart(); w->pictureSoon(); auto& all = store.recent; all.erase(std::remove_if(all.begin(), all.end(), [&](auto& p) { return p.url == id; }), all.end()); saveAll(); tellHome(); }
    else if (what == L"update") updateAsked(id); else if (what == L"own-add") w->after(0, [this] { ownPick(); }); else if (what == L"own-del") ownDrop(id);
    else if (what == L"group") openGroup(_wtoi(id.c_str()));
    else if (what == L"shortcut") { size_t n = id.find(L'\n'); if (n == std::wstring::npos) return; auto u = toUrl(id.substr(n + 1)); if (!u.empty() && !pageShortcut(id.substr(0, n), u)) w->say(L"The shortcut couldn't be made."); }
}
void Shared::firstPage(const wchar_t* what) { if (came) return; came = true; note("times", std::wstring(what) + L" after " + std::to_wstring(sinceLaunch()) + L" ms"); step("page"); note("times", L"steps: " + steps()); }
void Shared::tellMonitor(const std::wstring& j) { for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && startsWith(t->url, L"peek://monitoring")) t->view->PostWebMessageAsJson(j.c_str()); }
std::wstring Shared::downloadFolder() const {
    std::string f; if (readFile(data + L"\\download-folder.txt", f)) { auto w = trim(toWide(f)); if (GetFileAttributesW(w.c_str()) != INVALID_FILE_ATTRIBUTES) return w; }   // a folder that is gone falls back to Downloads
    PWSTR p = nullptr; SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &p); std::wstring w = p ? p : L""; CoTaskMemFree(p); return w;
}
void Shared::downloadAsked(const std::wstring& what) {
    auto& n = store.number;
    if (what == L"ask" || what == L"folder") { n[L"dlask"] = what == L"ask"; store.saveNumbers(); }
    else if (what == L"ext-own" || what == L"ext-ask") { n[L"dlextask"] = what == L"ext-ask"; store.saveNumbers(); ext.askFirst(what == L"ext-ask");
        if (last) last->after(2000, [this] { for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && startsWith(t->url, L"chrome-extension://") && t->url.find(kBlocker) == std::wstring::npos) t->view->Navigate(t->url.c_str()); }); }   // their open pages belonged to the copy that was just replaced
    else if (what == L"pics" || what == L"nopics") { n[L"dlnopics"] = what == L"nopics"; store.saveNumbers(); } else if (what == L"cards" || what == L"list") { n[L"dlcards"] = what == L"cards"; store.saveNumbers(); }
    else if (what == L"pick") {
        ComPtr<IFileOpenDialog> d; ComPtr<IShellItem> now, got; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return; DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); d->SetTitle(L"Save downloads in");
        if (SUCCEEDED(SHCreateItemFromParsingName(downloadFolder().c_str(), nullptr, IID_PPV_ARGS(&now)))) d->SetFolder(now.Get()); if (FAILED(d->Show(last ? last->hwnd() : nullptr)) || FAILED(d->GetResult(&got))) return;
        CoText path; if (FAILED(got->GetDisplayName(SIGDN_FILESYSPATH, &path)) || path.str().empty()) return; writeFile(data + L"\\download-folder.txt", toUtf8(path.str())); n[L"dlask"] = 0; store.saveNumbers(); ext.saveTo(path.str()); }
    tellPages();
}
// A download an extension started. The engine tells Peek only about those a page starts, so the bridge in each extension does it.
void Shared::savedBy(const std::wstring& news, bool secret) {
    auto path = param(news, L"p"), how = param(news, L"s"); if (path.size() < 4 || path.size() > 1000 || path[1] != L':') return; int state = how == L"complete" ? 1 : how == L"in_progress" ? 0 : 2; auto& all = store.downloads;
    auto k = std::find_if(all.begin(), all.end(), [&](auto& d) { return lower(d->path) == lower(path); }); if (k == all.end()) k = all.insert(all.begin(), std::make_shared<Saved>(Saved{ path, state, {}, time(nullptr), secret })); else if ((*k)->state != 1 || state == 1) (*k)->state = state; else return;
    // Never the tab in front: an extension may write its file long after its page was left. RedDot says where it started (keptBy).
    (*k)->cameFrom(L"link", param(news, L"r")); (*k)->cameFrom(L"file", param(news, L"u")); (*k)->cameFrom(L"file", param(news, L"f"));
    if (state) store.saveDownloads(); tellPages();
}
// RedDot's own record of a file it saved: the page it came from, and files it wrote straight into a folder picked in its settings, which are never browser downloads.
// Gets a file again from the address it came from. A tab behind the others opens it, so the site sees the logins it saw the first time.
void Shared::fetchAgain(const std::wstring& path) {
    for (auto& d : store.downloads) if (d->path == path && last) for (auto& f : d->from) if (f.kind == L"file") { againUrl = f.url; againFrom = d->from; auto t = last->addTab(f.url, path.substr(path.find_last_of(L'\\') + 1), false); t->again = true; last->ensureView(t); last->say(L"Downloading it again\u2026"); return; }
}
static int minuteOf(long long at) { return (int)(at / 60); }
void Shared::keptBy(const std::wstring& news, bool secret) { keep(param(news, L"p"), param(news, L"l"), param(news, L"d") == L"1", 0, secret); if (!secret) { store.number[L"heardto"] = minuteOf(time(nullptr)); store.saveNumbers(); } store.saveDownloads(); tellPages(); }
// `at` 0: it was saved just now. Otherwise it is older news, and only a file that is really there counts.
void Shared::keep(std::wstring path, const std::wstring& link, bool folder, long long at, bool secret) {
    std::replace(path.begin(), path.end(), L'/', L'\\'); if (path.size() < 2 || path.size() > 1000 || path.find(L"..\\") != std::wstring::npos) return; for (wchar_t c : path) if (c < 32) return;
    auto& all = store.downloads; bool whole = path[1] == L':'; if (!folder && !whole) return;
    if (!whole) {   // an extension only learns the folder's name, so look where such folders usually are
        auto exists = [](const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }; std::vector<std::wstring> roots = { downloadFolder() }; size_t cut = path.find(L'\\'); auto label = lower(path.substr(0, cut)), rest = cut == std::wstring::npos ? path : path.substr(cut + 1);
        for (auto* id : { &FOLDERID_Downloads, &FOLDERID_Desktop, &FOLDERID_Videos, &FOLDERID_Pictures, &FOLDERID_Music, &FOLDERID_Documents, &FOLDERID_Profile }) { PWSTR p = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(*id, 0, nullptr, &p))) roots.push_back(p); CoTaskMemFree(p); }
        for (auto& r : roots) { if (exists(r + L"\\" + path)) { path = r + L"\\" + path; break; } if (lower(r.substr(r.find_last_of(L'\\') + 1)) == label && exists(r + L"\\" + rest)) { path = r + L"\\" + rest; break; } } }
    auto k = std::find_if(all.begin(), all.end(), [&](auto& d) { return lower(d->path) == lower(path); });
    if (k == all.end()) { if (at && (path[1] != L':' || GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)) return; k = all.insert(all.begin(), std::make_shared<Saved>(Saved{ path, path[1] == L':' ? 1 : 3, {}, at ? at : time(nullptr), secret })); }
    (*k)->cameFrom(L"video", link);
}
// RedDot tells its own list once after the engine starts. Whatever is newer than the last thing Peek heard was missed; anything older was heard, and may have been taken off the list by hand.
void Shared::missedBy(const std::string& list, bool secret) {
    Json j; if (secret || !Json::parse(list, j) || j.kind != Json::Array) return; auto had = store.downloads.size(); auto known = store.number.find(L"heardto"); const long long now = time(nullptr), since = known == store.number.end() ? now - 3 * 86400 : known->second * 60ll;
    for (auto i = j.items.rbegin(); i != j.items.rend(); ++i) { long long at = (long long)((*i)[L"t"].number / 1000); if (at > since && at <= now + 60) keep((*i)[L"p"].text, (*i)[L"l"].text, (*i)[L"d"].number == 1, at, false); }
    store.number[L"heardto"] = minuteOf(now); store.saveNumbers(); if (store.downloads.size() == had) return; note("extension", L"RedDot had " + std::to_wstring(store.downloads.size() - had) + L" files Peek didn't know about");
    std::stable_sort(store.downloads.begin(), store.downloads.end(), [](auto& a, auto& b) { return (a->state == 0) != (b->state == 0) ? a->state == 0 : a->at > b->at; }); store.saveDownloads(); tellPages();
}
void Shared::fetchesNow(const std::string& list, bool secret) {
    Json j; if (!Json::parse(list, j) || j.kind != Json::Array) return; auto& now = fetching[secret]; std::map<int, Fetching> next;
    for (auto& x : j.items) { int id = (int)x[L"i"].number; auto was = now.find(id); TabRef tab = was == now.end() ? nullptr : was->second.tab.lock();   // once found it stays that tab, also when it goes to another page
        if (!tab || !tab->win) { tab = nullptr; for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); (t->room != 0) == secret && samePage(t->url, x[L"u"].text) && (!tab || t->turn > tab->turn)) tab = t; }
        if (tab && tab->suspended && !(store.number.count(L"nofetchguard") && store.number.at(L"nofetchguard") == 1)) if (ComPtr<ICoreWebView2_3> v3; tab->view && SUCCEEDED(tab->view.As(&v3)) && SUCCEEDED(v3->Resume())) { tab->suspended = false; tab->seen = GetTickCount64(); if (tab->win) tab->win->refresh(); note("tab", L"tab " + std::to_wstring(tab->id) + L" woken, RedDot is downloading on it"); }
        if (tab) next[id] = { tab, x[L"n"].text, GetTickCount64() }; }
    if (next.size() != now.size()) note("extension", L"RedDot is downloading on " + std::to_wstring(next.size()) + (next.size() == 1 ? L" tab" : L" tabs")); now = std::move(next);
}
bool Shared::sounds(const Tab& t) { ComPtr<ICoreWebView2_8> v; BOOL loud = FALSE; return t.view && SUCCEEDED(t.view.As(&v)) && SUCCEEDED(v->get_IsDocumentPlayingAudio(&loud)) && loud; }
Hold Shared::hold(const Tab& t) const {
    if (t.loading || t.creating) return Hold::Loading; if (t.leaving) return Hold::Leaving; if (fetchesOn(t)) return Hold::Fetching; if (auto c = t.child.lock(); c && c->win && c->win->floating()) return Hold::Player;
    if (sounds(t)) return Hold::Sound; if (pilot.busyWith(&t)) return Hold::Agent; if (t.gaming) return Hold::Game; return priority.on(t) ? Hold::Priority : Hold::None;
}
bool Shared::stays(const Tab& t) { return t.pinned || t.secret || isLocalSite(t.url); }   // may be frozen, never let go by itself: pinned, private, or served by this PC, whose server may end with its last page
std::wstring typedScript(bool searchToo) {
    return std::wstring(L"(()=>{const no=['hidden','checkbox','radio','submit','button','reset','range','color'") + (searchToo ? L"" : L",'search'") + L"],go=r=>{for(const e of r.querySelectorAll('*')){if(e.shadowRoot&&go(e.shadowRoot))return true;const n=e.localName;if(n=='input'||n=='textarea'){if(!no.includes(e.type)&&e.value!==e.defaultValue)return true}else if(e.hasAttribute('contenteditable')&&e.getAttribute('contenteditable')!='false'&&e.textContent.trim())return true}return false};return go(document)})()";
}
const wchar_t* holdSays(Hold h) {
    switch (h) {
    case Hold::None: case Hold::Leaving: break; case Hold::Loading: return L"That tab is still loading, so it stays."; case Hold::Fetching: return L"RedDot is downloading on that tab, so it stays."; case Hold::Player: return L"Its floating player is open, so it stays.";
    case Hold::Sound: return L"That tab is playing sound, so it stays."; case Hold::Priority: return L"That is a priority tab, so it stays."; case Hold::Agent: return L"An agent is working in that tab, so it stays."; case Hold::Game: return L"A game is being played in that tab, so it stays."; }
    return L"";
}
const std::wstring* Shared::fetchesOn(const Tab& t) const {
    if (auto off = store.number.find(L"nofetchguard"); off != store.number.end() && off->second == 1) return nullptr;
    for (auto& all : fetching) for (auto& [id, f] : all) if (GetTickCount64() - f.at < 3600000) if (auto k = f.tab.lock(); k.get() == &t) return &f.name; return nullptr;
}
// Size, and when: written down since 0.10.8, for older ones the file's own time.
static std::wstring facts(const Saved& d) {
    WIN32_FILE_ATTRIBUTE_DATA f; unsigned long long size = 0; long long at = d.at;
    if (d.state != 0 && GetFileAttributesExW(d.path.c_str(), GetFileExInfoStandard, &f)) { size = (unsigned long long)f.nFileSizeHigh << 32 | f.nFileSizeLow; if (!at) at = (long long)((((unsigned long long)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime) - 116444736000000000ull) / 10000000); }
    return L",\"size\":" + std::to_wstring(size) + L",\"at\":" + std::to_wstring(at);
}
// What the page about one extension needs.
std::wstring Shared::extensionMore(const Extension& e) const {
    auto yes = [](bool b) { return b ? L"true" : L"false"; }; auto& a = ext.how(e); std::wstring o = L",\"mode\":" + std::to_wstring((int)a.mode) + L",\"sites\":["; for (size_t i = 0; i < a.sites.size(); i++) o += (i ? L"," : L"") + jsonQuote(a.sites[i]);
    o += L"],\"files\":" + std::wstring(yes(a.files)) + L",\"guest\":" + yes(a.guest) + L",\"priv\":" + yes(a.priv || e.id == kRedDot) + L",\"key\":" + jsonQuote(ext.shortcutOf(e)) + L",\"button\":" + yes(e.button) + L",\"pinned\":" + yes(e.pinned) + L",\"popup\":" + yes(!e.popup.empty()) + L",\"trouble\":" + jsonQuote(e.trouble) + L",\"asks\":["; for (size_t i = 0; i < e.asks.size(); i++) o += (i ? L"," : L"") + jsonQuote(e.asks[i]); return o + L"]";
}
// Is that file gone? A drive on the network is never asked: a sleeping phone would hold up the whole window.
bool missing(const std::wstring& path) { if (path.size() > 2 && path[1] == L':') { wchar_t root[] = { path[0], L':', L'\\', 0 }; if (GetDriveTypeW(root) == DRIVE_REMOTE) return false; } else if (startsWith(path, L"\\\\")) return false; return GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES; }
int Shared::bringDownloads(std::vector<Saved> more) {
    std::set<std::wstring> have; for (auto& d : store.downloads) have.insert(lower(d->path)); int n = 0; for (auto& d : more) if (have.insert(lower(d.path)).second) { store.downloads.push_back(std::make_shared<Saved>(std::move(d))); n++; }
    std::stable_sort(store.downloads.begin(), store.downloads.end(), [](auto& a, auto& b) { return (a->state == 0) != (b->state == 0) ? a->state == 0 : a->at > b->at; }); if (n) { store.saveDownloads(); tellPages(); } return n;
}
void Shared::tellPages(const Tab* only) {
    std::wstring j = L"{\"extensions\":["; bool first = true; auto yes = [](bool b) { return b ? L"true" : L"false"; };
    for (auto& e : ext.all()) { j += first ? L"{" : L",{"; first = false; j += L"\"id\":" + jsonQuote(e.id) + L",\"name\":" + jsonQuote(e.name) + L",\"version\":" + jsonQuote(e.version) + L",\"about\":" + jsonQuote(e.about) + L",\"access\":" + jsonQuote(e.access) + L",\"folder\":" + jsonQuote(e.folder) + L",\"on\":" + yes(e.enabled) + L",\"missing\":" + yes(e.missing) + L",\"store\":" + yes(ext.fromStore(e)) + L",\"icon\":" + yes(e.icon != nullptr) + extensionMore(e) + L",\"options\":" + yes(!e.options.empty()) + L"}"; }
    j += L"],\"downloads\":["; first = true;
    int shown = 0, more = 0; auto words = lower(dlWords);   // a long list comes in pieces, newest first; a search goes through all of it
    for (auto& d : store.downloads) { if (!words.empty() && lower(d->path).find(words) == std::wstring::npos && std::none_of(d->from.begin(), d->from.end(), [&](auto& f) { return lower(f.url).find(words) != std::wstring::npos; })) continue; if (++shown > dlShown) { more++; continue; }
        const wchar_t* s = d->state == 0 ? L"running" : d->state == 2 ? L"stopped" : d->state == 3 ? L"kept" : missing(d->path) ? L"gone" : L"done"; j += first ? L"{" : L",{"; first = false; j += L"\"path\":" + jsonQuote(d->path) + L",\"state\":\"" + s + L"\",\"shows\":" + yes(canShow(d->path)) + facts(*d) + L",\"from\":["; for (size_t i = 0; i < d->from.size(); i++) j += (i ? L",[" : L"[") + jsonQuote(d->from[i].kind) + L"," + jsonQuote(d->from[i].url) + L"]"; j += L"]}"; }
    ULARGE_INTEGER free{}, all{}; std::wstring space = GetDiskFreeSpaceExW(downloadFolder().c_str(), &free, &all, nullptr) ? L",\"free\":" + std::to_wstring(free.QuadPart) + L",\"all\":" + std::to_wstring(all.QuadPart) : L"";
    j += L"],\"dl\":{\"ask\":" + std::wstring(yes(store.number[L"dlask"] == 1)) + L",\"ext\":" + yes(store.number[L"dlextask"] == 1) + L",\"folder\":" + jsonQuote(downloadFolder()) + L",\"pics\":" + yes(store.number[L"dlnopics"] != 1) + L",\"cards\":" + yes(store.number[L"dlcards"] == 1) + space + L"},\"more\":" + std::to_wstring(more) + L"}";
    for (auto& w : windows) w->tellPages(j, only);
}
void Shared::tellGames(const TabRef& t) { auto j = L"{\"back\":" + std::to_wstring(t->id) + L",\"name\":" + jsonQuote(hostOf(t->url)) + L"}"; for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto k = w->tab(i); k->view && startsWith(k->url, L"peek://games")) k->view->PostWebMessageAsJson(j.c_str()); }
Engine& Shared::engineFor(const Tab& t) { return t.room ? room.engine : engine; }
Extensions& Shared::extFor(const Tab& t) { return t.room ? room.ext : ext; }
void Shared::serve(ICoreWebView2WebResourceRequestedEventArgs* a, ComPtr<ICoreWebView2Environment> env) {
    ComPtr<ICoreWebView2WebResourceRequest> r; CoText u; a->get_Request(&r); r->get_Uri(&u); std::wstring url = u.str().substr(0, u.str().find_first_of(L"?#")), type = L"text/html; charset=utf-8"; int id = 0; std::string body;
    if (url == L"peek://extensions/") id = 10; else if (url == L"peek://teach/") id = 122; else if (url == L"peek://downloads/") id = 11; else if (url == L"peek://log/") id = 13; else if (url == L"peek://monitoring/") id = 14; else if (url == L"peek://home/") id = 15; else if (url == L"peek://about/") id = 17; else if (url == L"peek://accounts/") id = 19; else if (url == L"peek://shield/") id = 20; else if (url == L"peek://settings/") id = 21; else if (url == L"peek://agents/") id = 25; else if (url == L"peek://call/") id = 107; else if (url == L"peek://history/") id = 28; else if (url == L"peek://bookmarks/") id = 29; else if (url == L"peek://private/") id = 30; else if (url == L"peek://shortcuts/") id = 113; else if (url == L"peek://split/") id = 31; else if (url == L"peek://games/") id = 88; else if (url == L"peek://import/") id = 91; else if (url == L"peek://welcome/") id = 92; else if (url == L"peek://extras/") id = 100; else if (url == L"peek://ambient/") id = 15; else if (url == L"peek://about/Fraunces.ttf") { id = 18; type = L"font/ttf"; }
    else if (url == L"peek://home/icon" || url == L"peek://downloads/icon" || url == L"peek://history/icon" || url == L"peek://bookmarks/icon" || url == L"peek://split/icon" || url == L"peek://shortcuts/icon") { wchar_t d[4096]; DWORD n = 4096; std::wstring full = u.str(), q = full.substr((std::min)(full.size(), url.size() + 1)); if (q.size() < 4000 && SUCCEEDED(UrlUnescapeW(q.data(), d, &n, URL_UNESCAPE_AS_UTF8))) body = icons.png(toUrl(d)); type = L"image/png"; } else if (startsWith(url, L"peek://") && url.size() > 9 && url.compare(url.size() - 9, 9, L"/page.css") == 0) { id = 12; type = L"text/css"; } else if (startsWith(url, L"peek://") && url.size() > 7 && url.compare(url.size() - 7, 7, L"/nav.js") == 0) { id = 24; type = L"text/javascript; charset=utf-8"; }
    else if (startsWith(url, L"peek://extensions/icon/")) { int i = ext.find(url.substr(23)); if (i >= 0) readFile(ext.all()[i].iconFile, body); type = L"image/png"; }
    if (url == L"peek://downloads/pic" || url == L"peek://downloads/long") {   // a file on the list, looked at on another thread
        wchar_t d[4096]; DWORD n = 4096; std::wstring full = u.str(), q = full.substr((std::min)(full.size(), url.size() + 1)), path; if (q.size() < 4000 && SUCCEEDED(UrlUnescapeW(q.data(), d, &n, URL_UNESCAPE_AS_UTF8))) for (auto& k : store.downloads) if (k->path == d && k->state == 1) path = d;
        ComPtr<ICoreWebView2Deferral> wait; if (!path.empty() && SUCCEEDED(a->GetDeferral(&wait))) {
            struct Held { ComPtr<ICoreWebView2WebResourceRequestedEventArgs> a; ComPtr<ICoreWebView2Deferral> wait; }; auto* held = new Held{ a, wait }; bool pic = url.back() == L'c';
            std::thread([held, path, pic, env, to = hub] { auto k = lookAtFile(path, pic); auto* go = new std::function<void()>([held, env, k = std::move(k)] {
                ComPtr<IStream> s; s.Attach(SHCreateMemStream((const BYTE*)k.png.data(), (UINT)k.png.size())); ComPtr<ICoreWebView2WebResourceResponse> out; std::wstring head = L"Content-Type: image/png\r\nCache-Control: no-store\r\nX-Seconds: " + std::to_wstring(k.seconds);
                if (env && SUCCEEDED(env->CreateWebResourceResponse(k.png.empty() ? nullptr : s.Get(), 200, L"OK", head.c_str(), &out))) held->a->put_Response(out.Get()); held->wait->Complete(); delete held; });
                if (!PostMessageW(to, kLater, 0, (LPARAM)go)) delete go; }).detach(); return; } }
    if (startsWith(url, L"peek://games/") && !id && body.empty()) {   // the games themselves live in their part
        auto f = toUtf8(url.substr(13)); if (startsWith(url, L"peek://games/dlc/")) { auto rest = url.substr(17); auto cut = rest.find(L'/'); if (cut != std::wstring::npos) body = parts.read(rest.substr(0, cut), toUtf8(rest.substr(cut + 1))); } else body = parts.read(L"games", f); type = f.ends_with(".html") ? L"text/html; charset=utf-8" : f.ends_with(".js") ? L"text/javascript; charset=utf-8" : f.ends_with(".css") ? L"text/css; charset=utf-8" : L"application/octet-stream"; }
    if (id) if (HRSRC f = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA)) body.assign((const char*)LockResource(LoadResource(nullptr, f)), SizeofResource(nullptr, f));
    if (id == 17) { size_t at = body.find("/*version*/'0'"); if (at != std::string::npos) body.replace(at, 14, "'" + toUtf8(PEEK_VERSION) + "'"); }
    if (id == 15) {   // the home screen carries its data, so its first picture is already right
        auto j = toUtf8(homeState(true)); std::string safe; for (char c : j) if (c == '<') safe += "\\u003c"; else safe += c; size_t at = body.find("/*home*/null"); if (at != std::string::npos) body.replace(at, 12, safe); }
    if (id == 100) { auto z = body.find("/*scenes*/[]"); if (z != std::string::npos) body.replace(z, 12, extras.scenes()); } else if (url == L"peek://ambient/") body = extras.ambientPage();
    if (url == L"peek://call/pic") { body = call.picture(_wtoi(u.str().substr((std::min)(u.str().size(), url.size() + 1)).c_str())); type = L"image/png"; }
    if (url == L"peek://home/face") { body = facePng(mine() ? faceOf(root, *mine()) : guestFace(), 64); type = L"image/png"; }
    if (url == L"peek://settings/face") { auto q = u.str().substr((std::min)(u.str().size(), url.size() + 1)); q = q.substr(0, q.find(L'&')); const Profile* p = people.find(q); if (q.size() > 1 && q[0] == L'@') { Profile k; k.pic = q; auto f = faceOf(root, k); if (!f.file.empty()) body = facePng(f, 128); } else if (p) body = facePng(faceOf(root, *p), 128); type = L"image/png"; }
    ComPtr<IStream> s; s.Attach(SHCreateMemStream((const BYTE*)body.data(), (UINT)body.size())); ComPtr<ICoreWebView2WebResourceResponse> out;
    std::wstring head = L"Content-Type: " + type + L"\r\nCache-Control: no-store\r\nX-Frame-Options: DENY";
    if (env && SUCCEEDED(env->CreateWebResourceResponse(s.Get(), body.empty() ? 404 : 200, body.empty() ? L"Not found" : L"OK", head.c_str(), &out))) a->put_Response(out.Get());
}
std::wstring param(const std::wstring& url, const std::wstring& name) {
    size_t q = url.find(L'?'); if (q == std::wstring::npos) return L"";
    for (auto& p : split(url.substr(q + 1), L'&')) if (startsWith(p, name + L"=")) {
        std::string o, v = toUtf8(p.substr(name.size() + 1)); for (size_t i = 0; i < v.size(); i++) if (v[i] == '+') o += ' '; else if (v[i] == '%' && i + 2 < v.size()) { o += (char)strtol(v.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; } else o += v[i]; return toWide(o); }
    return L"";
}
void Shared::extensionTells(const std::wstring& url, bool secret, const std::string& body) {
    static std::vector<std::wstring> had; auto z = param(url, L"z"); if (z.empty() || std::find(had.begin(), had.end(), z) != had.end()) return; had.push_back(z); if (had.size() > 80) had.erase(had.begin()); extensionSays(url, secret, body);
}
void Shared::extensionSays(const std::wstring& url, bool secret, const std::string& body) {
    if (startsWith(url, L"busy?")) { fetchesNow(body, secret); return; } if (startsWith(url, L"past?")) { missedBy(body, secret); return; }
    std::wstring u = param(url, L"u"), n = param(url, L"n"); ULONGLONG now = GetTickCount64();
    behind.erase(std::remove_if(behind.begin(), behind.end(), [&](auto& b) { return now - b.second > 5000; }), behind.end());
    note("extension", L"asked Peek: " + url.substr(0, url.find(L'?')) + L" " + (secret ? L"<private>" : logUrl(param(url, L"u"))));
    if (startsWith(url, L"saved?")) { savedBy(url, secret); return; }
    if (startsWith(url, L"kept?")) { keptBy(url, secret); return; }
    if (startsWith(url, L"behind?")) { behind.push_back({ u, now }); return; }
    if (startsWith(url, L"sound?")) { for (auto& w : windows) if (w->extensionMuted(u, param(url, L"m") == L"1", secret)) break; return; }
    if (startsWith(url, L"reload?")) { auto& x = secret ? room.ext : ext; x.reload(x.find(u)); return; }
    for (auto& a : { u, n }) if (!a.empty()) for (auto& w : windows) if (w->show(a, false, secret)) { last = w.get(); w->raise(); return; }
}
bool Shared::takeBehind(const std::wstring& url) { for (size_t i = 0; i < behind.size(); i++) if (samePage(behind[i].first, url)) { behind.erase(behind.begin() + i); return true; } return false; }
void Shared::syncGroups() {
    for (auto& g : store.groups) {
        std::vector<Page> now; bool open = false;
        for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->group == g->id && !(t->pinned && t->away >= 0)) { open = true; if (!t->url.empty() && !t->secret) now.push_back({ t->url, t->title, false, g->id }); }
        if (!now.empty()) g->tabs = std::move(now); g->open = open; if (!open) g->folded = false;
    }
    store.groups.erase(std::remove_if(store.groups.begin(), store.groups.end(), [](auto& g) { return !g->open && g->tabs.empty(); }), store.groups.end());   // nothing in it to come back to
}
void Shared::openGroup(int id) {
    Group* g = store.group(id); if (!g || !last) return;
    for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (w->tab(i)->group == id) { w->raise(); w->showTab(i); return; }
    last->raise(); last->fillGroup(*g);
}
void Shared::deleteGroup(int id) {
    for (auto& w : windows) w->dropGroupTabs(id);
    store.groups.erase(std::remove_if(store.groups.begin(), store.groups.end(), [&](auto& g) { return g->id == id; }), store.groups.end()); saveAll(); refreshAll(); for (auto& w : windows) InvalidateRect(w->hwnd(), nullptr, FALSE);
}
void Shared::saveAll() { if (!quitting) priority.remember(); memory.flush();
    if (quitting) return;
    syncGroups(); store.saveGroups();
    std::vector<SavedWindow> all; for (auto& w : windows) if (w.get() != last && !w->floating()) all.push_back(w->saved()); if (last) all.push_back(last->saved());   // the last one used comes back in front
    if (last) { auto& v = all.back(); auto& n = store.number; n[L"x"] = v.x; n[L"y"] = v.y; n[L"w"] = v.w; n[L"h"] = v.h; }
    all.erase(std::remove_if(all.begin(), all.end(), [](auto& v) { return v.tabs.empty(); }), all.end());
    store.saveSession(all); store.saveRecent(); store.saveNumbers();
}
int Shared::realWindows() const { int n = 0; for (auto& w : windows) n += !w->floating(); return n; }
void Shared::closed_(Window* w) { pilot.gone(w); call.gone(w); teach.gone(w);
    windows.erase(std::remove_if(windows.begin(), windows.end(), [&](auto& x) { return x.get() == w; }), windows.end());
    if (last == w) { last = nullptr; for (HWND h = GetTopWindow(nullptr); h && !last; h = GetWindow(h, GW_HWNDNEXT)) for (auto& x : windows) if (x->hwnd() == h && !x->floating()) last = x.get(); }
    if (main == w) main = last;
    if (realWindows()) for (auto& o : windows) o->refresh();
    if (!realWindows()) PostQuitMessage(0); else saveAll();   // with only players left, the session was saved when the last real window closed
}
LRESULT CALLBACK Shared::hubProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
    auto* s = (Shared*)GetWindowLongPtrW(h, GWLP_USERDATA); if (!s) return DefWindowProcW(h, m, w, l);
    switch (m) {
    case WM_COPYDATA: { auto* c = (COPYDATASTRUCT*)l; if (c->dwData != kOpenMessage || c->cbData % 2 || c->cbData > 1 << 20 || s->windows.empty()) return FALSE; s->receive(std::wstring((const wchar_t*)c->lpData, c->cbData / 2)); return TRUE; }
    case WM_HOTKEY: if ((int)w > kHotKeys) s->shortcuts.hot((int)w - kHotKeys); return 0;
    case WM_INPUT: s->pilot.input((HRAWINPUT)l); break;
    case WM_TIMER: if (w == kSavingTimer) { s->saving.tick(); return 0; } if (w == kPriorityTimer) { s->priority.tick(); return 0; } if (w == kPilotTimer) { s->pilot.tick(); return 0; } if (w == kSqueezeTimer) { s->optimizer.onTimer(); return 0; } if (w == kLive) { s->monitor.live(); s->monitor.watch(); return 0; } if (w == kPulse || w == kPulseSoon) { if (w == kPulseSoon) KillTimer(h, w); if (w == kPulse) s->optimizer.tick(); s->monitor.measure(false); return 0; } if (w == kStateTimer) { s->pilot.prune(); note("state", s->state()); s->updater.tick(); s->keeper.tick(); s->shield.tick(); } if (w == kUpdateTimer && s->ext.attached()) { KillTimer(h, kUpdateTimer); s->lookForUpdates(); s->updater.tick(); s->keeper.tick(); } return 0;
    case WM_WTSSESSION_CHANGE: if (w == WTS_SESSION_LOCK) { s->locked = true; s->keeper.askAgain(); } else if (w == WTS_SESSION_UNLOCK) s->locked = false; return 0;
    case kKeeperNews: { std::unique_ptr<KeeperNews> n((KeeperNews*)l); s->keeper.news(std::move(*n)); return 0; }
    case kLater: { std::unique_ptr<std::function<void()>> f((std::function<void()>*)l); (*f)(); return 0; }
    case kUpdateNews: { std::unique_ptr<UpdateNews> n((UpdateNews*)l); s->updater.news(std::move(*n)); return 0; }
    case kPageNews: { std::unique_ptr<std::wstring> j((std::wstring*)l); s->tellMonitor(*j); return 0; }
    case kStoreDone: { std::unique_ptr<Fetched> f((Fetched*)l); if (s->last) s->last->storeDone(std::move(f)); return 0; }
    case kWindowGone: s->closed_((Window*)l); return 0;
    case kEngineGone:
        s->call.end(); s->teach.end();
        if (s->starting || !s->engine.ready() || (int)w != s->engineRun) return 0;
        s->engineRun++;
        s->saving.lost(); for (auto& x : s->windows) x->dropViews(); s->ext.release(); s->tools.lost(); s->engine.drop(); s->ext = Extensions(); for (auto& f : s->fetching) f.clear(); s->hookExtensions(); s->ext.door = s->ear.begin(s->data); s->ext.load(s->data);
        s->refreshAll(); s->failed("engine", L"The page engine stopped", L"Peek restarted it and your tabs are loading again. If you were signing in, please try again.", L""); s->startEngine(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
