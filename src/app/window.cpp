#include "app/window.h"
#include "app/file_types.h"
#include "app/version.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/flyout.h"
#include "ui/flyout_tags.h"
#include "ui/group_card.h"
#include "ui/face.h"
#include "ui/snip.h"
#include "ui/zoom_pill.h"
#include "ui/tab_list.h"
#include "ui/theme.h"
#include <commdlg.h>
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
bool Window::create(const RECT* at, bool floating) {
    float_ = floating; bar_.carries = floating;
    HINSTANCE in = GetModuleHandleW(nullptr); static ATOM once = 0; std::wstring cls = s_.windowClass + L".w";
    if (!once) { WNDCLASSEXW w{ sizeof w }; w.lpszClassName = cls.c_str(); w.lpfnWndProc = proc; w.hInstance = in; w.hCursor = LoadCursor(nullptr, IDC_ARROW); w.hIcon = LoadIconW(in, MAKEINTRESOURCEW(1)); once = RegisterClassExW(&w); }
    auto& n = store_.number; float s = GetDpiForSystem() / 96.f; int ww = (int)(1120 * s), hh = (int)(760 * s), x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    RECT r{ n[L"x"], n[L"y"], n[L"x"] + n[L"w"], n[L"y"] + n[L"h"] }; if (at) r = *at;
    if (r.right - r.left > 200 && r.bottom - r.top > 150 && (at || MonitorFromRect(&r, MONITOR_DEFAULTTONULL))) { x = r.left; y = r.top; ww = r.right - r.left; hh = r.bottom - r.top; }
    width_ = std::clamp(n[L"phone"], 0, 2);
    CreateWindowExW(floating ? WS_EX_TOPMOST : 0, cls.c_str(), L"Peek", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, ww, hh, nullptr, nullptr, in, this);
    if (!h_) return false;
    SetWindowPos(h_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);   // drops the system title bar
    darkFrame(h_); wear(); bar_.create(h_); marksBarSetUp(); sideSetUp(); DragAcceptFiles(h_, TRUE);   // files dropped on the bar or a new tab; pages take their own
    bar_.press = [this](Part p, int i) { press(p, i); };
    bar_.closeTab = [this](int i) { closeByHand(upright() ? cur_ : i); };
    bar_.extensionMenu = [this](int i) { auto b = barExtensions(); if (i < (int)b.size() && b[i] >= 0) extensionMenu(b[i], bar_.below(Part::Extension, i, true)); };
    bar_.tabMenu = [this](int i, POINT at) { if (upright()) i = cur_; if (i < count()) tabActions(i, at); };
    bar_.agentSide = [this](bool left) { s_.pilot.side(left); };
    bar_.groupMenu = [this](int id, POINT at) { groupActions(id, at); }; bar_.groupMove = [this](int id, float left) { moveGroup(id, left); };
    bar_.key = [this](UINT k) { return s_.shortcuts.pressed(this, k, false) == Shortcuts::Yes; };
    bar_.typing = [this](const std::wstring& t) { typing(t); }; bar_.listKey = [](UINT k) { return suggestKey(k); };
    bar_.left = [this] { words_++; endSuggest(); if (GetFocus() == nullptr || GetFocus() == bar_.hwnd()) focusPage(); };
    bar_.go = [this](const std::wstring& t) { if (s_.shortcuts.typed(this, t)) return; auto u = toUrl(t); if (!u.empty()) { current()->typed = !startsWith(u, searchUrl(L"").substr(0, 24)); navigate(current(), u); } };
    bar_.grab = [this](int i, POINT p, bool was) { if (upright()) after(0, [this] { editAddress(); }); else if (i < count()) s_.drag.press(this, i, p, was); };
    bar_.dragMove = [this](POINT p) { s_.drag.move(p); }; bar_.dragDrop = [this](POINT p) { s_.drag.drop(p); }; bar_.dragCancel = [this] { s_.drag.cancel(); }; bar_.dragLost = [this](HWND to) { s_.drag.captureLost(to); };
    SetTimer(h_, kSleep, (UINT)(std::min)((ULONGLONG)30000, s_.sleepMs / 2 + 50), nullptr);
    return true;
}
void Window::fill(const SavedWindow& w) { std::map<int, TabPtr> half; std::vector<TabPtr> as; for (auto& p : w.tabs) { bool home = p.url == kHome; auto t = addTab(home ? L"" : p.url, home ? L"New tab" : p.title, false); t->returns = !home; s_.priority.restored(t); as.push_back(t); t->priv = p.priv; t->away = p.away; t->awayGroup = p.awayGroup; if (p.pinned) pin(t, true); else if (store_.group(p.group)) t->group = p.group; if (p.beside) { t->right = p.right; t->part = p.part; auto& k = half[p.beside]; if (!k) k = t; else if (k->right != t->right && !k->mate.lock()) { k->mate = t; t->mate = k; } } } fixGroups(); for (auto& t : as) if (mateOf(t)) { if (!t->right) visit(t); } else t->away = -1; if (!as.empty()) cur_ = indexOf(as[std::clamp(w.active, 0, (int)as.size() - 1)].get()); }
void Window::start(bool front) {
    if (tabs_.empty()) addTab(L"", L"New tab", false);
    select(cur_, false);
    // Windows fades a new window in, which only delays it. After this one it fades again.
    BOOL still = TRUE; DwmSetWindowAttribute(h_, DWMWA_TRANSITIONS_FORCEDISABLED, &still, sizeof still); after(600, [this, h = h_] { BOOL off = FALSE; if (IsWindow(h)) DwmSetWindowAttribute(h, DWMWA_TRANSITIONS_FORCEDISABLED, &off, sizeof off); });
    ShowWindow(h_, front ? SW_SHOWNORMAL : SW_SHOWNOACTIVATE); UpdateWindow(h_); if (front) raise();
    if (static bool first = true; front && first) { first = false; note("times", L"window after " + std::to_wstring(sinceLaunch()) + L" ms");
        if (blank()) { std::string b; if (readFile(s_.startFile(), b)) s_.startPicture = loadImage(std::vector<BYTE>(b.begin(), b.end())); if (s_.startPicture) { UINT pw = 0, ph = 0; s_.startPicture->GetSize(&pw, &ph); RECT pr = pageRect(); note("times", L"home picture " + std::to_wstring(pw) + L"x" + std::to_wstring(ph) + L", page " + std::to_wstring(pr.right - pr.left) + L"x" + std::to_wstring(pr.bottom - pr.top)); InvalidateRect(h_, nullptr, FALSE); UpdateWindow(h_); } }
        after(460, [this, h = h_] { if (IsWindow(h) && s_.waking) InvalidateRect(h, nullptr, FALSE); }); after(12000, [this] { awake(); }); s_.parts.settle(); s_.priority.settle(); }
}
static bool s_first = false;   // the first page in front has been asked for
void Window::engineReady() {
    ensureView(current()); if (auto b = besideNow()) ensureView(b); SetTimer(h_, kSpare, 1500, nullptr);
}
void Window::newWindow() {
    RECT r; WINDOWPLACEMENT w{ sizeof w }; GetWindowPlacement(h_, &w); r = w.rcNormalPosition; int d = (int)(28 * scaleOf(h_)); OffsetRect(&r, d, d);
    if (auto* n = s_.open(&r)) { n->start(true); n->engineReady(); }
}
void Window::blockerReady() { if (current()->view && startsWith(current()->url, L"http") && !s_.shield.off(current()->url)) say(L"The shield is ready. Reload a page to clean it."); }
bool Window::extensionMuted(const std::wstring& url, bool on, bool secret) {
    TabPtr hit; for (auto& t : tabs_) if (t->room == secret && samePage(t->url, url) && (!hit || t->loud)) hit = t;
    if (!hit) return false; hit->muted = on; refresh(); return true;
}
// IsMuted only knows about mutes made here. When it already claims the wanted value, setting it does nothing,
// so it is moved away first. An extension's mute is otherwise left alone: RedDot checks that a mute is its own.
void Window::mute(const TabPtr& t, bool on) {
    ComPtr<ICoreWebView2_8> v; if (t->view && SUCCEEDED(t->view.As(&v))) { BOOL claims = FALSE; v->get_IsMuted(&claims); if ((claims != FALSE) == on) v->put_IsMuted(!on); v->put_IsMuted(on); }
    t->muted = on; refresh();
}
void Window::storeDone(std::unique_ptr<Fetched> f) {
    bool mine = ((f->id == kBlocker || f->id == kRedDot) && ext_.find(f->id) < 0) || s_.agreed.erase(f->id);
    if (f->folder.empty()) { if (!f->update && !mine) say(L"That extension couldn't be downloaded."); }
    else if (!ext_.attached()) { }   // no page has opened yet; the next check picks it up
    else if (f->update || mine) { ext_.install(*f, false); if (f->id == kRedDot) RemoveDirectoryW(f->folder.substr(0, f->folder.find_last_of(L'\\')).c_str()); } else confirmExtension(f->folder, *f);
}
// Starts Peek again once this one is gone.
static void startAfter(DWORD pid, const std::wstring& data, const std::wstring& id) {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH); std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --after " + std::to_wstring(pid) + L" --data" + quoted(data) + L" --profile " + id; STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{};
    if (CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
// The buttons left of the pin: the extensions kept in the bar, the list of all of them (-1), and the shield. In a narrow
// window the kept ones go back into the list from the left, so nothing else is ever pushed out.
std::vector<int> Window::barExtensions() const {
    RECT r{}; GetClientRect(h_, &r); int room = bar::extensionRoom(r.right / scaleOf(h_)); std::vector<int> o; int shield = -1;
    for (int i : ext_.buttons()) if (ext_.all()[i].id == kBlocker) shield = i; else if (ext_.all()[i].pinned) o.push_back(i);
    const bool pen = !tabs_.empty() && Viewer::editable(current()->url) && !current()->doc; const bool saving = !float_ && s_.saving.button(); room -= 1 + (shield >= 0) + pen + saving; if ((int)o.size() > room) o.erase(o.begin(), o.end() - (std::max)(0, room)); if (saving) o.push_back(-3); if (pen) o.push_back(-2); o.push_back(-1); if (shield >= 0) o.push_back(shield); return o;
}
int Window::barPlace(int ext) const { auto b = barExtensions(); auto k = std::find(b.begin(), b.end(), ext); if (k == b.end()) k = std::find(b.begin(), b.end(), -1); return (int)(k - b.begin()); }
void Window::runExtension(int ext) {
    if (ext < 0) return; if (ext_.all()[ext].id == kBlocker) { shieldMenu(); return; }
    auto t = current(); if (t->secret && !t->room) { say(L"These private tabs run no extensions."); return; }
    if (t->room) { int k = s_.room.ext.find(ext_.all()[ext].id); if (k < 0) askPrivate(ext); else s_.room.ext.press(k, h_, t->url.empty() ? nullptr : t->view.Get(), t->url, bar_.below(Part::Extension, barPlace(ext), true)); return; }
    ext_.press(ext, h_, t->url.empty() ? nullptr : t->view.Get(), t->url, bar_.below(Part::Extension, barPlace(ext), true));
}
void Window::askPrivate(int i) {
    auto e = ext_.all()[i]; askThen(L"Use " + e.name + L" in private tabs?", L"It will see the pages you open there. You can turn this off again on its page.", L"Allow", [this, id = e.id, folder = e.folder] { int n = ext_.find(id); if (n < 0) return; auto a = ext_.how(ext_.all()[n]); a.priv = true; ext_.allow(n, a); s_.room.allowed(id, true); s_.tellPages(); say(ext_.all()[n].name + L" works in private tabs now. Reload the page if it needs to."); });
}
// Every extension with a button. The pin at the end of a row keeps it in the bar; the menu stays open for that.
void Window::extensionList() {
    if (menuJustClosed(kExtensionList)) return; std::vector<Row> r;
    for (int i : ext_.buttons()) { auto& e = ext_.all()[i]; if (e.id == kBlocker) continue; Row k; k.id = 100 + i; k.text = e.name; k.picture = e.icon; if (!e.icon) { k.letter = (wchar_t)towupper(e.name.empty() ? L'?' : e.name[0]); k.colorKey = e.id; } k.side = e.pinned ? 0xE840 : 0xE718; k.sideOn = e.pinned; r.push_back(k); }
    if (r.empty()) { Row k; k.id = -2; k.text = L"No extensions yet"; r.push_back(k); }
    r.push_back({}); r.push_back({ 1, 0xEA86, L"Manage extensions", L"" }); r.push_back({ 2, 0xE719, L"Chrome Web Store", L"" });
    showMenu(h_, kExtensionList, bar_.below(Part::Extension, barPlace(-1), true), true, 300, r, [this](int k) {
        if (k >= kSide) { int i = k - kSide - 100; if (i >= 0 && i < (int)ext_.all().size()) ext_.keepInBar(i, !ext_.all()[i].pinned); extensionList(); }
        else if (k == 1) s_.openUrl(L"peek://extensions/", false); else if (k == 2) s_.openUrl(L"https://chromewebstore.google.com/category/extensions", false); else if (k >= 100) runExtension(k - 100); });
    menuRight([this](int k, POINT p) { if (k >= 100) extensionMenu(k - 100, p); });
}

// What a page of Peek's own asked for.
void Window::pageAsked(const TabPtr& t, const std::wstring& what, const std::wstring& id) {
    if (startsWith(what, L"home-")) {
        if (!t->home) return;
        if (what == L"home-ready") { t->home = 2; t->introd = false;   /* a new page, also after Back or Refresh: it waits in black until it is told to play */ if (t == current()) s_.firstPage(L"home screen"); if (!s_.waking) after(1000, [this] { s_.startPicture.Reset(); }); else after(4000, [this] { s_.startPicture.Reset(); awake(); });   /* normally the page says sooner that its scene is ready to be seen */ s_.monitor.loaded(kHome, 0); if (t != current() && shows(t)) showView(t, true); if (t == current()) { watchScene(true); s_.google.check(); showView(t, true); watchHome(t); if (bar_.editing() && bar_.typed().empty()) bar_.stopEdit(); if (!bar_.editing() && !s_.drag.pressed()) focusPage(); } }
        else if (what == L"home-show") { if (t == current()) s_.showUntil = GetTickCount64() + (std::min)(40000, (std::max)(0, _wtoi(id.c_str()))); }   // a replay: nothing heavy meanwhile
        else if (what == L"home-over") { if (t == current()) s_.showUntil = GetTickCount64() + 3500; }   // the calm scene settles first
        else if (what == L"home-set") { after(s_.waking ? 250 : 0, [this] { s_.startPicture.Reset(); awake(); }); }
        else if (what == L"home-drawn") { t->homeAnswer = _wtoi(id.c_str()); if (t->homeAnswer == t->homeAsk) t->homeTries = 0; }
        else s_.homeAsked(t.get(), what.substr(5), id);
        return; }
    if (startsWith(what, L"acc-")) { if (!startsWith(t->url, L"peek://accounts")) return; if (what == L"acc-page") s_.monitor.asked(t.get(), L"page", id); else if (what == L"acc-join") s_.openUrl(L"https://bitwarden.com/go/start-free/", false); else s_.keeper.asked(t.get(), what.substr(4), id); return; }
    if (startsWith(what, L"split-")) { if (picker(t)) pickAsked(t, what.substr(6), id); return; }
    if (startsWith(what, L"key-")) { if (startsWith(t->url, L"peek://shortcuts")) { if (what == L"key-page") s_.monitor.asked(t.get(), L"page", id); else s_.shortcuts.asked(t.get(), what.substr(4), id); } return; }
    if (startsWith(what, L"priv-") && t->secret && t->url == L"peek://private/") {
        auto tell = [this, t] { if (t->view) t->view->PostWebMessageAsJson((L"{\"priv\":{\"new\":" + jsonQuote(s_.shortcuts.label(L"private")) + L",\"close\":" + jsonQuote(s_.shortcuts.label(L"privateclose")) + L",\"lock\":" + jsonQuote(s_.shortcuts.label(L"privatelock")) + L",\"shot\":" + (store_.number[L"privshot"] == 1 ? L"true" : L"false") + L"}}").c_str()); };
        if (what == L"priv-hello") tell(); else if (what == L"priv-shot") { s_.priv.asked(this, L"shot", L""); tell(); } else if (what == L"priv-keys") after(0, [this] { s_.openUrl(L"peek://shortcuts/#private", false); });
        else if (what == L"priv-new" || what == L"priv-close" || what == L"priv-lock") after(0, [this, what] { s_.shortcuts.act(this, what == L"priv-new" ? L"private" : what == L"priv-close" ? L"privateclose" : L"privatelock"); }); return; }
    if (what == L"secret-go") { if (t->secret && t->url == L"peek://private/") if (auto u = toUrl(id.substr(0, 4000)); !u.empty()) navigate(t, u); return; }
    if (startsWith(what, L"mem-")) { if (startsWith(t->url, L"peek://history") || startsWith(t->url, L"peek://bookmarks")) s_.memory.asked(t.get(), what.substr(4), id); return; }
    if (startsWith(what, L"ag-")) { if (startsWith(t->url, L"peek://agents")) { if (what == L"ag-page") s_.monitor.asked(t.get(), L"page", id); else s_.pilot.asked(t.get(), what.substr(3), id); } return; }
    if (startsWith(what, L"sh-")) { if (startsWith(t->url, L"peek://shield")) { if (what == L"sh-page") s_.monitor.asked(t.get(), L"page", id); else s_.shield.asked(t.get(), what.substr(3), id); } return; }
    if (startsWith(what, L"set-")) { if (startsWith(t->url, L"peek://settings")) settingsAsked(t, what.substr(4), id); return; }
    if (startsWith(what, L"about-")) { if (!startsWith(t->url, L"peek://about")) return; if (what == L"about-open") { if (startsWith(id, L"https://")) s_.openUrl(id, false); } else s_.updateAsked(what.substr(6)); return; }
    if (startsWith(what, L"x-")) { if (startsWith(t->url, L"peek://extras")) s_.extras.asked(t.get(), this, what.substr(2), id); else if (what == L"x-end" && startsWith(t->url, L"peek://ambient")) after(0, [this, t] { setFull(false); if (int i = indexOf(t.get()); i >= 0) closeTab(i); }); return; }
    if (startsWith(what, L"store-")) { if (startsWith(t->url, L"peek://settings")) s_.storageAsked(this, what.substr(6)); return; }
    if (what == L"welcome-go") { if (startsWith(t->url, L"peek://welcome")) after(0, [this, t] { int i = indexOf(t.get()); if (i < 0) return; addTab(L"", L"New tab", true); closeTab(indexOf(t.get())); }); return; }
    if (what == L"welcome-open") { if (startsWith(t->url, L"peek://welcome") && (id == L"passwords" || id == L"extras")) after(0, [this, id] { addTab(id == L"passwords" ? L"peek://accounts/#bring" : L"peek://" + id + L"/", L"", true); }); return; }   // beside the introduction, so it is still there to come back to
    if (what == L"welcome-look") { if (startsWith(t->url, L"peek://welcome")) s_.homeLook(id); return; }
    if (what == L"set-default" && startsWith(t->url, L"peek://welcome")) { setDefault(); return; }
    if (what == L"welcome-done") { if (startsWith(t->url, L"peek://welcome")) { for (auto& [k, on] : std::initializer_list<std::pair<const wchar_t*, bool>>{ { L"documents", id.find(L"documents") != std::wstring::npos }, { L"reddot", id.find(L"reddot") != std::wstring::npos }, { L"games", id.find(L"games") != std::wstring::npos } }) s_.parts.want(k, on); } return; }
    if (startsWith(what, L"imp-")) { if (startsWith(t->url, L"peek://import") || startsWith(t->url, L"peek://welcome") || startsWith(t->url, L"peek://accounts")) s_.importer.asked(t.get(), what.substr(4), id); return; }
    if (startsWith(what, L"mon-")) { if (startsWith(t->url, L"peek://monitoring")) { if (what != L"mon-stats" && what != L"mon-disk") note("page-button", what); s_.monitor.asked(t.get(), what.substr(4), id); } return; }
    int i = ext_.find(id);
    if (what != L"log" && what != L"hello") note("page-button", what);
    if (startsWith(what, L"x-")) { if (startsWith(t->url, L"peek://extensions")) extensionAsked(t, what.substr(2), id); return; }
    if (what == L"page") s_.monitor.asked(t.get(), what, id); else if (what == L"log") s_.showLog(id, t.get()); else if (what == L"logcopy" || what == L"logcopyfull") s_.copyReport(id, what == L"logcopyfull"); else if (what == L"logfolder") ShellExecuteW(h_, L"explore", logFolder().c_str(), nullptr, nullptr, SW_SHOWNORMAL); else if (what == L"logdelete") { logDeleteOld(); s_.showLog(L"", t.get()); }
    else if (what == L"hello") s_.tellPages(t.get()); else if (what == L"on" || what == L"off") ext_.enable(i, what == L"on"); else if (what == L"remove") askRemove(id); else if (what == L"reload") ext_.reload(i);
    else if (what == L"options" && id == kBlocker) s_.openUrl(L"peek://shield/", false); else if (what == L"options" && i >= 0) s_.openUrl(L"chrome-extension://" + id + L"/" + ext_.all()[i].options, false); else if (what == L"folder") addFolder(); else if (what == L"store") s_.openUrl(L"https://chromewebstore.google.com/category/extensions", false);
    else if (what == L"update") { say(L"Checking for updates\u2026"); s_.lookForUpdates(true); }
    else if (what == L"open" || what == L"reveal") { for (auto& d : store_.downloads) if (d->path == id && d->state == 1) { openPath(id, what == L"reveal"); break; } }   // only files on the list
    else if (what == L"again") s_.fetchAgain(id); else if (what == L"visit") { for (auto& d : store_.downloads) for (auto& f : d->from) if (f.url == id) { s_.openUrl(id, false); return; } }   // only addresses on the list
    else if (what == L"parts") s_.tellParts(); else if (what == L"part-get") s_.parts.want(id, true); else if (what == L"part-drop") s_.parts.want(id, false);
    else if (what == L"game-back") { int n = _wtoi(id.c_str()); for (auto& w : s_.windows) for (int k = 0; k < w->count(); k++) if (w->tab(k)->id == n) { w->raise(); w->showTab(k); return; } }
    else if (what == L"list-find") { s_.dlWords = trim(id).substr(0, 100); s_.dlShown = 150; s_.tellPages(); } else if (what == L"list-more") { s_.dlShown = (std::min)(6000, s_.dlShown + 300); s_.tellPages(); }
    else if (what == L"files-copy" || what == L"files-bin") {   // only files that are on the list
        std::vector<std::wstring> these; for (auto& p : split(id, L'\n')) for (auto& d : store_.downloads) if (d->path == p && d->state == 1 && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) { these.push_back(p); break; } if (these.empty()) { say(L"Those files aren't there any more."); return; }
        std::wstring list; for (auto& p : these) list += p + L'\0'; list += L'\0'; const bool one = these.size() == 1;
        if (what == L"files-bin") { SHFILEOPSTRUCTW o{ h_, FO_DELETE, list.c_str(), nullptr, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI }; bool ok = !SHFileOperationW(&o) && !o.fAnyOperationsAborted; say(ok ? (one ? L"Moved to the Recycle Bin." : std::to_wstring(these.size()) + L" files moved to the Recycle Bin.") : L"Some files couldn't be moved. They may be open somewhere."); s_.tellPages(); return; }
        size_t n = sizeof(DROPFILES) + list.size() * sizeof(wchar_t); HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, n); if (!g) return; auto* d = (DROPFILES*)GlobalLock(g); d->pFiles = sizeof(DROPFILES); d->fWide = TRUE; memcpy((BYTE*)d + sizeof(DROPFILES), list.data(), list.size() * sizeof(wchar_t)); GlobalUnlock(g);
        if (!OpenClipboard(h_)) { GlobalFree(g); return; } EmptyClipboard(); if (!SetClipboardData(CF_HDROP, g)) GlobalFree(g); CloseClipboard(); say(one ? L"Copied. Paste it in a folder or a chat." : std::to_wstring(these.size()) + L" files copied. Paste them in a folder or a chat."); }
    else if (what == L"forget" || what == L"clear") { auto& all = store_.downloads; all.erase(std::remove_if(all.begin(), all.end(), [&](auto& d) { return d->state != 0 && (what == L"clear" || d->path == id); }), all.end()); store_.saveDownloads(); s_.tellPages(); }
    else if (startsWith(what, L"dl-")) s_.downloadAsked(what.substr(3));
    else if (what == L"dlfolder") {
        auto dir = s_.downloadFolder(); ShellExecuteW(h_, L"explore", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
}
void Window::tellPages(const std::wstring& json, const Tab* only) const { for (auto& t : tabs_) if (t->view && startsWith(t->url, L"peek://") && (!only || only == t.get())) t->view->PostWebMessageAsJson(json.c_str()); }

// ---- moving tabs ----
void Window::release(const TabPtr& t) {
    int i = indexOf(t.get()); if (i < 0) return;
    const bool half = besideNow() == t; unpair(t, false); i = indexOf(t.get()); if (t->ctl) t->ctl->put_IsVisible(FALSE);
    tabs_.erase(tabs_.begin() + i); t->win = nullptr; if (tabs_.empty()) { cur_ = 0; return; }
    if (i < cur_) { cur_--; refresh(); } else if (i == cur_) { cur_ = (std::min)(i, count() - 1); select(cur_, false); } else refresh();
    if (half) { showNow(); layout(); InvalidateRect(h_, nullptr, FALSE); }   // it was the other half of what is on screen: the page that stays gets the whole window
}
void Window::adopt(const TabPtr& t, int at) {
    if (!tabs_.empty()) showView(current(), false);
    at = t->pinned ? std::clamp(at, 0, pins()) : std::clamp(at, pins(), count()); tabs_.insert(tabs_.begin() + at, t); if (tabs_.size() > 1 && at <= cur_) cur_++; t->win = this; fixGroups(); at = indexOf(t.get());
    if (t->ctl) t->ctl->put_ParentWindow(h_);
    select(at, false); SetWindowPos(bar_.hwnd(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
int Window::clearOf(const TabPtr& t, int to) const {
    auto m = together(t) ? mateOf(t) : nullptr; int add = m && t->right ? 1 : 0, at = to - add; std::vector<TabPtr> rest; for (auto& k : tabs_) if (k != t && k != m) rest.push_back(k);
    if (at <= 0 || at >= (int)rest.size() || mateOf(rest[at - 1]) != rest[at]) return to; int now = indexOf((add ? m : t).get()); return (now >= 0 && now < at ? at - 1 : at + 1) + add;   // it hops over once it is past both
}
std::vector<Window::Tie> Window::ties(const std::vector<TabPtr>& of) const { std::vector<Tie> o; for (auto& t : of) if (auto m = mateOf(t); m && !t->right && std::find(of.begin(), of.end(), m) != of.end()) o.push_back({ t, m, t->part }); return o; }
void Window::retie(const std::vector<Tie>& all) {
    for (auto& [l, r, part] : all) if (l->win == this && r->win == this && !float_) { l->mate = r; r->mate = l; l->right = false; r->right = true; l->part = r->part = part; if (l->pinned != r->pinned) visit(l); else r->group = l->group; } fixGroups(); refresh(); bar_.relayout();
}
void Window::reorder(int from, int to) {
    if (from < 0 || from >= count() || to < 0 || to >= count()) return; to = clearOf(tabs_[from], to); if (from == to) return;
    auto cur = current(), t = tabs_[from]; tabs_.erase(tabs_.begin() + from); tabs_.insert(tabs_.begin() + to, t); cur_ = indexOf(cur.get()); refresh(); bar_.relayout(); later();
}
void Window::settle() { if (!float_) s_.last = this; pairUp(current()); for (auto& t : { current(), besideNow() }) if (picker(t)) pickAsked(t, L"hello", L"");   /* other tabs to choose from in this window */ if (auto t = current(); t->ctl) t->ctl->NotifyParentWindowPositionChanged(); layout(); refresh(); focusPage(); later(); }
void Window::closeEmpty() {
    if (tabs_.empty()) dropSpare();
    if (tabs_.empty()) { ShowWindow(h_, SW_HIDE); DestroyWindow(h_); } }
bool Window::overBar(POINT p, float margin) const {
    if (!IsWindowVisible(bar_.hwnd())) return false;
    RECT r; GetWindowRect(bar_.hwnd(), &r); int m = (int)(margin * scaleOf(h_)); InflateRect(&r, 0, m); return PtInRect(&r, p);
}

// ---- tabs ----
int Window::indexOf(const Tab* t) const { for (int i = 0; i < (int)tabs_.size(); i++) if (tabs_[i].get() == t) return i; return -1; }
std::wstring Window::logged(const Tab& t, const std::wstring& url) { return t.secret ? L"<private>" : logUrl(url); }
TabPtr Window::addSecret(const std::wstring& url, int at, bool front) {
    auto t = addTab(url.empty() ? L"peek://private/" : url, url.empty() ? L"Private tab" : L"", false, at); t->secret = t->priv = true; t->room = s_.room.wanted(); t->icon.Reset(); if (front) { select(indexOf(t.get())); if (url.empty()) editAddress(); } else refresh(); return t;   // priv: an agent has to ask first
}
// The engine forgets a private tab's logins with the last one. This is what Peek itself still had.
void Window::secretGone() { for (auto& w : s_.windows) for (auto& t : w->tabs_) if (t->secret) return; auto& d = store_.downloads; if (s_.room.on() || !s_.room.folder().empty()) after(0, [this] { for (auto& w : s_.windows) for (auto& t : w->tabs_) if (t->secret) return; s_.room.close(); }); if (std::erase_if(d, [](auto& k) { return k->secret && k->state != 0; })) s_.tellPages(); }
TabPtr Window::addTab(const std::wstring& url, const std::wstring& title, bool front, int at) {
    bool ready = url.empty() && spare_; auto t = ready ? std::move(spare_) : std::make_shared<Tab>(); spare_ = ready ? nullptr : spare_; t->win = this; t->url = url; t->title = title; t->icon = s_.icons.of(url); t->seen = GetTickCount64();
    if (at < 0 || at > (int)tabs_.size()) at = (int)tabs_.size();
    at = (std::max)(at, pins());
    tabs_.insert(tabs_.begin() + at, t); if (at <= cur_ && tabs_.size() > 1) cur_++; fixGroups(); at = indexOf(t.get());
    if (ready) { if (t->home == 2) t->view->PostWebMessageAsJson((L"{\"home\":" + s_.homeState(false) + L"}").c_str()); SetTimer(h_, kSpare, 300, nullptr); }   // pins and recent pages may have changed since it was made
    if (front) select(at); else refresh();
    later(); return t;
}
// True only when no pixel of the page can be seen: minimised, on another desktop, off the screen, behind the lock screen, or under other windows.
bool Window::covered() const { if (s_.locked || !IsWindowVisible(h_) || IsIconic(h_)) return true; RECT r = pageRect(); MapWindowPoints(h_, nullptr, (POINT*)&r, 2); return outOfSight(h_, r); }
bool Window::outOfSight(HWND h, RECT r) {
    auto cloaked = [](HWND h) { DWORD c = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof c); return c != 0; }; if (!IsWindowVisible(h) || IsIconic(h) || cloaked(h)) return true;
    HRGN left = CreateRectRgn(0, 0, 0, 0); struct Add { HRGN to; RECT page; } add{ left, r };
    EnumDisplayMonitors(nullptr, &r, [](HMONITOR, HDC, LPRECT m, LPARAM p) -> BOOL { auto& a = *(Add*)p; RECT k; if (IntersectRect(&k, m, &a.page)) { HRGN g = CreateRectRgnIndirect(&k); CombineRgn(a.to, a.to, g, RGN_OR); DeleteObject(g); } return TRUE; }, (LPARAM)&add);
    RECT box; bool none = GetRgnBox(left, &box) == NULLREGION;
    for (HWND w = GetWindow(h, GW_HWNDPREV); w && !none; w = GetWindow(w, GW_HWNDPREV)) {   // everything above it. See-through windows don't count
        if (!IsWindowVisible(w) || IsIconic(w) || (GetWindowLongPtrW(w, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT)) || cloaked(w)) continue; RECT k; if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &k, sizeof k)) && !GetWindowRect(w, &k)) continue;
        int round = IsZoomed(w) ? 0 : (int)(16 * scaleOf(w)); HRGN g = CreateRoundRectRgn(k.left, k.top, k.right + 1, k.bottom + 1, round, round); none = CombineRgn(left, left, g, RGN_DIFF) == NULLREGION; DeleteObject(g); }
    DeleteObject(left); return none;
}
void Window::watchScene(bool again) {
    auto* t = tabs_.empty() ? nullptr : current().get(); if (!t || t->home != 2 || !t->view) { KillTimer(h_, kScene); scene_ = nullptr; return; }
    int on = covered() ? 0 : 1; if (scene_ != t) pictureAt_ = 0; if (again || scene_ != t || moving_ != on) { scene_ = t; moving_ = on; t->view->PostWebMessageAsJson(on ? L"{\"front\":true}" : L"{\"front\":false}"); } SetTimer(h_, kScene, 400, nullptr);
    if (again || !pictureAt_) pictureAt_ = GetTickCount64() + 2500; if (on && pictureAt_ != ~0ull && GetTickCount64() > pictureAt_ && GetTickCount64() > s_.showUntil) { pictureAt_ = ~0ull; keepPicture(); }
}
void Window::keepPicture() {
    if (s_.main != this || phone_ || s_.guest()) return; auto t = current(); std::weak_ptr<Tab> weak = t;   // only as it looks at rest: nothing typed, nothing open on it
    t->view->ExecuteScript(L"!document.querySelector('.pop,.menu,dialog[open]')&&document.getElementById('panel').hidden&&!(document.getElementById('q')||{}).value", Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this, weak](HRESULT, LPCWSTR r) {
        auto k = weak.lock(); ComPtr<IStream> s; if (!r || std::wstring(r) != L"true" || !k || k->win != this || k != current() || k->home != 2 || FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &s))) return S_OK;
        k->view->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_JPEG, s.Get(), Callback<ICoreWebView2CapturePreviewCompletedHandler>([file = s_.startFile(), s, weak](HRESULT hr) {
            auto k = weak.lock(); STATSTG st{}; if (FAILED(hr) || !k || k->home != 2 || FAILED(s->Stat(&st, STATFLAG_NONAME)) || st.cbSize.QuadPart > 8 << 20) return S_OK; std::string b((size_t)st.cbSize.QuadPart, 0); LARGE_INTEGER z{}; s->Seek(z, STREAM_SEEK_SET, nullptr); ULONG n = 0; s->Read(b.data(), (ULONG)b.size(), &n); if (n == b.size()) writeFile(file, b); return S_OK; }).Get()); return S_OK; }).Get());
}
void Window::makeSpare() {
    KillTimer(h_, kSpare); if (float_ || spare_ || tabs_.empty() || !engine_.ready() || s_.quitting || s_.last != this || IsIconic(h_)) return;
    if (current()->creating || current()->loading || GetTickCount64() < s_.showUntil) { SetTimer(h_, kSpare, 500, nullptr); return; }   // the page someone waits for goes first
    for (auto& w : s_.windows) if (w.get() != this) w->dropSpare();
    spare_ = std::make_shared<Tab>(); spare_->win = this; spare_->title = L"New tab"; ensureView(spare_);
}
void Window::dropSpare() { if (auto t = std::move(spare_)) { spare_ = nullptr; dropView(t); t->win = nullptr; } }
void Window::awake() { if (!s_.waking) return; s_.waking = false; for (auto& w : s_.windows) if (!w->tabs_.empty()) { w->showNow(); w->playIntro(w->current()); w->playIntro(w->besideNow()); InvalidateRect(w->h_, nullptr, FALSE); } if (!bar_.editing()) focusPage(); }
// The page behind a floating player. Some sites put their own video into the player, and the engine stops the picture of a page nobody sees.
static bool plays(const TabPtr& t) { auto c = t->child.lock(); return c && !c->aside && c->win && c->win->floating(); }
void Window::showView(const TabPtr& t, bool on) {
    if (!on && t->ctl && plays(t)) { RECT r = pageRect(); if (r.right - r.left < 200 || r.bottom - r.top < 200) r = { 0, 0, 1200, 800 }; t->ctl->put_Bounds(aside(r)); t->ctl->put_IsVisible(TRUE); t->suspended = false; return; }
    if (!t->ctl || (!on && (s_.pilot.keepLit(t) || (t != spare_ && s_.priority.keep(t))))) return;
    ComPtr<ICoreWebView2_19> v; t->view.As(&v);
    if (on) { s_.priority.here(t); t->leaving = false; t->ctl->put_Bounds(behind(t) ? aside(viewRect(t)) : viewRect(t));   // a scene gets ready out of sight, so its black start has no grey in it
        if (v) v->put_MemoryUsageTargetLevel(COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_NORMAL); t->suspended = false; }
    if (on && t->secret && s_.priv.locked()) { t->ctl->put_IsVisible(FALSE); return; }
    t->ctl->put_IsVisible(on && (s_.waking ? t->home == 2 : !t->url.empty() || t->home == 2));   // the first page stays behind Peek's mark until it has something to show
    if (!on && v && t != spare_) v->put_MemoryUsageTargetLevel(COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW);
}
void Window::select(int i, bool focus) {
    if (i < 0 || i >= (int)tabs_.size()) return;
    TabPtr old = cur_ < (int)tabs_.size() ? tabs_[cur_] : nullptr; cur_ = i; auto t = tabs_[i];
    if (Group* g = store_.group(t->group); g && g->folded) g->folded = false;   // the open tab is never hidden
    if (old && old != t && mateOf(old) != t && on_.empty()) { old->seen = GetTickCount64(); showView(old, false); }
    endSuggest(); if (old != t) closeZoomPill(h_); bar_.stopEdit(); t->seen = GetTickCount64(); t->turn = ++Tab::turns;
    showNow();
    if (t->url.empty()) watchHome(t);
    s_.teach.turned(this); layout(); refresh(); InvalidateRect(h_, nullptr, FALSE); if (focus) focusPage(); later(); watchScene(); SetTimer(h_, kBadge, 400, nullptr);
}
void Window::focusPage() { auto t = current(); if (GetForegroundWindow() != h_) return; if (t->ctl && (!t->url.empty() || t->home == 2)) t->ctl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); else SetFocus(h_); }
bool Window::guards(const std::vector<TabPtr>& go, const wchar_t* what, const wchar_t* yes, std::function<void()> then) {
    if (s_.quiet || s_.sureFetch) return false; std::wstring name; int n = 0; for (auto& t : go) if (auto* f = s_.fetchesOn(*t)) { if (!n++) name = f->empty() ? t->title : *f; } if (!n) return false; if (name.size() > 80) name = name.substr(0, 79) + L"\u2026";
    askThen(n == 1 ? L"RedDot is still downloading" : L"RedDot is still downloading on " + std::to_wstring(n) + L" tabs", (n == 1 ? L"\u201c" + name + L"\u201d isn\u2019t finished. " : std::wstring(L"They aren\u2019t finished. ")) + what, yes, [this, then] { s_.sureFetch = true; then(); s_.sureFetch = false; }); return true;
}
void Window::closeByHand(int i) { if (i < 0 || i >= count()) return; auto t = tabs_[i]; if (!guards({ t }, L"Closing this tab can stop it.", L"Close the tab", [this, t] { if (int k = indexOf(t.get()); k >= 0) closeTab(k); })) closeTab(i); }
void Window::closeTab(int i) {
    if (i < 0 || i >= (int)tabs_.size()) return;
    auto t = tabs_[i]; if (!t->url.empty() && !float_ && !t->secret && !picker(t)) { s_.closed.push_back({ t->url, t->title }); if (s_.closed.size() > 200) s_.closed.erase(s_.closed.begin()); }
    auto beside = mateOf(t); unpair(t, false); i = indexOf(t.get()); bar_.stopEdit(); s_.priority.closing(*t); s_.shield.closing(*t); s_.looks.gone(t->id); dropView(t, true); t->win = nullptr; tabs_.erase(tabs_.begin() + i);
    if (float_) for (auto& w : s_.windows) for (auto& k : w->tabs_) if (k->child.lock() == t) { k->child.reset(); if (!w->shows(k) || IsIconic(w->h_)) w->showView(k, false); }   // its page may rest again
    if (t->secret) secretGone(); if (startsWith(t->url, L"peek://games")) { bool more = false; for (auto& w : s_.windows) for (auto& k : w->tabs_) more |= startsWith(k->url, L"peek://games"); if (!more) s_.parts.rest(); }
    if (tabs_.empty() && (float_ || side())) { closeEmpty(); return; }
    if (tabs_.empty()) { cur_ = 0; addTab(L"", L"New tab", false); select(0); restFocus(); return; }
    if (i < cur_) { cur_--; refresh(); later(); } else if (i == cur_) {
        cur_ = (std::min)(i, (int)tabs_.size() - 1); int back = cur_; if (store_.number[L"closenext"] != 1) for (int k = 0; k < count(); k++) if (tabs_[k]->turn > tabs_[back]->turn) back = k;   // the one looked at before it
        if (beside) back = indexOf(beside.get());
        select(back); } else { if (beside) { showNow(); layout(); InvalidateRect(h_, nullptr, FALSE); } refresh(); later(); }
}
void Window::closeAll(bool sure) {
    if (guards(tabs_, L"Closing these tabs can stop it.", L"Close them", [this] { closeAll(true); })) return;
    if (!sure && count() > 5 && store_.number[L"nowarn"] != 1) { askThen(L"Close all " + std::to_wstring(count()) + L" tabs?", s_.shortcuts.named(L"reopen") + L" brings them back, and groups stay saved.", L"Close all", [this] { closeAll(true); }); return; }
    s_.syncGroups();   // groups close whole and stay saved
    int n = 0; bar_.stopEdit();
    for (auto& t : tabs_) { if (!t->url.empty()) { s_.closed.push_back({ t->url, t->title }); n++; } dropView(t, true); t->win = nullptr; }
    tabs_.clear(); cur_ = 0; addTab(L"", L"New tab", false); select(0); bar_.edit(L""); if (n) say((n == 1 ? L"1 tab closed." : std::to_wstring(n) + L" tabs closed.") + L" " + s_.shortcuts.named(L"reopen") + L" brings them back.");
}
// ---- right click on a tab ----
int Window::pins() const { int n = 0; for (auto& t : tabs_) n += inPins(t); return n; }
int Window::slotFor(const TabPtr& t, int want) const { int n = pins(); return inPins(t) ? (std::min)(want, n - 1) : (std::max)(want, n); }
void Window::pin(const TabPtr& t, bool on) {
    int from = indexOf(t.get()); if (from < 0 || t->pinned == on) return;
    auto tied = mateOf(t) ? ties({ t, mateOf(t) }) : std::vector<Tie>{}; if (!tied.empty()) { unpair(t, false); from = indexOf(t.get()); }
    if (on) t->group = 0; int to = on ? pins() : pins() - 1; t->pinned = on; if (from != to) reorder(from, to); else { refresh(); bar_.relayout(); later(); } if (!tied.empty()) retie(tied);
}
// Closes several at once, and ends on `keep`. Ctrl+Shift+T brings them back one by one.
void Window::closeWhere(const TabPtr& keep, const std::function<bool(int)>& which, bool sure) {
    { std::vector<TabPtr> go; for (int i = 0; i < count(); i++) if (which(i) && tabs_[i] != keep) go.push_back(tabs_[i]);
      if (guards(go, L"Closing these tabs can stop it.", L"Close them", [this, keep, go] { closeWhere(keep, [this, go](int k) { return std::find(go.begin(), go.end(), tabs_[k]) != go.end(); }, true); })) return; }
    if (int n = 0; !sure && store_.number[L"nowarn"] != 1) { for (int i = 0; i < count(); i++) n += which(i); if (n > 5) { std::vector<const Tab*> go; for (int i = 0; i < count(); i++) if (which(i)) go.push_back(tabs_[i].get()); askThen(L"Close " + std::to_wstring(n) + L" tabs?", s_.shortcuts.named(L"reopen") + L" brings them back one by one.", L"Close them", [this, keep, go] { closeWhere(keep, [this, go](int k) { return std::find(go.begin(), go.end(), tabs_[k].get()) != go.end(); }, true); }); return; } }
    s_.syncGroups(); std::vector<TabPtr> stay; int n = 0; auto front = current(); bar_.stopEdit();
    for (int i = 0; i < count(); i++) {
        auto t = tabs_[i]; if (t == keep || !which(i)) { stay.push_back(t); continue; }
        if (!t->url.empty()) s_.closed.push_back({ t->url, t->title }); dropView(t, true); t->win = nullptr; n++;
    }
    if (!n) return;
    tabs_ = std::move(stay); int at = indexOf(front.get());
    if (at >= 0) { cur_ = at; refresh(); later(); } else { cur_ = indexOf(keep.get()); select(cur_); }
    say(n == 1 ? L"1 tab closed. " + s_.shortcuts.named(L"reopen") + L" brings it back." : std::to_wstring(n) + L" tabs closed. " + s_.shortcuts.named(L"reopen") + L" brings them back.");
}
void Window::moveTo(const TabPtr& t, Window* w, bool alone) {
    auto m = alone || !together(t) ? nullptr : mateOf(t); if (!w && m && count() == 2) return; std::vector<TabPtr> go; if (m && t->right) go.push_back(m); go.push_back(t); if (m && !t->right) go.push_back(m); auto tied = ties(go); for (auto& k : go) k->group = 0;
    if (!w) {
        RECT r; WINDOWPLACEMENT p{ sizeof p }; GetWindowPlacement(h_, &p); r = p.rcNormalPosition; int d = (int)(28 * scaleOf(h_)); OffsetRect(&r, d, d);
        w = s_.open(&r); if (!w) return; for (auto& k : go) release(k); for (auto& k : go) k->group = 0; for (int i = 0; i < (int)go.size(); i++) w->adopt(go[i], i); w->retie(tied); w->select(w->indexOf(t.get()), false); ShowWindow(w->hwnd(), s_.quiet ? SW_SHOWNOACTIVATE : SW_SHOW);
    } else { for (auto& k : go) release(k); for (auto& k : go) k->group = 0; for (auto& k : go) w->adopt(k, w->count()); w->retie(tied); w->select(w->indexOf(t.get()), false); }
    if (!s_.quiet) SetForegroundWindow(w->hwnd()); w->settle(); closeEmpty();
}
void Window::tabActions(int i, POINT at) {
    auto t = tabs_[i]; int n = count(), loose = 0, left = 0, right = 0;
    for (int k = 0; k < n; k++) if (k != i && !tabs_[k]->pinned) { loose++; (k < i ? left : right)++; }   // like Chrome, closing many spares pinned tabs
    auto row = [](int id, wchar_t icon, std::wstring text, std::wstring keys = L"", bool can = true) { Row r; r.id = id; r.icon = icon; r.text = std::move(text); r.right = std::move(keys); r.off = !can; return r; };
    std::vector<Row> r = { row(2, 0xE710, L"New tab to the right"), row(1, 0xE710, L"New tab to the left"), row(3, 0xE8A7, L"Move to new window", L"", n > 1) };
    std::vector<Window*> others; for (auto& w : s_.windows) if (w.get() != this && !w->tabs_.empty() && others.size() < 5) others.push_back(w.get());
    for (size_t k = 0; k < others.size(); k++) { auto& c = *others[k]->current(); r.push_back(row(100 + (int)k, 0xE8A7, L"Move to window: " + (c.url.empty() ? L"New tab" : c.title.empty() ? shortAddress(c.url) : c.title))); }
    if (!inPins(t)) {
        r.push_back({}); r.push_back(row(20, 0xF168, L"Add to new group")); int shown = 0;
        for (auto& g : groupsNow_) if (g.id != t->group && shown++ < 5) { Row k = row(200 + g.id, 0, L"Add to " + (g.name.empty() ? L"group of " + std::to_wstring(g.count) : g.name)); k.group = g.color; r.push_back(k); }
        if (t->group) r.push_back(row(21, 0xE711, L"Remove from group"));
    }
    if (!float_) { r.push_back({}); if (mateOf(t)) { r.push_back(row(28, 0xE8AB, L"Swap sides", L"", shows(t))); r.push_back(row(27, 0xE8A7, L"Take out of split view", t == current() ? s_.shortcuts.label(L"split") : L"")); } else r.push_back(row(29, 0xE89F, L"Split this tab\u2026", t == current() ? s_.shortcuts.label(L"split") : L"")); }
    r.push_back({}); r.push_back(row(4, 0xE72C, L"Reload", L"", !t->url.empty())); r.push_back(row(5, 0xE8C8, L"Duplicate", L"", !t->url.empty())); r.push_back(row(25, 0xEC4A, L"Let go", L"Frees memory", !s_.priority.on(*t) && !t->secret && t->ctl != nullptr && !t->url.empty() && n > 1));
    { auto p = s_.priority.of(*t); r.push_back(row(30, 0xE945, L"Priority", p.kind == 2 ? L"I never left" : p.kind ? L"Full speed" : L"", !t->url.empty())); }
    r.push_back(row(6, t->pinned ? 0xE77A : 0xE718, t->pinned ? L"Unpin" : L"Pin")); r.push_back(row(22, 0xE80F, L"Add to home screen", L"", !t->url.empty() && !startsWith(t->url, L"peek://"))); r.push_back(row(23, 0xE7F4, L"Add to the desktop", L"", !t->url.empty())); if (s_.people.many() || s_.guest()) r.push_back(row(24, 0xE77B, L"Open in another profile", L"", !t->url.empty())); r.push_back(row(7, t->muted ? 0xE767 : 0xE74F, t->muted ? L"Unmute tab" : L"Mute tab", L"", t->view != nullptr && !t->url.empty()));
    if (s_.pilot.rules().on) { Row k = row(26, 0xE72E, L"Keep private from agents", L"", !t->url.empty() && !t->secret); k.on = t->priv; r.push_back(k); }
    if (auto site = PrivateTabs::siteOf(t->url); !site.empty() && !float_) { Row k = row(40, 0xE727, L"Always open " + (site.size() > 26 ? site.substr(0, 25) + L"\u2026" : site) + L" in private", L""); k.on = s_.priv.always(t->url); r.push_back(k); }
    r.push_back({}); r.push_back(row(8, 0xE8BB, L"Close", i == cur_ ? s_.shortcuts.label(L"close") : L"")); r.push_back(row(9, L' ', L"Close other tabs", L"", loose > 0)); r.push_back(row(10, L' ', L"Close tabs to the left", L"", left > 0)); r.push_back(row(11, L' ', L"Close tabs to the right", L"", right > 0));
    r.push_back({}); r.push_back(row(12, 0xE7A7, L"Reopen closed tab", s_.shortcuts.label(L"reopen"), !s_.closed.empty()));
    for (auto& k : r) k.more = k.id == 30 || k.id == 24;
    showMenu(h_, kTabActions, at, false, 270, r, [this, t, others, at](int id) {
        int i = indexOf(t.get()); if (i < 0) return;   // it closed while the menu was open
        switch (id) {
        case 1: case 2: { auto d = addTab(L"", L"New tab", false, id == 1 ? i : i + 1); if (!d->pinned) d->group = t->group; fixGroups(); select(indexOf(d.get())); restFocus(); break; }
        case 40: { bool on = !s_.priv.always(t->url); auto site = PrivateTabs::siteOf(t->url); s_.priv.setAlways(t->url, on); say(on ? site + L" opens in private tabs from now on." : site + L" opens in normal tabs again."); if (on && !t->secret) { addSecret(t->url, i + 1, i == cur_); closeTab(indexOf(t.get())); } break; }
        case 22: s_.addToHome(t->title, t->url); say(L"Added to the home screen."); break;
        case 23: say(s_.pageShortcut(t->title, t->url) ? L"Added to the desktop." : L"The shortcut couldn't be made."); break; case 24: openAs(t, at); break;
        case 20: newGroup(t, upright() ? at : bar_.below(Part::Tab, i)); break; case 21: leaveGroup(t); break;
        case 3: moveTo(t, nullptr); break;
        case 4: if (t->view) t->view->Reload(); else ensureView(t); break;
        case 27: unpair(t); break; case 28: swapSides(); break; case 29: if (t != current()) select(indexOf(t.get())); splitPick(); break;   // always the picker, also from another tab: "Open beside this one" didn't say split view to the user (2026-12-24)
        case 25: letGoNow(t); break; case 30: s_.priority.menu(this, t, at); break; case 26: t->priv = !t->priv; refresh(); bar_.relayout(); later(); break;
        case 5: { auto d = t->secret ? addSecret(t->url, i + 1, false) : addTab(t->url, t->title, false, i + 1); d->group = t->group; fixGroups(); select(indexOf(d.get())); break; }
        case 6: pin(t, !t->pinned); break; case 7: mute(t, !t->muted); break; case 8: closeByHand(i); break;
        case 9: closeWhere(t, [this](int k) { return !tabs_[k]->pinned; }); break;
        case 10: closeWhere(t, [this, i](int k) { return k < i && !tabs_[k]->pinned; }); break;
        case 11: closeWhere(t, [this, i](int k) { return k > i && !tabs_[k]->pinned; }); break;
        case 12: reopen(); break;
        default: if (id >= 200) { joinGroup(t, id - 200); break; } for (auto& w : s_.windows) if (id >= 100 && w.get() == others[id - 100]) { moveTo(t, w.get()); break; }
        } });
}
void Window::reopenAt(int i) { auto& all = s_.closed; if (i < 0 || i >= (int)all.size()) return; auto c = all[i]; all.erase(all.begin() + i); all.push_back(c); reopen(); }
void Window::starMenu() { auto t = current(); s_.memory.star(this, t, bar_.below(Part::Star, inBar(), true)); }
static bool canPrivate(const std::wstring& u) { return startsWith(u, L"http"); }
void Window::marksBarSetUp() {
    if (float_) return; marks_.create(h_); static auto go = [](Window* w, const std::wstring& u, bool fresh) { if (fresh) w->addTab(u, L"", false); else w->navigate(w->current(), u); };
    // One menu for a bookmark, wherever it is right-clicked. `back` shows the list as it is now.
    static std::function<void(Window*, int, POINT, bool, std::function<void()>)> about; about = [](Window* w, int id, POINT at, bool listed, std::function<void()> back) {
        auto& b = w->s_.memory.marks(); auto* m = b.byId(id); if (!m) return; std::vector<Row> r; auto add = [&](int n, wchar_t g, const std::wstring& t) { Row k; k.id = n; k.icon = g; k.text = t; r.push_back(k); };
        add(6, 0xE737, L"Open"); add(1, 0xE8A7, L"Open in a new tab"); if (!w->s_.guest() && canPrivate(m->url)) add(7, 0xE727, L"Open in a private tab"); add(8, 0xE8C8, L"Copy the address"); r.push_back({}); add(5, 0xE70F, L"Rename\u2026");
        if (m->off) add(9, 0xE7B3, L"Show on the bar"); else if (listed) add(10, 0xE728, m->folder.empty() ? L"Move to the front of the bar" : L"Move to the bar"); if (!m->off && m->folder.empty()) add(11, 0xED1A, L"Hide from the bar"); add(2, 0xE74D, L"Remove bookmark"); r.push_back({}); add(3, 0xE728, L"All bookmarks"); if (!listed) add(4, 0xED1A, L"Hide this bar");
        if (back) for (auto& k : r) k.stays = k.id == 2 || (k.id >= 9 && k.id <= 11);   // the list stays, so several can be sorted in a row
        showMenu(w->h_, 79, at, false, 250, r, [w, id, back](int k) { auto& b = w->s_.memory.marks(); auto* m = b.byId(id); if (!m) return; auto done = [&] { w->s_.memory.changedMarks(); if (back) back(); };
            if (k == 1) w->addTab(m->url, L"", false); else if (k == 6) go(w, m->url, false); else if (k == 7) w->addSecret(m->url); else if (k == 8) { copyText(w->h_, m->url); w->say(L"Address copied."); } else if (k == 5) w->s_.memory.rename(id, L""); else if (k == 3) w->s_.openUrl(L"peek://bookmarks/", false);
            else if (k == 4) { w->s_.store.number[L"marksbar"] = 0; w->s_.store.saveNumbers(); w->s_.memory.changedMarks(); } else if (k == 2) { b.remove(id); done(); } else if (k == 11) { m->off = true; done(); if (!back) w->say(L"Hidden from the bar. It is behind the three dots at its end."); } else if (k == 9) { m->off = false; done(); }
            else if (k == 10) { m->off = false; m->folder.clear(); int first = 0; for (auto& o : b.all()) if (o.folder.empty() && !o.off && o.id != id) { first = o.id; break; } b.move(id, first); done(); } }); };
    static std::function<void(Window*, std::function<std::vector<int>()>, POINT)> list; list = [](Window* w, std::function<std::vector<int>()> which, POINT at) {
        std::vector<Row> r; auto& b = w->s_.memory.marks(); for (int id : which()) { auto* m = b.byId(id); if (!m) continue; if (r.size() >= 200) break; Row k; k.id = id; k.text = m->title; k.picture = w->s_.icons.of(m->url); k.letter = m->title.empty() ? L'?' : m->title[0]; k.colorKey = m->url; k.dim = m->off; k.right = m->off ? L"Hidden" : L""; r.push_back(k); }
        if (r.empty()) { Row k; k.id = -1; k.text = L"This folder is empty"; r.push_back(k); }
        showMenu(w->h_, 78, at, false, 300, r, [w](int id) { if (auto* m = w->s_.memory.marks().byId(id)) go(w, m->url, GetKeyState(VK_CONTROL) < 0); });
        menuRight([w, which, at](int id, POINT p) { about(w, id, p, true, [w, which, at] { if (!which().empty()) list(w, which, at); }); }); };
    marks_.open = [this](int i, bool fresh) { go(this, marks_.items()[i].url, fresh); };
    marks_.folder = [this](int i, POINT at) { list(this, [this, name = marks_.items()[i].title] { std::vector<int> o; for (auto& m : s_.memory.marks().all()) if (m.folder == name) o.push_back(m.id); return o; }, at); };
    marks_.rest = [this](std::vector<int>, POINT at) { list(this, [this] { std::vector<int> o; auto& all = marks_.items(); for (size_t i = marks_.shown(); i < all.size(); i++) { if (all[i].folder) { for (auto& m : s_.memory.marks().all()) if (m.folder == all[i].title) o.push_back(m.id); } else o.push_back(all[i].id); } return o; }, at); };
    marks_.menu = [this](int i, POINT at) { if (i >= 0 && !marks_.items()[i].folder) { about(this, marks_.items()[i].id, at, false, {}); return; } std::vector<Row> r; auto add = [&](int id, wchar_t g, const wchar_t* t) { Row k; k.id = id; k.icon = g; k.text = t; r.push_back(k); }; int id = i >= 0 && !marks_.items()[i].folder ? marks_.items()[i].id : 0; std::wstring fold = i >= 0 && marks_.items()[i].folder ? marks_.items()[i].title : L""; if (id) { add(1, 0xE8A7, L"Open in a new tab"); add(5, 0xE70F, L"Rename\u2026"); add(2, 0xE74D, L"Remove bookmark"); r.push_back({}); } else if (!fold.empty()) { add(5, 0xE70F, L"Rename folder\u2026"); r.push_back({}); } add(3, 0xE728, L"All bookmarks"); add(4, 0xED1A, L"Hide this bar");
        showMenu(h_, 79, at, false, 220, r, [this, id, fold](int k) { auto* m = s_.memory.marks().byId(id); if (k == 1 && m) addTab(m->url, L"", false); else if (k == 5) s_.memory.rename(id, fold); else if (k == 2 && m) { s_.memory.marks().remove(id); s_.memory.changedMarks(); } else if (k == 3) s_.openUrl(L"peek://bookmarks/", false); else if (k == 4) { s_.store.number[L"marksbar"] = 0; s_.store.saveNumbers(); s_.memory.changedMarks(); } }); };
    after(0, [this] { marksChanged(); });   // a new window shows them from the start
}
void Window::marksChanged() {
    if (float_ || !marks_.hwnd()) return; if (marksShow()) { std::vector<MarkItem> r; auto& b = s_.memory.marks(); for (auto& f : b.folders()) r.push_back({ 0, f, L"", true, nullptr }); for (auto& m : b.all()) if (m.folder.empty()) r.push_back({ m.id, m.title, m.url, false, s_.icons.of(m.url), m.off }); marks_.set(std::move(r)); }
    if (!tabs_.empty()) { layout(); InvalidateRect(h_, nullptr, FALSE); }
}
void Window::reopen() {
    if (s_.closed.empty()) return; auto c = s_.closed.back(); s_.closed.pop_back(); if (!c.window) { auto t = addTab(c.page.url, c.page.title, false); t->returns = true; select(indexOf(t.get())); return; }
    s_.store.saveClosed(s_.closed); auto v = *c.window; for (auto& p : v.tabs) if (Group* g = store_.group(p.group); !g || g->open) p.group = 0;   // its group may have been opened again since
    RECT r{ v.x, v.y, v.x + v.w, v.y + v.h }; bool here = v.w > 200 && MonitorFromRect(&r, MONITOR_DEFAULTTONULL); if (Window* w = s_.open(here ? &r : nullptr)) { w->fill(v); w->start(true); w->engineReady(); s_.syncGroups(); s_.saveAll(); }
}
bool Window::side() const { return s_.main != this && s_.realWindows() > 1; }
// A side window's tabs move to the main one, with their groups, and it closes. The pages keep running.
void Window::bringHome() {
    Window* m = s_.main; if (!m || m == this || float_) return; s_.syncGroups(); bar_.stopEdit(); bar_.remember(); auto front = current(); auto all = tabs_; auto tied = ties(all); int n = 0;
    bool spare = m->count() == 1 && m->blank(); auto empty = spare ? m->current() : nullptr;
    for (auto& t : all) { if (t->url.empty() && all.size() > 1 && std::none_of(tied.begin(), tied.end(), [&](auto& k) { return k.left == t || k.right == t; })) { dropView(t); tabs_.erase(tabs_.begin() + indexOf(t.get())); cur_ = std::clamp(cur_, 0, (std::max)(0, count() - 1)); t->win = nullptr; if (t == front) front = nullptr; continue; } release(t); m->adopt(t, m->count()); n++; }
    m->retie(tied); if (empty) if (int i = m->indexOf(empty.get()); i >= 0 && m->count() > 1) m->closeTab(i);
    int i = front ? m->indexOf(front.get()) : -1; m->select(i >= 0 ? i : m->cur_, false); m->raise(); m->settle(); m->say(n == 1 ? L"1 tab moved here." : std::to_wstring(n) + L" tabs moved here."); closeEmpty();
}
void Window::leadMenu() {
    if (menuJustClosed(kLeadMenu)) return; std::vector<Row> r{ { 1, 0xE944, L"Move every side window's tabs here", L"" }, {} }; std::vector<Window*> sides; for (auto& w : s_.windows) if (w.get() != this && !w->float_ && !w->tabs_.empty()) sides.push_back(w.get());
    for (size_t i = 0; i < sides.size(); i++) { auto& c = *sides[i]->current(); int n = sides[i]->count(); Row k; k.id = 100 + (int)i; k.icon = 0xE78B; k.text = c.url.empty() ? L"New tab" : c.title.empty() ? shortAddress(c.url) : c.title; k.right = std::to_wstring(n) + (n == 1 ? L" tab" : L" tabs"); r.push_back(k); }
    showMenu(h_, kLeadMenu, bar_.below(Part::Lead), false, 320, r, [this, sides](int id) { for (size_t i = 0; i < sides.size(); i++) for (auto& w : s_.windows) if (w.get() == sides[i]) { if (id == 1) { w->bringHome(); break; } if (id == 100 + (int)i) { w->raise(); return; } } });
}
void Window::moveOn(int step) { int n = (int)tabs_.size(), i = cur_; do i = (i + step + n) % n; while (i != cur_ && store_.group(tabs_[i]->group) && store_.group(tabs_[i]->group)->folded); select(i); }
void Window::closeChild(const TabPtr& t) { auto c = t->child.lock(); t->child.reset(); if (c && c->win && c->win->floating()) PostMessageW(c->win->h_, WM_CLOSE, 0, 0); }   // a player can't outlive its page
void Window::dropView(const TabPtr& t, bool closing) { closeChild(t); if (closing && s_.saving.hold(t)) { t->ctl.Reset(); t->view.Reset(); } if (t->ctl) note("tab", L"tab " + std::to_wstring(t->id) + L" " + L"view closed"); if (t->ctl) t->ctl->Close(); t->ctl.Reset(); t->view.Reset(); t->home = 0; t->suspended = false; t->loading = false; t->loud = false; t->cover = 0; t->checking = 0; t->drew = false; }
// ---- the home screen: a new tab's page. Its address stays empty, so everything that asks "is this tab blank" still works. ----
void Window::goHome(const TabPtr& t) { t->url.clear(); t->title = L"New tab"; t->icon.Reset(); if (t->view) { t->home = 1; t->view->Navigate(kHome); } else ensureView(t); refresh(); later(); }
// The page kept ready for the next new tab can be stuck, mostly when the PC is short of memory: its tab then stays blank for good. So a home screen on show has to say that it drew something, or it is made again.
// A new tab's page waits, black and prepared, at the first moment of its intro. It plays only once the tab can be seen: 1 for the first after a start, 2 for later ones.
void Window::playIntro(const TabPtr& t) { if (!t || t->introd || s_.waking || t->home != 2 || !t->view || !t->url.empty() || !shows(t)) return; t->introd = true; s_.showUntil = GetTickCount64() + (s_.intros ? 2500 : 25000); t->view->PostWebMessageAsJson(s_.intros++ ? L"{\"intro\":2}" : L"{\"intro\":1}"); }
void Window::watchHome(const TabPtr& t) {
    playIntro(t);
    if (!t->url.empty() || float_ || s_.quitting) return; int n = ++t->homeAsk; if (t->home == 2 && t->view) t->view->PostWebMessageAsJson((L"{\"drawn\":" + std::to_wstring(n) + L"}").c_str());
    after(t->home == 2 ? 3000 : 15000, [this, t, n] { if (t->win != this || t->homeAsk != n || t->homeAnswer == n || t != current() || !t->url.empty() || IsIconic(h_) || s_.quitting || !engine_.ready()) return;
        if (t->home == 2 || !t->creating) remakeHome(t, t->home == 2 ? L"didn't answer" : L"didn't load"); });
}
void Window::remakeHome(const TabPtr& t, const wchar_t* why) {
    logLine(Level::Warn, "tab", L"tab " + std::to_wstring(t->id) + L" the home screen " + why + (t->homeTries < 2 ? L", so it is made again" : L" again, left as it is")); if (t->homeTries++ >= 2) return;
    dropSpare(); bool others = false; for (auto& w : s_.windows) for (auto& k : w->tabs_) others = others || (k != t && k->ctl);
    if (!others && t->homeTries > 1) { PostMessageW(s_.hub, kEngineGone, s_.engineRun, 0); return; }   // nothing else is open: a fresh engine
    if (!others) {   // the engine ends with its last page, so the old one stays, out of sight, until the new one is there
        auto old = std::move(t->ctl); t->ctl.Reset(); t->view.Reset(); t->home = 0; if (old) old->put_IsVisible(FALSE); InvalidateRect(h_, nullptr, FALSE); ensureView(t); watchHome(t); after(2500, [old] { if (old) old->Close(); }); return; }
    dropView(t); InvalidateRect(h_, nullptr, FALSE); after(700, [this, t] { if (t->win == this && t->url.empty() && t == current()) { ensureView(t); watchHome(t); } });   // the engine first has to end the stuck process, or the new page lands in it
}
// What shows before a page has drawn: the bar's colour for the home screen, white for websites, which count on it.
void Window::backdrop(const TabPtr& t, bool home) { ComPtr<ICoreWebView2Controller2> c; if (!t->ctl || FAILED(t->ctl.As(&c))) return; auto k = home && s_.opensDark() ? gdi(theme().black) : gdi(theme().bar); c->put_DefaultBackgroundColor(home ? COREWEBVIEW2_COLOR{ 255, GetRValue(k), GetGValue(k), GetBValue(k) } : COREWEBVIEW2_COLOR{ 255, 255, 255, 255 }); }
void Window::restFocus() { if (current()->home == 2) focusPage(); else if (GetForegroundWindow() == h_) SetFocus(h_); }   // keys typed before it shows go to the bar (WM_CHAR)
void Window::navigate(const TabPtr& t, const std::wstring& url) {
    if (url == kHome) { goHome(t); return; }
    t->returns = false; bool was = t->url.empty(); t->url = url; if (was) t->title = L""; t->icon = s_.icons.of(url); t->ghost.clear(); t->shown.Reset(); t->waking = false; t->future.clear();
    if (t->view) { if (FAILED(t->view->Navigate(url.c_str()))) say(L"That address can't be opened."); showView(t, shows(t)); } else ensureView(t);
    refresh(); InvalidateRect(h_, nullptr, FALSE); if (t == current()) focusPage(); later();
}
void Window::ensureView(const TabPtr& t) {
    if (t->ctl || t->creating || !engine_.ready()) return;
    if (t->room && !s_.room.on()) {   // the first private tab: its engine starts, about a second
        t->creating = true; s_.room.open([t](bool ok) { t->creating = false; if (!t->win) return; if (!ok) { t->room = false; t->win->say(L"Private tabs run without extensions this time."); } t->win->ensureView(t); }); return; }
    t->creating = true; t->loading = !t->url.empty();
    s_.engineFor(*t).createView(h_, [t](HRESULT hr, ICoreWebView2Controller* c) {
        t->creating = false; if (!t->win) { if (c) c->Close(); return; }   // closed meanwhile
        t->win->viewReady(t, hr, c); }, t->secret && !t->room);
}
void Window::viewReady(const TabPtr& t, HRESULT hr, ICoreWebView2Controller* c) {
    if (t == spare_ && (FAILED(hr) || !c)) { dropSpare(); return; }
    if (FAILED(hr) || !c) {   // a previous Peek may still be letting go of the profile
        { wchar_t x[40]; swprintf_s(x, L"no view (%08lX)", (unsigned long)hr); logLine(Level::Warn, "tab", L"tab " + std::to_wstring(t->id) + L" " + x); }
        t->loading = false; if (++engineTries_ < 40) SetTimer(h_, kEngine, 250, nullptr); else say(L"The page engine didn't start. Close Peek and open it again."); refresh(); return; }
    engineTries_ = 0; t->ctl = c; c->get_CoreWebView2(&t->view); wire(t); s_.tools.made(t); s_.nameDevTools(t->view.Get()); note("tab", L"tab " + std::to_wstring(t->id) + L" " + L"view ready"); if (s_.waking) step("first view"); s_.priority.fresh(t); t->waking = !t->ghost.empty(); if (t->waking) { t->wokeAt = GetTickCount64(); after(400, [t] { if (t->win) t->win->placeWaits(); }); } t->drew = false; if (t->url.empty()) backdrop(t, true);
    if (t->waking) after(6000, [t] { if (t->win) t->win->wake(t); });   // however slow the page is
    HWND in = nullptr; c->get_ParentWindow(&in); if (in != h_) c->put_ParentWindow(h_);   // dragged to another window while it was starting
    bool front = shows(t); if (t == spare_) c->put_Bounds(pageRect()); showView(t, front); if (!t->secret) s_.attachExtensions(t->view.Get()); else {
        if (t->room) s_.room.attach(t->view.Get());
        ComPtr<ICoreWebView2_13> v13; ComPtr<ICoreWebView2Profile> p; if (int k = store_.number[L"theme"]; k && SUCCEEDED(t->view.As(&v13)) && SUCCEEDED(v13->get_Profile(&p))) p->put_PreferredColorScheme(k == 1 ? COREWEBVIEW2_PREFERRED_COLOR_SCHEME_LIGHT : COREWEBVIEW2_PREFERRED_COLOR_SCHEME_DARK); }
    if (static bool asked = false; !asked) { asked = true; s_.google.check(); }   // later ones come from Google's own pages and the home screen
    SetWindowPos(bar_.hwnd(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (t == current() && !bar_.editing() && !s_.drag.pressed()) focusPage();
    c->add_GotFocus(Callback<ICoreWebView2FocusChangedEventHandler>([w = std::weak_ptr<Tab>(t)](ICoreWebView2Controller*, IUnknown*) { if (auto k = w.lock(); k && k->win && k == k->win->besideNow() && k->win->current()->ctl) k->win->after(0, [k] { if (k->win && k == k->win->besideNow()) k->win->select(k->win->indexOf(k.get()), false); }); return S_OK; }).Get(), nullptr);   // a click on the other side makes that one the open tab
    refresh();
}
void Window::wire(const TabPtr& t) {
    std::weak_ptr<Tab> weak = t; Shared* shared = &s_; auto* v = t->view.Get();
    ComPtr<ICoreWebView2Settings> s; v->get_Settings(&s); ComPtr<ICoreWebView2Settings4> s4;
    if (SUCCEEDED(s.As(&s4))) { s4->put_IsPasswordAutosaveEnabled(FALSE); s4->put_IsGeneralAutofillEnabled(FALSE); }   // no engine list of suggestions under forms, and nothing typed there is kept; password saving stays off: engine 159.0.4402.72 dies when a sign-in window closes with a password waiting to be saved
    v->add_SourceChanged(Callback<ICoreWebView2SourceChangedEventHandler>([weak](ICoreWebView2* w, ICoreWebView2SourceChangedEventArgs*) {
        auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; CoText u; w->get_Source(&u); if (u.str() != kHome && (u.str() != L"about:blank" || !k->url.empty())) k->url = W.s_.viewer.real(k, u.str()); W.refresh(); W.later(); return S_OK; }).Get(), nullptr);
    v->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([weak](ICoreWebView2* w, ICoreWebView2NavigationStartingEventArgs* a) {
        auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; CoText u; a->get_Uri(&u); if (u.str() == L"about:blank" && k->url.empty()) return S_OK; k->out = outside(u.str()); if (k->out) return S_OK;   // another program's: page_asks
        W.backdrop(k, u.str() == kHome); if (u.str() == kHome) { k->url.clear(); k->title = L"New tab"; k->icon.Reset(); k->home = 1; k->loading = false; W.closeChild(k); W.refresh(); W.later(); return S_OK; }   // also reached with Back
        { BOOL again = FALSE, user = FALSE; a->get_IsRedirected(&again); a->get_IsUserInitiated(&user); if (W.s_.shield.moves(k, u.str(), again, user)) { a->put_Cancel(TRUE); return S_OK; } } k->stopped = 0; if (!k->picking.empty()) W.s_.shield.stopPicking(k);
        if (!k->secret && !W.float_ && W.s_.priv.always(u.str())) {   // before anything is written down about it
            a->put_Cancel(TRUE); bool nothing = k->went == 0; CoText was; w->get_Source(&was); std::wstring here = was.str(); W.after(0, [k, nothing, here, to = u.str()] { if (!k->win) return; auto& W = *k->win; bool front = W.shows(k); W.addSecret(to, W.indexOf(k.get()) + 1, front); if (nothing) W.closeTab(W.indexOf(k.get())); else { k->url = here; k->loading = false; W.refresh(); } });
            note("private", L"a site that always opens in a private tab"); return S_OK; }
        k->home = 0; { ComPtr<ICoreWebView2NavigationStartingEventArgs3> a3; COREWEBVIEW2_NAVIGATION_KIND how = COREWEBVIEW2_NAVIGATION_KIND_NEW_DOCUMENT; if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a3)))) a3->get_NavigationKind(&how); W.s_.viewer.starts(k, u.str(), how != COREWEBVIEW2_NAVIGATION_KIND_NEW_DOCUMENT); }
        if (!k->secret && W.store_.sawOrigin(u.str())) W.store_.saveOrigins();
        k->gaming = false; W.s_.shortcuts.left(k.get()); W.s_.printBox.gone(k.get()); k->went = GetTickCount64(); BOOL re = FALSE; a->get_IsRedirected(&re); W.closeChild(k); note("page", L"tab " + std::to_wstring(k->id) + L" " + (re ? L"sent on to " : L"opens ") + logged(*k, u.str())); if (!s_first && k == W.current()) { s_first = true; step("opens"); }
        W.s_.pilot.leaving(k->id); bool was = k->url.empty(); k->loading = true; W.waits(k, u.str(), was, re); if (!re) W.unhush(k); k->url = W.s_.viewer.real(k, u.str()); if (was) W.showView(k, W.shows(k)); W.refresh(); return S_OK; }).Get(), nullptr);
    v->add_ContentLoading(Callback<ICoreWebView2ContentLoadingEventHandler>([weak](ICoreWebView2*, ICoreWebView2ContentLoadingEventArgs* a) { if (auto k = weak.lock(); k && k->win) { BOOL bad = FALSE; a->get_IsErrorPage(&bad); k->failed = bad; k->stands = false; k->win->zoomFor(k); if (k->cover) k->win->after(2500, [k, went = k->went] { if (k->win && k->went == went && !k->checking) k->win->uncover(k); }); } if (auto k = weak.lock(); k && k->win && (k->doc || k->next)) { k->win->s_.viewer.arrived(k); k->win->refresh(); } if (auto k = weak.lock(); k && k->win && !k->url.empty() && k == k->win->current()) k->win->awake(); return S_OK; }).Get(), nullptr);
    v->add_FrameNavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([shared, weak](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) { auto& store_ = shared->store; if (auto k = weak.lock(); !k || k->secret) return S_OK; CoText u; a->get_Uri(&u); if (store_.sawOrigin(u.str())) store_.saveOrigins(); return S_OK; }).Get(), nullptr);
    // Engine bug, seen in 159.0.4402.72: a site asking to turn a password into a passkey by itself ("conditional" create)
    // stops the whole engine, right after a password. Say no the way the standard
    // allows, and say up front that it isn't offered. Passkeys a person asks for still work.
    // Tells Peek that the next empty window is a floating player. A page that lies about it only gets a small window.
    v->AddScriptToExecuteOnDocumentCreated(L"(()=>{const P=self.DocumentPictureInPicture,w=self.chrome&&chrome.webview;if(!P||!w||self!==top)return;const ask=P.prototype.requestWindow,post=w.postMessage.bind(w);"
        L"P.prototype.requestWindow={requestWindow(o){try{post({do:'float',id:(o&&o.width|0)+'x'+(o&&o.height|0)})}catch(e){}return ask.apply(this,arguments)}}.requestWindow})()", nullptr);
    v->AddScriptToExecuteOnDocumentCreated(L"(()=>{const C=self.CredentialsContainer,P=self.PublicKeyCredential;if(!C||!C.prototype.create)return;const make=C.prototype.create;"
        L"C.prototype.create={create(o){if(o&&o.mediation==='conditional')return Promise.reject(new DOMException('The operation is not allowed.','NotAllowedError'));return make.apply(this,arguments)}}.create;"
        L"if(P&&P.getClientCapabilities){const caps=P.getClientCapabilities.bind(P);P.getClientCapabilities={async getClientCapabilities(){return{...await caps(),conditionalCreate:false}}}.getClientCapabilities}})()", nullptr);
    if (t->returns) { t->returns = t->hushed = false; v->AddScriptToExecuteOnDocumentCreated(hushScript(), Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([weak](HRESULT, LPCWSTR id) { if (auto k = weak.lock(); k && id) k->hush = id; return S_OK; }).Get()); }
    v->AddScriptToExecuteOnDocumentCreated(drawnScript(), nullptr); s->put_IsBuiltInErrorPageEnabled(FALSE);
    if (ComPtr<ICoreWebView2_14> v14; SUCCEEDED(t->view.As(&v14))) v14->add_ServerCertificateErrorDetected(Callback<ICoreWebView2ServerCertificateErrorDetectedEventHandler>([shared](ICoreWebView2*, ICoreWebView2ServerCertificateErrorDetectedEventArgs* a) { CoText u; a->get_RequestUri(&u); if (shared->trusted.count(hostOf(u.str()))) a->put_Action(COREWEBVIEW2_SERVER_CERTIFICATE_ERROR_ACTION_ALWAYS_ALLOW); return S_OK; }).Get(), nullptr);   // only what the user let through themselves, until Peek closes
    v->AddScriptToExecuteOnDocumentCreated(Keeper::script(), nullptr); s_.shield.dress(t); s_.looks.dress(t); s_.shield.strictness(v);
    v->AddScriptToExecuteOnDocumentCreated(ext_.bridge().c_str(), Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([t](HRESULT, LPCWSTR) {
        // Only now may the first page load: before this, an extension's own page would miss the bridge.
        if (t->room && t->onView.empty() && startsWith(t->url, L"http")) { t->onView.push_back([t] { if (t->view) t->view->Navigate(t->url.c_str()); }); t->win->s_.room.armed([t] { auto todo = std::move(t->onView); t->onView.clear(); if (t->view && t->win) for (auto& f : todo) f(); }); return S_OK; }   // not before the shield is on duty there
        auto todo = std::move(t->onView); t->onView.clear(); if (!t->view) return S_OK; if (!todo.empty()) for (auto& f : todo) f(); else if (!t->url.empty()) t->view->Navigate(t->url.c_str()); else if (t->win) t->win->goHome(t); return S_OK; }).Get());
    // Peek's own pages: served from the exe, and the only pages Peek takes orders from.
    v->AddWebResourceRequestedFilter(L"peek://*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL); if (t->secret && (!t->room || !s_.room.guarded())) { s_.shield.readHosts(); v->AddWebResourceRequestedFilter(L"http://*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL); v->AddWebResourceRequestedFilter(L"https://*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL); }
    // Files with a viewer keep their own address; the viewer answers for them.
    v->AddWebResourceRequestedFilter(L"file://*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_DOCUMENT); v->AddWebResourceRequestedFilter(L"https://lib.peekfile/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    v->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>([shared, weak](ICoreWebView2* w, ICoreWebView2WebResourceRequestedEventArgs* a) {
        ComPtr<ICoreWebView2WebResourceRequest> r; a->get_Request(&r); CoText u; if (r) r->get_Uri(&u);
        if (startsWith(u.str(), L"http") && !startsWith(u.str(), L"https://lib.peekfile/")) { auto k = weak.lock(); if (k && k->next && k->next->web && shared->viewer.serve(k, w, a, u.str())) return S_OK; if (!k || !k->secret) return S_OK; if (k->room && shared->room.guarded()) { w->RemoveWebResourceRequestedFilter(L"http://*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL); w->RemoveWebResourceRequestedFilter(L"https://*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL); return S_OK; } COREWEBVIEW2_WEB_RESOURCE_CONTEXT kind{}; a->get_ResourceContext(&kind); if (!shared->shield.blocks(k, u.str(), kind)) return S_OK; ComPtr<ICoreWebView2WebResourceResponse> no; if (SUCCEEDED(shared->engineFor(*k).environment()->CreateWebResourceResponse(nullptr, 403, L"Blocked", L"", &no))) a->put_Response(no.Get()); return S_OK; }
        auto k0 = weak.lock(); if (startsWith(u.str(), L"peek:")) { if (u.str() == kHome) shared->ownOpen(w); shared->serve(a, k0 ? shared->engineFor(*k0).environment() : shared->engine.environment()); } else shared->viewer.serve(weak.lock(), w, a, u.str()); return S_OK; }).Get(), nullptr);
    if (ComPtr<ICoreWebView2_11> v11; SUCCEEDED(t->view.As(&v11))) v11->add_ContextMenuRequested(Callback<ICoreWebView2ContextMenuRequestedEventHandler>([weak](ICoreWebView2*, ICoreWebView2ContextMenuRequestedEventArgs* a) { if (auto k = weak.lock(); k && k->win) k->win->pageMenu(k, a); return S_OK; }).Get(), nullptr);
    s_.permissions.wire(v); wireAsks(t);
    v->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([weak](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) {
        CoText src, j; a->get_Source(&src); auto k = weak.lock(); if (!k || !k->win) return S_OK; a->get_WebMessageAsJson(&j);
        if ((startsWith(src.str(), L"file:") || (k->doc && k->doc->web)) && k->win->s_.viewer.heard(k, j.str())) return S_OK;
        if (startsWith(j.str(), L"\"peek-tools:") && j.str().size() == 37) { k->win->s_.tools.hello(k, j.str().substr(12, 24)); return S_OK; }   // the Peek tab in F12 says which page it stands beside. A page that says it itself gains nothing: orders come another way
        if (!startsWith(src.str(), L"peek://")) {
            Json m; if (j.str().size() > 160000 || (j.str().size() > 60000 && j.str().find(L"\"rec-done\"") == std::wstring::npos) || (j.str().size() > 6000 && j.str().find(L"\"before\"") == std::wstring::npos && j.str().find(L"\"rec-done\"") == std::wstring::npos) || !Json::parse(toUtf8(j.str()), m)) return S_OK; auto& what = m[L"do"].text; auto& id = m[L"id"].text;
            if (startsWith(what, L"login")) {   // from Keeper::script. Only the page in front, and only about itself
                auto& keep = k->win->s_.keeper; if (originOf(src.str()) != originOf(k->url)) return S_OK; Json p;
                if (what == L"login") keep.field(k, id); else if (what == L"login-off") k->win->after(180, [k] { if (k->win) k->win->s_.keeper.field(k, L""); }); else if (what == L"login-user") keep.typed(k, id.substr(0, 300), L""); else if (what == L"login-sent" && Json::parse(toUtf8(id), p) && p.items.size() == 2) keep.typed(k, p.items[0].text, p.items[1].text); return S_OK; }
            if (startsWith(what, L"rec-")) { k->win->s_.priority.heard(k, what, id); return S_OK; }
            if (what == L"drawn") { k->win->drawn(k, id == L"check"); return S_OK; } if (startsWith(what, L"oops-")) { k->win->oopsSaid(k, what, id); return S_OK; }
            if (what == L"clicked" || what == L"before" || what == L"pick-at" || what == L"pick-here" || what == L"pick-size" || what == L"caught" || what == L"pick-off") { k->win->s_.shield.heard(k, what, id); return S_OK; }
            if (what != L"float") return S_OK;
            auto size = split(m[L"id"].text, L'x'); k->floatW = _wtoi(size[0].c_str()); k->floatH = size.size() > 1 ? _wtoi(size[1].c_str()) : 0; k->floatAsked = GetTickCount64();
            if (auto n = k->child.lock(); n && n->win && !n->win->floating() && k->floatAsked - k->childAt < 1500) { k->floatAsked = 0; n->win->floatOut(n, k->floatW, k->floatH); k->win->refresh(); }   // the window came first
            return S_OK; }
        Json m; if (!Json::parse(toUtf8(j.str()), m)) return S_OK;
        if (m[L"do"].text == L"home-own-drop" && k->home) {   // files dropped on the home screen: only the engine can say where they are
            ComPtr<ICoreWebView2WebMessageReceivedEventArgs2> a2; ComPtr<ICoreWebView2ObjectCollectionView> all; UINT32 n = 0; std::vector<std::wstring> paths; if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a2))) && SUCCEEDED(a2->get_AdditionalObjects(&all)) && all) all->get_Count(&n);
            for (UINT32 i = 0; i < n && i < 50; i++) { ComPtr<IUnknown> o; ComPtr<ICoreWebView2File> f; CoText p; if (SUCCEEDED(all->GetValueAtIndex(i, &o)) && SUCCEEDED(o.As(&f)) && SUCCEEDED(f->get_Path(&p)) && !p.str().empty()) paths.push_back(p.str()); } k->win->s_.ownTake(paths); return S_OK; }
        if (m[L"do"].text == L"game-keys") { k->gaming = startsWith(src.str(), L"peek://games/") && m[L"id"].text == L"1"; return S_OK; }
        k->win->pageAsked(k, m[L"do"].text, m[L"id"].text); return S_OK; }).Get(), nullptr);
    v->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([weak](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* a) {
        if (auto k = weak.lock(); k && k->win && !k->secret) { k->win->s_.lookForPicture(k); auto h = hostOf(k->url); for (auto e : { L"google.com", L"youtube.com" }) if (h == e || (h.size() > wcslen(e) && h.compare(h.size() - wcslen(e) - 1, std::wstring::npos, L"." + std::wstring(e)) == 0)) { k->win->s_.google.check(); break; } }
        auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; k->loading = false; if (k->home) return S_OK;
        if (k->out) { k->out = false; if (!k->went) W.after(0, [k] { if (!k->win) return; auto& W = *k->win; if (W.count() > 1) W.closeTab(W.indexOf(k.get())); else W.goHome(k); }); W.refresh(); return S_OK; }
        if (k->again && k->view) W.after(700, [k] { if (k->win && k->again && k->view) k->view->ExecuteScript((L"(n=>{const d=document;if(/html/.test(d.contentType)&&!d.querySelector('body>video,body>audio,body>img,embed'))return 0;const a=d.createElement('a');a.href=location.href;a.download=n;d.documentElement.append(a);a.click();return 1})(" + jsonQuote(k->title) + L")").c_str(), Callback<ICoreWebView2ExecuteScriptCompletedHandler>([k](HRESULT, LPCWSTR r) {   // Peek would show this file: ask for it as a download
            if (!k->win || !k->again || (r && *r == L'1')) return S_OK; k->again = false; k->win->select(k->win->indexOf(k.get())); k->win->say(L"That address opens a page now, not the file. It may still be on it."); return S_OK; }).Get()); });   // a real download has begun by now
        W.s_.keeper.settled(k); BOOL ok; a->get_IsSuccess(&ok); if (ok && k->plays) { k->plays = false; W.s_.tellGames(k); } COREWEBVIEW2_WEB_ERROR_STATUS why; a->get_WebErrorStatus(&why); int code = 0; ComPtr<ICoreWebView2NavigationCompletedEventArgs2> a2; if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a2)))) a2->get_HttpStatusCode(&code); if (k->failed && !ok && k->stands) k->view->ExecuteScript(L"self.resume&&resume()", nullptr); else if (k->failed && !ok) W.oops(k, (int)why, code); else if (!ok && code >= 400 && k->view) k->view->ExecuteScript(L"!document.body||!document.body.childElementCount&&!document.body.innerText.trim()", Callback<ICoreWebView2ExecuteScriptCompletedHandler>([k, code, went = k->went](HRESULT, LPCWSTR r) { if (k->win && k->went == went) { if (r && !wcscmp(r, L"true")) k->win->oops(k, 0, code); else if (k->cover) k->win->uncover(k); } return S_OK; }).Get()); else if (k->cover && !k->checking) W.after(300, [k, went = k->went] { if (k->win && k->went == went && !k->checking) k->win->uncover(k); });
        if (k == W.current()) W.s_.firstPage(L"page in front");
        if (ok && !k->resume.empty()) k->view->ExecuteScript((L"(B=>{let n=0;const go=()=>{const v=[...document.querySelectorAll('video')].find(v=>Math.abs(v.duration-B.d)<1.5);if(v){if(Math.abs(v.currentTime-B.t)>3)v.currentTime=B.t;B.p?v.play().catch(()=>{}):v.pause();return}if(n++<480)setTimeout(go,250)};if(B.d)go();let m=0,mine=true;for(const e of ['wheel','touchstart','keydown','mousedown'])addEventListener(e,()=>mine=false,{once:true,passive:true});const to=()=>{if(!mine)return;scrollTo({top:B.y,behavior:'instant'});if(Math.abs(scrollY-B.y)>2&&m++<50)setTimeout(to,60)};if(B.y>0)to()})(" + k->resume + L")").c_str(), nullptr); k->resume.clear();
        k->settled = GetTickCount64(); logLine(ok ? Level::Info : Level::Warn, "page", L"tab " + std::to_wstring(k->id) + L" " + (ok ? L"loaded" : L"failed, error " + std::to_wstring((int)why)) + L" in " + std::to_wstring(GetTickCount64() - k->went) + L" ms, status " + std::to_wstring(code) + L" " + logged(*k, k->url)); if (ok && !k->url.empty() && !k->secret) { W.s_.monitor.loaded(k->url, (int)(GetTickCount64() - k->went)); W.store_.visited({ k->url, k->title }); W.s_.memory.visited(k); W.later(); } if (k == W.current()) SetTimer(W.h_, kBadge, 800, nullptr); W.refresh(); return S_OK; }).Get(), nullptr);
    ComPtr<ICoreWebView2_2> v2; if (SUCCEEDED(t->view.As(&v2))) v2->add_DOMContentLoaded(Callback<ICoreWebView2DOMContentLoadedEventHandler>([weak](ICoreWebView2* w, ICoreWebView2DOMContentLoadedEventArgs*) {
        auto k = weak.lock(); if (!k || !k->win) return S_OK; if (!k->home) { k->win->s_.viewer.landed(k); k->win->s_.shield.loaded(k); k->win->s_.pilot.loaded(k); k->win->s_.tools.loaded(k); } if (!k->waking) return S_OK;
        // Scroll as soon as the page is tall enough, for up to three seconds, unless the user scrolls first.
        std::wstring y = std::to_wstring((int)k->scroll); if (k->scroll > 0) w->ExecuteScript((L"(()=>{const y=" + y + L",end=performance.now()+3000;let mine=true;for(const e of ['wheel','touchstart','keydown','mousedown'])addEventListener(e,()=>mine=false,{once:true,passive:true});const go=()=>{if(!mine)return;scrollTo({top:y,behavior:'instant'});if(Math.abs(scrollY-y)>2&&performance.now()<end)setTimeout(go,60)};go()})()").c_str(), nullptr);
        k->win->after(450, [k] { if (k->win) k->win->wake(k); }); return S_OK; }).Get(), nullptr);
    v->add_DocumentTitleChanged(Callback<ICoreWebView2DocumentTitleChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) {
        auto k = weak.lock(); if (!k || !k->win || k->url.empty()) return S_OK; auto& W = *k->win; CoText x; w->get_DocumentTitle(&x); k->title = x.str(); if (!k->secret) for (auto& r : W.store_.recent) if (samePage(r.url, k->url)) r.title = k->title; W.s_.memory.named(k); W.refresh(); W.later(); return S_OK; }).Get(), nullptr);
    v->add_HistoryChanged(Callback<ICoreWebView2HistoryChangedEventHandler>([weak](ICoreWebView2*, IUnknown*) { auto k = weak.lock(); if (k && k->win) k->win->refresh(); return S_OK; }).Get(), nullptr);
    v->add_WindowCloseRequested(Callback<ICoreWebView2WindowCloseRequestedEventHandler>([weak](ICoreWebView2*, IUnknown*) { auto k = weak.lock(); if (k) note("tab", L"tab " + std::to_wstring(k->id) + L" " + L"asked to close itself"); if (k && k->win) PostMessageW(k->win->h_, WM_APP + 2, 0, (LPARAM)k.get()); return S_OK; }).Get(), nullptr);
    v->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>([weak](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* a) {
        auto k = weak.lock(); if (k && k->win) k->win->onNewWindow(k, a); return S_OK; }).Get(), nullptr);
    v->add_ProcessFailed(Callback<ICoreWebView2ProcessFailedEventHandler>([weak](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs* a) {
        COREWEBVIEW2_PROCESS_FAILED_KIND kind; a->get_ProcessFailedKind(&kind); auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win;
        std::wstring d = L"kind " + std::to_wstring((int)kind); ComPtr<ICoreWebView2ProcessFailedEventArgs2> a2; ComPtr<ICoreWebView2ProcessFailedEventArgs3> a3; if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a2)))) { COREWEBVIEW2_PROCESS_FAILED_REASON r; int e = 0; CoText what; a2->get_Reason(&r); a2->get_ExitCode(&e); a2->get_ProcessDescription(&what); wchar_t x[80]; swprintf_s(x, L", reason %d, exit code %08X, ", (int)r, (unsigned)e); d += x + what.str(); }
        if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a3)))) { CoText file; a3->get_FailureSourceModulePath(&file); if (file.p && *file.p) d += L", in " + file.str(); }
        logLine(Level::Fail, "engine", L"tab " + std::to_wstring(k->id) + L" saw a process fail: " + d + L" " + logged(*k, k->url));
        if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED && k->room) { auto* go = new std::function<void()>([s = &W.s_] { s->room.died(); }); if (!PostMessageW(W.s_.hub, kLater, 0, (LPARAM)go)) delete go; }
        else if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED) PostMessageW(W.s_.hub, kEngineGone, W.s_.engineRun, 0);
        else if (k == W.spare_) W.after(0, [k] { if (k->win && k == k->win->spare_) k->win->dropSpare(); });   // nobody saw it; the next new tab starts from nothing
        else if (k->home && kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED && k->homeTries < 2) W.after(0, [k] { if (k->win && k->url.empty()) { if (k == k->win->current()) k->win->remakeHome(k, L"crashed"); else k->win->dropView(k); } });   // it holds nothing that could be lost
        else if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_UNRESPONSIVE) W.s_.failed("page-stuck", L"A page isn't answering", L"It may recover by itself. If not, reload it with F5 or close its tab.", d);
        else if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED) { k->loading = false; W.refresh(); W.s_.failed("page-crash", L"A page crashed", L"Press F5 in its tab to load it again. The rest of Peek is fine.", d); }
        return S_OK; }).Get(), nullptr);
    v->add_ContainsFullScreenElementChanged(Callback<ICoreWebView2ContainsFullScreenElementChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) {
        BOOL f; w->get_ContainsFullScreenElement(&f); auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; if (f && k == W.besideNow()) W.select(W.indexOf(k.get()), false); if (k != W.current()) return S_OK; if (f && !W.full_) { W.pageFull_ = true; W.setFull(true); } else if (!f && W.pageFull_) { W.setFull(false); } return S_OK; }).Get(), nullptr);
    // Peek shows its own list (app/saving). The engine's one only opens for a file it holds back ("Review it"), in the same corner. It also comes by itself for what an extension downloads: then it is shut at once, and far away until then.
    ComPtr<ICoreWebView2_9> v9; if (SUCCEEDED(t->view.As(&v9))) { v9->put_DefaultDownloadDialogCornerAlignment(COREWEBVIEW2_DEFAULT_DOWNLOAD_DIALOG_CORNER_ALIGNMENT_TOP_RIGHT); v9->put_DefaultDownloadDialogMargin({ -6000, -6000 });
        v9->add_IsDefaultDownloadDialogOpenChanged(Callback<ICoreWebView2IsDefaultDownloadDialogOpenChangedEventHandler>([shared](ICoreWebView2* w, IUnknown*) { ComPtr<ICoreWebView2_9> v; BOOL open = FALSE; if (FAILED(w->QueryInterface(IID_PPV_ARGS(&v))) || FAILED(v->get_IsDefaultDownloadDialogOpen(&open))) return S_OK; if (open && GetTickCount64() - shared->saving.reviewed > 3000) v->CloseDefaultDownloadDialog(); else if (!open) v->put_DefaultDownloadDialogMargin({ -6000, -6000 }); return S_OK; }).Get(), nullptr); }
    ComPtr<ICoreWebView2_4> v4; if (SUCCEEDED(t->view.As(&v4))) v4->add_DownloadStarting(Callback<ICoreWebView2DownloadStartingEventHandler>([shared, weak](ICoreWebView2* w, ICoreWebView2DownloadStartingEventArgs* a) {
        ComPtr<ICoreWebView2DownloadOperation> op; a->get_DownloadOperation(&op); a->put_Handled(TRUE);
        TabPtr helper;   // a tab that is only here for this file goes when the file is done; closing it sooner would stop the download
        auto file = std::make_shared<Saved>(); file->at = time(nullptr); if (auto k = weak.lock()) { file->secret = k->secret; file->by = shared->pilot.userOf(k.get()); } auto& list = shared->store.downloads; list.insert(list.begin(), file);
        CoText path; a->get_ResultFilePath(&path); file->path = path.str(); auto own = std::find_if(list.begin() + 1, list.end(), [&](auto& d) { return lower(d->path) == lower(file->path) && (d->state != 1 || GetFileAttributesW(d->path.c_str()) == INVALID_FILE_ATTRIBUTES); }); if (own != list.end()) list.erase(own);
        if (!file->secret) { CoText page, uri; w->get_Source(&page); op->get_Uri(&uri); auto k = weak.lock(); if (k && k->again && !shared->againUrl.empty()) { file->from = shared->againFrom; shared->againUrl.clear(); k->again = false; helper = k; }
          file->cameFrom(L"page", startsWith(page.str(), L"http") || !k ? page.str() : k->cameFrom); if (k) file->cameFrom(L"link", k->cameFrom); file->cameFrom(L"file", uri.str()); }
        shared->saving.add(op.Get(), file, weak.lock(), [helper] { if (helper && helper->win) helper->win->after(200, [helper] { if (helper->win && helper->win->count() > 1) helper->win->closeTab(helper->win->indexOf(helper.get())); }); });
        const bool asks = shared->store.number[L"dlask"] == 1; if (auto k = weak.lock(); k && k->win && !asks && file->by.empty()) k->win->after(0, [shared, k] { shared->saving.pop(k->win); });
        if (asks) if (auto k = weak.lock(); k && k->win) {   // the engine waits while the user chooses
            ComPtr<ICoreWebView2Deferral> wait; ComPtr<ICoreWebView2DownloadStartingEventArgs> args = a; a->GetDeferral(&wait); k->win->after(0, [shared, wait, args, file, h = k->win->h_] {
                wchar_t f[1024]{}; auto name = file->path.substr(file->path.find_last_of(L'\\') + 1), dir = shared->downloadFolder(), ext = name.find(L'.') == std::wstring::npos ? L"" : name.substr(name.find_last_of(L'.') + 1); wcsncpy_s(f, name.c_str(), _TRUNCATE); std::wstring kinds = (ext.empty() ? std::wstring(L"All files") : L"." + ext + L" file") + L'\0' + (ext.empty() ? L"*.*" : L"*." + ext) + L'\0' + L"All files" + L'\0' + L"*.*" + L'\0' + L'\0';
                OPENFILENAMEW o{ sizeof o }; o.hwndOwner = h; o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrFilter = kinds.c_str(); o.lpstrInitialDir = dir.c_str(); o.lpstrDefExt = ext.empty() ? nullptr : ext.c_str(); o.lpstrTitle = L"Save as"; o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
                if (GetSaveFileNameW(&o)) { args->put_ResultFilePath(f); file->path = f; } else args->put_Cancel(TRUE); wait->Complete(); shared->tellPages(); if (*f && file->path == f && shared->last && shared->last->h_ == h) shared->saving.pop(shared->last); }); }
        shared->tellPages();
        // The address was a download, not a page: a tab opened only for it goes back to a new tab.
        CoText src; w->get_Source(&src); if (auto k = weak.lock(); k && k->win && !helper && src.str() == L"about:blank" && !k->url.empty()) { k->url.clear(); k->title.clear(); k->loading = false; k->win->showView(k, k == k->win->current()); k->win->refresh(); InvalidateRect(k->win->h_, nullptr, FALSE); }
        return S_OK; }).Get(), nullptr);
    ComPtr<ICoreWebView2_8> v8; if (SUCCEEDED(t->view.As(&v8))) {   // muted by the speaker on the tab or by an extension: both end up here
        if (t->muted) v8->put_IsMuted(TRUE);
        v8->add_IsMutedChanged(Callback<ICoreWebView2IsMutedChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) { ComPtr<ICoreWebView2_8> q; w->QueryInterface(IID_PPV_ARGS(&q)); BOOL m = FALSE; q->get_IsMuted(&m); if (auto k = weak.lock()) { k->muted = m; if (k->win) k->win->refresh(); } return S_OK; }).Get(), nullptr);
        v8->add_IsDocumentPlayingAudioChanged(Callback<ICoreWebView2IsDocumentPlayingAudioChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) { ComPtr<ICoreWebView2_8> q; w->QueryInterface(IID_PPV_ARGS(&q)); BOOL m = FALSE; q->get_IsDocumentPlayingAudio(&m); if (auto k = weak.lock()) { k->loud = m; if (k->win) k->win->refresh(); } return S_OK; }).Get(), nullptr);
    }
    ComPtr<ICoreWebView2_15> v15; if (SUCCEEDED(t->view.As(&v15))) v15->add_FaviconChanged(Callback<ICoreWebView2FaviconChangedEventHandler>([weak](ICoreWebView2* w, IUnknown*) {
        ComPtr<ICoreWebView2_15> x; w->QueryInterface(IID_PPV_ARGS(&x)); CoText uri; x->get_FaviconUri(&uri); auto k = weak.lock(); if (!k || !k->win) return S_OK; auto& W = *k->win; if (!uri.p || !*uri.p) { k->icon = W.s_.icons.of(k->url); W.refresh(); return S_OK; }   // a new page starts without one; the site's last one fills in
        std::wstring page = k->url; Shared* all = &W.s_;
        x->GetFavicon(COREWEBVIEW2_FAVICON_IMAGE_FORMAT_PNG, Callback<ICoreWebView2GetFaviconCompletedHandler>([weak, page, all](HRESULT, IStream* st) {
            auto q = weak.lock(); if (!q || !st) return S_OK; std::vector<BYTE> b; BYTE buf[4096]; ULONG n; while (SUCCEEDED(st->Read(buf, sizeof buf, &n)) && n && b.size() < 4u << 20) b.insert(b.end(), buf, buf + n);
            if (!q->secret) all->icons.keep(page, b); q->icon = loadPicture(b); if (q->win) q->win->refresh(); return S_OK; }).Get());
        return S_OK; }).Get(), nullptr);
    t->ctl->add_ZoomFactorChanged(Callback<ICoreWebView2ZoomFactorChangedEventHandler>([weak](ICoreWebView2Controller*, IUnknown*) { if (auto k = weak.lock(); k && k->win) k->win->zoomed(k); return S_OK; }).Get(), nullptr);
    t->ctl->add_AcceleratorKeyPressed(Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>([weak](ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* a) {
        COREWEBVIEW2_KEY_EVENT_KIND kind; a->get_KeyEventKind(&kind); if (kind != COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN && kind != COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN) return S_OK;
        COREWEBVIEW2_PHYSICAL_KEY_STATUS st; a->get_PhysicalKeyStatus(&st); UINT k; a->get_VirtualKey(&k); auto q = weak.lock();
        // A game of Peek's is being played: every key is the game's, also Ctrl+D and Ctrl+W, which is crouching and walking there. Only full screen stays. Pausing gives all of them back
        if (q && q->win && q->gaming && k != VK_F11) { ComPtr<ICoreWebView2AcceleratorKeyPressedEventArgs2> a2; if (SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a2)))) a2->put_IsBrowserAcceleratorKeyEnabled(FALSE); return S_OK; }
        if (q && q->win && q->win->s_.shortcuts.records(q, k)) { a->put_Handled(TRUE); return S_OK; }   // peek://shortcuts waits for new keys
        if (k != VK_TAB && st.WasKeyDown) return S_OK; auto did = q && q->win ? q->win->s_.shortcuts.pressed(q->win, k, true) : Shortcuts::No; if (did == Shortcuts::Yes) a->put_Handled(TRUE);
        else if (did == Shortcuts::Off) if (ComPtr<ICoreWebView2AcceleratorKeyPressedEventArgs2> a2; SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&a2)))) a2->put_IsBrowserAcceleratorKeyEnabled(FALSE);
        return S_OK; }).Get(), nullptr);
}
// ---- floating players ----
void Window::floatOut(const TabPtr& t, int w, int h) {
    Window* f = s_.open(nullptr, true); if (!f) return;   // on top from birth: Windows ignores the request later, as the player doesn't take the focus
    f->becomeFloat(w, h, h_); note("tab", L"tab " + std::to_wstring(t->id) + L" floats");
    if (indexOf(t.get()) >= 0) release(t);
    f->tabs_.push_back(t); t->win = f; t->title = L"Floating player"; if (t->ctl) t->ctl->put_ParentWindow(f->h_); else f->ensureView(t);
    f->select(0, false); SetWindowPos(f->bar_.hwnd(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); ShowWindow(f->h_, SW_SHOWNOACTIVATE); f->layout();
    if (tabs_.empty()) { addTab(L"", L"New tab", false); select(0); }
}
void Window::backToTab() {   // the player closes, and its page takes the video back
    if (tabs_.empty()) return; auto me = current(); for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (w->tab(i)->child.lock() == me) { w->select(i); w->raise(); PostMessageW(h_, WM_CLOSE, 0, 0); return; }
    if (me->aside && s_.last) { s_.last->raise(); s_.last->addTab(me->url, me->title, true); }
    PostMessageW(h_, WM_CLOSE, 0, 0);
}
void Window::becomeFloat(int w, int h, HWND beside) {
    pinned_ = true;   // its bar stays above the page, like Chrome's: over the page it hid the site's own buttons
    MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(beside, MONITOR_DEFAULTTONEAREST), &mi); auto& a = mi.rcWork; float s = scaleOf(beside); int aw = a.right - a.left, ah = a.bottom - a.top, gap = (int)(20 * s);
    int cw = std::clamp((int)((w > 0 ? w : 400) * s), (int)(200 * s), aw * 4 / 5), ch = std::clamp((int)((h > 0 ? h : 260) * s), (int)(120 * s), ah * 4 / 5);
    SetWindowPos(h_, HWND_TOPMOST, a.right - cw - gap, a.bottom - ch - gap, cw, ch, SWP_NOACTIVATE); RECT c; GetClientRect(h_, &c); int ew = cw - c.right, eh = ch - c.bottom + (int)(bar::kHeight * s + .5f);   // the frame takes some; the page gets what it asked for
    SetWindowPos(h_, HWND_TOPMOST, a.right - cw - ew - gap, a.bottom - ch - eh - gap, cw + ew, ch + eh, SWP_NOACTIVATE);
}
void Window::onNewWindow(const TabPtr& k, ICoreWebView2NewWindowRequestedEventArgs* a) {
    if (float_ && s_.last && s_.last != this) { s_.last->onNewWindow(k, a); return; }   // links in a floating player open in the real window
    CoText u; a->get_Uri(&u); BOOL user = FALSE; a->get_IsUserInitiated(&user); a->put_Handled(TRUE);
    // Pages may not open tabs on their own; extensions may.
    ComPtr<ICoreWebView2NewWindowRequestedEventArgs3> a3; ComPtr<ICoreWebView2FrameInfo> from; CoText src; a->QueryInterface(IID_PPV_ARGS(&a3)); if (a3) a3->get_OriginalSourceFrameInfo(&from); if (from) from->get_Source(&src);
    bool fromExtension = !src.p || !*src.p || startsWith(src.str(), L"chrome-extension:");
    if (startsWith(u.str(), L"peek:") && !fromExtension) return;
    note("popup", L"tab " + std::to_wstring(k->id) + L" " + (user ? L"clicked open " : L"opens by itself ") + logged(*k, u.str()));
    // A link that hides its opener has no source, and neither has an extension; only the first follows a click on the page.
    if (!startsWith(src.str(), L"chrome-extension:") && (!fromExtension || !startsWith(u.str(), L"peek:")) && s_.shield.opens(k, u.str(), user && (!fromExtension || k->clickedAt == 0 || GetTickCount64() - k->clickedAt < 3000), src.str())) { note("shield", L"stopped a new tab"); return; }
    if (!user && src.p && *src.p && !startsWith(src.str(), L"chrome-extension:")) { say(L"Pop-up blocked: " + shortAddress(u.str()).substr(0, 60)); return; }
    ComPtr<ICoreWebView2Deferral> wait; a->GetDeferral(&wait); ComPtr<ICoreWebView2NewWindowRequestedEventArgs> args = a;
    bool behind = GetAsyncKeyState(VK_CONTROL) < 0 && GetAsyncKeyState(VK_SHIFT) >= 0; if (GetAsyncKeyState(VK_MBUTTON) & 1) behind = true; if (s_.takeBehind(u.str())) behind = true;
    auto n = std::make_shared<Tab>(); n->win = this; n->cameFrom = k->url; n->secret = k->secret; n->room = k->room; n->priv = k->secret; n->url = u.str(); n->seen = GetTickCount64(); int at = (std::max)(indexOf(k.get()) + 1, pins());
    n->onView.push_back([n, args, wait] { args->put_NewWindow(n->view.Get()); wait->Complete(); });   // keeps window.opener, which sign-in pop-ups need
    if (u.str() == L"about:blank" || u.str().empty()) {
        k->child = n; k->childAt = GetTickCount64();
        if (k->floatAsked && k->childAt - k->floatAsked < 1500) { k->floatAsked = 0; floatOut(n, k->floatW, k->floatH); refresh(); return; }
    }
    if (user) k->popped = n; if (user && sameOwner(u.str(), k->url)) { k->twinAt = GetTickCount64(); k->twin = n; }
    n->group = k->group;   // a link opened from a group stays in it
    tabs_.insert(tabs_.begin() + at, n); if (at <= cur_) cur_++; fixGroups(); at = indexOf(n.get()); ensureView(n); if (!behind) select(at); else refresh(); later();
}
// Two steps. A tab out of sight is frozen, which keeps the page as it was. Later it is let go: only a "ghost" stays, a
// small picture with its scroll place and history, and the page loads behind that picture on the way back.
// Never let go: pinned tabs, and pages served by this PC, whose server may stop when its last page leaves.
// A tab that is playing, or has something typed in it, is left alone.
// Freezes a tab, or lets it go, unless it is in use: showing, loading, playing, or holding something typed.
// Right click, Let go: the open tab too, by going to the one looked at before it.
void Window::letGoNow(const TabPtr& t) {
    if (!t->ctl || t->leaving) return; if (s_.saving.busy(t)) { say(L"A download from this tab is still running."); return; } unpair(t); bool open = t == current();
    if (open) { int back = -1; for (int k = 0; k < count(); k++) { auto* g = store_.group(tabs_[k]->group); if (tabs_[k] == t || (g && g->folded)) continue; if (back < 0 || tabs_[k]->turn > tabs_[back]->turn) back = k; } if (back < 0) return; select(back); }
    rest(t, true, [t, open](const wchar_t* why) { if (!t->win) return; if (open) t->win->select(t->win->indexOf(t.get())); t->win->say(why); });
}
void Window::rest(const TabPtr& t, bool drop, std::function<void(const wchar_t*)> kept) {
    const Hold why = s_.hold(*t); if (kept && why == Hold::Loading) { kept(holdSays(why)); return; }
    if (shows(t) || !t->ctl || why == Hold::Loading || why == Hold::Leaving) return;
    if (t->home) { dropView(t); return; }   // it holds nothing, and is back in a moment
    if (why != Hold::None && !(kept && why == Hold::Priority)) { t->seen = GetTickCount64(); if (kept) kept(holdSays(why)); return; }   // the user may let go of a priority tab by hand
    if (drop && !kept && (t->pinned || isLocalSite(t->url))) return;
    if (t->suspended) { if (drop) letGo(t); return; }   // checked before it was frozen, and nothing ran since
    t->view->ExecuteScript(L"[...document.querySelectorAll('video,audio')].some(m=>!m.paused&&!m.ended)||[...document.querySelectorAll('input,textarea')].some(e=>!['hidden','checkbox','radio','submit','button'].includes(e.type)&&e.value!==e.defaultValue)||[...document.querySelectorAll('[contenteditable=\"\"],[contenteditable=true]')].some(e=>e.textContent.trim())",
        Callback<ICoreWebView2ExecuteScriptCompletedHandler>([t, drop, kept](HRESULT, LPCWSTR r) {   // the tab may have changed windows, or closed, by the time its page answers
            if (!t->win || t->win->shows(t) || !t->ctl) return S_OK; if (r && !wcscmp(r, L"true")) { t->seen = GetTickCount64(); if (kept) t->win->after(0, [kept] { kept(L"That tab has a video playing or something typed on it, so it stays."); }); return S_OK; }
            if (drop) { t->win->letGo(t); return S_OK; }
            ComPtr<ICoreWebView2_3> v3; if (SUCCEEDED(t->view.As(&v3))) v3->TrySuspend(Callback<ICoreWebView2TrySuspendCompletedHandler>([t](HRESULT, BOOL ok) { if (ok && t->win && t != t->win->current()) { note("tab", L"tab " + std::to_wstring(t->id) + L" " + L"frozen"); t->suspended = true; t->win->refresh(); } return S_OK; }).Get());
            return S_OK; }).Get());
}
void Window::sleepTabs() {
    MEMORYSTATUSEX ram{ sizeof ram }; GlobalMemoryStatusEx(&ram); bool tight = ram.dwMemoryLoad >= 85;
    ULONGLONG now = GetTickCount64(), sleepMs = s_.sleepMs, dropMs = tight ? s_.dropMs / 4 : s_.dropMs; if (tight) sleepMs /= 4;
    if (s_.downloads) return;
    bool saver = store_.number[L"saver"] == 1;   // the user's switch: with it off a tab is only ever frozen, so nothing on a page is lost
    for (int i = 0; i < count(); i++) {
        auto t = tabs_[i]; if (s_.hold(*t) != Hold::None) { t->seen = now; continue; }   // busy in some way: its time starts again
        if (shows(t) || !t->ctl || t->loading || t->leaving || now - t->seen < (std::min)(sleepMs, dropMs)) continue;
        bool drop = saver && !t->secret && now - t->seen >= dropMs && !t->pinned && !isLocalSite(t->url); if (t->suspended && !drop) continue;
        rest(t, drop);
    }
}
// The engine draws nothing for a hidden page, so it is shown off the edge of the window for a moment to be pictured.
void Window::letGo(const TabPtr& t) {
    note("tab", L"tab " + std::to_wstring(t->id) + L" " + L"being let go"); t->leaving = true; auto view = t->view;
    auto finish = [t] { if (!t->leaving) return; t->leaving = false; if (!t->win || t->win->shows(t)) return; t->win->dropView(t); t->returns = true; t->win->refresh(); };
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
    if (!t->waking) return; t->waking = false; t->drew = true; t->ghost.clear(); t->shown.Reset(); placeWaits(); if (shows(t)) { showView(t, true); InvalidateRect(h_, nullptr, FALSE); if (t == current()) focusPage(); }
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
bool Window::show(const std::wstring& url, bool reload, bool secret) {
    for (int i = 0; i < count(); i++) if (tabs_[i]->secret == secret && samePage(tabs_[i]->url, url)) { bool live = tabs_[i]->view != nullptr; select(i); bar_.flash(upright() ? 0 : i); if (reload && live) tabs_[i]->view->Reload(); return true; }
    return false;
}
void Window::open(const std::wstring& url) { bar_.stopEdit(); if (!tabs_.empty() && blank() && !startsWith(url, L"peek://")) navigate(current(), url); else addTab(url, L"", true); }
void Window::raise() {
    if (IsIconic(h_)) ShowWindow(h_, SW_RESTORE);
    if (!SetForegroundWindow(h_)) { SetWindowPos(h_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); if (!pinned_) SetWindowPos(h_, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
}
// ---- layout ----
bool Window::marksShow() const { return !float_ && !hidden_ && !full_ && s_.memory.bar(); }
float Window::top() const { return hidden_ || full_ ? 0 : bar::kHeight + (marksShow() ? MarksBar::kHeight : 0); }
RECT Window::pageRect() const {
    RECT r; GetClientRect(h_, &r); float s = scaleOf(h_); r.top = (LONG)(top() * s); r.left = (LONG)(rail() * s); if (!float_) r.right -= (LONG)((s_.call.dock(this) + s_.teach.dock(this)) * s); if (r.right < r.left) r.right = r.left;
    if (phone_ && !pageFull_) {
        r.top += (LONG)(36 * s); int w = (int)((land_ ? kTall[width_] : kWide[width_]) * s), k = (int)((land_ ? kWide[width_] : kTall[width_]) * s);
        if (w < r.right - r.left) { r.left += (r.right - r.left - w) / 2; r.right = r.left + w; } if (r.top + k < r.bottom) r.bottom = r.top + k;
    }
    if (r.bottom < r.top) r.bottom = r.top; return r;
}
void Window::layout() {
    if (!bar_.hwnd()) return;
    RECT r; GetClientRect(h_, &r); float s = scaleOf(h_); int bh = (int)(bar::kHeight * s + .5f); bool floats = hidden_ || full_; bar_.covers = floats;
    int y = floats ? (int)(-bh + bh * (revealed_ ? slide_ : 1 - slide_)) : 0; bool show = !floats || revealed_ || slide_ < 1;
    SetWindowPos(bar_.hwnd(), HWND_TOP, 0, y, r.right, bh, SWP_NOACTIVATE | (show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    if (marks_.hwnd()) { bool on = marksShow(); SetWindowPos(marks_.hwnd(), HWND_TOP, 0, bh, r.right, (int)(MarksBar::kHeight * s + .5f), SWP_NOACTIVATE | (on ? SWP_SHOWWINDOW : SWP_HIDEWINDOW)); }
    if (side_.hwnd()) { int w = (int)(rail() * s), from = (int)(top() * s); SetWindowPos(side_.hwnd(), HWND_TOP, 0, from, w, (std::max)(0L, r.bottom - from), SWP_NOACTIVATE | (w ? SWP_SHOWWINDOW : SWP_HIDEWINDOW)); }
    for (auto& t : { current(), besideNow() }) if (t && t->ctl) t->ctl->put_Bounds(behind(t) ? aside(viewRect(t)) : viewRect(t));
    paneButtons(); placeWaits(); placeBoxes(); if (!float_) { s_.call.place(this); s_.teach.place(this); s_.printBox.place(this); }
}
void Window::refresh() {
    if (!bar_.hwnd() || tabs_.empty()) return;
    for (auto& t : tabs_) if (plays(t)) { auto c = t->child.lock(); auto name = t->title.empty() ? shortAddress(t->url) : t->title; if (c->title != name || c->icon != t->icon) { c->title = name; c->icon = t->icon; c->win->refresh(); } }   // a player is called what its page is called
    placeBoxes(); s_.priv.shade(this); BarModel m; if (!float_) m.gauge = s_.optimizer.fill(); if (!float_ && s_.realWindows() > 1) { m.lead = side() ? 2 : 1; m.mark = s_.mark(); } if (!float_) { m.face = s_.face(); auto* p = s_.mine(); m.who = p ? p->name + (s_.people.many() ? L". Switch profile" : L". Profiles") : L"Guest. Nothing is kept"; if (p && p->line) { m.line = true; m.color = faceColor(p->color); } } s_.pilot.dress(this, m); m.active = cur_; m.phone = phone_; m.pinned = pinned_; m.maximised = IsZoomed(h_);
    for (auto& t : tabs_) { BarTab b; b.id = t.get(); b.url = t->url; b.title = t->url.empty() ? L"New tab" : t->title; b.address = t->url.empty() ? L"New tab" : shortAddress(t->url); b.insecure = notSecure(t->url); b.pinned = inPins(t); b.priv = t->priv; b.bolt = s_.priority.on(*t); b.secret = t->secret; if (t->secret && s_.priv.locked()) { b.url = L"peek://private/"; b.title = L"Private tab"; b.address = L"Locked"; } b.beside = t != current() && shows(t); if (auto o = mateOf(t); o && !float_ && !together(t)) b.apart = true; else if (o && !float_ && o->group == t->group) { int i = (int)m.tabs.size(); if (!t->right && i + 1 < count() && tabs_[i + 1] == o) b.join = 1; else if (t->right && i > 0 && tabs_[i - 1] == o) b.join = 2; } if (t == current()) { b.canStar = !float_ && Memory::canMark(t->url); b.starred = b.canStar && s_.memory.marked(t->url); } if (Group* g = store_.group(t->group)) { if (m.groups.empty() || m.groups.back().id != g->id) m.groups.push_back({ g->id, g->color, (int)m.tabs.size(), 0, g->name, g->folded }); m.groups.back().count++; } b.sound = t->muted ? 2 : t->loud ? 1 : 0; if (!t->secret || !s_.priv.locked()) b.icon = t->icon; b.loading = t->loading; b.asleep = t->suspended || (!t->ctl && !t->creating && !t->url.empty() && t != current()); if (startsWith(t->url, L"chrome-extension://")) { int e = ext_.find(hostOf(t->url)); if (e >= 0) { b.address = L"peek-extension://" + ext_.all()[e].name + b.address.substr((std::min)(b.address.size(), b.address.find(L'/', 17))); if (!b.icon) b.icon = ext_.all()[e].icon; } } b.url = peekName(b.url); m.tabs.push_back(std::move(b)); }
    for (int i : barExtensions()) {
        if (i == -3) { BarExtension b{ s_.saving.tip(), s_.saving.asks() ? L"!" : L"", nullptr }; b.glyph = 0xE896; b.on = true; b.ring = s_.saving.share(); m.extensions.push_back(std::move(b)); continue; }
        if (i == -2) { BarExtension b{ withKeys(L"Edit this page", L"edit"), L"", nullptr }; b.glyph = 0xE70F; m.extensions.push_back(std::move(b)); continue; }
        if (i < 0) { BarExtension b{ L"Extensions", L"", nullptr }; b.glyph = 0xEA86; m.extensions.push_back(std::move(b)); continue; }
        auto& e = ext_.all()[i]; BarExtension b{ e.name, e.badge, e.icon }; if (current()->secret) { int k = current()->room ? s_.room.ext.find(e.id) : -1; b.badge = k < 0 ? L"" : s_.room.ext.all()[k].badge; if (k < 0) b.name += L"\nNot used in private tabs"; }
        if (e.id == kBlocker) { auto h = shieldHost(current()->url); auto l = s_.shield.level(current()->url); b.glyph = 0xEA18; b.on = l != Guard::Off; b.badge.clear(); b.name = h.empty() ? L"Shield" : L"Shield: " + std::wstring(levelName(l)) + L" on " + h; }
        m.extensions.push_back(std::move(b));
    }
    if (auto v = current()->view) { BOOL b = FALSE, f = FALSE; v->get_CanGoBack(&b); v->get_CanGoForward(&f); m.canBack = b || !current()->past.empty(); m.canForward = f || (!b && !current()->future.empty()); }
    groupsNow_ = m.groups; if (rail() > 0) side_.set(m, rail() < SideTabs::kWide); if (upright()) { BarTab mine = m.tabs[cur_]; m.tabs = { mine }; m.groups.clear(); m.active = 0; }
    bar_.set(std::move(m)); updateTabList(h_); auto t = current(); std::wstring n = t->url.empty() ? L"Peek" : (t->title.empty() ? shortAddress(t->url) : t->title) + L" - Peek";
    wchar_t now[512]; GetWindowTextW(h_, now, 512); if (n.substr(0, 511) != now) SetWindowTextW(h_, n.c_str());
}
void Window::later() { dirty_ = true; SetTimer(h_, kSave, 2000, nullptr); }
SavedWindow Window::saved() const {
    SavedWindow o; for (int i = 0; i < count(); i++) { if (tabs_[i]->secret || picker(tabs_[i])) continue; if (i == cur_ || (picker(tabs_[cur_]) && tabs_[i] == mateOf(tabs_[cur_]))) o.active = (int)o.tabs.size(); o.tabs.push_back({ tabs_[i]->url.empty() ? std::wstring(kHome) : tabs_[i]->url, tabs_[i]->title, tabs_[i]->pinned, tabs_[i]->group, tabs_[i]->priv }); if (auto m = mateOf(tabs_[i]); m && !m->secret) { auto& p = o.tabs.back(); p.beside = (std::min)(i, indexOf(m.get())) + 1; p.right = tabs_[i]->right; p.part = tabs_[i]->part; p.away = tabs_[i]->away; p.awayGroup = tabs_[i]->awayGroup; } }
    WINDOWPLACEMENT w = before_; if (!full_) GetWindowPlacement(h_, &w);
    // rcNormalPosition is in workspace coordinates; convert so a taskbar on top or left doesn't shift the window.
    MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(h_, MONITOR_DEFAULTTONEAREST), &mi); RECT r = w.rcNormalPosition; OffsetRect(&r, mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top);
    o.x = r.left; o.y = r.top; o.w = r.right - r.left; o.h = r.bottom - r.top; o.max = w.showCmd == SW_SHOWMAXIMIZED; o.main = s_.main == this; store_.number[L"phone"] = width_; return o;
}

// ---- switches ----
void Window::setPhone(bool on) { phone_ = on; if (!tabs_.empty()) showNow(); layout(); refresh(); InvalidateRect(h_, nullptr, FALSE); }
void Window::setPin(bool on) { pinned_ = on; SetWindowPos(h_, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); refresh(); }
void Window::setHidden(bool on) {
    hidden_ = on; revealed_ = false; slide_ = 1; bar_.stopEdit(); if (on) { SetTimer(h_, kReveal, 60, nullptr); say(L"Bar hidden. Touch the top edge or press " + s_.shortcuts.named(L"bar") + L"."); } else if (!full_) KillTimer(h_, kReveal);
    layout(); InvalidateRect(h_, nullptr, FALSE);
}
void Window::setFull(bool on) {
    if (on == full_) return;
    if (on) { before_.length = sizeof before_; GetWindowPlacement(h_, &before_); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(h_, MONITOR_DEFAULTTONEAREST), &mi); full_ = true; revealed_ = false; slide_ = 1; bar_.stopEdit();
        SetWindowLongPtrW(h_, GWL_STYLE, GetWindowLongPtrW(h_, GWL_STYLE) & ~WS_OVERLAPPEDWINDOW); auto& r = mi.rcMonitor; SetWindowPos(h_, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED); if (!pageFull_) SetTimer(h_, kReveal, 60, nullptr);
    } else { full_ = false; pageFull_ = false; SetWindowLongPtrW(h_, GWL_STYLE, GetWindowLongPtrW(h_, GWL_STYLE) | WS_OVERLAPPEDWINDOW); SetWindowPlacement(h_, &before_); SetWindowPos(h_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); if (!hidden_) KillTimer(h_, kReveal); }
    showNow(); layout(); refresh(); InvalidateRect(h_, nullptr, FALSE);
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

bool Window::translate(MSG& m) {   // keys pressed while a Peek window, not the page, has focus
    if (m.message != WM_KEYDOWN && m.message != WM_SYSKEYDOWN) return false;
    if (m.hwnd != h_ && m.hwnd != bar_.hwnd()) return false;
    if (s_.drag.active()) return false;   // only Esc means anything while a tab is held
    UINT k = (UINT)m.wParam; if (s_.shortcuts.pressed(this, k, false) == Shortcuts::Yes) return true;
    return false;
}
void Window::press(Part p, int i) {
    if (upright() && (p == Part::Tab || p == Part::CloseTab || p == Part::Sound)) i = cur_;
    auto t = current(); auto v = t->view;
    switch (p) {
    case Part::Back: if (!jump(t, true) && v) v->GoBack(); break; case Part::Forward: { BOOL own = FALSE; if (v) v->get_CanGoForward(&own); if (own) v->GoForward(); else jump(t, false); break; }
    case Part::Reload: if (!v) ensureView(t); else if (t->loading) { v->Stop(); t->loading = false; refresh(); } else v->Reload(); break;
    case Part::Tab: if (i == cur_) editAddress(); else select(i); break;
    case Part::Star: starMenu(); break; case Part::CloseTab: closeByHand(i); break;
    case Part::Sound: if (i < count()) { mute(tabs_[i], !tabs_[i]->muted); } break; case Part::AllTabs: tabMenu(); break;
    case Part::Group: if (Group* g = store_.group(i)) foldGroup(i, !g->folded); break;
    case Part::Add: if (float_) { backToTab(); break; } addTab(L"", L"New tab", true); restFocus(); break;
    case Part::Extension: { auto b = barExtensions(); if (i >= (int)b.size()) break; if (b[i] == -3) s_.saving.press(this); else if (b[i] == -2) s_.viewer.edit(current()); else if (b[i] < 0) extensionList(); else runExtension(b[i]); SetTimer(h_, kBadge, 1200, nullptr); break; }
    case Part::Agent: if (i == 1) s_.pilot.menu(this); else s_.call.toggle(this, bar_.below(Part::Agent, 0, true), false); break; case Part::AgentStop: s_.pilot.stop(); break;
    case Part::Lead: if (side()) bringHome(); else leadMenu(); break; case Part::Face: profileMenu(); break;
    case Part::Gauge: if (i == 1) gaugeMenu(); else s_.optimizer.press(this); break; case Part::More: moreMenu(); break;
    case Part::Minimise: ShowWindow(h_, SW_MINIMIZE); break; case Part::Maximise: if (full_) setFull(false); else ShowWindow(h_, IsZoomed(h_) ? SW_RESTORE : SW_MAXIMIZE); break; case Part::Close: PostMessageW(h_, WM_CLOSE, 0, 0); break;
    default: break;
    }
}

// ---- menus ----
void Window::gaugeMenu() {
    std::vector<Row> r = { { 1, 0xE9F5, L"Squeeze now" }, { 2, 0xE9D9, L"Open Monitoring" }, {}, { 3, 0xED1A, L"Hide from the bar" } }; showMenu(h_, 0, gaugeCorner(), true, 230, r, [this](int id) { if (id == 1) s_.optimizer.squeeze(); else if (id == 2) s_.openUrl(L"peek://monitoring/", false); else if (id == 3) { s_.optimizer.hide(true); say(L"The gauge is hidden. The Optimizer is still in the menu."); } });
}
void Window::moreMenu() {
    if (menuJustClosed(kMoreMenu)) return;
    std::vector<Row> r = { { 8, 0xE78B, L"New window", s_.shortcuts.label(L"window") }, { 24, 0xE727, L"New private tab", s_.shortcuts.label(L"private") }, { 25, 0xE81C, L"History", s_.shortcuts.label(L"history") }, { 26, 0xE728, L"Bookmarks", s_.shortcuts.label(L"bookmarks") }, { 20, 0xE77B, L"Profiles", s_.guest() ? L"Guest" : s_.mine()->name }, { 9, 0xE8E5, L"Open a file\u2026", s_.shortcuts.label(L"openfile") }, { 10, 0xE896, L"Downloads", s_.shortcuts.label(L"downloads") }, { 21, 0xE7F4, L"Add this page to the desktop", L"" }, { 12, 0xE894, L"Close all tabs", L"" }, { 15, 0xF168, L"Tab groups", store_.groups.empty() ? L"" : std::to_wstring(store_.groups.size()) }, {}, { 27, 0xE71E, L"Zoom", L"" }, { 1, 0xE8EA, L"Phone size", s_.shortcuts.label(L"phone"), phone_ }, { 2, 0xE718, L"Stay on top", s_.shortcuts.label(L"top"), pinned_ }, { 3, 0xE740, L"Hide the bar", s_.shortcuts.label(L"bar"), hidden_ }, { 13, 0xEC4A, L"Save memory", store_.number[L"saver"] == 1 ? L"On" : L"Off", store_.number[L"saver"] == 1 }, { 41, 0xE9F5, L"Optimizer", L"" }, { 4, 0xEC7A, L"Developer tools", s_.shortcuts.label(L"tools") }, {}, { 22, 0xE721, L"Search part of the page", s_.shortcuts.label(L"lens") }, { 23, 0xE8C1, L"Translate this page", L"" }, {}, { 5, 0xEA86, L"Extensions", L"" }, { 16, 0xE9D9, L"Monitoring", L"" }, { 14, 0xE9F9, L"Log", L"" }, { 6, 0xE77B, L"Accounts", s_.shortcuts.label(L"accounts") }, { 18, 0xE713, L"Settings", s_.shortcuts.label(L"settings") }, { 7, 0xE7C3, L"Open files with Peek\u2026", L"" }, { 17, 0xE946, L"About Peek", s_.updater.ready() ? L"Update ready" : L"" } }; if (bar_.has(Part::Gauge)) std::erase_if(r, [](auto& k) { return k.id == 41; });
    if (!s_.google.on()) { size_t i = 0; while (r[i].id != 22) i++; r.erase(r.begin() + i, r.begin() + i + 3); }
    double zoom = 1; if (current()->ctl) current()->ctl->get_ZoomFactor(&zoom);
    for (auto& k : r) { if (k.id == 27) { k.right = zoomText(zoom); k.off = !current()->ctl || current()->doc; } if (k.id == 21) k.off = current()->url.empty(); if (k.id == 22) k.off = !current()->view; if (k.id == 23) { k.off = !s_.google.canTranslate(current()->url); k.right = s_.google.language(); } }
    if (bar_.tight() && bar_.model().canForward) r.insert(r.begin(), { { 19, 0xE72A, L"Forward", s_.shortcuts.label(L"forward") }, {} });   // a narrow window has no room for its button
    if (auto l = s_.looks.of(current()->url); !l.empty()) { bool on = false; for (int i : l) on |= s_.looks.all()[i].on; r.insert(r.begin(), { { 28, 0xE790, L"Makeover of this site", on ? L"On" : L"Off" }, {} }); }
    if (!storeId(current()->url).empty()) r.insert(r.begin(), { { 11, 0xE896, L"Add this extension to Peek", L"" }, {} });
    for (auto& k : r) { k.more = k.id == 20 || k.id == 15 || k.id == 28; k.stays = k.id == 1 || k.id == 2 || k.id == 13; }
    showMenu(h_, kMoreMenu, bar_.below(Part::More, 0, true), true, 290, r, [this](int id) {
        switch (id) { case 1: setPhone(!phone_); moreMenu(); break; case 2: setPin(!pinned_); moreMenu(); break; case 41: s_.optimizer.press(this); break;   // switches leave the menu open
            case 13: store_.flip(L"saver"); moreMenu(); break;
            case 27: { double z = 1; if (current()->ctl) current()->ctl->get_ZoomFactor(&z); showZoom(current(), z, true); break; } case 24: addSecret(L""); break; case 25: s_.openUrl(L"peek://history/", false); break; case 26: s_.openUrl(L"peek://bookmarks/", false); break;
            case 3: setHidden(!hidden_); break; case 4: s_.tools.open(current()); break; case 5: s_.openUrl(L"peek://extensions/", false); break; case 11: { auto wanted = storeId(current()->url); if (!wanted.empty()) { say(L"Getting the extension\u2026"); ext_.fetchFromStore(s_.hub, kStoreDone, wanted); } break; } case 6: s_.openUrl(L"peek://accounts/", false); break; case 18: s_.openUrl(L"peek://settings/", false); break; case 19: press(Part::Forward, 0); break; case 20: profileMenu(); break; case 28: looksMenu(); break; case 22: after(150, [this] { searchPart(); }); break; case 23: navigate(current(), s_.google.translatePage(current()->url)); break; case 21: say(s_.pageShortcut(current()->title, current()->url) ? L"Added to the desktop." : L"The shortcut couldn't be made."); break; case 7: setDefault(); break; case 14: s_.openUrl(L"peek://log/", false); break; case 15: groupsMenu(); break; case 17: s_.openUrl(L"peek://about/", false); break; case 16: s_.openUrl(L"peek://monitoring/", false); break; case 8: newWindow(); break; case 12: closeAll(); break; case 9: openFile(); break; case 10: s_.openUrl(L"peek://downloads/", false); break; } });
}
// The makeovers of the site in front: on and off, an older version, gone.
void Window::looksMenu() {
    std::vector<Row> r; auto l = s_.looks.of(current()->url); auto when = [](long long at) { time_t t = (time_t)at; tm d{}, n{}; localtime_s(&d, &t); time_t now = time(nullptr); localtime_s(&n, &now); wchar_t b[60]; wcsftime(b, 60, d.tm_yday == n.tm_yday && d.tm_year == n.tm_year ? L"today %H:%M" : L"%Y-%m-%d %H:%M", &d); return std::wstring(b); };
    for (int i : l) { auto& k = s_.looks.all()[i]; if (!r.empty()) r.push_back({}); r.push_back({ i * 100 + 1, 0xE790, k.name, L"", k.on }); r.back().stays = true; if (!k.older.empty()) r.push_back({ i * 100 + 2, 0xE81C, L"Back to the one before", when(k.older[0].at) }); r.push_back({ i * 100 + 3, 0xE74D, L"Remove\u2026", L"" }); } r.push_back({}); r.push_back({ 9999999, 0xE99A, L"All makeovers", L"" });
    showMenu(h_, kLooksMenu, bar_.below(Part::More, 0, true), true, 300, r, [this](int id) { if (id == 9999999) { s_.openUrl(L"peek://agents/#makeovers", false); return; } size_t i = id / 100; if (i >= s_.looks.all().size()) return; auto k = s_.looks.all()[i]; if (id % 100 == 1) { s_.looks.set(i, !k.on); looksMenu(); } else if (id % 100 == 2) { s_.looks.back(i, 0); say(L"\u201c" + k.name + L"\u201d is as it was before."); } else askThen(L"Remove \u201c" + k.name + L"\u201d?", k.site + L" looks like the site made it again. To pause a makeover, switch it off instead.", L"Remove", [this, id = k.id] { for (size_t n = 0; n < s_.looks.all().size(); n++) if (s_.looks.all()[n].id == id) { s_.looks.remove(n); break; } }); });
}
// ---- tab groups ----
void Window::fixGroups() {
    auto front = tabs_.empty() ? nullptr : tabs_[(std::min)(cur_, count() - 1)];
    for (int i = 0; i < count(); i++) { auto& t = tabs_[i]; if (inPins(t) || !store_.group(t->group)) t->group = 0; if (!t->group && !inPins(t) && i > 0 && i + 1 < count() && tabs_[i - 1]->group && tabs_[i - 1]->group == tabs_[i + 1]->group) t->group = tabs_[i - 1]->group; }
    std::vector<TabPtr> out; for (auto& t : tabs_) { auto at = out.end(); if (t->group) for (auto k = out.begin(); k != out.end(); ++k) if ((*k)->group == t->group) at = k + 1; out.insert(at, t); }
    // The two halves of a split stay next to each other, left one first, whatever was put between them.
    for (size_t i = 0; i < out.size(); i++) { auto l = out[i]; auto r = mateOf(l); if (!r || l->right || !together(l) || l->group != r->group) continue; auto at = std::find(out.begin(), out.end(), r); if (at == out.end() || at - out.begin() == (ptrdiff_t)i + 1) continue; out.erase(at); out.insert(std::find(out.begin(), out.end(), l) + 1, r); }
    tabs_ = std::move(out); if (front) cur_ = indexOf(front.get());
}
// `t` was moved: the other half of its split comes along.
void Window::pairUp(const TabPtr& t) {
    auto m = mateOf(t); if (!together(t)) return; int i = indexOf(t.get()), k = indexOf(m.get()); if (k == i + (t->right ? -1 : 1) && m->group == t->group) return;
    bar_.remember(); auto front = current(); m->group = t->group; tabs_.erase(tabs_.begin() + k); tabs_.insert(tabs_.begin() + indexOf(t.get()) + (t->right ? 0 : 1), m); cur_ = indexOf(front.get()); fixGroups(); refresh(); bar_.relayout(); later();
}
void Window::carry(const TabPtr& t, int to) {
    auto m = mateOf(t); if (!together(t)) { reorder(indexOf(t.get()), to); return; } to = clearOf(t, to); if (to == indexOf(t.get()) && indexOf(m.get()) == to + (t->right ? -1 : 1)) return; auto front = current(), l = t->right ? m : t, r = t->right ? t : m; int at = to - (t->right ? 1 : 0); m->group = t->group;
    tabs_.erase(tabs_.begin() + indexOf(l.get())); tabs_.erase(tabs_.begin() + indexOf(r.get())); at = inPins(l) ? std::clamp(at, 0, pins()) : std::clamp(at, pins(), count()); tabs_.insert(tabs_.begin() + at, r); tabs_.insert(tabs_.begin() + at, l); cur_ = indexOf(front.get()); refresh(); bar_.relayout(); later();
}
void Window::regroup(const TabPtr& t, int id) { if (t->group == id) return; t->group = id; if (together(t)) mateOf(t)->group = id; refresh(); bar_.relayout(); later(); }
void Window::joinGroup(const TabPtr& t, int id) {
    if (!store_.group(id) || indexOf(t.get()) < 0) return; bar_.remember(); if (t->pinned && inPins(t)) pin(t, false);
    int from = indexOf(t.get()), end = -1; for (int i = 0; i < count(); i++) if (tabs_[i]->group == id && i != from) end = i;
    t->group = id; if (end >= 0) reorder(from, from < end ? end : end + 1); fixGroups(); if (t == current()) store_.group(id)->folded = false; refresh(); bar_.relayout(); later(); pairUp(t);
}
void Window::leaveGroup(const TabPtr& t) {
    int id = t->group, from = indexOf(t.get()), end = from; if (!id || from < 0) return; s_.syncGroups(); bar_.remember(); for (int i = 0; i < count(); i++) if (tabs_[i]->group == id) end = i;
    t->group = 0; reorder(from, end); refresh(); bar_.relayout(); later(); pairUp(t);
}
void Window::newGroup(const TabPtr& t, POINT) {
    if (t->pinned && inPins(t)) pin(t, false); s_.syncGroups(); int from = indexOf(t.get()); if (t->group) { leaveGroup(t); from = indexOf(t.get()); } if (from < 0) return;
    Group* g = store_.addGroup(); t->group = g->id; pairUp(t); refresh(); bar_.relayout(); later(); int k = 0; for (auto& m : groupsNow_) { if (m.id == g->id) break; k++; } groupActions(g->id, bar_.below(Part::Group, k));
}
void Window::foldGroup(int id, bool on) {
    Group* g = store_.group(id); if (!g || g->folded == on) return; bar_.stopEdit(); bar_.remember();
    if (on && current()->group == id) {   // the open tab can't be folded away: go to the nearest one that shows
        int best = -1; for (int i = 0; i < count(); i++) { auto* o = store_.group(tabs_[i]->group); if (tabs_[i]->group == id || (o && o->folded)) continue; if (best < 0 || std::abs(i - cur_) < std::abs(best - cur_)) best = i; }
        g->folded = true; if (best >= 0) select(best); else addTab(L"", L"New tab", true);
    }
    g->folded = on; refresh(); bar_.relayout(); later();
}
void Window::dropGroupTabs(int id) {   // closes its tabs here
    std::vector<TabPtr> stay; auto front = current(); bool any = false; for (auto& t : tabs_) if (t->group == id) { any = true; dropView(t, true); t->win = nullptr; } else stay.push_back(t);
    if (!any) return; bar_.stopEdit(); int was = cur_; tabs_ = std::move(stay);
    if (tabs_.empty()) { cur_ = 0; if (side()) { closeEmpty(); return; } addTab(L"", L"New tab", false); select(0); return; }
    int at = indexOf(front.get()); if (at >= 0) { cur_ = at; refresh(); bar_.relayout(); later(); } else { cur_ = (std::min)(was, count() - 1); select(cur_); }
}
void Window::closeGroup(int id) { s_.syncGroups(); Group* g = store_.group(id); if (!g) return; std::wstring n = g->name; dropGroupTabs(id); s_.saveAll(); if (IsWindow(h_) && !tabs_.empty()) { say((n.empty() ? L"Group" : n) + L" closed and saved. Find it in the menu, under Tab groups."); InvalidateRect(h_, nullptr, FALSE); } }
void Window::fillGroup(const Group& saved) {
    auto list = saved.tabs; int id = saved.id; bool only = count() == 1 && blank(); TabPtr empty = only ? current() : nullptr, first; bar_.remember();
    for (auto& p : list) { auto t = addTab(p.url, p.title, false); t->returns = true; t->group = id; if (!first) first = t; } fixGroups();
    if (first) select(indexOf(first.get())); if (empty && first) { int i = indexOf(empty.get()); if (i >= 0) closeTab(i); } later();
}
void Window::moveGroup(int id, float left) {
    int g = -1, k = 0; for (auto& m : groupsNow_) { if (m.id == id) g = k; k++; } if (g < 0) return;
    moveGroupTo(id, bar_.groupSlot(g, left));
}
void Window::moveGroupTo(int id, int at) {
    int first = -1; for (int i = 0; i < count() && first < 0; i++) if (tabs_[i]->group == id) first = i; at = (std::max)(at, pins()); if (first < 0 || at == first) return;
    auto front = current(); std::vector<TabPtr> block, rest; for (auto& t : tabs_) (t->group == id ? block : rest).push_back(t); at = (std::min)(at, (int)rest.size());
    bar_.remember(); rest.insert(rest.begin() + at, block.begin(), block.end()); tabs_ = std::move(rest); cur_ = indexOf(front.get()); refresh(); bar_.relayout(false); updateTabList(h_); later();
}
void Window::groupToWindow(int id) {
    std::vector<TabPtr> block; for (auto& t : tabs_) if (t->group == id) block.push_back(t); if (block.empty() || (int)block.size() == count()) return;
    RECT r; WINDOWPLACEMENT p{ sizeof p }; GetWindowPlacement(h_, &p); r = p.rcNormalPosition; int d = (int)(28 * scaleOf(h_)); OffsetRect(&r, d, d); Window* w = s_.open(&r); if (!w) return;
    auto tied = ties(block); for (auto& t : block) { release(t); w->adopt(t, w->count()); } w->retie(tied); w->select(0, false); ShowWindow(w->hwnd(), SW_SHOW); SetForegroundWindow(w->hwnd()); w->settle();
}
void Window::groupActions(int id, POINT at) {
    Group* g = store_.group(id); if (!g) return; int n = 0; for (auto& t : tabs_) n += t->group == id; bool part = n < count();
    GroupCard c; c.name = g->name; c.color = g->color;
    auto row = [&](int k, wchar_t icon, const wchar_t* text, bool can = true) { Row r; r.id = k; r.icon = icon; r.text = text; r.off = !can; c.rows.push_back(r); };
    if (!g->open) { row(7, 0xE8A7, L"Open group"); c.rows.push_back({}); row(6, 0xE74D, L"Delete group\u2026"); }   // closed: folding or ungrouping it would only lose its tabs
    else { row(1, 0xE710, L"New tab in group"); row(2, g->folded ? 0xE70D : 0xE70E, g->folded ? L"Unfold" : L"Fold"); row(3, 0xE8A7, L"Move group to new window", part); c.rows.push_back({}); row(4, 0xF16A, L"Ungroup"); row(5, 0xE8BB, L"Close group, keep it saved"); row(6, 0xE74D, L"Delete group\u2026"); }
    c.named = [this, id](const std::wstring& n) { if (Group* g = store_.group(id)) { g->name = n; refresh(); bar_.relayout(false); later(); menuRows(kGroupList, groupRows()); } };
    c.colored = [this, id](int k) { if (Group* g = store_.group(id)) { g->color = k; refresh(); later(); menuRows(kGroupList, groupRows()); } };
    c.pick = [this, id](int k) {
        Group* g = store_.group(id); if (!g) return;
        switch (k) {
        case 1: { int end = -1; for (int i = 0; i < count(); i++) if (tabs_[i]->group == id) end = i; auto t = addTab(L"", L"New tab", false, end + 1); t->group = id; fixGroups(); select(indexOf(t.get())); restFocus(); break; }
        case 2: foldGroup(id, !g->folded); break; case 3: groupToWindow(id); break;
        case 4: for (auto& t : tabs_) if (t->group == id) t->group = 0; g->tabs.clear(); g->open = false; refresh(); bar_.relayout(); s_.saveAll(); break;   // its tabs stay; the group is gone
        case 5: closeGroup(id); break;
        case 6: askDeleteGroup(id); break;
        case 7: s_.openGroup(id); break;
        } };
    showGroupCard(h_, at, std::move(c));
}
void Window::askDeleteGroup(int id) {
    s_.syncGroups(); Group* g = store_.group(id); if (!g) return; int n = (int)g->tabs.size();
    askThen(L"Delete " + (g->name.empty() ? L"this group" : L"\u201c" + g->name + L"\u201d") + L"?", (g->open ? L"This closes its " : L"This forgets its ") + (n == 1 ? std::wstring(L"tab") : std::to_wstring(n) + L" tabs") + L". The group can't be brought back.", L"Delete group", [this, id] { s_.deleteGroup(id); });
}
void Window::rowMenu(POINT at) {
    auto row = [](int id, wchar_t icon, std::wstring text, std::wstring keys = L"", bool can = true) { Row r; r.id = id; r.icon = icon; r.text = std::move(text); r.right = std::move(keys); r.off = !can; return r; };
    s_.syncGroups(); int shut = 0; for (auto& g : store_.groups) shut += !g->open; std::vector<Row> r = { row(1, 0xE710, L"New tab", s_.shortcuts.label(L"newtab")), row(2, 0xE727, L"New private tab"), row(3, 0xE7A7, L"Reopen closed tab", s_.shortcuts.label(L"reopen"), !s_.closed.empty()), {}, row(4, 0xE8FD, L"All tabs"), row(5, 0xF168, L"Closed groups", shut ? std::to_wstring(shut) : L"None", shut > 0), {} };
    { Row k = row(6, 0xE90C, L"Tabs on the left"); k.on = upright(); r.push_back(k); k = row(7, 0xE728, L"Bookmarks bar"); k.on = store_.number[L"marksbar"] == 1; r.push_back(k); }
    r.push_back({}); r.push_back(row(8, 0xE921, L"Minimise")); r.push_back(row(9, IsZoomed(h_) ? 0xE923 : 0xE922, IsZoomed(h_) ? L"Restore" : L"Maximise")); r.push_back(row(10, 0xE8BB, L"Close window", L"Alt+F4")); for (auto& k : r) k.more = k.id == 5;
    showMenu(h_, 80, at, false, 260, r, [this, at](int id) {
        if (id == 1) addTab(L"", L"New tab", true); else if (id == 2) addSecret(L""); else if (id == 3) reopen(); else if (id == 4) tabMenu(); else if (id == 5) groupsMenu(&at); else if (id == 6) setUpright(!upright());
        else if (id == 7) { auto& n = store_.number[L"marksbar"]; n = n == 1 ? 0 : 1; store_.saveNumbers(); s_.memory.changedMarks(); } else PostMessageW(h_, WM_SYSCOMMAND, id == 8 ? SC_MINIMIZE : id == 10 ? SC_CLOSE : IsZoomed(h_) ? SC_RESTORE : SC_MAXIMIZE, 0); });
}
std::vector<Row> Window::groupRows() {
    std::vector<Row> r; for (auto& g : store_.groups) { if (shutGroups_ && g->open) continue; Row k; k.id = g->id; k.group = g->color; k.text = g->name.empty() ? L"Unnamed group" : g->name; int n = (int)g->tabs.size(); k.right = g->open ? L"Open" : std::to_wstring(n) + (n == 1 ? L" tab" : L" tabs"); r.push_back(k); }
    if (r.empty()) { Row k; k.id = -2; k.text = L"No groups yet. Right-click a tab to make one."; k.off = true; r.push_back(k); }
    return r;
}
void Window::groupsMenu(const POINT* here) {
    s_.syncGroups(); shutGroups_ = here != nullptr; showMenu(h_, kGroupList, here ? *here : bar_.below(Part::More, 0, true), !here, 290, groupRows(), [this](int id) { if (id > 0) s_.openGroup(id); });
    menuRight([this](int id, POINT p) { groupActions(id, p); });
}
void Window::tabMenu() {
    if (tabListOpen(h_)) { closeTabList(); return; } TabList l; bar_.stopEdit(); bar_.listOpen(true);
    l.corner = [this] { return bar_.below(Part::AllTabs, 0, true); }; l.closed = [this] { bar_.listOpen(false); }; l.pick = [this](int i) { select(i); }; l.close = [this](int i) { closeByHand(i); };
    l.fold = [this](int id) { if (Group* g = store_.group(id)) foldGroup(id, !g->folded); }; l.moveGroup = [this](int id, int at) { moveGroupTo(id, at); };
    l.moveTab = [this](int from, int to, int group) {
        if (from < 0 || from >= count()) return; auto t = tabs_[from]; auto front = current(); to = slotFor(t, std::clamp(to, 0, count() - 1)); tabs_.erase(tabs_.begin() + from); tabs_.insert(tabs_.begin() + to, t); t->group = inPins(t) ? 0 : group;
        cur_ = indexOf(front.get()); fixGroups(); refresh(); bar_.relayout(false); updateTabList(h_); later(); };
    openTabList(h_, bar_, std::move(l));
}
void Window::shieldMenu() { s_.shield.panel(this); }
// Pages, PDFs, pictures and media open in a tab. Anything else is shown in its folder, never run.
void Window::openPath(const std::wstring& path, bool reveal) {
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) { say(L"That file isn't there any more."); return; }
    if (canShow(path) && !reveal) { s_.openUrl(toUrl(path), false); return; }
    PIDLIST_ABSOLUTE id = nullptr; if (SUCCEEDED(SHParseDisplayName(path.c_str(), nullptr, &id, 0, nullptr))) { SHOpenFolderAndSelectItems(id, 0, nullptr, 0); CoTaskMemFree(id); }
}
POINT Window::saveCorner() const { RECT p = pageRect(); float s = scaleOf(h_); POINT o{ p.right - (LONG)(8 * s), p.top + (LONG)(6 * s) }; ClientToScreen(h_, &o); return o; }
void Window::openExtras() { s_.openUrl(L"peek://extras/", false); }
void Window::openAmbient() { auto t = addTab(L"peek://ambient/", L"Ambient screen", true); ensureView(t); setFull(true); }
void Window::openFile() {
    ComPtr<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    d->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_ALLOWMULTISELECT); if (FAILED(d->Show(h_))) return;
    ComPtr<IShellItemArray> all; DWORD n = 0; if (FAILED(d->GetResults(&all))) return; all->GetCount(&n);
    for (DWORD i = 0; i < n; i++) { ComPtr<IShellItem> it; CoText p; if (SUCCEEDED(all->GetItemAt(i, &it)) && SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) s_.openUrl(toUrl(p.str()), false); }
}
void copyText(HWND h, const std::wstring& t) { if (!OpenClipboard(h)) return; EmptyClipboard(); if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * 2)) { memcpy(GlobalLock(g), t.c_str(), (t.size() + 1) * 2); GlobalUnlock(g); if (!SetClipboardData(CF_UNICODETEXT, g)) GlobalFree(g); } CloseClipboard(); }
void Window::pageMenu(const TabPtr& t, ICoreWebView2ContextMenuRequestedEventArgs* a) {
    if (!shows(t) || t->doc || t->home) return; ComPtr<ICoreWebView2ContextMenuTarget> g; if (FAILED(a->get_ContextMenuTarget(&g)) || !g) return;
    CoText from; g->get_PageUri(&from); COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND kind; g->get_Kind(&kind); BOOL has = FALSE, typing = FALSE, link = FALSE; g->get_HasSelection(&has); g->get_IsEditable(&typing); g->get_HasLinkUri(&link);
    const bool pdf = from.str().find(L"/edge_pdf/") != std::wstring::npos, web = Viewer::editable(t->url); if ((!pdf && !web) || typing || (web && !pdf && kind != COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_PAGE && kind != COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_SELECTED_TEXT)) { webMenu(t, a); return; }   // the engine knows best what can be done with pictures and text boxes
    a->put_Handled(TRUE); std::wstring picked, to; if (has) { CoText x; g->get_SelectionText(&x); picked = x.str(); } if (link) { CoText x; g->get_LinkUri(&x); to = x.str(); }
    std::wstring path = pathOf(t->url);
    std::vector<Row> r; auto gap = [&] { if (!r.empty() && r.back().id) r.push_back({}); };
    if (!picked.empty()) { r.push_back({ 1, 0xE8C8, L"Copy", L"Ctrl+C" }); r.push_back({ 2, 0xE721, L"Search the web for it", L"" }); if (s_.google.on()) r.push_back({ 16, 0xE8C1, L"Translate to " + s_.google.language(), L"" }); } if (!to.empty()) { r.push_back({ 3, 0xE8A7, L"Open link in a new tab", L"" }); if (!float_) r.push_back({ 17, 0xE89F, L"Open link in split view", L"" }); if (!t->secret) r.push_back({ 18, 0xE727, L"Open link in a private tab", L"" }); r.push_back({ 4, 0xE71B, L"Copy link", L"" }); } gap();
    if (web && !pdf) { BOOL back = FALSE; t->view->get_CanGoBack(&back); if (back) r.push_back({ 5, 0xE72B, L"Back", s_.shortcuts.label(L"back") }); r.push_back({ 6, 0xE72C, L"Reload", s_.shortcuts.label(L"reload") }); r.push_back({ 7, 0xE70F, L"Edit this page", s_.shortcuts.label(L"edit") }); gap(); r.push_back({ 8, 0xE8EA, L"Phone size", s_.shortcuts.label(L"phone"), phone_ }); r.push_back({ 9, 0xE943, L"Developer tools", s_.shortcuts.label(L"tools") }); }
    r.push_back({ 10, 0xE749, L"Print", s_.shortcuts.label(L"print") }); if (pdf) r.push_back({ 11, 0xE74E, L"Save a copy\u2026", L"Ctrl+S" });
    if (!path.empty()) { gap(); r.push_back({ 12, 0xE8C8, L"Copy the file", L"" }); r.push_back({ 13, 0xE838, L"Show in folder", L"" }); r.push_back({ 14, 0xE7AC, L"Open with\u2026", L"" }); r.push_back({ 15, 0xE946, L"Details", L"" }); }
    POINT at; GetCursorPos(&at); std::weak_ptr<Tab> w = t; after(0, [this, at, r, w, picked, to, path] { showMenu(h_, 0, at, false, 270, r, [this, w, picked, to, path](int id) {
        auto t = w.lock(); if (!t || !t->view || t->win != this) return; static const wchar_t* const acts[] = { L"copyfile", L"reveal", L"openwith", L"details" };
        if (id == 1) copyText(h_, picked); else if (id == 16) translateBit(picked); else if (id == 2) { auto u = searchUrl(picked.substr(0, 300)); if (t->secret) addSecret(u, indexOf(t.get()) + 1); else s_.openUrl(u, false); } else if (id == 3) { if (t->secret) addSecret(to, indexOf(t.get()) + 1); else s_.openUrl(to, false); } else if (id == 18) addSecret(to, indexOf(t.get()) + 1); else if (id == 17) openBeside(t, to); else if (id == 4) copyText(h_, to); else if (id == 5) t->view->GoBack(); else if (id == 6) t->view->Reload(); else if (id == 7) s_.viewer.edit(t); else if (id == 8) setPhone(!phone_); else if (id == 9) t->view->OpenDevToolsWindow();
        else if (id == 10) print(t); else if (id == 11) { if (ComPtr<ICoreWebView2_25> v; SUCCEEDED(t->view.As(&v))) v->ShowSaveAsUI(nullptr); } else if (id >= 12) s_.viewer.fileAct(this, acts[id - 12], path); }); });
}
bool Window::print(const TabPtr& t) { if (!t->view || t->home) return false; if (t->doc && (t->doc->kind == L"pdf" || t->doc->kind == L"picture")) { s_.viewer.tell(t, L"print"); return true; } if (t->doc && (t->doc->kind == L"sound" || t->doc->kind == L"video")) { say(L"There is nothing to print here."); return true; } return float_ ? PrintBox::plain(t->view.Get()) : s_.printBox.open(t); }
// On websites the engine's own menu stays, with Peek's rows added after its copy row.
void Window::googleMenu(const TabPtr& t, ICoreWebView2ContextMenuRequestedEventArgs* a) {
    if (float_) return; ComPtr<ICoreWebView2ContextMenuTarget> g; ComPtr<ICoreWebView2ContextMenuItemCollection> all; ComPtr<ICoreWebView2Environment9> e; COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND kind; BOOL has = FALSE, link = FALSE;
    if (FAILED(a->get_ContextMenuTarget(&g)) || FAILED(a->get_MenuItems(&all)) || FAILED(s_.engineFor(*t).environment()->QueryInterface(IID_PPV_ARGS(&e)))) return; g->get_Kind(&kind); g->get_HasSelection(&has); std::wstring picked, from;
    if (has) { CoText x; g->get_SelectionText(&x); picked = x.str(); } if (kind == COREWEBVIEW2_CONTEXT_MENU_TARGET_KIND_IMAGE) { CoText x; g->get_SourceUri(&x); from = x.str(); }
    UINT n = 0, at = 0; all->get_Count(&n); for (UINT i = 0; i < n; i++) { ComPtr<ICoreWebView2ContextMenuItem> k; CoText name; if (SUCCEEDED(all->GetValueAtIndex(i, &k)) && SUCCEEDED(k->get_Name(&name)) && (name.str() == L"copy" || name.str() == L"copyImage")) at = i + 1; }
    auto add = [&](const std::wstring& text, std::function<void()> f) { ComPtr<ICoreWebView2ContextMenuItem> k; if (FAILED(e->CreateContextMenuItem(text.c_str(), nullptr, COREWEBVIEW2_CONTEXT_MENU_ITEM_KIND_COMMAND, &k))) return; k->add_CustomItemSelected(Callback<ICoreWebView2CustomItemSelectedEventHandler>([this, f](ICoreWebView2ContextMenuItem*, IUnknown*) { after(0, f); return S_OK; }).Get(), nullptr); all->InsertValueAtIndex(at++, k.Get()); };
    g->get_HasLinkUri(&link); if (link) { CoText x; g->get_LinkUri(&x); auto to = x.str(); UINT was = at; at = 0; for (UINT i = 0; i < n; i++) { ComPtr<ICoreWebView2ContextMenuItem> k; CoText name; if (SUCCEEDED(all->GetValueAtIndex(i, &k)) && SUCCEEDED(k->get_Name(&name)) && name.str() == L"openLinkInNewWindow") at = i + 1; } UINT put = at; if (startsWith(to, L"http") || startsWith(to, L"file:")) add(L"Open link in split view", [this, w = std::weak_ptr<Tab>(t), to] { if (auto k = w.lock(); k && k->win == this) openBeside(k, to); }); if (!t->secret && startsWith(to, L"http")) add(L"Open link in a private tab", [this, w = std::weak_ptr<Tab>(t), to] { if (auto k = w.lock(); k && k->win == this) addSecret(to, indexOf(k.get()) + 1); }); at = was + (was >= put ? at - put : 0); }
    if (startsWith(from, L"http") || startsWith(from, L"data:") || startsWith(from, L"file:")) {   // first of the picture's rows. A blob only exists on its own page
        UINT was = at; for (UINT i = 0, all9 = 0; SUCCEEDED(all->get_Count(&all9)) && i < all9; i++) { ComPtr<ICoreWebView2ContextMenuItem> k; CoText name; if (SUCCEEDED(all->GetValueAtIndex(i, &k)) && SUCCEEDED(k->get_Name(&name)) && name.str() == L"saveImageAs") { at = i; break; } }
        add(L"Open picture in a new tab", [this, w = std::weak_ptr<Tab>(t), from] { if (auto k = w.lock(); k && k->win == this) openPicture(k, from); }); at = was + 1; }
    if (!from.empty() && !t->secret && (startsWith(from, L"http") || startsWith(from, L"data:"))) add(L"Use as Peek background", [this, w = std::weak_ptr<Tab>(t), from] { if (auto k = w.lock(); k && k->view) s_.google.pictureOf(k, from, [this](const std::string& b) { s_.ownTakeBytes(b); }); });
    if (!s_.google.on()) return;
    if (!picked.empty()) add(L"Translate to " + s_.google.language(), [this, picked] { translateBit(picked); }); if (!from.empty()) add(L"Search with Google Lens", [this, w = std::weak_ptr<Tab>(t), from] { if (auto k = w.lock(); k && k->view) s_.google.lensOf(k, from); });
}
void Window::translateBit(const std::wstring& text) {
    for (auto& w : s_.windows) if (w->float_ && !w->tabs_.empty() && w->current()->aside) { PostMessageW(w->h_, WM_CLOSE, 0, 0); break; }   // one at a time
    POINT p; GetCursorPos(&p); auto t = std::make_shared<Tab>(); t->url = s_.google.translateText(text); t->aside = true; floatOut(t, 480, 420); if (!t->win) return; t->title = L"Google Translate"; t->win->refresh();
    HWND f = t->win->h_; RECT r; GetWindowRect(f, &r); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi); int w = r.right - r.left, h = r.bottom - r.top, d = (int)(14 * scaleOf(h_)); auto& a = mi.rcWork;
    SetWindowPos(f, nullptr, std::clamp((int)p.x, (int)a.left, (std::max)((int)a.left, (int)a.right - w)), p.y + d + h <= a.bottom ? p.y + d : (std::max)((int)a.top, (int)p.y - d - h), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
void Window::searchPart() {
    auto t = current(); if (!t->view || float_) return; ComPtr<IStream> s; if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &s))) return; std::weak_ptr<Tab> weak = t;
    t->view->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG, s.Get(), Callback<ICoreWebView2CapturePreviewCompletedHandler>([this, s, weak](HRESULT hr) {
        auto k = weak.lock(); if (FAILED(hr) || !k || k->win != this || k != current()) return S_OK; STATSTG st{}; s->Stat(&st, STATFLAG_NONAME); std::vector<BYTE> b((size_t)st.cbSize.QuadPart); LARGE_INTEGER z{}; s->Seek(z, STREAM_SEEK_SET, nullptr); ULONG n = 0; s->Read(b.data(), (ULONG)b.size(), &n); auto shot = loadImage(b); if (!shot) return S_OK;
        RECT r = pageRect(); MapWindowPoints(h_, nullptr, (POINT*)&r, 2); after(0, [this, r, shot] { showSnip(h_, r, shot, L"Search with Lens", [this, shot, r](RECT box) { UINT w = 0, h = 0; shot->GetSize(&w, &h); double k = r.right > r.left ? (double)w / (r.right - r.left) : 1; s_.google.lens(cutPicture(shot, { (LONG)(box.left * k), (LONG)(box.top * k), (LONG)(box.right * k), (LONG)(box.bottom * k) })); }); }); return S_OK; }).Get());
}
// ---- suggestions under the address ----
void Window::typing(const std::wstring& text) {
    int mine = ++words_; auto t = trim(text); if (t.empty()) { endSuggest(); return; } showWords(t, {}); if (!s_.google.suggests() || current()->secret) return;
    // An address or a file never leaves this PC. Neither does something long that was pasted.
    bool address = t.size() > 100 || t.find_first_of(L":/\\@") != std::wstring::npos || (t.find(L' ') == std::wstring::npos && t.find(L'.') != std::wstring::npos); if (address) return;
    after(130, [this, mine, t] { if (mine == words_) s_.google.suggest(t, [this, mine, t](std::vector<std::wstring> all) { if (mine == words_ && bar_.editing()) showWords(t, all); }); });
}
void Window::showWords(const std::wstring& text, const std::vector<std::wstring>& more) {
    static std::vector<std::wstring> before; if (!more.empty()) before = more; auto low = lower(text); std::vector<Row> r; struct To { std::wstring url; int tab = 0; }; std::vector<To> to; auto o = s_.memory.offers(text); if (more.empty()) bar_.fill(o.fill);
    for (auto& p : o.list) { auto a = plainAddress(p.url); Row k; k.id = (int)to.size() + 1; k.text = p.title; k.right = p.kind == Offer::Tab ? L"Open tab  \u00b7  " + a : p.kind == Offer::Marked ? L"\u2605 " + (p.note.empty() ? L"" : p.note + L"  \u00b7  ") + a : a; k.picture = s_.icons.of(p.url); k.letter = p.title.empty() ? L'?' : (wchar_t)towupper(p.title[0]); k.colorKey = p.url; if (p.kind == Offer::Page) k.side = 0xE711; r.push_back(k); to.push_back({ p.url, p.tab }); }
    if (std::wstring rest; auto* own = s_.shortcuts.offered(text, rest)) { Row k; k.id = (int)to.size() + 1; k.icon = 0xE92E; k.text = own->name + (rest.empty() ? L"" : L": " + rest); k.right = L"Shortcut"; r.insert(r.begin(), k); to.push_back({ L"peek://run/" + std::to_wstring(own->id) }); }
    auto search = [&](const std::wstring& w) { Row k; k.id = (int)to.size() + 1; k.icon = 0xE721; k.dim = true; k.text = w; r.push_back(k); to.push_back({ searchUrl(w) }); }; bool address = text.find(L"://") != std::wstring::npos || (text.find(L' ') == std::wstring::npos && text.find(L'.') != std::wstring::npos);
    if (!address) { if (!r.empty()) r.push_back({}); search(text); int n = 0; for (auto& w : more.empty() ? before : more) { if (lower(w) == low || (more.empty() && !startsWith(lower(w), low))) continue; if (n++ >= 5) break; search(w); } }
    if (r.empty()) { endSuggest(); return; } POINT p = bar_.below(Part::Tab, inBar()); float s = scaleOf(h_); RECT c; GetWindowRect(h_, &c); int wide = (int)(620 * s); if (p.x + wide > c.right - 8) p.x = (std::max)(c.left + 8, c.right - 8 - wide);
    suggest(h_, { p.x, p.y - (LONG)(6 * s), p.x + wide, p.y - (LONG)(2 * s) }, r, [this, to, text](int id) { if (id > kSide && id - kSide <= (int)to.size()) { s_.memory.forget(to[id - kSide - 1].url); bar_.retype(text); showWords(text, {}); return; }   // the small cross: Peek stops suggesting this one
        if (id < 1 || id > (int)to.size()) return; auto u = to[id - 1]; bar_.stopEdit(); if (startsWith(u.url, L"peek://run/")) { s_.shortcuts.typed(this, text); return; } if (u.tab) for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (w->tab(i)->id == u.tab) { bool blankNow = current()->url.empty() && w.get() == this; auto mine = current(); w->showTab(i); if (w.get() != this) w->raise(); if (blankNow) closeTab(indexOf(mine.get())); return; } navigate(current(), u.url); }, 620);
}
void Window::extensionMenu(int i, POINT at) {
    if (i < 0 || i >= (int)ext_.all().size()) return; auto e = ext_.all()[i];
    std::vector<Row> r = { { -1, 0, e.name + (e.version.empty() ? L"" : L" " + e.version), L"" } };
    if (!e.missing) { r.push_back({ 1, 0xE7E8, e.enabled ? L"Turn off" : L"Turn on", L"" }); if (!e.options.empty() && e.enabled) r.push_back({ 2, 0xE713, L"Options", L"" }); }
    if (e.enabled && e.id != kBlocker) r.push_back({ 5, (wchar_t)(e.pinned ? 0xE77A : 0xE718), e.pinned ? L"Take out of the bar" : L"Keep in the bar", L"" });
    r.push_back({ 3, 0xE74D, L"Remove\u2026", L"" }); r.push_back({ 4, 0xEA86, L"Manage extensions", L"" });
    for (auto& k : r) k.stays = k.id == 1;
    showMenu(h_, kExtensionsMenu, at, true, 300, r, [this, i, e, at](int k) {
        if (k == 1) { ext_.enable(i, !e.enabled); extensionMenu(i, at); } else if (k == 2) s_.openUrl(L"chrome-extension://" + e.id + L"/" + e.options, false);
        else if (k == 5) ext_.keepInBar(i, !e.pinned); else if (k == 4) s_.openUrl(L"peek://extensions/", false); else if (k == 3) askRemove(e.id); });
}
void Window::askRemove(const std::wstring& id) {
    int i = ext_.find(id); if (i < 0) return;
    askThen(L"Remove " + ext_.all()[i].name + L"?", ext_.fromStore(ext_.all()[i]) ? L"Its settings and saved data in Peek go with it." : L"Its settings and saved data in Peek go with it. Its folder isn't touched.", L"Remove", [this, id] {
        int n = ext_.find(id); if (n < 0) return; if (id == kBlocker || id == kRedDot) { store_.number[id == kBlocker ? L"blocker" : L"reddot"] = 2; store_.saveNumbers(); } ext_.remove(n); });
}
void Window::askThen(const std::wstring& t, const std::wstring& b, const std::wstring& v, std::function<void()> f) { ask(h_, t, b, v, std::move(f)); }
void Window::confirmExtension(const std::wstring& folder, const Fetched& got) {
    Extension e; if (!Extensions::describe(folder, e)) { say(L"No extension found in that folder."); return; }
    if (Extras::ours(folder)) { Extras::refuse(this); return; }
    askThen(L"Add " + e.name + L"?", e.access, L"Add", [this, folder, got] { if (!got.id.empty()) ext_.install(got, true); else if (ext_.attached()) ext_.add(folder, true); else s_.pendingExt.push_back(folder); });
}
void Window::addFolder() {
    ComPtr<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    d->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); d->SetTitle(L"Choose the folder that holds manifest.json"); if (FAILED(d->Show(h_))) return;
    ComPtr<IShellItem> it; CoText p; if (SUCCEEDED(d->GetResult(&it)) && SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) confirmExtension(p.str());
}
void Window::signOutEverywhere() {   // saved accounts stay
    ComPtr<ICoreWebView2> v; for (auto& w : s_.windows) if (auto* any = w->anyView()) { v = any; break; } ComPtr<ICoreWebView2_13> v13; ComPtr<ICoreWebView2Profile> p; ComPtr<ICoreWebView2Profile2> p2;
    if (!v || FAILED(v.As(&v13)) || FAILED(v13->get_Profile(&p)) || FAILED(p.As(&p2))) { say(L"Open a page first, then try again."); return; }
    // Never use the ALL_SITE or DOM storage kinds here: they also wipe the databases extensions
    // keep (RedDot's recordings). Site storage is cleared one web origin at a time instead.
    for (auto& o : store_.origins) Engine::cdp(v.Get(), L"", L"Storage.clearDataForOrigin", L"{\"origin\":" + jsonQuote(o) + L",\"storageTypes\":\"cookies,local_storage,indexeddb,cache_storage,service_workers,file_systems,websql\"}");
    store_.origins.clear(); for (auto& w : s_.windows) w->eachUrl([this](const std::wstring& u) { store_.sawOrigin(u); }); store_.saveOrigins();
    auto kinds = (COREWEBVIEW2_BROWSING_DATA_KINDS)(COREWEBVIEW2_BROWSING_DATA_KINDS_COOKIES | COREWEBVIEW2_BROWSING_DATA_KINDS_PASSWORD_AUTOSAVE);
    p2->ClearBrowsingData(kinds, Callback<ICoreWebView2ClearBrowsingDataCompletedHandler>([this](HRESULT hr) { say(SUCCEEDED(hr) ? L"Logins forgotten." : L"Logins couldn't be cleared."); return S_OK; }).Get());
}
// Where a box on the page is on the screen.
RECT Window::onScreen(RECT b) const {
    auto t = current(); double z = 1; RECT r{}; if (t->ctl) { t->ctl->get_ZoomFactor(&z); t->ctl->get_Bounds(&r); } z *= scaleOf(h_); POINT o{ r.left, r.top }; ClientToScreen(h_, &o);
    LONG x = o.x + (LONG)((std::clamp)((int)b.left, 0, 8000) * z), y = o.y + (LONG)((std::clamp)((int)b.top, 0, 8000) * z); return { x, y, x + (LONG)((std::clamp)((int)b.right, 40, 2000) * z), y + (LONG)((std::clamp)((int)b.bottom, 10, 400) * z) };
}
// Lists Peek with Windows, then opens Settings. Windows only lets the person make the final choice.
void Window::setDefault() {
    askThen(L"Open files with Peek?", L"Windows Settings opens next. There you choose Peek for .html, .pdf, pictures or any type listed. You can switch each one back there any time.", L"Continue", [this] {
        registerFileTypes();
        ShellExecuteW(h_, L"open", L"ms-settings:defaultapps?registeredAppUser=Peek", nullptr, nullptr, SW_SHOW); });
}

