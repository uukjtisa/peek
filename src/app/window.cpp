#include "app/window.h"
#include "app/version.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/flyout.h"
#include "ui/flyout_tags.h"
#include "ui/theme.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <thread>

static const int kWide[] = { 360, 390, 412 }, kTall[] = { 800, 844, 915 };

void Window::say(const std::wstring& s) { note("told", s); hint(h_, s, top() + 14); }
bool Window::create(const RECT* at) {
    HINSTANCE in = GetModuleHandleW(nullptr); static ATOM once = 0; std::wstring cls = s_.windowClass + L".w";
    if (!once) { WNDCLASSEXW w{ sizeof w }; w.lpszClassName = cls.c_str(); w.lpfnWndProc = proc; w.hInstance = in; w.hCursor = LoadCursor(nullptr, IDC_ARROW); w.hIcon = LoadIconW(in, MAKEINTRESOURCEW(1)); once = RegisterClassExW(&w); }
    auto& n = store_.number; float s = GetDpiForSystem() / 96.f; int ww = (int)(1120 * s), hh = (int)(760 * s), x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    RECT r{ n[L"x"], n[L"y"], n[L"x"] + n[L"w"], n[L"y"] + n[L"h"] }; if (at) r = *at;
    if (r.right - r.left > 200 && r.bottom - r.top > 150 && (at || MonitorFromRect(&r, MONITOR_DEFAULTTONULL))) { x = r.left; y = r.top; ww = r.right - r.left; hh = r.bottom - r.top; }
    width_ = std::clamp(n[L"phone"], 0, 2);
    CreateWindowExW(0, cls.c_str(), L"Peek", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, ww, hh, nullptr, nullptr, in, this);
    if (!h_) return false;
    SetWindowPos(h_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);   // drops the system title bar
    darkFrame(h_); bar_.create(h_); DragAcceptFiles(h_, TRUE);   // files dropped on the bar or a new tab; pages take their own
    bar_.press = [this](Part p, int i) { press(p, i); };
    bar_.closeTab = [this](int i) { closeTab(i); };
    bar_.extensionMenu = [this](int i) { auto b = barExtensions(); if (i < (int)b.size()) extensionMenu(b[i], bar_.below(Part::Extension, i, true)); };
    bar_.tabMenu = [this](int i, POINT at) { if (i < count()) tabActions(i, at); };
    bar_.key = [this](UINT k) { return key(k); };
    bar_.left = [this] { if (GetFocus() == nullptr || GetFocus() == bar_.hwnd()) focusPage(); };
    bar_.go = [this](const std::wstring& t) { auto u = toUrl(t); if (!u.empty()) navigate(current(), u); };
    bar_.grab = [this](int i, POINT p, bool was) { if (i < count()) s_.drag.press(this, i, p, was); };
    bar_.dragMove = [this](POINT p) { s_.drag.move(p); }; bar_.dragDrop = [this](POINT p) { s_.drag.drop(p); }; bar_.dragCancel = [this] { s_.drag.cancel(); }; bar_.dragLost = [this](HWND to) { s_.drag.captureLost(to); };
    SetTimer(h_, kSleep, (UINT)(std::min)((ULONGLONG)30000, s_.sleepMs / 2 + 50), nullptr);
    return true;
}
void Window::fill(const SavedWindow& w) { for (auto& p : w.tabs) { auto t = addTab(p.url, p.title, false); if (p.pinned) pin(t, true); } if (!tabs_.empty()) cur_ = std::clamp(w.active, 0, count() - 1); }
void Window::start(bool front) {
    if (tabs_.empty()) addTab(L"", L"New tab", false);
    bool nothing = blank(); select(cur_, false);
    ShowWindow(h_, front ? SW_SHOWNORMAL : SW_SHOWNOACTIVATE); UpdateWindow(h_); if (front) raise(); if (nothing && front) bar_.edit(L"");
}
void Window::engineReady() {
    if (!blank()) { ensureView(current()); return; }
    engine_.createView(h_, [this](HRESULT, ICoreWebView2Controller* c) {   // warm the engine so the first address is quick
        if (!c) return; c->put_IsVisible(FALSE); ComPtr<ICoreWebView2> v; c->get_CoreWebView2(&v); s_.attachExtensions(v.Get());
        if (s_.last == this && !tabs_.empty() && blank() && !current()->ctl && !current()->creating) { auto t = current(); t->ctl = c; t->view = v; wire(t); showView(t, true); } else c->Close(); });
}
void Window::newWindow() {
    RECT r; WINDOWPLACEMENT w{ sizeof w }; GetWindowPlacement(h_, &w); r = w.rcNormalPosition; int d = (int)(28 * scaleOf(h_)); OffsetRect(&r, d, d);
    if (auto* n = s_.open(&r)) { n->start(true); n->engineReady(); }
}
void Window::blockerReady() { if (current()->view && startsWith(current()->url, L"http") && ext_.allowedBy(hostOf(current()->url)).empty()) say(L"Ad blocker ready. Reload a page to clean it."); }
bool Window::extensionMuted(const std::wstring& url, bool on) {
    TabPtr hit; for (auto& t : tabs_) if (samePage(t->url, url) && (!hit || t->loud)) hit = t;
    if (!hit) return false; hit->muted = on; refresh(); return true;
}
// IsMuted only knows about mutes made here. When it already claims the wanted value, setting it does nothing,
// so it is moved away first. An extension's mute is otherwise left alone: RedDot checks that a mute is its own.
void Window::mute(const TabPtr& t, bool on) {
    ComPtr<ICoreWebView2_8> v; if (t->view && SUCCEEDED(t->view.As(&v))) { BOOL claims = FALSE; v->get_IsMuted(&claims); if ((claims != FALSE) == on) v->put_IsMuted(!on); v->put_IsMuted(on); }
    t->muted = on; refresh();
}
void Window::storeDone(std::unique_ptr<Fetched> f) {
    bool mine = f->id == kBlocker && ext_.find(kBlocker) < 0;
    if (f->folder.empty()) { if (!f->update && !mine) say(L"That extension couldn't be downloaded."); }
    else if (!ext_.attached()) { }   // no page has opened yet; the next check picks it up
    else if (f->update || mine) ext_.install(*f, false); else confirmExtension(f->folder, *f);
}
std::vector<int> Window::barExtensions() const { auto b = ext_.buttons(); std::stable_partition(b.begin(), b.end(), [this](int i) { return ext_.all()[i].id == kBlocker; }); return b; }

