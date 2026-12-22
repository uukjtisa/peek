#include "app/shared.h"
#include "app/window.h"
#include "app/version.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include <algorithm>
#include <ctime>
#include <shellapi.h>
#include <shlwapi.h>

constexpr UINT_PTR kUpdateTimer = 1, kStateTimer = 2;

static std::wstring param(const std::wstring& url, const std::wstring& name);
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
bool Shared::begin(const std::wstring& cls, const std::wstring& folder, const std::vector<std::wstring>& urls, bool phone, const std::wstring& extension) {
    windowClass = cls; data = folder; store.load(data); ext.load(data); if (!extension.empty()) pendingExt.push_back(extension);
    wchar_t env[32]; if (GetEnvironmentVariableW(L"PEEK_TEST_SLEEP_MS", env, 32)) { sleepMs = _wtoi(env); dropMs = sleepMs * 2; }
    if (GetEnvironmentVariableW(L"PEEK_TEST_DROP_MS", env, 32)) dropMs = _wtoi(env);
    WNDCLASSW w{}; w.lpszClassName = windowClass.c_str(); w.lpfnWndProc = hubProc; w.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&w);
    hub = CreateWindowExW(WS_EX_TOOLWINDOW, windowClass.c_str(), L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, w.hInstance, this); if (!hub) return false;
    logStart(data + L"\\Logs"); note("peek", L"started " PEEK_VERSION); note("state", state());
    hookExtensions(); auto session = store.session;
    for (auto& v : session) if (!v.tabs.empty()) {
        RECT r{ v.x, v.y, v.x + v.w, v.y + v.h }; bool here = v.w > 200 && MonitorFromRect(&r, MONITOR_DEFAULTTONULL);
        if (Window* x = open(here ? &r : nullptr)) { x->fill(v); if (v.max) SendMessageW(x->hwnd(), WM_SYSCOMMAND, SC_MAXIMIZE, 0); }
    }
    if (windows.empty() && !open(nullptr)) return false;
    last = windows.back().get(); Window* front = last;
    for (auto& u : urls) front = openUrl(u, false);
    for (auto& x : windows) if (x.get() != front) x->start(false);
    if (phone) front->setPhone(true);
    front->start(true); last = front; SetTimer(hub, kUpdateTimer, 4000, nullptr); SetTimer(hub, kStateTimer, 5 * 60 * 1000, nullptr); startEngine();
    if (logEndedBadly()) failed("last-run", L"Peek stopped unexpectedly last time", L"Your tabs are back. The log of that run may show why.", L"no goodbye in the run before this one");
    return true;
}
Window* Shared::open(const RECT* at) { auto w = std::make_unique<Window>(*this); if (!w->create(at)) return nullptr; windows.push_back(std::move(w)); return windows.back().get(); }
bool Shared::translate(MSG& m) { for (auto& w : windows) if (w->translate(m)) return true; return false; }
void Shared::startEngine() {
    if (starting) return; starting = true; ULONGLONG from = GetTickCount64(); note("engine", L"starting");
    engine.start(data + L"\\Profile", ext.clickless(), [this, from](HRESULT hr) {
        starting = false; wchar_t code[64]; swprintf_s(code, L"%s after %llu ms (%08lX)", SUCCEEDED(hr) ? L"ready" : L"did not start", GetTickCount64() - from, (unsigned long)hr); logLine(SUCCEEDED(hr) ? Level::Info : Level::Fail, "engine", code);
        if (SUCCEEDED(hr)) { ComPtr<ICoreWebView2Environment5> e5; if (SUCCEEDED(engine.environment()->QueryInterface(IID_PPV_ARGS(&e5)))) e5->add_BrowserProcessExited(Callback<ICoreWebView2BrowserProcessExitedEventHandler>([](ICoreWebView2Environment*, ICoreWebView2BrowserProcessExitedEventArgs* a) {
            COREWEBVIEW2_BROWSER_PROCESS_EXIT_KIND k; UINT32 pid = 0; a->get_BrowserProcessExitKind(&k); a->get_BrowserProcessId(&pid); note("engine", L"process " + std::to_wstring(pid) + (k == COREWEBVIEW2_BROWSER_PROCESS_EXIT_KIND_NORMAL ? L" ended normally" : L" ended by a failure")); return S_OK; }).Get(), nullptr); }
        if (FAILED(hr)) { MessageBoxW(last ? last->hwnd() : nullptr, L"Peek needs the Microsoft Edge WebView2 Runtime, and it didn't start.\n\nInstall or repair it from microsoft.com/edge/webview2.", L"Peek", MB_ICONERROR); return; }
        if (last) last->engineReady(); for (auto& w : windows) if (w.get() != last) w->engineReady();
    });
}
void Shared::attachExtensions(ICoreWebView2* v) { if (ext.attached()) return; ext.attach(hub, &engine, v); for (auto& f : pendingExt) ext.add(f, true); pendingExt.clear(); }
void Shared::hookExtensions() {
    ext.changed = [this] { refreshAll(); }; ext.say = [this](const std::wstring& t) { if (last) last->say(t); }; ext.open = [this](const std::wstring& u) { if (last) last->addTab(u, L"", true); };
    ext.blockerSetUp = [this] { store.number[L"blocker"] = 1; store.saveNumbers(); if (last) last->blockerReady(); };
}
// Gets the ad blocker on the first run, then checks the store every two days. Its filter lists
// come with its updates, so an old copy would slowly stop blocking.
void Shared::lookForUpdates(bool now) {
    auto& n = store.number; if (GetEnvironmentVariableW(L"PEEK_TEST_NO_BLOCKER", nullptr, 0)) return;
    if (ext.find(kBlocker) < 0 && n[L"blocker"] != 2) { ext.fetchFromStore(hub, kStoreDone, kBlocker); return; }   // 2: the user removed it
    int today = (int)(time(nullptr) / 86400); if (!now && today - n[L"checked"] < 2) return; n[L"checked"] = today; store.saveNumbers();
    for (auto& e : ext.all()) if (ext.fromStore(e) && e.enabled) ext.fetchFromStore(hub, kStoreDone, e.id, e.version);
}
Window* Shared::openUrl(const std::wstring& url, bool reload) {
    if (last && last->show(url, reload)) return last;
    for (auto& w : windows) if (w.get() != last && w->show(url, reload)) { last = w.get(); if (IsWindowVisible(last->hwnd())) last->raise(); return last; }
    if (last) last->open(url);
    return last;
}
void Shared::receive(const std::wstring& m) {
    note("command", L"from a terminal or another program");
    bool reload = false, phone = false; Window* at = last;
    for (auto& l : split(m, L'\n')) {
        if (l == L"reload") reload = true; else if (l == L"phone") phone = true;
        else if (startsWith(l, L"open ")) at = openUrl(l.substr(5), reload);
        else if (startsWith(l, L"ext ")) { if (ext.attached()) ext.add(l.substr(4), true); else pendingExt.push_back(l.substr(4)); }
    }
    if (at) { if (phone) at->setPhone(true); at->raise(); }
}
void Shared::refreshAll() { for (auto& w : windows) w->refresh(); tellPages(); }
void Shared::tellPages(const Tab* only) {
    std::wstring j = L"{\"extensions\":["; bool first = true; auto yes = [](bool b) { return b ? L"true" : L"false"; };
    for (auto& e : ext.all()) { j += first ? L"{" : L",{"; first = false; j += L"\"id\":" + jsonQuote(e.id) + L",\"name\":" + jsonQuote(e.name) + L",\"version\":" + jsonQuote(e.version) + L",\"about\":" + jsonQuote(e.about) + L",\"access\":" + jsonQuote(e.access) + L",\"folder\":" + jsonQuote(e.folder) + L",\"on\":" + yes(e.enabled) + L",\"missing\":" + yes(e.missing) + L",\"store\":" + yes(ext.fromStore(e)) + L",\"icon\":" + yes(e.icon != nullptr) + L",\"options\":" + yes(!e.options.empty()) + L"}"; }
    j += L"],\"downloads\":["; first = true;
    for (auto& d : store.downloads) { const wchar_t* s = d->state == 0 ? L"running" : d->state == 2 ? L"stopped" : GetFileAttributesW(d->path.c_str()) == INVALID_FILE_ATTRIBUTES ? L"gone" : L"done"; j += first ? L"{" : L",{"; first = false; j += L"\"path\":" + jsonQuote(d->path) + L",\"state\":\"" + s + L"\",\"shows\":" + yes(canShow(d->path)) + L"}"; }
    for (auto& w : windows) w->tellPages(j + L"]}", only);
}
void Shared::serve(ICoreWebView2WebResourceRequestedEventArgs* a) {
    ComPtr<ICoreWebView2WebResourceRequest> r; CoText u; a->get_Request(&r); r->get_Uri(&u); std::wstring url = u.str().substr(0, u.str().find_first_of(L"?#")), type = L"text/html; charset=utf-8"; int id = 0; std::string body;
    if (url == L"peek://extensions/") id = 10; else if (url == L"peek://downloads/") id = 11; else if (url == L"peek://log/") id = 13; else if (url == L"peek://extensions/page.css" || url == L"peek://downloads/page.css" || url == L"peek://log/page.css") { id = 12; type = L"text/css"; }
    else if (startsWith(url, L"peek://extensions/icon/")) { int i = ext.find(url.substr(23)); if (i >= 0) readFile(ext.all()[i].iconFile, body); type = L"image/png"; }
    if (id) if (HRSRC f = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA)) body.assign((const char*)LockResource(LoadResource(nullptr, f)), SizeofResource(nullptr, f));
    ComPtr<IStream> s; s.Attach(SHCreateMemStream((const BYTE*)body.data(), (UINT)body.size())); ComPtr<ICoreWebView2WebResourceResponse> out;
    std::wstring head = L"Content-Type: " + type + L"\r\nCache-Control: no-store\r\nX-Frame-Options: DENY";
    if (engine.environment() && SUCCEEDED(engine.environment()->CreateWebResourceResponse(s.Get(), body.empty() ? 404 : 200, body.empty() ? L"Not found" : L"OK", head.c_str(), &out))) a->put_Response(out.Get());
}
static std::wstring param(const std::wstring& url, const std::wstring& name) {
    size_t q = url.find(L'?'); if (q == std::wstring::npos) return L"";
    for (auto& p : split(url.substr(q + 1), L'&')) if (startsWith(p, name + L"=")) {
        std::string o, v = toUtf8(p.substr(name.size() + 1)); for (size_t i = 0; i < v.size(); i++) if (v[i] == '+') o += ' '; else if (v[i] == '%' && i + 2 < v.size()) { o += (char)strtol(v.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; } else o += v[i]; return toWide(o); }
    return L"";
}
void Shared::extensionSays(const std::wstring& url) {
    std::wstring u = param(url, L"u"), n = param(url, L"n"); ULONGLONG now = GetTickCount64();
    behind.erase(std::remove_if(behind.begin(), behind.end(), [&](auto& b) { return now - b.second > 5000; }), behind.end());
    note("extension", L"asked Peek: " + url.substr(0, url.find(L'?')) + L" " + logUrl(param(url, L"u")));
    if (startsWith(url, L"behind?")) { behind.push_back({ u, now }); return; }
    if (startsWith(url, L"sound?")) { for (auto& w : windows) if (w->extensionMuted(u, param(url, L"m") == L"1")) break; return; }
    if (startsWith(url, L"reload?")) { ext.reload(ext.find(u)); return; }
    for (auto& a : { u, n }) if (!a.empty()) for (auto& w : windows) if (w->show(a, false)) { last = w.get(); w->raise(); return; }
}
bool Shared::takeBehind(const std::wstring& url) { for (size_t i = 0; i < behind.size(); i++) if (samePage(behind[i].first, url)) { behind.erase(behind.begin() + i); return true; } return false; }
void Shared::saveAll() {
    std::vector<SavedWindow> all; for (auto& w : windows) if (w.get() != last) all.push_back(w->saved()); if (last) all.push_back(last->saved());   // the last one used comes back in front
    if (last) { auto& v = all.back(); auto& n = store.number; n[L"x"] = v.x; n[L"y"] = v.y; n[L"w"] = v.w; n[L"h"] = v.h; }
    all.erase(std::remove_if(all.begin(), all.end(), [](auto& v) { return v.tabs.empty(); }), all.end());
    store.saveSession(all); store.saveRecent(); store.saveNumbers();
}
void Shared::closed_(Window* w) {
    windows.erase(std::remove_if(windows.begin(), windows.end(), [&](auto& x) { return x.get() == w; }), windows.end());
    if (last == w) { last = nullptr; for (HWND h = GetTopWindow(nullptr); h && !last; h = GetWindow(h, GW_HWNDNEXT)) for (auto& x : windows) if (x->hwnd() == h) last = x.get(); }
    if (windows.empty()) PostQuitMessage(0); else saveAll();
}
LRESULT CALLBACK Shared::hubProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
    auto* s = (Shared*)GetWindowLongPtrW(h, GWLP_USERDATA); if (!s) return DefWindowProcW(h, m, w, l);
    switch (m) {
    case WM_COPYDATA: { auto* c = (COPYDATASTRUCT*)l; if (c->dwData != kOpenMessage || c->cbData % 2 || c->cbData > 1 << 20 || s->windows.empty()) return FALSE; s->receive(std::wstring((const wchar_t*)c->lpData, c->cbData / 2)); return TRUE; }
    case WM_TIMER: if (w == kStateTimer) note("state", s->state()); if (w == kUpdateTimer && s->ext.attached()) { KillTimer(h, kUpdateTimer); s->lookForUpdates(); } return 0;
    case kStoreDone: { std::unique_ptr<Fetched> f((Fetched*)l); if (s->last) s->last->storeDone(std::move(f)); return 0; }
    case kWindowGone: s->closed_((Window*)l); return 0;
    case kEngineGone:
        if (s->starting || !s->engine.ready() || (int)w != s->engineRun) return 0;
        s->engineRun++;
        for (auto& x : s->windows) x->dropViews(); s->ext.release(); s->engine.drop(); s->ext = Extensions(); s->hookExtensions(); s->ext.load(s->data);
        s->refreshAll(); s->failed("engine", L"The page engine stopped", L"Peek restarted it and your tabs are loading again. If you were signing in, please try again.", L""); s->startEngine(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