// ---- the parts of the window that aren't a page ----
RECT Window::lockButton(const TabPtr& t) const { RECT r = viewRect(t); float k = scaleOf(h_); int w = (int)(210 * k), h = (int)(38 * k), x = (r.left + r.right - w) / 2, y = (r.top + r.bottom) / 2 + (int)(36 * k); return { x, y, x + w, y + h }; }
void Window::paint() {
    Canvas c(h_); auto& t = theme(); bool none = blank(); c.clear(none ? t.bar : t.around); float y = top();
    if (phone_ && !pageFull_) {
        std::wstring n = std::to_wstring(land_ ? kTall[width_] : kWide[width_]) + L" \u00d7 " + std::to_wstring(land_ ? kWide[width_] : kTall[width_]); float m = (c.width() + rail()) / 2;
        if (hot_ == -2) c.box(m - 52, y + 5, 84, 26, t.hover, 4); if (hot_ == -3) c.box(m + 34, y + 5, 30, 26, t.hover, 4);
        c.text(n, m - 52, y + 5, 84, 26, t.dim, { 13, false, Align::Center }); c.icon(0xE7AD, m + 34, y + 5, 30, 26, t.dim); y += 36;
    }
    if (!float_ && s_.priv.locked()) for (auto& t2 : tabs_) if (t2->secret && shows(t2)) {   // locked: a sign, a line and one button, in the middle of their half
        float k = scaleOf(h_); RECT r = viewRect(t2), b = lockButton(t2); float x = r.left / k, w = (r.right - r.left) / k, m = b.top / k; c.box(x, r.top / k, w, (r.bottom - r.top) / k, t.bar); c.icon(0xE72E, x, m - 132, w, 50, t.text, 40); c.text(L"Private tabs are locked", x, m - 72, w, 30, t.text, { 20, true, Align::Center }); c.text(L"Peek was in the background for a while.", x, m - 42, w, 22, t.dim, { 13.5f, false, Align::Center });
        c.box(b.left / k, m, (b.right - b.left) / k, (b.bottom - b.top) / k, t.accent, 6); c.text(L"Unlock with your PIN", b.left / k, m, (b.right - b.left) / k, (b.bottom - b.top) / k, t.onAccent, { 14, true, Align::Center }); }
    // Until the first page is there: the home screen's picture, or Peek's mark. The words only come when it takes long enough to read them.
    if (!float_ && !tabs_.empty() && current()->url.empty() && s_.opensDark()) { RECT r = pageRect(); float k = scaleOf(h_); c.box(r.left / k, r.top / k, (r.right - r.left) / k, (r.bottom - r.top) / k, theme().black); }   // the page itself comes out of black
    if (s_.waking && !float_) {
        UINT w = 0, h = 0; RECT r = pageRect(); float k = scaleOf(h_); const bool dark = none && s_.opensDark(); if (none && s_.startPicture && !dark) s_.startPicture->GetSize(&w, &h);
        if (w && (int)w == r.right - r.left && (int)h == r.bottom - r.top) c.image(s_.startPicture, r.left / k, r.top / k);   // a picture of another size would only jump
        else { static Picture mark = appPicture((UINT)(56 * k)); float x = (r.left + r.right) / 2 / k, m = (r.top + r.bottom) / 2 / k - 26; if (mark) c.picture(mark, x - 28, m - 28, 56); if (sinceLaunch() > 450) c.text(L"Starting the engine\u2026", x - 150, m + 44, 300, 22, t.dim, { 13, false, Align::Center }); }
    }
    paintSplit(c); for (auto& t2 : { current(), besideNow() }) if (t2 && !none && !t2->ghost.empty() && (!t2->ctl || t2->waking)) { if (!t2->shown) t2->shown = loadImage(t2->ghost); RECT r = viewRect(t2); float k = scaleOf(h_); c.image(t2->shown, r.left / k, r.top / k); }
}