// What a page of Peek's own asked for.
void Window::pageAsked(const TabPtr& t, const std::wstring& what, const std::wstring& id) {
    int i = ext_.find(id);
    if (what != L"log" && what != L"hello") note("page-button", what);
    if (what == L"log") s_.showLog(id, t.get()); else if (what == L"logcopy" || what == L"logcopyfull") s_.copyReport(id, what == L"logcopyfull"); else if (what == L"logfolder") ShellExecuteW(h_, L"explore", logFolder().c_str(), nullptr, nullptr, SW_SHOWNORMAL); else if (what == L"logdelete") { logDeleteOld(); s_.showLog(L"", t.get()); }
    else if (what == L"hello") s_.tellPages(t.get()); else if (what == L"on" || what == L"off") ext_.enable(i, what == L"on"); else if (what == L"remove") askRemove(id); else if (what == L"reload") ext_.reload(i);
    else if (what == L"options" && i >= 0) s_.openUrl(L"chrome-extension://" + id + L"/" + ext_.all()[i].options, false); else if (what == L"folder") addFolder(); else if (what == L"store") s_.openUrl(L"https://chromewebstore.google.com/category/extensions", false);
    else if (what == L"update") { say(L"Checking for updates\u2026"); s_.lookForUpdates(true); }
    else if (what == L"open" || what == L"reveal") { for (auto& d : store_.downloads) if (d->path == id && d->state == 1) { openPath(id, what == L"reveal"); break; } }   // only files on the list
    else if (what == L"forget" || what == L"clear") { auto& all = store_.downloads; all.erase(std::remove_if(all.begin(), all.end(), [&](auto& d) { return d->state != 0 && (what == L"clear" || d->path == id); }), all.end()); store_.saveDownloads(); s_.tellPages(); }
    else if (what == L"dlfolder") {
        wchar_t* p = nullptr; std::wstring dir; for (auto& d : store_.downloads) if (!d->path.empty()) { dir = d->path.substr(0, d->path.find_last_of(L'\\')); break; }
        if (dir.empty() || GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES) { SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &p); dir = p ? p : L""; CoTaskMemFree(p); } ShellExecuteW(h_, L"explore", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
}
void Window::tellPages(const std::wstring& json, const Tab* only) const { for (auto& t : tabs_) if (t->view && startsWith(t->url, L"peek://") && (!only || only == t.get())) t->view->PostWebMessageAsJson(json.c_str()); }

// ---- moving tabs ----
void Window::release(const TabPtr& t) {
    int i = indexOf(t.get()); if (i < 0) return;
    if (t->ctl) t->ctl->put_IsVisible(FALSE);
    tabs_.erase(tabs_.begin() + i); t->win = nullptr; if (tabs_.empty()) { cur_ = 0; return; }
    if (i < cur_) { cur_--; refresh(); } else if (i == cur_) { cur_ = (std::min)(i, count() - 1); select(cur_, false); } else refresh();
}
void Window::adopt(const TabPtr& t, int at) {
    if (!tabs_.empty()) showView(current(), false);
    at = t->pinned ? std::clamp(at, 0, pins()) : std::clamp(at, pins(), count()); tabs_.insert(tabs_.begin() + at, t); if (tabs_.size() > 1 && at <= cur_) cur_++; t->win = this;
    if (t->ctl) t->ctl->put_ParentWindow(h_);
    select(at, false); SetWindowPos(bar_.hwnd(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
void Window::reorder(int from, int to) {
    if (from < 0 || from >= count() || to < 0 || to >= count() || from == to) return;
    auto cur = current(), t = tabs_[from]; tabs_.erase(tabs_.begin() + from); tabs_.insert(tabs_.begin() + to, t); cur_ = indexOf(cur.get()); refresh(); bar_.relayout(); later();
}
void Window::settle() { s_.last = this; if (auto t = current(); t->ctl) t->ctl->NotifyParentWindowPositionChanged(); layout(); refresh(); focusPage(); later(); }
void Window::closeEmpty() { if (tabs_.empty()) { ShowWindow(h_, SW_HIDE); DestroyWindow(h_); } }
bool Window::overBar(POINT p, float margin) const {
    if (!IsWindowVisible(bar_.hwnd())) return false;
    RECT r; GetWindowRect(bar_.hwnd(), &r); int m = (int)(margin * scaleOf(h_)); InflateRect(&r, 0, m); return PtInRect(&r, p);
}

// ---- tabs ----
int Window::indexOf(const Tab* t) const { for (int i = 0; i < (int)tabs_.size(); i++) if (tabs_[i].get() == t) return i; return -1; }
TabPtr Window::addTab(const std::wstring& url, const std::wstring& title, bool front, int at) {
    auto t = std::make_shared<Tab>(); t->win = this; t->url = url; t->title = title; t->seen = GetTickCount64();
    if (at < 0 || at > (int)tabs_.size()) at = (int)tabs_.size();
    at = (std::max)(at, pins());
    tabs_.insert(tabs_.begin() + at, t); if (at <= cur_ && tabs_.size() > 1) cur_++;
    if (front) select(at); else refresh();
    later(); return t;
}
void Window::showView(const TabPtr& t, bool on) {
    if (!t->ctl) return;
    ComPtr<ICoreWebView2_19> v; t->view.As(&v);
    if (on) { t->leaving = false; t->ctl->put_Bounds(t->waking ? aside(pageRect()) : pageRect()); if (v) v->put_MemoryUsageTargetLevel(COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_NORMAL); t->suspended = false; }
    t->ctl->put_IsVisible(on && !(t->url.empty() && indexOf(t.get()) == cur_));
    if (!on && v) v->put_MemoryUsageTargetLevel(COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW);
}
void Window::select(int i, bool focus) {
    if (i < 0 || i >= (int)tabs_.size()) return;
    TabPtr old = cur_ < (int)tabs_.size() ? tabs_[cur_] : nullptr; cur_ = i; auto t = tabs_[i];
    if (old && old != t) { old->seen = GetTickCount64(); showView(old, false); }
    bar_.stopEdit(); t->seen = GetTickCount64();
    if (!t->url.empty() || t->ctl) { if (t->ctl) showView(t, true); else ensureView(t); }
    layout(); refresh(); InvalidateRect(h_, nullptr, FALSE); if (focus) focusPage(); later(); SetTimer(h_, kBadge, 400, nullptr);
}
void Window::focusPage() { auto t = current(); if (GetForegroundWindow() != h_) return; if (t->ctl && !t->url.empty()) t->ctl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); else SetFocus(h_); }
void Window::closeTab(int i) {
    if (i < 0 || i >= (int)tabs_.size()) return;
    auto t = tabs_[i]; if (!t->url.empty()) { s_.closed.push_back({ t->url, t->title }); if (s_.closed.size() > 200) s_.closed.erase(s_.closed.begin()); }
    bar_.stopEdit(); dropView(t); t->win = nullptr; tabs_.erase(tabs_.begin() + i);
    if (tabs_.empty() && s_.windows.size() > 1) { closeEmpty(); return; }
    if (tabs_.empty()) { cur_ = 0; addTab(L"", L"New tab", false); select(0); editAddress(); return; }
    if (i < cur_) { cur_--; refresh(); later(); } else if (i == cur_) { cur_ = (std::min)(i, (int)tabs_.size() - 1); select(cur_); } else { refresh(); later(); }
}
void Window::closeAll() {
    int n = 0; bar_.stopEdit();
    for (auto& t : tabs_) { if (!t->url.empty()) { s_.closed.push_back({ t->url, t->title }); n++; } dropView(t); t->win = nullptr; }
    tabs_.clear(); cur_ = 0; addTab(L"", L"New tab", false); select(0); bar_.edit(L""); if (n) say((n == 1 ? L"1 tab closed." : std::to_wstring(n) + L" tabs closed.") + std::wstring(L" Ctrl+Shift+T brings them back."));
}
// ---- right click on a tab ----
int Window::pins() const { int n = 0; for (auto& t : tabs_) n += t->pinned; return n; }
int Window::slotFor(const TabPtr& t, int want) const { int n = pins(); return t->pinned ? (std::min)(want, n - 1) : (std::max)(want, n); }
void Window::pin(const TabPtr& t, bool on) {
    int from = indexOf(t.get()); if (from < 0 || t->pinned == on) return;
    int to = on ? pins() : pins() - 1; t->pinned = on; if (from != to) reorder(from, to); else { refresh(); bar_.relayout(); later(); }
}
// Closes several at once, and ends on `keep`. Ctrl+Shift+T brings them back one by one.
void Window::closeWhere(const TabPtr& keep, const std::function<bool(int)>& which) {
    std::vector<TabPtr> stay; int n = 0; auto front = current(); bar_.stopEdit();
    for (int i = 0; i < count(); i++) {
        auto t = tabs_[i]; if (t == keep || !which(i)) { stay.push_back(t); continue; }
        if (!t->url.empty()) s_.closed.push_back({ t->url, t->title }); dropView(t); t->win = nullptr; n++;
    }
    if (!n) return;
    tabs_ = std::move(stay); int at = indexOf(front.get());
    if (at >= 0) { cur_ = at; refresh(); later(); } else { cur_ = indexOf(keep.get()); select(cur_); }
    say(n == 1 ? L"1 tab closed. Ctrl+Shift+T brings it back." : std::to_wstring(n) + L" tabs closed. Ctrl+Shift+T brings them back.");
}
void Window::moveTo(const TabPtr& t, Window* w) {
    if (!w) {
        RECT r; WINDOWPLACEMENT p{ sizeof p }; GetWindowPlacement(h_, &p); r = p.rcNormalPosition; int d = (int)(28 * scaleOf(h_)); OffsetRect(&r, d, d);
        w = s_.open(&r); if (!w) return; release(t); w->adopt(t, 0); ShowWindow(w->hwnd(), SW_SHOW);
    } else { release(t); w->adopt(t, w->count()); }
    SetForegroundWindow(w->hwnd()); w->settle(); closeEmpty();
}
void Window::tabActions(int i, POINT at) {
    auto t = tabs_[i]; int n = count(), loose = 0, left = 0, right = 0;
    for (int k = 0; k < n; k++) if (k != i && !tabs_[k]->pinned) { loose++; (k < i ? left : right)++; }   // like Chrome, closing many spares pinned tabs
    auto row = [](int id, wchar_t icon, std::wstring text, std::wstring keys = L"", bool can = true) { Row r; r.id = id; r.icon = icon; r.text = std::move(text); r.right = std::move(keys); r.off = !can; return r; };
    std::vector<Row> r = { row(1, 0xE710, L"New tab to the left"), row(2, 0xE710, L"New tab to the right"), row(3, 0xE8A7, L"Move to new window", L"", n > 1) };
    std::vector<Window*> others; for (auto& w : s_.windows) if (w.get() != this && !w->tabs_.empty() && others.size() < 5) others.push_back(w.get());
    for (size_t k = 0; k < others.size(); k++) { auto& c = *others[k]->current(); r.push_back(row(100 + (int)k, 0xE8A7, L"Move to window: " + (c.url.empty() ? L"New tab" : c.title.empty() ? shortAddress(c.url) : c.title))); }
    r.push_back({}); r.push_back(row(4, 0xE72C, L"Reload", L"", !t->url.empty())); r.push_back(row(5, 0xE8C8, L"Duplicate", L"", !t->url.empty()));
    r.push_back(row(6, t->pinned ? 0xE77A : 0xE718, t->pinned ? L"Unpin" : L"Pin")); r.push_back(row(7, t->muted ? 0xE767 : 0xE74F, t->muted ? L"Unmute tab" : L"Mute tab", L"", t->view != nullptr && !t->url.empty()));
    r.push_back({}); r.push_back(row(8, 0xE8BB, L"Close", i == cur_ ? L"Ctrl+W" : L"")); r.push_back(row(9, L' ', L"Close other tabs", L"", loose > 0)); r.push_back(row(10, L' ', L"Close tabs to the left", L"", left > 0)); r.push_back(row(11, L' ', L"Close tabs to the right", L"", right > 0));
    r.push_back({}); r.push_back(row(12, 0xE7A7, L"Reopen closed tab", L"Ctrl+Shift+T", !s_.closed.empty()));
    showMenu(h_, kTabActions, at, false, 270, r, [this, t, others](int id) {
        int i = indexOf(t.get()); if (i < 0) return;   // it closed while the menu was open
        switch (id) {
        case 1: case 2: addTab(L"", L"New tab", true, id == 1 ? i : i + 1); editAddress(); break;
        case 3: moveTo(t, nullptr); break;
        case 4: if (t->view) t->view->Reload(); else ensureView(t); break;
        case 5: addTab(t->url, t->title, true, i + 1); break;
        case 6: pin(t, !t->pinned); break; case 7: mute(t, !t->muted); break; case 8: closeTab(i); break;
        case 9: closeWhere(t, [this](int k) { return !tabs_[k]->pinned; }); break;
        case 10: closeWhere(t, [this, i](int k) { return k < i && !tabs_[k]->pinned; }); break;
        case 11: closeWhere(t, [this, i](int k) { return k > i && !tabs_[k]->pinned; }); break;
        case 12: reopen(); break;
        default: for (auto& w : s_.windows) if (id >= 100 && w.get() == others[id - 100]) { moveTo(t, w.get()); break; }
        } });
}
void Window::reopen() { if (s_.closed.empty()) return; auto p = s_.closed.back(); s_.closed.pop_back(); addTab(p.url, p.title, true); }
void Window::moveOn(int step) { int n = (int)tabs_.size(); select((cur_ + step + n) % n); }
void Window::dropView(const TabPtr& t) { if (t->ctl) note("tab", L"tab " + std::to_wstring(t->id) + L" " + L"view closed"); if (t->ctl) t->ctl->Close(); t->ctl.Reset(); t->view.Reset(); t->suspended = false; t->loading = false; t->loud = false; }
void Window::navigate(const TabPtr& t, const std::wstring& url) {
    bool was = t->url.empty(); t->url = url; if (was) t->title = L""; t->icon.Reset(); t->ghost.clear(); t->shown.Reset(); t->waking = false; t->future.clear();
    if (t->view) { if (FAILED(t->view->Navigate(url.c_str()))) say(L"That address can't be opened."); showView(t, indexOf(t.get()) == cur_); } else ensureView(t);
    refresh(); InvalidateRect(h_, nullptr, FALSE); if (t == current()) focusPage(); later();
}
void Window::ensureView(const TabPtr& t) {
    if (t->ctl || t->creating || !engine_.ready()) return;
    t->creating = true; t->loading = !t->url.empty();
    engine_.createView(h_, [t](HRESULT hr, ICoreWebView2Controller* c) {
        t->creating = false; if (!t->win) { if (c) c->Close(); return; }   // closed meanwhile
        t->win->viewReady(t, hr, c); });
}
void Window::viewReady(const TabPtr& t, HRESULT hr, ICoreWebView2Controller* c) {
    if (FAILED(hr) || !c) {   // a previous Peek may still be letting go of the profile
        { wchar_t x[40]; swprintf_s(x, L"no view (%08lX)", (unsigned long)hr); logLine(Level::Warn, "tab", L"tab " + std::to_wstring(t->id) + L" " + x); }
        t->loading = false; if (++engineTries_ < 40) SetTimer(h_, kEngine, 250, nullptr); else say(L"The page engine didn't start. Close Peek and open it again."); refresh(); return; }
    engineTries_ = 0; t->ctl = c; c->get_CoreWebView2(&t->view); wire(t); note("tab", L"tab " + std::to_wstring(t->id) + L" " + L"view ready"); t->waking = !t->ghost.empty();
    if (t->waking) after(6000, [t] { if (t->win) t->win->wake(t); });   // however slow the page is
    HWND in = nullptr; c->get_ParentWindow(&in); if (in != h_) c->put_ParentWindow(h_);   // dragged to another window while it was starting
    bool front = t == current(); showView(t, front); s_.attachExtensions(t->view.Get());
    SetWindowPos(bar_.hwnd(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (front && !bar_.editing() && !s_.drag.pressed()) focusPage();
    refresh();
}
void Window::wire(const TabPtr& t) {
    std::weak_ptr<Tab> weak = t; Shared* shared = &s_; auto* v = t->view.Get();
    ComPtr<ICoreWebView2Settings> s; v->get_Settings(&s); ComPtr<ICoreWebView2Settings4> s4;
    if (SUCCEEDED(s.As(&s4))) { s4->put_IsPasswordAutosaveEnabled(FALSE); s4->put_IsGeneralAutofillEnabled(TRUE); }   // password saving stays off: engine 159.0.4402.72 dies when a sign-in window closes with a password waiting to be saved
    v->add_SourceChanged(Callback<ICoreWebView2SourceChangedEventHandler>([weak](ICoreWebView2* w, ICoreWebView2SourceChangedEventArgs*) {
        auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; CoText u; w->get_Source(&u); if (u.str() != L"about:blank" || !k->url.empty()) k->url = u.str(); W.refresh(); W.later(); return S_OK; }).Get(), nullptr);
    v->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([weak](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) {
        auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; CoText u; a->get_Uri(&u); if (u.str() == L"about:blank" && k->url.empty()) return S_OK;
        if (W.store_.sawOrigin(u.str())) W.store_.saveOrigins();
        k->went = GetTickCount64(); BOOL re = FALSE; a->get_IsRedirected(&re); note("page", L"tab " + std::to_wstring(k->id) + L" " + (re ? L"sent on to " : L"opens ") + logUrl(u.str()));
        bool was = k->url.empty(); k->loading = true; k->url = u.str(); if (was) W.showView(k, k == W.current()); W.refresh(); return S_OK; }).Get(), nullptr);
    v->add_FrameNavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([shared](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) { auto& store_ = shared->store; CoText u; a->get_Uri(&u); if (store_.sawOrigin(u.str())) store_.saveOrigins(); return S_OK; }).Get(), nullptr);
    // Engine bug, seen in 159.0.4402.72: a site asking to turn a password into a passkey by itself ("conditional" create)
    // stops the whole engine, right after a password. Say no the way the standard
    // allows, and say up front that it isn't offered. Passkeys a person asks for still work.
    v->AddScriptToExecuteOnDocumentCreated(L"(()=>{const C=self.CredentialsContainer,P=self.PublicKeyCredential;if(!C||!C.prototype.create)return;const make=C.prototype.create;"
        L"C.prototype.create={create(o){if(o&&o.mediation==='conditional')return Promise.reject(new DOMException('The operation is not allowed.','NotAllowedError'));return make.apply(this,arguments)}}.create;"
        L"if(P&&P.getClientCapabilities){const caps=P.getClientCapabilities.bind(P);P.getClientCapabilities={async getClientCapabilities(){return{...await caps(),conditionalCreate:false}}}.getClientCapabilities}})()", nullptr);
    v->AddScriptToExecuteOnDocumentCreated(ext_.bridge().c_str(), Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([t](HRESULT, LPCWSTR) {
        // Only now may the first page load: before this, an extension's own page would miss the bridge.
        auto todo = std::move(t->onView); t->onView.clear(); if (!t->view) return S_OK; if (!todo.empty()) for (auto& f : todo) f(); else if (!t->url.empty()) t->view->Navigate(t->url.c_str()); return S_OK; }).Get());
    // Peek's own pages: served from the exe, and the only pages Peek takes orders from.
    v->AddWebResourceRequestedFilter(L"peek://*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    v->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>([shared](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* a) { shared->serve(a); return S_OK; }).Get(), nullptr);
    v->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([weak](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) {
        CoText src, j; a->get_Source(&src); auto k = weak.lock(); if (!k || !k->win || !startsWith(src.str(), L"peek://")) return S_OK; a->get_WebMessageAsJson(&j); Json m; if (Json::parse(toUtf8(j.str()), m)) k->win->pageAsked(k, m[L"do"].text, m[L"id"].text); return S_OK; }).Get(), nullptr);
    v->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([weak](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* a) {
        auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; k->loading = false; BOOL ok; a->get_IsSuccess(&ok); COREWEBVIEW2_WEB_ERROR_STATUS why; a->get_WebErrorStatus(&why); int code = 0; ComPtr<ICoreWebView2NavigationCompletedEventArgs2> a2; if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a2)))) a2->get_HttpStatusCode(&code);
        logLine(ok ? Level::Info : Level::Warn, "page", L"tab " + std::to_wstring(k->id) + L" " + (ok ? L"loaded" : L"failed, error " + std::to_wstring((int)why)) + L" in " + std::to_wstring(GetTickCount64() - k->went) + L" ms, status " + std::to_wstring(code) + L" " + logUrl(k->url)); if (ok && !k->url.empty()) { W.store_.visited({ k->url, k->title }); W.later(); } if (k == W.current()) SetTimer(W.h_, kBadge, 800, nullptr); W.refresh(); return S_OK; }).Get(), nullptr);
    ComPtr<ICoreWebView2_2> v2; if (SUCCEEDED(t->view.As(&v2))) v2->add_DOMContentLoaded(Callback<ICoreWebView2DOMContentLoadedEventHandler>([weak](ICoreWebView2* w, ICoreWebView2DOMContentLoadedEventArgs*) {
        auto k = weak.lock(); if (!k || !k->win || !k->waking) return S_OK;
        // Scroll as soon as the page is tall enough, for up to three seconds, unless the user scrolls first.
        std::wstring y = std::to_wstring((int)k->scroll); if (k->scroll > 0) w->ExecuteScript((L"(()=>{const y=" + y + L",end=performance.now()+3000;let mine=true;for(const e of ['wheel','touchstart','keydown','mousedown'])addEventListener(e,()=>mine=false,{once:true,passive:true});const go=()=>{if(!mine)return;scrollTo({top:y,behavior:'instant'});if(Math.abs(scrollY-y)>2&&performance.now()<end)setTimeout(go,60)};go()})()").c_str(), nullptr);
        k->win->after(450, [k] { if (k->win) k->win->wake(k); }); return S_OK; }).Get(), nullptr);
    v->add_DocumentTitleChanged(Callback<ICoreWebView2DocumentTitleChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) {
        auto k = weak.lock(); if (!k || !k->win || k->url.empty()) return S_OK; auto& W = *k->win; CoText x; w->get_DocumentTitle(&x); k->title = x.str(); for (auto& r : W.store_.recent) if (samePage(r.url, k->url)) r.title = k->title; W.refresh(); W.later(); return S_OK; }).Get(), nullptr);
    v->add_HistoryChanged(Callback<ICoreWebView2HistoryChangedEventHandler>([weak](ICoreWebView2*, IUnknown*) { auto k = weak.lock(); if (k && k->win) k->win->refresh(); return S_OK; }).Get(), nullptr);
    v->add_WindowCloseRequested(Callback<ICoreWebView2WindowCloseRequestedEventHandler>([weak](ICoreWebView2*, IUnknown*) { auto k = weak.lock(); if (k) note("tab", L"tab " + std::to_wstring(k->id) + L" " + L"asked to close itself"); if (k && k->win) PostMessageW(k->win->h_, WM_APP + 2, 0, (LPARAM)k.get()); return S_OK; }).Get(), nullptr);
    v->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>([weak](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* a) {
        auto k = weak.lock(); if (k && k->win) k->win->onNewWindow(k, a); return S_OK; }).Get(), nullptr);
    v->add_ProcessFailed(Callback<ICoreWebView2ProcessFailedEventHandler>([weak](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs* a) {
        COREWEBVIEW2_PROCESS_FAILED_KIND kind; a->get_ProcessFailedKind(&kind); auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win;
        std::wstring d = L"kind " + std::to_wstring((int)kind); ComPtr<ICoreWebView2ProcessFailedEventArgs2> a2; ComPtr<ICoreWebView2ProcessFailedEventArgs3> a3; if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a2)))) { COREWEBVIEW2_PROCESS_FAILED_REASON r; int e = 0; CoText what; a2->get_Reason(&r); a2->get_ExitCode(&e); a2->get_ProcessDescription(&what); wchar_t x[80]; swprintf_s(x, L", reason %d, exit code %08X, ", (int)r, (unsigned)e); d += x + what.str(); }
        if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a3)))) { CoText file; a3->get_FailureSourceModulePath(&file); if (file.p && *file.p) d += L", in " + file.str(); }
        logLine(Level::Fail, "engine", L"tab " + std::to_wstring(k->id) + L" saw a process fail: " + d + L" " + logUrl(k->url));
        if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED) PostMessageW(W.s_.hub, kEngineGone, W.s_.engineRun, 0);
        else if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_UNRESPONSIVE) W.s_.failed("page-stuck", L"A page isn't answering", L"It may recover by itself. If not, reload it with F5 or close its tab.", d);
        else if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED) { k->loading = false; W.refresh(); W.s_.failed("page-crash", L"A page crashed", L"Press F5 in its tab to load it again. The rest of Peek is fine.", d); }
        return S_OK; }).Get(), nullptr);
    v->add_ContainsFullScreenElementChanged(Callback<ICoreWebView2ContainsFullScreenElementChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) {
        BOOL f; w->get_ContainsFullScreenElement(&f); auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; if (k != W.current()) return S_OK; if (f && !W.full_) { W.pageFull_ = true; W.setFull(true); } else if (!f && W.pageFull_) { W.setFull(false); } return S_OK; }).Get(), nullptr);
    ComPtr<ICoreWebView2_4> v4; if (SUCCEEDED(t->view.As(&v4))) v4->add_DownloadStarting(Callback<ICoreWebView2DownloadStartingEventHandler>([shared, weak](ICoreWebView2* w, ICoreWebView2DownloadStartingEventArgs* a) {
        ComPtr<ICoreWebView2DownloadOperation> op; a->get_DownloadOperation(&op); shared->downloads++; note("download", L"starts"); auto done = std::make_shared<bool>(false);
        auto file = std::make_shared<Saved>(); auto& list = shared->store.downloads; list.insert(list.begin(), file);
        op->add_StateChanged(Callback<ICoreWebView2StateChangedEventHandler>([shared, done, file](ICoreWebView2DownloadOperation* o, IUnknown*) { CoText path; o->get_ResultFilePath(&path); file->path = path.str(); COREWEBVIEW2_DOWNLOAD_STATE x; o->get_State(&x); if (x != COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS && !*done) { *done = true; shared->downloads--; note("download", x == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED ? L"finished" : L"stopped"); file->state = x == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED ? 1 : 2; shared->store.saveDownloads(); shared->tellPages(); } return S_OK; }).Get(), nullptr);
        CoText path; a->get_ResultFilePath(&path); file->path = path.str();
        shared->tellPages();
        // The address was a download, not a page: a tab opened only for it goes back to a new tab.
        CoText src; w->get_Source(&src); if (auto k = weak.lock(); k && k->win && src.str() == L"about:blank" && !k->url.empty()) { k->url.clear(); k->title.clear(); k->loading = false; k->win->showView(k, k == k->win->current()); k->win->refresh(); InvalidateRect(k->win->h_, nullptr, FALSE); }
        return S_OK; }).Get(), nullptr);
    ComPtr<ICoreWebView2_8> v8; if (SUCCEEDED(t->view.As(&v8))) {   // muted by the speaker on the tab or by an extension: both end up here
        if (t->muted) v8->put_IsMuted(TRUE);
        v8->add_IsMutedChanged(Callback<ICoreWebView2IsMutedChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) { ComPtr<ICoreWebView2_8> q; w->QueryInterface(IID_PPV_ARGS(&q)); BOOL m = FALSE; q->get_IsMuted(&m); if (auto k = weak.lock()) { k->muted = m; if (k->win) k->win->refresh(); } return S_OK; }).Get(), nullptr);
        v8->add_IsDocumentPlayingAudioChanged(Callback<ICoreWebView2IsDocumentPlayingAudioChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) { ComPtr<ICoreWebView2_8> q; w->QueryInterface(IID_PPV_ARGS(&q)); BOOL m = FALSE; q->get_IsDocumentPlayingAudio(&m); if (auto k = weak.lock()) { k->loud = m; if (k->win) k->win->refresh(); } return S_OK; }).Get(), nullptr);
    }
    ComPtr<ICoreWebView2_15> v15; if (SUCCEEDED(t->view.As(&v15))) v15->add_FaviconChanged(Callback<ICoreWebView2FaviconChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) {
        ComPtr<ICoreWebView2_15> x; w->QueryInterface(IID_PPV_ARGS(&x)); CoText uri; x->get_FaviconUri(&uri); auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; if (!uri.p || !*uri.p) { k->icon.Reset(); W.refresh(); return S_OK; }
        x->GetFavicon(COREWEBVIEW2_FAVICON_IMAGE_FORMAT_PNG, Callback<ICoreWebView2GetFaviconCompletedHandler>([weak](HRESULT, IStream* st) {
            auto q = weak.lock(); if (!q || !st) return S_OK; std::vector<BYTE> b; BYTE buf[4096]; ULONG n; while (SUCCEEDED(st->Read(buf, sizeof buf, &n)) && n && b.size() < 4u << 20) b.insert(b.end(), buf, buf + n);
            q->icon = loadPicture(b); if (q->win) q->win->refresh(); return S_OK; }).Get());
        return S_OK; }).Get(), nullptr);
    t->ctl->add_AcceleratorKeyPressed(Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>([weak](ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* a) {
        COREWEBVIEW2_KEY_EVENT_KIND kind; a->get_KeyEventKind(&kind); if (kind != COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN && kind != COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN) return S_OK;
        COREWEBVIEW2_PHYSICAL_KEY_STATUS st; a->get_PhysicalKeyStatus(&st); UINT k; a->get_VirtualKey(&k); if (k != VK_TAB && st.WasKeyDown) return S_OK;
        auto q = weak.lock(); if (q && q->win && q->win->key(k)) a->put_Handled(TRUE); return S_OK; }).Get(), nullptr);
}
void Window::onNewWindow(const TabPtr& k, ICoreWebView2NewWindowRequestedEventArgs* a) {
    CoText u; a->get_Uri(&u); BOOL user = FALSE; a->get_IsUserInitiated(&user); a->put_Handled(TRUE);
    if (startsWith(u.str(), ext_.bridgeUrl())) { s_.extensionSays(u.str().substr(ext_.bridgeUrl().size())); return; }
    // Pages may not open tabs on their own; extensions may.
    ComPtr<ICoreWebView2NewWindowRequestedEventArgs3> a3; ComPtr<ICoreWebView2FrameInfo> from; CoText src; a->QueryInterface(IID_PPV_ARGS(&a3)); if (a3) a3->get_OriginalSourceFrameInfo(&from); if (from) from->get_Source(&src);
    bool fromExtension = !src.p || !*src.p || startsWith(src.str(), L"chrome-extension:");
    if (startsWith(u.str(), L"peek:") && !fromExtension) return;
    note("popup", L"tab " + std::to_wstring(k->id) + L" " + (user ? L"clicked open " : L"opens by itself ") + logUrl(u.str()));
    if (!user && src.p && *src.p && !startsWith(src.str(), L"chrome-extension:")) { say(L"Pop-up blocked: " + shortAddress(u.str()).substr(0, 60)); return; }
    ComPtr<ICoreWebView2Deferral> wait; a->GetDeferral(&wait); ComPtr<ICoreWebView2NewWindowRequestedEventArgs> args = a;
    bool behind = GetAsyncKeyState(VK_CONTROL) < 0 && GetAsyncKeyState(VK_SHIFT) >= 0; if (GetAsyncKeyState(VK_MBUTTON) & 1) behind = true; if (s_.takeBehind(u.str())) behind = true;
    auto n = std::make_shared<Tab>(); n->win = this; n->url = u.str(); n->seen = GetTickCount64(); int at = (std::max)(indexOf(k.get()) + 1, pins());
    n->onView.push_back([n, args, wait] { args->put_NewWindow(n->view.Get()); wait->Complete(); });   // keeps window.opener, which sign-in pop-ups need
    tabs_.insert(tabs_.begin() + at, n); if (at <= cur_) cur_++; ensureView(n); if (!behind) select(at); else refresh(); later();
}
// Two steps. A tab out of sight is frozen, which keeps the page as it was. Later it is let go: only a "ghost" stays, a
// small picture with its scroll place and history, and the page loads behind that picture on the way back.
// Never let go: pinned tabs, and pages served by this PC, whose server may stop when its last page leaves.
// A tab that is playing, or has something typed in it, is left alone.
void Window::sleepTabs() {
    MEMORYSTATUSEX ram{ sizeof ram }; GlobalMemoryStatusEx(&ram); bool tight = ram.dwMemoryLoad >= 85;
    ULONGLONG now = GetTickCount64(), sleepMs = s_.sleepMs, dropMs = tight ? s_.dropMs / 4 : s_.dropMs; if (tight) sleepMs /= 4;
    if (s_.downloads) return;
    bool saver = store_.number[L"saver"] == 1;   // the user's switch: with it off a tab is only ever frozen, so nothing on a page is lost
    for (int i = 0; i < count(); i++) {
        auto t = tabs_[i]; if (i == cur_ || !t->ctl || t->loading || t->leaving || now - t->seen < (std::min)(sleepMs, dropMs)) continue;
        bool drop = saver && now - t->seen >= dropMs && !t->pinned && !isLocalSite(t->url); if (t->suspended && !drop) continue;
        ComPtr<ICoreWebView2_8> v8; BOOL loud = FALSE; if (SUCCEEDED(t->view.As(&v8))) v8->get_IsDocumentPlayingAudio(&loud); if (loud) { t->seen = now; continue; }
        if (t->suspended) { letGo(t); continue; }   // checked before it was frozen, and nothing ran since
        t->view->ExecuteScript(L"[...document.querySelectorAll('video,audio')].some(m=>!m.paused&&!m.ended)||[...document.querySelectorAll('input,textarea')].some(e=>!['hidden','checkbox','radio','submit','button'].includes(e.type)&&e.value!==e.defaultValue)||[...document.querySelectorAll('[contenteditable=\"\"],[contenteditable=true]')].some(e=>e.textContent.trim())",
            Callback<ICoreWebView2ExecuteScriptCompletedHandler>([t, drop](HRESULT, LPCWSTR r) {   // the tab may have changed windows, or closed, by the time its page answers
                if (!t->win || t == t->win->current() || !t->ctl) return S_OK; if (r && !wcscmp(r, L"true")) { t->seen = GetTickCount64(); return S_OK; }
                if (drop) { t->win->letGo(t); return S_OK; }
                ComPtr<ICoreWebView2_3> v3; if (SUCCEEDED(t->view.As(&v3))) v3->TrySuspend(Callback<ICoreWebView2TrySuspendCompletedHandler>([t](HRESULT, BOOL ok) { if (ok && t->win && t != t->win->current()) { note("tab", L"tab " + std::to_wstring(t->id) + L" " + L"frozen"); t->suspended = true; t->win->refresh(); } return S_OK; }).Get());
                return S_OK; }).Get());
    }
}
// The engine draws nothing for a hidden page, so it is shown off the edge of the window for a moment to be pictured.
void Window::letGo(const TabPtr& t) {
    note("tab", L"tab " + std::to_wstring(t->id) + L" " + L"being let go"); t->leaving = true; auto view = t->view;
    auto finish = [t] { if (!t->leaving) return; t->leaving = false; if (!t->win || t == t->win->current()) return; t->win->dropView(t); t->win->refresh(); };
    after(4000, finish);   // a page that can't be pictured is let go without one
    t->ctl->put_Bounds(aside(pageRect())); t->ctl->put_IsVisible(TRUE); t->suspended = false;
    Engine::cdp(view.Get(), L"", L"Page.getNavigationHistory", L"{}", [t](bool, const std::wstring& j) {
        Json h; if (!Json::parse(toUtf8(j), h) || h[L"entries"].items.empty()) return; int at = (int)h[L"currentIndex"].number; auto& e = h[L"entries"].items;
        if (at > 0) { t->past.clear(); for (int i = 0; i < at; i++) t->past.push_back(e[i][L"url"].text); }
        if (at + 1 < (int)e.size()) { t->future.clear(); for (int i = (int)e.size() - 1; i > at; i--) t->future.push_back(e[i][L"url"].text); } });
    view->ExecuteScript(L"scrollY", Callback<ICoreWebView2ExecuteScriptCompletedHandler>([t, view, finish](HRESULT, LPCWSTR y) {
        t->scroll = y ? _wtof(y) : 0;
        t->win ? t->win->after(350, [t, view, finish] {
            ComPtr<IStream> s; s.Attach(SHCreateMemStream(nullptr, 0)); if (!s || !t->leaving) return;
            view->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_JPEG, s.Get(), Callback<ICoreWebView2CapturePreviewCompletedHandler>([t, s, finish](HRESULT hr) {
                STATSTG st{}; LARGE_INTEGER z{}; if (t->leaving && SUCCEEDED(hr) && SUCCEEDED(s->Stat(&st, STATFLAG_NONAME)) && st.cbSize.QuadPart < 8 << 20) { t->ghost.resize((size_t)st.cbSize.QuadPart); s->Seek(z, STREAM_SEEK_SET, nullptr); ULONG n; s->Read(t->ghost.data(), (ULONG)t->ghost.size(), &n); }
                if (t->win) t->win->after(0, finish); return S_OK; }).Get()); }) : void();
        return S_OK; }).Get());
}
// The page is ready behind its picture: put it back where it was and swap them.
void Window::wake(const TabPtr& t) {
    if (!t->waking) return; t->waking = false; t->ghost.clear(); t->shown.Reset(); if (t == current()) { showView(t, true); InvalidateRect(h_, nullptr, FALSE); focusPage(); }
}
// Back or forward past the point where the tab was let go. The page's own history starts fresh there.
bool Window::jump(const TabPtr& t, bool back) {
    auto& from = back ? t->past : t->future; auto& to = back ? t->future : t->past; if (from.empty()) return false;
    BOOL own = FALSE; if (t->view) { t->view->get_CanGoBack(&own); if (own) return false; }
    to.push_back(t->url); t->url = from.back(); from.pop_back(); t->title.clear(); dropView(t); ensureView(t); refresh(); InvalidateRect(h_, nullptr, FALSE); return true;
}
void Window::after(UINT ms, std::function<void()> f) {
    auto* p = new std::function<void()>(std::move(f));   // on the hub window, which outlives this one
    SetTimer(s_.hub, (UINT_PTR)p, ms, [](HWND h, UINT, UINT_PTR k, DWORD) { KillTimer(h, k); std::unique_ptr<std::function<void()>> g((std::function<void()>*)k); (*g)(); });
}

// ---- opening from outside ----
bool Window::show(const std::wstring& url, bool reload) {
    for (int i = 0; i < count(); i++) if (samePage(tabs_[i]->url, url)) { bool live = tabs_[i]->view != nullptr; select(i); bar_.flash(i); if (reload && live) tabs_[i]->view->Reload(); return true; }
    return false;
}
void Window::open(const std::wstring& url) { if (!tabs_.empty() && blank()) navigate(current(), url); else addTab(url, L"", true); }
void Window::raise() {
    if (IsIconic(h_)) ShowWindow(h_, SW_RESTORE);
    if (!SetForegroundWindow(h_)) { SetWindowPos(h_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); if (!pinned_) SetWindowPos(h_, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
}
// ---- layout ----
float Window::top() const { return hidden_ || full_ ? 0 : bar::kHeight; }
RECT Window::pageRect() const {
    RECT r; GetClientRect(h_, &r); float s = scaleOf(h_); r.top = (LONG)(top() * s);
    if (phone_ && !pageFull_) {
        r.top += (LONG)(36 * s); int w = (int)((land_ ? kTall[width_] : kWide[width_]) * s), k = (int)((land_ ? kWide[width_] : kTall[width_]) * s);
        if (w < r.right) { r.left = (r.right - w) / 2; r.right = r.left + w; } if (r.top + k < r.bottom) r.bottom = r.top + k;
    }
    if (r.bottom < r.top) r.bottom = r.top; return r;
}
void Window::layout() {
    if (!bar_.hwnd()) return;
    RECT r; GetClientRect(h_, &r); float s = scaleOf(h_); int bh = (int)(bar::kHeight * s + .5f); bool floats = hidden_ || full_;
    int y = floats ? (int)(-bh + bh * (revealed_ ? slide_ : 1 - slide_)) : 0; bool show = !floats || revealed_ || slide_ < 1;
    SetWindowPos(bar_.hwnd(), HWND_TOP, 0, y, r.right, bh, SWP_NOACTIVATE | (show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    if (auto t = current(); t->ctl) t->ctl->put_Bounds(t->waking ? aside(pageRect()) : pageRect());
}
void Window::refresh() {
    if (!bar_.hwnd() || tabs_.empty()) return;
    BarModel m; m.active = cur_; m.phone = phone_; m.pinned = pinned_; m.maximised = IsZoomed(h_);
    for (auto& t : tabs_) { BarTab b; b.id = t.get(); b.url = t->url; b.title = t->url.empty() ? L"New tab" : t->title; b.address = t->url.empty() ? L"New tab" : shortAddress(t->url); b.insecure = notSecure(t->url); b.pinned = t->pinned; b.sound = t->muted ? 2 : t->loud ? 1 : 0; b.icon = t->icon; b.loading = t->loading; b.asleep = t->suspended || (!t->ctl && !t->creating && !t->url.empty() && t != current()); if (startsWith(t->url, L"chrome-extension://")) { int e = ext_.find(hostOf(t->url)); if (e >= 0) { b.address = L"peek-extension://" + ext_.all()[e].name + b.address.substr((std::min)(b.address.size(), b.address.find(L'/', 17))); if (!b.icon) b.icon = ext_.all()[e].icon; } } b.url = peekName(b.url); m.tabs.push_back(std::move(b)); }
    for (int i : barExtensions()) {
        auto& e = ext_.all()[i]; BarExtension b{ e.name, e.badge, e.icon };
        if (e.id == kBlocker) { auto h = hostOf(current()->url); bool off = h.empty() || !ext_.allowedBy(h).empty(); b.glyph = 0xEA18; b.on = !off; b.badge.clear(); b.name = off ? (h.empty() ? L"Ad blocker" : L"Ads allowed on " + h) : L"Blocking ads on " + h; }
        m.extensions.push_back(std::move(b));
    }
    if (auto v = current()->view) { BOOL b = FALSE, f = FALSE; v->get_CanGoBack(&b); v->get_CanGoForward(&f); m.canBack = b || !current()->past.empty(); m.canForward = f || (!b && !current()->future.empty()); }
    bar_.set(std::move(m)); auto t = current(); std::wstring n = t->url.empty() ? L"Peek" : (t->title.empty() ? shortAddress(t->url) : t->title) + L" - Peek";
    wchar_t now[512]; GetWindowTextW(h_, now, 512); if (n.substr(0, 511) != now) SetWindowTextW(h_, n.c_str());
}
void Window::later() { dirty_ = true; SetTimer(h_, kSave, 2000, nullptr); }
SavedWindow Window::saved() const {
    SavedWindow o; for (int i = 0; i < count(); i++) if (!tabs_[i]->url.empty()) { if (i == cur_) o.active = (int)o.tabs.size(); o.tabs.push_back({ tabs_[i]->url, tabs_[i]->title, tabs_[i]->pinned }); }
    WINDOWPLACEMENT w = before_; if (!full_) GetWindowPlacement(h_, &w);
    // rcNormalPosition is in workspace coordinates; convert so a taskbar on top or left doesn't shift the window.
    MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(h_, MONITOR_DEFAULTTONEAREST), &mi); RECT r = w.rcNormalPosition; OffsetRect(&r, mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top);
    o.x = r.left; o.y = r.top; o.w = r.right - r.left; o.h = r.bottom - r.top; o.max = w.showCmd == SW_SHOWMAXIMIZED; store_.number[L"phone"] = width_; return o;
}

// ---- switches ----
void Window::setPhone(bool on) { phone_ = on; layout(); refresh(); InvalidateRect(h_, nullptr, FALSE); }
void Window::setPin(bool on) { pinned_ = on; SetWindowPos(h_, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); refresh(); }
void Window::setHidden(bool on) {
    hidden_ = on; revealed_ = false; slide_ = 1; bar_.stopEdit(); if (on) { SetTimer(h_, kReveal, 60, nullptr); say(L"Bar hidden. Touch the top edge or press F9."); } else if (!full_) KillTimer(h_, kReveal);
    layout(); InvalidateRect(h_, nullptr, FALSE);
}
void Window::setFull(bool on) {
    if (on == full_) return;
    if (on) { before_.length = sizeof before_; GetWindowPlacement(h_, &before_); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(h_, MONITOR_DEFAULTTONEAREST), &mi); full_ = true; revealed_ = false; slide_ = 1; bar_.stopEdit();
        SetWindowLongPtrW(h_, GWL_STYLE, GetWindowLongPtrW(h_, GWL_STYLE) & ~WS_OVERLAPPEDWINDOW); auto& r = mi.rcMonitor; SetWindowPos(h_, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED); if (!pageFull_) SetTimer(h_, kReveal, 60, nullptr);
    } else { full_ = false; pageFull_ = false; SetWindowLongPtrW(h_, GWL_STYLE, GetWindowLongPtrW(h_, GWL_STYLE) | WS_OVERLAPPEDWINDOW); SetWindowPlacement(h_, &before_); SetWindowPos(h_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); if (!hidden_) KillTimer(h_, kReveal); }
    layout(); refresh(); InvalidateRect(h_, nullptr, FALSE);
}
void Window::reveal(bool on) {
    if (on == revealed_) return;
    revealed_ = on; BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0); slide_ = moves ? 0.f : 1.f; slideAt_ = GetTickCount64(); if (moves) SetTimer(h_, kSlide, 10, nullptr); layout();
}
void Window::pollEdge() {
    POINT p; GetCursorPos(&p); HWND under = WindowFromPoint(p); bool ours = under && GetAncestor(under, GA_ROOT) == h_; POINT c = p; ScreenToClient(h_, &c); float s = scaleOf(h_); RECT r; GetClientRect(h_, &r); bool across = c.x >= 0 && c.x < r.right;
    if (!revealed_) { if (ours && across && c.y >= 0 && c.y < 5 * s && GetAsyncKeyState(VK_LBUTTON) >= 0) { awaySince_ = 0; reveal(true); } return; }
    bool stay = bar_.editing() || menuOpen() || (across && c.y >= -8 * s && c.y < (bar::kHeight + 4) * s);
    if (stay) awaySince_ = 0; else if (!awaySince_) awaySince_ = GetTickCount64(); else if (GetTickCount64() - awaySince_ > 450) { awaySince_ = 0; reveal(false); }
}
void Window::editAddress() { if ((hidden_ || full_) && !revealed_) { awaySince_ = 0; reveal(true); } bar_.edit(peekName(current()->url)); }

bool Window::key(UINT k) {
    bool c = GetKeyState(VK_CONTROL) < 0, s = GetKeyState(VK_SHIFT) < 0, a = GetKeyState(VK_MENU) < 0;
    int x = ext_.byShortcut(k); if (x >= 0) { auto b = barExtensions(); int i = (int)(std::find(b.begin(), b.end(), x) - b.begin()); press(Part::Extension, i); return true; }
    if (!c && !a && !s) switch (k) { case VK_F7: setPin(!pinned_); return true; case VK_F8: setPhone(!phone_); return true; case VK_F9: setHidden(!hidden_); return true; case VK_F11: setFull(!full_); return true; }
    if (a && !c && !s && k == VK_LEFT && !current()->past.empty() && jump(current(), true)) return true;
    if (a && !c && !s && k == VK_RIGHT && current()->view && !current()->future.empty()) { press(Part::Forward, 0); return true; }
    if (a && !c && k == 'D') { editAddress(); return true; }
    if (!c || a) return false;
    if (s && k == VK_DELETE) { forgetLogins(); return true; }
    if (k == VK_TAB) { moveOn(s ? -1 : 1); return true; } if (k == VK_NEXT) { moveOn(1); return true; } if (k == VK_PRIOR) { moveOn(-1); return true; }
    if (s && k == 'T') { reopen(); return true; }
    if (s) return false;
    if (k == 'T') { press(Part::Add, 0); return true; } if (k == 'N') { newWindow(); return true; } if (k == 'O') { openFile(); return true; } if (k == 'J') { s_.openUrl(L"peek://downloads/", false); return true; } if (k == 'W' || k == VK_F4) { closeTab(cur_); return true; } if (k == 'L') { editAddress(); return true; }
    if (k >= '1' && k <= '8') { if ((int)(k - '1') < (int)tabs_.size()) select(k - '1'); return true; } if (k == '9') { select((int)tabs_.size() - 1); return true; }
    return false;
}
bool Window::translate(MSG& m) {   // keys pressed while a Peek window, not the page, has focus
    if (m.message != WM_KEYDOWN && m.message != WM_SYSKEYDOWN) return false;
    if (m.hwnd != h_ && m.hwnd != bar_.hwnd()) return false;
    if (s_.drag.active()) return false;   // only Esc means anything while a tab is held
    UINT k = (UINT)m.wParam; if (key(k)) return true;
    if (k == VK_F5 || (k == 'R' && GetKeyState(VK_CONTROL) < 0)) { press(Part::Reload, 0); return true; }
    if (GetKeyState(VK_MENU) < 0 && (k == VK_LEFT || k == VK_RIGHT)) { press(k == VK_LEFT ? Part::Back : Part::Forward, 0); return true; }
    return false;
}
void Window::press(Part p, int i) {
    auto t = current(); auto v = t->view;
    switch (p) {
    case Part::Back: if (!jump(t, true) && v) v->GoBack(); break; case Part::Forward: { BOOL own = FALSE; if (v) v->get_CanGoForward(&own); if (own) v->GoForward(); else jump(t, false); break; }
    case Part::Reload: if (!v) ensureView(t); else if (t->loading) { v->Stop(); t->loading = false; refresh(); } else v->Reload(); break;
    case Part::Tab: if (i == cur_) editAddress(); else select(i); break;
    case Part::CloseTab: closeTab(i); break;
    case Part::Sound: if (i < count()) { mute(tabs_[i], !tabs_[i]->muted); } break; case Part::AllTabs: tabMenu(); break;
    case Part::Add: addTab(L"", L"New tab", true); editAddress(); break;
    case Part::Extension: { auto b = barExtensions(); if (i < (int)b.size() && ext_.all()[b[i]].id == kBlocker) { shieldMenu(); break; } if (i < (int)b.size()) ext_.press(b[i], h_, t->url.empty() ? nullptr : v.Get(), t->url, bar_.below(Part::Extension, i, true)); SetTimer(h_, kBadge, 1200, nullptr); break; }
    case Part::Phone: setPhone(!phone_); break; case Part::Pin: setPin(!pinned_); break; case Part::More: moreMenu(); break;
    case Part::Minimise: ShowWindow(h_, SW_MINIMIZE); break; case Part::Maximise: if (full_) setFull(false); else ShowWindow(h_, IsZoomed(h_) ? SW_RESTORE : SW_MAXIMIZE); break; case Part::Close: PostMessageW(h_, WM_CLOSE, 0, 0); break;
    default: break;
    }
}

// ---- menus ----
void Window::moreMenu() {
    if (menuJustClosed(kMoreMenu)) return;
    std::vector<Row> r = { { 8, 0xE78B, L"New window", L"Ctrl+N" }, { 9, 0xE8E5, L"Open a file\u2026", L"Ctrl+O" }, { 10, 0xE896, L"Downloads", L"Ctrl+J" }, { 12, 0xE894, L"Close all tabs", L"" }, {}, { 1, 0xE8EA, L"Phone size", L"F8", phone_ }, { 2, 0xE718, L"Stay on top", L"F7", pinned_ }, { 3, 0xE740, L"Hide the bar", L"F9", hidden_ }, { 13, 0xEC4A, L"Save memory", store_.number[L"saver"] == 1 ? L"On" : L"Off", store_.number[L"saver"] == 1 }, { 4, 0xEC7A, L"Developer tools", L"F12" }, {}, { 5, 0xEA86, L"Extensions", L"" }, { 14, 0xE9F9, L"Log", L"" }, { 6, 0xE74D, L"Forget logins\u2026", L"Ctrl+Shift+Del" }, { 7, 0xE7C3, L"Open files with Peek\u2026", L"" } };
    if (!storeId(current()->url).empty()) r.insert(r.begin(), { { 11, 0xE896, L"Add this extension to Peek", L"" }, {} });
    showMenu(h_, kMoreMenu, bar_.below(Part::More, 0, true), true, 290, r, [this](int id) {
        switch (id) { case 1: setPhone(!phone_); moreMenu(); break; case 2: setPin(!pinned_); moreMenu(); break;   // switches leave the menu open
            case 13: { auto& on = store_.number[L"saver"]; on = on != 1; store_.saveNumbers(); moreMenu(); break; }
            case 3: setHidden(!hidden_); break; case 4: if (current()->view) current()->view->OpenDevToolsWindow(); break; case 5: s_.openUrl(L"peek://extensions/", false); break; case 11: { auto wanted = storeId(current()->url); if (!wanted.empty()) { say(L"Getting the extension\u2026"); ext_.fetchFromStore(s_.hub, kStoreDone, wanted); } break; } case 6: forgetLogins(); break; case 7: setDefault(); break; case 14: s_.openUrl(L"peek://log/", false); break; case 8: newWindow(); break; case 12: closeAll(); break; case 9: openFile(); break; case 10: s_.openUrl(L"peek://downloads/", false); break; } });
}
void Window::tabMenu() {
    if (menuJustClosed(kTabMenu)) return;
    std::vector<Row> r; int i = 0; for (auto& b : bar_.model().tabs) { Row k; k.id = ++i; k.text = b.title.empty() ? b.address : b.title; k.right = b.asleep ? L"Asleep" : L""; k.dim = b.asleep; k.current = i - 1 == cur_; k.picture = b.icon; k.letter = (wchar_t)towupper(k.text.empty() ? L'?' : k.text[0]); k.colorKey = b.address; r.push_back(k); }
    POINT at = bar_.below(Part::AllTabs); at.x -= (int)(160 * scaleOf(h_)); showMenu(h_, kTabMenu, at, false, 300, r, [this](int id) { select(id - 1); });
}
void Window::shieldMenu() {
    if (menuJustClosed(kShieldMenu)) return;
    std::wstring host = hostOf(current()->url); if (startsWith(host, L"www.")) host = host.substr(4);
    std::wstring by = ext_.allowedBy(host); std::vector<Row> r;
    if (!host.empty()) { r.push_back({ 1, 0xEA18, L"Block ads on " + host, by.empty() ? L"On" : L"Off", by.empty() }); r.push_back({}); }
    r.push_back({ -1, 0, L"Allowed sites", L"" });
    auto list = ext_.allowed(); std::sort(list.begin(), list.end()); if (list.empty()) r.push_back({ -1, 0, L"None yet", L"" });
    for (int i = 0; i < (int)list.size(); i++) r.push_back({ 100 + i, 0xE774, list[i], L"Remove" });
    r.push_back({}); r.push_back({ 2, 0xE713, L"Blocker settings", L"" }); int at = 0; auto b = barExtensions(); for (int i = 0; i < (int)b.size(); i++) if (ext_.all()[b[i]].id == kBlocker) at = i;
    showMenu(h_, kShieldMenu, bar_.below(Part::Extension, at, true), true, 300, r, [this, host, by, list](int k) {
        if (k == 1) ext_.allow(by.empty() ? host : by, by.empty(), [this] { if (current()->view) current()->view->Reload(); shieldMenu(); });
        else if (k == 2) s_.openUrl(std::wstring(L"chrome-extension://") + kBlocker + L"/dashboard.html", false);
        else if (k >= 100) ext_.allow(list[k - 100], false, [this] { shieldMenu(); }); });
}
// Pages, PDFs, pictures and media open in a tab. Anything else is shown in its folder, never run.
void Window::openPath(const std::wstring& path, bool reveal) {
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) { say(L"That file isn't there any more."); return; }
    if (canShow(path) && !reveal) { s_.openUrl(toUrl(path), false); return; }
    PIDLIST_ABSOLUTE id = nullptr; if (SUCCEEDED(SHParseDisplayName(path.c_str(), nullptr, &id, 0, nullptr))) { SHOpenFolderAndSelectItems(id, 0, nullptr, 0); CoTaskMemFree(id); }
}
void Window::openFile() {
    ComPtr<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    d->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_ALLOWMULTISELECT); if (FAILED(d->Show(h_))) return;
    ComPtr<IShellItemArray> all; DWORD n = 0; if (FAILED(d->GetResults(&all))) return; all->GetCount(&n);
    for (DWORD i = 0; i < n; i++) { ComPtr<IShellItem> it; CoText p; if (SUCCEEDED(all->GetItemAt(i, &it)) && SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) s_.openUrl(toUrl(p.str()), false); }
}
void Window::extensionMenu(int i, POINT at) {
    if (i < 0 || i >= (int)ext_.all().size()) return; auto e = ext_.all()[i];
    std::vector<Row> r = { { -1, 0, e.name + (e.version.empty() ? L"" : L" " + e.version), L"" } };
    if (!e.missing) { r.push_back({ 1, 0xE7E8, e.enabled ? L"Turn off" : L"Turn on", L"" }); if (!e.options.empty() && e.enabled) r.push_back({ 2, 0xE713, L"Options", L"" }); }
    r.push_back({ 3, 0xE74D, L"Remove\u2026", L"" }); r.push_back({ 4, 0xEA86, L"Manage extensions", L"" });
    showMenu(h_, kExtensionsMenu, at, true, 300, r, [this, i, e, at](int k) {
        if (k == 1) { ext_.enable(i, !e.enabled); extensionMenu(i, at); } else if (k == 2) s_.openUrl(L"chrome-extension://" + e.id + L"/" + e.options, false);
        else if (k == 4) s_.openUrl(L"peek://extensions/", false); else if (k == 3) askRemove(e.id); });
}
void Window::askRemove(const std::wstring& id) {
    int i = ext_.find(id); if (i < 0) return;
    askThen(L"Remove " + ext_.all()[i].name + L"?", ext_.fromStore(ext_.all()[i]) ? L"Its settings and saved data in Peek go with it." : L"Its settings and saved data in Peek go with it. Its folder isn't touched.", L"Remove", [this, id] {
        int n = ext_.find(id); if (n < 0) return; if (id == kBlocker) { store_.number[L"blocker"] = 2; store_.saveNumbers(); } ext_.remove(n); });
}
void Window::askThen(const std::wstring& t, const std::wstring& b, const std::wstring& v, std::function<void()> f) { ask(h_, t, b, v, std::move(f)); }
void Window::confirmExtension(const std::wstring& folder, const Fetched& got) {
    Extension e; if (!Extensions::describe(folder, e)) { say(L"No extension found in that folder."); return; }
    askThen(L"Add " + e.name + L"?", e.access, L"Add", [this, folder, got] { if (!got.id.empty()) ext_.install(got, true); else if (ext_.attached()) ext_.add(folder, true); else s_.pendingExt.push_back(folder); });
}
void Window::addFolder() {
    ComPtr<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    d->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); d->SetTitle(L"Choose the folder that holds manifest.json"); if (FAILED(d->Show(h_))) return;
    ComPtr<IShellItem> it; CoText p; if (SUCCEEDED(d->GetResult(&it)) && SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) confirmExtension(p.str());
}
void Window::forgetLogins() {
    askThen(L"Forget all logins?", L"This signs you out of every site in Peek and removes passwords saved in it. Chrome and Edge aren't touched.", L"Forget logins", [this] {
        ComPtr<ICoreWebView2> v; for (auto& w : s_.windows) if (auto* any = w->anyView()) { v = any; break; } ComPtr<ICoreWebView2_13> v13; ComPtr<ICoreWebView2Profile> p; ComPtr<ICoreWebView2Profile2> p2;
        if (!v || FAILED(v.As(&v13)) || FAILED(v13->get_Profile(&p)) || FAILED(p.As(&p2))) { say(L"Open a page first, then try again."); return; }
        // Never use the ALL_SITE or DOM storage kinds here: they also wipe the databases extensions
        // keep (RedDot's recordings). Site storage is cleared one web origin at a time instead.
        for (auto& o : store_.origins) Engine::cdp(v.Get(), L"", L"Storage.clearDataForOrigin", L"{\"origin\":" + jsonQuote(o) + L",\"storageTypes\":\"cookies,local_storage,indexeddb,cache_storage,service_workers,file_systems,websql\"}");
        store_.origins.clear(); for (auto& w : s_.windows) w->eachUrl([this](const std::wstring& u) { store_.sawOrigin(u); }); store_.saveOrigins();
        auto kinds = (COREWEBVIEW2_BROWSING_DATA_KINDS)(COREWEBVIEW2_BROWSING_DATA_KINDS_COOKIES | COREWEBVIEW2_BROWSING_DATA_KINDS_PASSWORD_AUTOSAVE);
        p2->ClearBrowsingData(kinds, Callback<ICoreWebView2ClearBrowsingDataCompletedHandler>([this](HRESULT hr) { say(SUCCEEDED(hr) ? L"Logins forgotten." : L"Logins couldn't be cleared."); return S_OK; }).Get()); });
}
// Lists Peek with Windows, then opens Settings. Windows only lets the person make the final choice.
void Window::setDefault() {
    askThen(L"Open files with Peek?", L"Windows Settings opens next. There you choose Peek for .html, .pdf, pictures or any type listed. You can switch each one back there any time.", L"Continue", [this] {
        wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH); std::wstring cmd = L"\"" + std::wstring(exe) + L"\" \"%1\"", icon = std::wstring(exe) + L",0";
        auto set = [](const std::wstring& k, const wchar_t* n, const std::wstring& v) { RegSetKeyValueW(HKEY_CURRENT_USER, k.c_str(), n, REG_SZ, v.c_str(), (DWORD)((v.size() + 1) * 2)); };
        set(L"Software\\Classes\\PeekHTML", nullptr, L"Web page"); set(L"Software\\Classes\\PeekHTML\\DefaultIcon", nullptr, icon); set(L"Software\\Classes\\PeekHTML\\shell\\open\\command", nullptr, cmd);
        std::wstring cap = L"Software\\Peek\\Capabilities"; set(cap, L"ApplicationName", L"Peek"); set(cap, L"ApplicationDescription", L"A small browser for pages and mockups"); set(cap, L"ApplicationIcon", icon);
        for (auto e : { L".html", L".htm", L".xhtml", L".mhtml", L".pdf", L".svg", L".png", L".jpg", L".jpeg", L".gif", L".webp", L".avif", L".webm", L".mp4", L".mp3", L".txt", L".json", L".xml" }) set(cap + L"\\FileAssociations", e, L"PeekHTML"); for (auto e : { L"http", L"https" }) set(cap + L"\\URLAssociations", e, L"PeekHTML");
        set(L"Software\\RegisteredApplications", L"Peek", cap); SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
        ShellExecuteW(h_, L"open", L"ms-settings:defaultapps?registeredAppUser=Peek", nullptr, nullptr, SW_SHOW); });
}