LRESULT CALLBACK Window::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) { auto* s = (Window*)((CREATESTRUCTW*)l)->lpCreateParams; s->h_ = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)s); }
    auto* s = (Window*)GetWindowLongPtrW(h, GWLP_USERDATA); return s ? s->on(m, w, l) : DefWindowProcW(h, m, w, l);
}
LRESULT Window::on(UINT m, WPARAM w, LPARAM l) {
    HWND h = h_; POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; float s = scaleOf(h);
    auto stripHot = [&](POINT q) { if (!phone_ || pageFull_) return -1; RECT r; GetClientRect(h, &r); float x = q.x / s - (r.right / s + rail()) / 2, y = q.y / s - top(); if (y < 5 || y >= 31) return -1; return x >= -52 && x < 32 ? -2 : x >= 34 && x < 64 ? -3 : -1; };
    switch (m) {
    case WM_NCCALCSIZE: if (w) {
        if (full_) return 0; auto* r = &((NCCALCSIZE_PARAMS*)l)->rgrc[0]; LONG topWas = r->top; DefWindowProcW(h, m, w, l); r->top = topWas;
        if (IsZoomed(h)) r->top += GetSystemMetricsForDpi(SM_CYSIZEFRAME, GetDpiForWindow(h)) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, GetDpiForWindow(h)); return 0; } break;
    case WM_NCHITTEST: {
        LRESULT k = DefWindowProcW(h, m, w, l); if (k != HTCLIENT || !bar_.hwnd()) return k; ScreenToClient(h, &p); RECT r; GetClientRect(h, &r); RECT b; GetWindowRect(bar_.hwnd(), &b); MapWindowPoints(nullptr, h, (POINT*)&b, 2); bool barHere = IsWindowVisible(bar_.hwnd()) && p.y < b.bottom;
        if (!IsZoomed(h) && !full_ && p.y < 5 * s) return p.x < 10 * s ? HTTOPLEFT : p.x > r.right - 10 * s ? HTTOPRIGHT : HTTOP;
        if (!barHere) return HTCLIENT; POINT q{ p.x, p.y - b.top }; Part x = bar_.hit(q); return x == Part::Maximise ? HTMAXBUTTON : x == Part::Drag || x == Part::None || (float_ && x == Part::Tab) ? (full_ ? HTCLIENT : HTCAPTION) : HTCLIENT; }
    case WM_NCMOUSEMOVE: bar_.hoverMaximise(w == HTMAXBUTTON); { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE | TME_NONCLIENT, h, 0 }; TrackMouseEvent(&t); } break;
    case WM_NCMOUSELEAVE: bar_.hoverMaximise(false); break;
    case WM_NCLBUTTONDOWN: if (w == HTMAXBUTTON) return 0; bar_.stopEdit(); break;
    case WM_NCLBUTTONUP: if (w == HTMAXBUTTON) { press(Part::Maximise, 0); return 0; } break;
    case WM_NCRBUTTONUP: if (w == HTCAPTION && !float_ && !full_) { rowMenu({ p.x, p.y }); return 0; } if (w == HTCAPTION) { HMENU sys = GetSystemMenu(h, FALSE); int c = TrackPopupMenu(sys, TPM_RETURNCMD, p.x, p.y, 0, h, nullptr); if (c) PostMessageW(h, WM_SYSCOMMAND, c, 0); return 0; } break;
    case WM_NCACTIVATE: return DefWindowProcW(h, m, w, -1);
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = { (LONG)((float_ ? 200 : 590) * s), (LONG)((float_ ? 120 : 260) * s) }; return 0;
    case WM_SIZE: endSuggest(); placeCard(h); if (tabs_.empty()) return 0; placeBoxes(); if (w == SIZE_MINIMIZED) { for (auto& t : { current(), besideNow() }) if (t) showView(t, false); return 0; } pictureAt_ = 0; for (auto& t : { current(), besideNow() }) if (t && t->ctl) { BOOL vis; t->ctl->get_IsVisible(&vis); if (!vis) showView(t, true); } layout(); refresh(); InvalidateRect(h, nullptr, FALSE); later(); return 0;
    case WM_MOVE: updateTabList(h_); endSuggest(); placeCard(h); placeBoxes(); if (!tabs_.empty()) for (auto& t : { current(), besideNow() }) if (t && t->ctl) t->ctl->NotifyParentWindowPositionChanged(); later(); break;
    case WM_DPICHANGED: { auto* r = (RECT*)l; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); bar_.relayout(); return 0; }
    case WM_SETTINGCHANGE: if (refreshTheme()) { darkFrame(h); InvalidateRect(h, nullptr, FALSE); InvalidateRect(marks_.hwnd(), nullptr, FALSE); InvalidateRect(bar_.hwnd(), nullptr, FALSE); } break;
    case WM_CHAR: if (w > 32 && !tabs_.empty() && blank()) { bar_.edit(L""); PostMessageW(GetFocus(), WM_CHAR, w, l); return 0; } break;   // typed before the home screen was up
    case WM_SETFOCUS: if (!tabs_.empty() && (!blank() || current()->home == 2) && !bar_.editing() && current()->ctl) current()->ctl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); return 0;
    case WM_SETCURSOR: if ((HWND)w == h && LOWORD(l) == HTCLIENT && !tabs_.empty()) { POINT q; GetCursorPos(&q); ScreenToClient(h, &q); RECT b = splitBar(); if (splitHeld_ || (b.right && PtInRect(&b, q))) { SetCursor(LoadCursorW(nullptr, IDC_SIZEWE)); return TRUE; } } break;
    case WM_LBUTTONUP: if (splitMouse(m, p)) return 0; break; case WM_CAPTURECHANGED: splitMouse(m, p); break;
    case WM_MOUSEMOVE: { if (splitMouse(m, p)) return 0; int k = stripHot(p); if (k != hot_) { hot_ = k; InvalidateRect(h, nullptr, FALSE); } TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: if (hot_ != -1) { hot_ = -1; InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_RBUTTONUP: if (!tabs_.empty()) { RECT b = splitBar(); if (b.right && PtInRect(&b, p)) { ClientToScreen(h, &p); splitMenu(p); return 0; } } break;
    case WM_LBUTTONDOWN: { if (!tabs_.empty() && splitMouse(m, p)) return 0; if (!tabs_.empty() && s_.priv.locked()) for (auto& t : tabs_) if (t->secret && shows(t)) { RECT r = lockButton(t); if (PtInRect(&r, p)) { s_.priv.unlock(this); return 0; } }
        int k = stripHot(p); if (k == -2) { width_ = (width_ + 1) % 3; setPhone(true); later(); } else if (k == -3) { land_ = !land_; setPhone(true); } else SetFocus(h); return 0; }
    case WM_APP + 2: { int i = indexOf((Tab*)l); if (i >= 0) closeTab(i); return 0; }
    case WM_TIMER: switch (w) {
        case kReveal: if (!pageFull_) pollEdge(); return 0;
        case kSlide: { float k = (std::min)(1.f, (GetTickCount64() - slideAt_) / 160.f); slide_ = 1 - (1 - k) * (1 - k); if (k >= 1) { slide_ = 1; KillTimer(h, kSlide); } layout(); return 0; }
        case kHands: if (!tabs_.empty()) paneButtons(); return 0;
        case kSleep: sleepTabs(); ext_.idle(); s_.room.ext.idle(); return 0; case kSave: KillTimer(h, kSave); if (dirty_ && !s_.drag.active()) { dirty_ = false; s_.saveAll(); } return 0;
        case kBadge: KillTimer(h, kBadge); if (!blank() && (!current()->secret || current()->room)) s_.extFor(*current()).refreshBadges(current()->view.Get(), current()->url); return 0;
        case kEngine: KillTimer(h, kEngine); ensureView(current()); return 0; case kSpare: makeSpare(); return 0; case kScene: watchScene(); return 0; } break;
    case WM_DROPFILES: { auto d = (HDROP)w; UINT n = DragQueryFileW(d, 0xFFFFFFFF, nullptr, 0); for (UINT i = 0; i < n; i++) { std::wstring f(DragQueryFileW(d, i, nullptr, 0) + 1, 0); f.resize(DragQueryFileW(d, i, f.data(), (UINT)f.size())); s_.openUrl(toUrl(f), false); } DragFinish(d); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: if (tabs_.empty()) break; paint(); return 0;
    case WM_ACTIVATEAPP: watchScene(); if (!float_) s_.priv.front(w != 0); break;
    case WM_ACTIVATE: if (LOWORD(w) != WA_INACTIVE && !float_) { s_.last = this; if (s_.people.many()) rememberLast(s_.root, s_.me); SetTimer(h, kSpare, 1000, nullptr); } break;
    case WM_CLOSE:
        if (float_) {   // the page closes it, so it can take its video back; if it doesn't answer, Peek does
            if (!tabs_.empty() && current()->aside) { closeTab(0); return 0; }
            if (!tabs_.empty() && current()->view && !closing_) { closing_ = true; auto t = current(); t->view->ExecuteScript(L"window.close()", nullptr); after(1200, [t] { if (t->win && t->win->floating()) t->win->closeTab(t->win->indexOf(t.get())); }); }
            else if (!tabs_.empty()) closeTab(0); else closeEmpty(); return 0; }
        if (!s_.quitting) { std::vector<TabPtr> go; if (side()) go = tabs_; else for (auto& w : s_.windows) go.insert(go.end(), w->tabs_.begin(), w->tabs_.end()); if (guards(go, side() ? L"Closing this window can stop it." : L"Closing Peek stops it.", side() ? L"Close the window" : L"Close Peek", [this] { SendMessageW(h_, WM_CLOSE, 0, 0); })) return 0; }
        if (side() && !s_.quitting) {   // only a side window goes; Ctrl+Shift+T brings all of it back. Closing the main one closes Peek, and every window is there next time
            s_.syncGroups();
            { auto v = std::make_shared<SavedWindow>(saved()); if (std::any_of(tabs_.begin(), tabs_.end(), [](auto& t) { return !t->url.empty() && !t->secret; })) { s_.closed.push_back({ {}, v }); s_.store.saveClosed(s_.closed); } }
            for (auto& t : tabs_) { dropView(t, true); t->win = nullptr; }
            tabs_.clear(); closeEmpty(); return 0;
        }
        if (s_.downloads > 0) { askThen(L"Stop the download?", L"A download is still running. Closing Peek stops it.", L"Close Peek", [this] { s_.downloads = 0; PostMessageW(h_, WM_CLOSE, 0, 0); }); return 0; }
        s_.saveAll(); s_.quitting = true; note("state", s_.state()); logGoodbye(); early.closing = GetTickCount64(); ShowWindow(h, SW_HIDE); for (auto& o : s_.windows) if (o.get() != this) { ShowWindow(o->h_, SW_HIDE); o->dropSpare(); for (auto& t : o->tabs_) o->dropView(t); }
        { bool again; s_.updater.swapIn(again); if (again) startAfter(GetCurrentProcessId(), s_.root, s_.me); }   // before anything slow: the exe must be whole when the next launch comes
        // Everything is saved. If the engine is busy (compiling ad filters), don't keep the next launch waiting for it.
        std::thread([] { Sleep(1500); note("times", L"the page engine was still busy after 1500 ms: ended without it"); TerminateProcess(GetCurrentProcess(), 0); }).detach();
        ext_.release(); dropSpare(); for (auto& t : tabs_) dropView(t); s_.room.close(); engine_.drop(); if (s_.quitting) for (size_t i = 0; i < s_.windows.size(); i++) if (s_.windows[i].get() != this) DestroyWindow(s_.windows[i]->h_); DestroyWindow(h); return 0;
    case WM_QUERYENDSESSION: s_.saveAll(); logGoodbye(); return TRUE;
    case WM_DESTROY: PostMessageW(s_.hub, kWindowGone, 0, (LPARAM)this); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