// ---- the parts of the window that aren't a page ----
int Window::recentAt(POINT p) const {
    if (!tabs_[cur_]->url.empty()) return -1; float s = scaleOf(h_), x = p.x / s, y = p.y / s - top() - (phone_ ? 36 : 0) - 48 - 26; RECT r; GetClientRect(h_, &r); float w = (std::min)(520.f, r.right / s - 48), x0 = (r.right / s - w) / 2;
    int i = (int)floorf(y / 34); return x >= x0 && x < x0 + w && i >= 0 && i < (int)(std::min)((size_t)10, store_.recent.size()) ? i : -1;
}
void Window::paint() {
    Canvas c(h_); auto& t = theme(); bool none = blank(); c.clear(none ? t.pop : t.around); float y = top();
    if (phone_ && !pageFull_) {
        std::wstring n = std::to_wstring(land_ ? kTall[width_] : kWide[width_]) + L" \u00d7 " + std::to_wstring(land_ ? kWide[width_] : kTall[width_]); float m = c.width() / 2;
        if (hot_ == -2) c.box(m - 52, y + 5, 84, 26, t.hover, 4); if (hot_ == -3) c.box(m + 34, y + 5, 30, 26, t.hover, 4);
        c.text(n, m - 52, y + 5, 84, 26, t.dim, { 13, false, Align::Center }); c.icon(0xE7AD, m + 34, y + 5, 30, 26, t.dim); y += 36;
    }
    if (auto t2 = current(); !none && !t2->ghost.empty() && (!t2->ctl || t2->waking)) { if (!t2->shown) t2->shown = loadImage(t2->ghost); RECT r = pageRect(); float k = scaleOf(h_); c.image(t2->shown, r.left / k, r.top / k); }
    if (!none) return;
    float w = (std::min)(520.f, c.width() - 48), x = (c.width() - w) / 2; y += 48;
    if (store_.recent.empty()) { c.text(L"Type an address, a file path or a search in the bar.", x, y, w, 24, t.dim, { 13, false, Align::Center }); return; }
    c.text(L"Recent", x, y - 4, w, 24, t.text, { 14, true }); y += 26;
    for (int i = 0; i < (int)(std::min)((size_t)10, store_.recent.size()); i++, y += 34) {
        auto& p = store_.recent[i]; std::wstring a = shortAddress(p.url), n = p.title.empty() ? a : p.title, from;
        if (startsWith(p.url, L"file:")) { auto parts = split(p.url.substr(0, p.url.find_first_of(L"?#")), L'/'); wchar_t d[1024]; DWORD k = 1024; from = parts.size() > 1 ? parts[parts.size() - 2] : L""; if (SUCCEEDED(UrlUnescapeW(from.data(), d, &k, 0))) from = d; } else from = hostOf(p.url);
        if (hot_ == i) c.box(x, y, w, 34, t.hover, 4);
        c.box(x + 8, y + 9, 16, 16, letterColor(a), 3); c.text(std::wstring(1, (wchar_t)towupper(n[0])), x + 8, y + 9, 16, 16, t.white, { 10, true, Align::Center });
        float rw = (std::min)(Canvas::measure(from) + 2, w * .35f); c.text(n, x + 34, y, w - 34 - rw - 20, 34, t.text); c.text(from, x + w - rw - 8, y, rw, 34, t.dim, { 13, false, Align::Right });
    }
}

LRESULT CALLBACK Window::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) { auto* s = (Window*)((CREATESTRUCTW*)l)->lpCreateParams; s->h_ = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)s); }
    auto* s = (Window*)GetWindowLongPtrW(h, GWLP_USERDATA); return s ? s->on(m, w, l) : DefWindowProcW(h, m, w, l);
}
LRESULT Window::on(UINT m, WPARAM w, LPARAM l) {
    HWND h = h_; POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; float s = scaleOf(h);
    auto stripHot = [&](POINT q) { if (!phone_ || pageFull_) return -1; RECT r; GetClientRect(h, &r); float x = q.x / s - r.right / s / 2, y = q.y / s - top(); if (y < 5 || y >= 31) return -1; return x >= -52 && x < 32 ? -2 : x >= 34 && x < 64 ? -3 : -1; };
    switch (m) {
    case WM_NCCALCSIZE: if (w) {
        if (full_) return 0; auto* r = &((NCCALCSIZE_PARAMS*)l)->rgrc[0]; LONG topWas = r->top; DefWindowProcW(h, m, w, l); r->top = topWas;
        if (IsZoomed(h)) r->top += GetSystemMetricsForDpi(SM_CYSIZEFRAME, GetDpiForWindow(h)) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, GetDpiForWindow(h)); return 0; } break;
    case WM_NCHITTEST: {
        LRESULT k = DefWindowProcW(h, m, w, l); if (k != HTCLIENT || !bar_.hwnd()) return k; ScreenToClient(h, &p); RECT r; GetClientRect(h, &r); RECT b; GetWindowRect(bar_.hwnd(), &b); MapWindowPoints(nullptr, h, (POINT*)&b, 2); bool barHere = IsWindowVisible(bar_.hwnd()) && p.y < b.bottom;
        if (!IsZoomed(h) && !full_ && p.y < 5 * s) return p.x < 10 * s ? HTTOPLEFT : p.x > r.right - 10 * s ? HTTOPRIGHT : HTTOP;
        if (!barHere) return HTCLIENT; POINT q{ p.x, p.y - b.top }; Part x = bar_.hit(q); return x == Part::Maximise ? HTMAXBUTTON : x == Part::Drag || x == Part::None ? (full_ ? HTCLIENT : HTCAPTION) : HTCLIENT; }
    case WM_NCMOUSEMOVE: bar_.hoverMaximise(w == HTMAXBUTTON); { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE | TME_NONCLIENT, h, 0 }; TrackMouseEvent(&t); } break;
    case WM_NCMOUSELEAVE: bar_.hoverMaximise(false); break;
    case WM_NCLBUTTONDOWN: if (w == HTMAXBUTTON) return 0; bar_.stopEdit(); break;
    case WM_NCLBUTTONUP: if (w == HTMAXBUTTON) { press(Part::Maximise, 0); return 0; } break;
    case WM_NCRBUTTONUP: if (w == HTCAPTION) { HMENU sys = GetSystemMenu(h, FALSE); int c = TrackPopupMenu(sys, TPM_RETURNCMD, p.x, p.y, 0, h, nullptr); if (c) PostMessageW(h, WM_SYSCOMMAND, c, 0); return 0; } break;
    case WM_NCACTIVATE: return DefWindowProcW(h, m, w, -1);
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = { (LONG)(500 * s), (LONG)(260 * s) }; return 0;
    case WM_SIZE: placeCard(h); if (tabs_.empty()) return 0; if (w == SIZE_MINIMIZED) { showView(current(), false); return 0; } if (current()->ctl) { BOOL vis; current()->ctl->get_IsVisible(&vis); if (!vis && !blank()) showView(current(), true); } layout(); refresh(); InvalidateRect(h, nullptr, FALSE); later(); return 0;
    case WM_MOVE: placeCard(h); if (!tabs_.empty() && current()->ctl) current()->ctl->NotifyParentWindowPositionChanged(); later(); break;
    case WM_DPICHANGED: { auto* r = (RECT*)l; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); bar_.relayout(); return 0; }
    case WM_SETTINGCHANGE: if (refreshTheme()) { darkFrame(h); InvalidateRect(h, nullptr, FALSE); InvalidateRect(bar_.hwnd(), nullptr, FALSE); } break;
    case WM_SETFOCUS: if (!tabs_.empty() && !blank() && !bar_.editing() && current()->ctl) current()->ctl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); return 0;
    case WM_MOUSEMOVE: { int k = stripHot(p); if (k == -1) k = recentAt(p); if (k != hot_) { hot_ = k; InvalidateRect(h, nullptr, FALSE); } TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: if (hot_ != -1) { hot_ = -1; InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_LBUTTONDOWN: { int k = stripHot(p); if (k == -2) { width_ = (width_ + 1) % 3; setPhone(true); later(); } else if (k == -3) { land_ = !land_; setPhone(true); } else if ((k = recentAt(p)) >= 0) { auto u = store_.recent[k].url; bar_.stopEdit(); navigate(current(), u); } else SetFocus(h); return 0; }
    case WM_APP + 2: { int i = indexOf((Tab*)l); if (i >= 0) closeTab(i); return 0; }
    case WM_TIMER: switch (w) {
        case kReveal: if (!pageFull_) pollEdge(); return 0;
        case kSlide: { float k = (std::min)(1.f, (GetTickCount64() - slideAt_) / 160.f); slide_ = 1 - (1 - k) * (1 - k); if (k >= 1) { slide_ = 1; KillTimer(h, kSlide); } layout(); return 0; }
        case kSleep: sleepTabs(); ext_.idle(); return 0; case kSave: KillTimer(h, kSave); if (dirty_ && !s_.drag.active()) { dirty_ = false; s_.saveAll(); } return 0;
        case kBadge: KillTimer(h, kBadge); if (!blank()) ext_.refreshBadges(current()->view.Get(), current()->url); return 0;
        case kEngine: KillTimer(h, kEngine); if (!blank()) ensureView(current()); return 0; } break;
    case WM_DROPFILES: { auto d = (HDROP)w; UINT n = DragQueryFileW(d, 0xFFFFFFFF, nullptr, 0); for (UINT i = 0; i < n; i++) { std::wstring f(DragQueryFileW(d, i, nullptr, 0) + 1, 0); f.resize(DragQueryFileW(d, i, f.data(), (UINT)f.size())); s_.openUrl(toUrl(f), false); } DragFinish(d); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: if (tabs_.empty()) break; paint(); return 0;
    case WM_ACTIVATE: if (LOWORD(w) != WA_INACTIVE) s_.last = this; break;
    case WM_CLOSE:
        if (s_.windows.size() > 1) {   // only this window goes; Ctrl+Shift+T brings its tabs back
            for (auto& t : tabs_) { if (!t->url.empty()) s_.closed.push_back({ t->url, t->title }); dropView(t); t->win = nullptr; }
            tabs_.clear(); closeEmpty(); return 0;
        }
        if (s_.downloads > 0) { askThen(L"Stop the download?", L"A download is still running. Closing Peek stops it.", L"Close Peek", [this] { s_.downloads = 0; PostMessageW(h_, WM_CLOSE, 0, 0); }); return 0; }
        s_.saveAll(); note("state", s_.state()); logGoodbye(); ShowWindow(h, SW_HIDE);
        // Everything is saved. If the engine is busy (compiling ad filters), don't keep the next launch waiting for it.
        std::thread([] { Sleep(1500); TerminateProcess(GetCurrentProcess(), 0); }).detach();
        ext_.release(); for (auto& t : tabs_) dropView(t); engine_.drop(); DestroyWindow(h); return 0;
    case WM_QUERYENDSESSION: s_.saveAll(); logGoodbye(); return TRUE;
    case WM_DESTROY: PostMessageW(s_.hub, kWindowGone, 0, (LPARAM)this); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
