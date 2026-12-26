#include "browser/extensions.h"
#include "browser/address.h"
#include "browser/crx.h"
#include "common/log.h"
#include "net/http.h"
#include "common/text.h"
#include "ui/theme.h"
#include <bcrypt.h>
#include <shellapi.h>
#include <shlobj.h>
#include <urlmon.h>
#include <wininet.h>
#include <algorithm>
#include <cmath>
#include <thread>
static void wipe(std::wstring p);
static void listFiles(const std::wstring& dir, const std::wstring& rel, std::map<std::wstring, ULONGLONG>& out);

// The tab a page is in. Every WebView2 is its own one-tab window to extensions, so "the current
// tab" is found by address, the most recently used first.
static const wchar_t* kFindTab =
    L"(async(q,u)=>{const all=await q({});const same=all.filter(t=>t.url===u||t.pendingUrl===u);"
    L"return (same.length?same:all.filter(t=>!t.url||!t.url.startsWith('chrome-extension://'+chrome.runtime.id))).sort((a,b)=>(b.lastAccessed||0)-(a.lastAccessed||0))[0]})";

void Extensions::load(const std::wstring& data) {
    data_ = data; std::string s; list_.clear(); makeBridge(); loadHow();
    if (!readFile(data_ + L"\\extensions.txt", s)) return;
    for (auto& line : split(toWide(s), L'\n')) {
        auto f = split(line, L'\t'); if (f.size() < 3) continue;
        Extension e; e.missing = !describe(f[1], e); e.id = f[0]; e.folder = f[1]; e.enabled = f[2] != L"off"; e.pinned = f.size() < 4 || f[3] != L"loose"; if (e.missing) e.name = f[1]; else if (e.enabled) { if (e.id == kBlocker) { dress(e.folder, e.stale); describe(f[1], e); e.id = f[0]; e.enabled = true; e.pinned = f.size() < 4 || f[3] != L"loose"; } else prepare(e.folder, e.stale); }
        list_.push_back(std::move(e));
    }
}
// The same files under another name, without copying a byte. What the engine makes for itself (_metadata) stays behind.
static bool linkTree(const std::wstring& from, const std::wstring& to) {
    std::map<std::wstring, ULONGLONG> files; listFiles(from, L"", files); if (files.empty()) return false; std::wstring last;
    for (auto& [n, t] : files) { if (startsWith(n, L"\\_metadata\\")) continue; auto at = to + n, dir = at.substr(0, at.find_last_of(L'\\')); if (dir != last) { SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); last = dir; } if (!CreateHardLinkW(at.c_str(), (from + n).c_str(), nullptr) && !CopyFileW((from + n).c_str(), at.c_str(), TRUE)) return false; } return true;
}
// Leaves out the lists that are off. The names here belong to the copy alone: each file is let go of before it is written, or the shared one would change too.
static void trimLists(const std::wstring& folder, const std::vector<std::wstring>& keep) {
    auto wanted = [&](const Json& r) { return std::find(keep.begin(), keep.end(), r[L"id"].text) != keep.end(); }; auto path = folder + L"\\manifest.json", about = folder + L"\\rulesets\\ruleset-details.json"; std::string a, b; Json m, d;
    if (keep.empty() || !readFile(path, a) || !Json::parse(a, m) || !readFile(about, b) || !Json::parse(b, d) || d.kind != Json::Array) return; auto& all = m.fields[L"declarative_net_request"].fields[L"rule_resources"].items; std::vector<std::wstring> off; for (auto& r : all) if (!wanted(r)) off.push_back(r[L"path"].text);
    std::erase_if(all, [&](auto& r) { return !wanted(r); }); std::erase_if(d.items, [&](auto& r) { return !wanted(r); }); if (all.empty()) return; if (!DeleteFileW(path.c_str()) || !DeleteFileW(about.c_str())) return; writeFile(path, toUtf8(jsonText(m))); writeFile(about, toUtf8(jsonText(d)));
    for (auto p : off) { for (auto& c : p) if (c == L'/') c = L'\\'; DeleteFileW((folder + (p.empty() || p[0] != L'\\' ? L"\\" : L"") + p).c_str()); }
}
// The other set has these ready to run. Only one that asks for a click per site needs a copy of its own, since that rewrites its manifest.
Extension Extensions::lentOne(const Extensions& from, const Extension& e) {
    auto a = from.how(e); Extension o = e; o.live.Reset(); o.badge.clear(); o.trouble.clear(); o.enabled = true; o.stale = false; o.lent = e.id == kBlocker || a.mode != SiteAccess::Clicked; if (o.lent) { auto at = e.id == kBlocker ? e.folder : from.runFolder(e.folder); std::string m; Json j; o.folder = readFile(at + L"\\manifest.json", m) && Json::parse(m, j) && !j[L"key"].text.empty() && linkTree(at, data_ + L"\\Extensions\\" + e.id) ? data_ + L"\\Extensions\\" + e.id : at; if (e.id == kBlocker && o.folder != at) trimLists(o.folder, onlyLists); } how_[lower(o.folder)] = a; return o;
}
void Extensions::borrow(const std::wstring& data, const Extensions& from, const std::vector<std::wstring>& ids) {
    lent_ = true; data_ = data; list_.clear(); how_.clear(); bridge_ = from.bridge_; bridgeUrl_ = from.bridgeUrl_; askFirst_ = from.askFirst_; for (auto& e : from.list_) if (e.enabled && !e.missing && std::find(ids.begin(), ids.end(), e.id) != ids.end()) list_.push_back(lentOne(from, e));
}
void Extensions::lend(const Extensions& from, const std::wstring& id) { int i = from.find(id); if (i < 0 || find(id) >= 0 || !profile_) return; list_.push_back(lentOne(from, from.list_[i])); addLive(std::wstring(list_.back().folder), false); if (changed) changed(); }
void Extensions::giveBack(int i) { if (i < 0 || i >= (int)list_.size()) return; if (list_[i].live) list_[i].live->Remove(Callback<ICoreWebView2BrowserExtensionRemoveCompletedHandler>([](HRESULT) { return S_OK; }).Get()); list_.erase(list_.begin() + i); if (changed) changed(); }
void Extensions::save() {
    if (lent_) return;
    std::wstring s; for (auto& e : list_) s += e.id + L"\t" + e.folder + L"\t" + (e.enabled ? L"on" : L"off") + (e.pinned ? L"" : L"\tloose") + L"\n";
    writeFile(data_ + L"\\extensions.txt", toUtf8(s));
}
// Which sites each may work on. By folder: an extension without a key has another ID in another place.
void Extensions::loadHow() {
    std::string t; Json j; how_.clear(); if (!readFile(data_ + L"\\extension-access.json", t) || !Json::parse(t, j)) return;
    for (auto& [k, v] : j.fields) { SiteAccess a; a.mode = (SiteAccess::Mode)std::clamp((int)v[L"mode"].number, 0, 2); for (auto& s : v[L"sites"].items) a.sites.push_back(s.text); a.files = v[L"files"].kind != Json::Bool || v[L"files"].flag; a.guest = v[L"guest"].flag; a.priv = v[L"private"].flag; a.key = v[L"key"].text; how_[k] = a; }
}
void Extensions::saveHow() {
    if (lent_) return;
    std::wstring o = L"{"; auto yes = [](bool b) { return b ? L"true" : L"false"; }; for (auto& [k, a] : how_) { o += (o.size() > 1 ? L"," : L"") + jsonQuote(k) + L":{\"mode\":" + std::to_wstring((int)a.mode) + L",\"sites\":["; for (size_t i = 0; i < a.sites.size(); i++) o += (i ? L"," : L"") + jsonQuote(a.sites[i]); o += L"],\"files\":" + std::wstring(yes(a.files)) + L",\"guest\":" + yes(a.guest) + L",\"private\":" + yes(a.priv) + L",\"key\":" + jsonQuote(a.key) + L"}"; } writeFile(data_ + L"\\extension-access.json", toUtf8(o + L"}"));
}
void Extensions::allow(int i, const SiteAccess& a) {
    if (i < 0 || i >= (int)list_.size() || list_[i].id == kBlocker) return; auto folder = list_[i].folder; auto& now = how_[lower(folder)]; bool other = now.mode != a.mode || now.files != a.files || now.now != a.now || (a.mode == SiteAccess::Sites && now.sites != a.sites); now = a; saveHow(); if (changed) changed();
    if (other && list_[i].enabled && !list_[i].missing && profile_) addLive(std::wstring(folder), false);
}
// A store extension runs from its own folder, so what its manifest asked for before Peek narrowed it is kept beside it.
static const wchar_t* const kAsked = L"\\peek-asked.json";
static void asItWas(const std::wstring& folder, Json& m) { std::string t; Json was; if (!readFile(folder + kAsked, t) || !Json::parse(t, was) || was.kind != Json::Object) return; for (auto k : { L"permissions", L"host_permissions", L"optional_host_permissions", L"content_scripts" }) if (was.fields.count(k)) m.fields[k] = was.fields[k]; else m.fields.erase(k); }

bool Extensions::describe(const std::wstring& folder, Extension& e) {
    std::string s; Json m; if (!readFile(folder + L"\\manifest.json", s) || !Json::parse(s, m)) return false; asItWas(folder, m); e.asks = asksFor(m);
    e.folder = folder;
    Json words; std::string w;
    if (!m[L"default_locale"].text.empty() && readFile(folder + L"\\_locales\\" + m[L"default_locale"].text + L"\\messages.json", w)) Json::parse(w, words);
    auto say = [&](const std::wstring& t) {
        if (!startsWith(t, L"__MSG_") || t.size() < 9) return t;
        std::wstring k = lower(t.substr(6, t.size() - 8)); for (auto& [n, v] : words.fields) if (lower(n) == k) return v[L"message"].text; return t; };
    e.name = say(m[L"name"].text); e.version = m[L"version"].text; e.about = say(m[L"description"].text);
    auto& act = m[L"action"].kind ? m[L"action"] : m[L"browser_action"];
    e.button = act.kind == Json::Object; e.popup = act[L"default_popup"].text;
    e.options = m[L"options_ui"][L"page"].text; if (e.options.empty()) e.options = m[L"options_page"].text;
    auto& keys = m[L"commands"][L"_execute_action"][L"suggested_key"]; e.shortcut = keys[L"windows"].text.empty() ? keys[L"default"].text : keys[L"windows"].text;
    bool everywhere = false; std::wstring hosts; int count = 0; e.tabCapture = false;
    auto host = [&](const std::wstring& p) { if (p == L"<all_urls>" || p.find(L"://*/") != std::wstring::npos) everywhere = true; else if (p.find(L"://") != std::wstring::npos && count++ < 3) hosts += (hosts.empty() ? L"" : L", ") + p.substr(p.find(L"://") + 3, p.find(L'/', p.find(L"://") + 3) - p.find(L"://") - 3); };
    for (auto& p : m[L"permissions"].items) { if (p.text == L"tabCapture") e.tabCapture = true; host(p.text); }
    for (auto& p : m[L"host_permissions"].items) host(p.text);
    for (auto& c : m[L"content_scripts"].items) for (auto& p : c[L"matches"].items) host(p.text);
    e.access = everywhere ? L"It can read and change your data on every site." : count ? L"It can read and change your data on " + hosts + (count > 3 ? L" and others." : L".") : L"It asks for no access to sites.";
    int best = 0; std::wstring file;
    for (auto* set : { &act[L"default_icon"], &m[L"icons"] }) { for (auto& [n, v] : set->fields) { int k = _wtoi(n.c_str()); if (!best || (best < 32 ? k > best : k >= 32 && k < best)) { best = k; file = v.text; } } if (file.empty() && !set->text.empty()) file = set->text; if (!file.empty()) break; }
    if (!file.empty()) { while (!file.empty() && file[0] == L'/') file.erase(0, 1); e.iconFile = folder + L"\\" + file; e.icon = loadPicture(e.iconFile); }
    return true;
}
std::wstring Extensions::clickless() const { for (auto& e : list_) if (e.tabCapture && e.enabled && !e.missing) return e.id; return L""; }
std::vector<int> Extensions::buttons() const { std::vector<int> r; for (int i = 0; i < (int)list_.size(); i++) if (list_[i].button && list_[i].enabled && !list_[i].missing) r.push_back(i); return r; }

void Extensions::attach(HWND owner, Engine* engine, ICoreWebView2* view) {
    owner_ = owner; engine_ = engine; ComPtr<ICoreWebView2_13> v; ComPtr<ICoreWebView2Profile> p;
    if (FAILED(view->QueryInterface(IID_PPV_ARGS(&v))) || FAILED(v->get_Profile(&p)) || FAILED(p.As(&profile_))) return;
    profile_->GetBrowserExtensions(Callback<ICoreWebView2ProfileGetBrowserExtensionsCompletedHandler>([this](HRESULT, ICoreWebView2BrowserExtensionList* l) {
        UINT n = 0; if (l) l->get_Count(&n);
        for (UINT i = 0; i < n; i++) { ComPtr<ICoreWebView2BrowserExtension> x; CoText id; l->GetValueAtIndex(i, &x); x->get_Id(&id); for (auto& e : list_) if (e.id == id.str()) e.live = x; }
        for (auto& e : list_) if ((!e.live || e.stale) && !e.missing && e.enabled) { e.stale = false; addLive(std::wstring(e.folder), false); }
        if (blocking() && blockerReady) { bool here = false; for (auto& e : list_) here = here || (e.id == kBlocker && e.live && !e.stale); if (here) blockerReady(false); }
        return S_OK; }).Get());
}
void Extensions::add(const std::wstring& folder, bool announce) {
    Extension e; if (!describe(folder, e)) { if (say) say(L"No extension found in that folder."); return; }
    if (profile_) addLive(folder, announce);
}
void Extensions::nextLoad() { loading_ = false; if (loads_.empty()) return; auto f = std::move(loads_.front()); loads_.erase(loads_.begin()); f(); }
// One at a time.
void Extensions::addLive(const std::wstring& folder, bool announce, int tries) {
    if (!profile_) return;
    if (loading_) { loads_.push_back([=, this] { addLive(folder, announce, tries); }); return; }
    loading_ = true; bool fresh; std::wstring run = folder; if (std::any_of(list_.begin(), list_.end(), [&](auto& e) { return e.lent && e.folder == folder; })) { } else if (folder.find(kBlocker) != std::wstring::npos) dress(folder, fresh); else if (prepare(folder, fresh)) run = runFolder(folder);
    HRESULT hr = profile_->AddBrowserExtension(run.c_str(), Callback<ICoreWebView2ProfileAddBrowserExtensionCompletedHandler>([this, folder, announce, tries](HRESULT h, ICoreWebView2BrowserExtension* x) {
        nextLoad(); { wchar_t c[60]; swprintf_s(c, L" try %d (%08lX)", tries + 1, (unsigned long)h); logLine(FAILED(h) ? Level::Warn : Level::Info, "extension", L"load " + logUrl(L"file://" + folder.substr(folder.find_last_of(L'\\'))) + c); }
        if (FAILED(h) || !x) {
            if (tries < 3) after(700, [=, this] { addLive(folder, announce, tries + 1); });
            else if (say) { wchar_t code[16]; swprintf_s(code, L" (%08lX)", (unsigned long)h); for (auto& e : list_) if (lower(e.folder) == lower(folder)) e.trouble = L"The engine refused it" + std::wstring(code); say(L"That extension couldn't be added." + std::wstring(code)); }
            return S_OK; }
        Extension e; describe(folder, e); CoText id; x->get_Id(&id); e.id = id.str(); e.live = x; if (int k = find(e.id); k >= 0) { e.lent = list_[k].lent; if (lent_) { e.icon = list_[k].icon; e.name = list_[k].name; } } std::wstring before = clickless();
        // One folder is one extension. Without a "key" its ID comes from where it runs, so an older entry may carry another ID.
        for (size_t k = 0; k < list_.size(); k++) if (list_[k].id != e.id && lower(list_[k].folder) == lower(folder)) { if (list_[k].live) list_[k].live->Remove(Callback<ICoreWebView2BrowserExtensionRemoveCompletedHandler>([](HRESULT) { return S_OK; }).Get()); list_.erase(list_.begin() + k--); }
        auto it = std::find_if(list_.begin(), list_.end(), [&](auto& o) { return o.id == e.id; });
        bool engine = e.id == kBlocker, firstBlocker = engine && it == list_.end(); std::wstring name = e.name; e.pinned = it == list_.end() ? e.id == kBlocker || e.id == kRedDot : it->pinned; if (it == list_.end()) list_.push_back(std::move(e)); else *it = std::move(e);   // a new one starts in the list, like in Chrome
        save(); if (changed) changed(); if (then_ && thenFor_ == lower(folder)) { auto f = std::move(then_); then_ = {}; after(250, f); } if (engine && blockerReady) blockerReady(firstBlocker);
        if (announce && say) say(clickless() != before ? name + L" added. Restart Peek so it can capture tab sound." : name + L" added.");
        return S_OK; }).Get());
    if (FAILED(hr)) nextLoad();
}
void Extensions::keepInBar(int i, bool on) { if (i < 0 || i >= (int)list_.size()) return; list_[i].pinned = on; save(); if (changed) changed(); }
void Extensions::askFirst(bool on) {   // the bridge carries this, so each extension is prepared and loaded again
    if (askFirst_ == on) return; askFirst_ = on; if (list_.empty()) return; makeBridge(); for (int i = 0; i < (int)list_.size(); i++) if (list_[i].enabled && !list_[i].missing && list_[i].id != kBlocker) addLive(std::wstring(list_[i].folder), false);
}
void Extensions::saveTo(const std::wstring& folder) { if (profile_ && !folder.empty()) profile_->put_DefaultDownloadFolderPath(folder.c_str()); }
void Extensions::remove(int i) {
    if (i < 0 || i >= (int)list_.size()) return;
    auto x = list_[i].live; wipe(fromStore(list_[i]) ? list_[i].folder : runFolder(list_[i].folder)); list_.erase(list_.begin() + i); save(); if (changed) changed();
    if (x) x->Remove(Callback<ICoreWebView2BrowserExtensionRemoveCompletedHandler>([](HRESULT) { return S_OK; }).Get());
}
void Extensions::enable(int i, bool on) {
    if (i < 0 || i >= (int)list_.size()) return;
    auto& e = list_[i]; e.enabled = on; save(); if (changed) changed();
    if (e.live) e.live->Enable(on, Callback<ICoreWebView2BrowserExtensionEnableCompletedHandler>([](HRESULT) { return S_OK; }).Get());
    else if (on && !e.missing && profile_) addLive(std::wstring(e.folder), false);
}
void Extensions::after(UINT ms, std::function<void()> f) {
    auto* p = new std::function<void()>(std::move(f));
    SetTimer(owner_, (UINT_PTR)p, ms, [](HWND h, UINT, UINT_PTR k, DWORD) { KillTimer(h, k); std::unique_ptr<std::function<void()>> g((std::function<void()>*)k); (*g)(); });
}
// Runs a script inside an extension's background worker, waking it first when asked.
void Extensions::inWorker(ICoreWebView2* page, std::wstring id, std::wstring script, bool wakeIt, std::function<void(const std::wstring&)> done, int tries) {
    ComPtr<ICoreWebView2> v = page;
    Engine::cdp(page, L"", L"Target.getTargets", L"{}", [=, this](bool ok, const std::wstring& j) {
        Json r; std::wstring target; if (ok) Json::parse(toUtf8(j), r);
        for (auto& t : r[L"targetInfos"].items) if ((t[L"type"].text == L"service_worker" || t[L"type"].text == L"background_page") && startsWith(t[L"url"].text, L"chrome-extension://" + id + L"/")) { target = t[L"targetId"].text; if (t[L"type"].text == L"service_worker") break; }
        if (target.empty()) {
            if (!wakeIt || tries > 25) { if (done) done(L""); return; }
            if (tries % 6 == 0) wake(id);   // more than once: at launch the extension may not be loaded yet
            after(150, [=, this] { inWorker(v.Get(), id, script, wakeIt, done, tries + 1); });
            return;
        }
        Engine::cdp(v.Get(), L"", L"Target.attachToTarget", L"{\"flatten\":true,\"targetId\":" + jsonQuote(target) + L"}", [=](bool, const std::wstring& a) {
            Json s; Json::parse(toUtf8(a), s); std::wstring session = s[L"sessionId"].text; if (session.empty()) { if (done) done(L""); return; }
            Engine::cdp(v.Get(), session, L"Runtime.evaluate", L"{\"awaitPromise\":true,\"returnByValue\":true,\"userGesture\":true,\"expression\":" + jsonQuote(script) + L"}", [=](bool, const std::wstring& o) {
                // Staying attached would keep the worker awake for good.
                Engine::cdp(v.Get(), L"", L"Target.detachFromTarget", L"{\"sessionId\":" + jsonQuote(session) + L"}");
                Json e; Json::parse(toUtf8(o), e); if (done) done(e[L"result"][L"value"].text);
            });
        });
    });
}
// An idle worker has no target. Connecting to it from one of its own pages starts it.
void Extensions::wake(const std::wstring& id) {
    auto run = [this, id] {
        ComPtr<ICoreWebView2> v; waker_->get_CoreWebView2(&v); auto token = std::make_shared<EventRegistrationToken>();
        v->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([token](ICoreWebView2* s, ICoreWebView2NavigationCompletedEventArgs*) {
            s->remove_NavigationCompleted(*token); s->ExecuteScript(L"try{chrome.runtime.connect({name:'peek-wake'}).disconnect()}catch(e){}", nullptr); return S_OK; }).Get(), token.get());
        v->Navigate((L"chrome-extension://" + id + L"/manifest.json").c_str());
    };
    wakerUsed_ = GetTickCount64(); if (waker_) { run(); return; }
    engine_->createView(owner_, [this, run](HRESULT, ICoreWebView2Controller* c) { if (!c) return; if (waker_) c->Close(); else { waker_ = c; c->put_IsVisible(FALSE); watch(c); } run(); });
}
int Extensions::byShortcut(UINT vk) const {
    bool c = GetKeyState(VK_CONTROL) < 0, a = GetKeyState(VK_MENU) < 0, s = GetKeyState(VK_SHIFT) < 0;
    if (!c && !a) return -1;
    for (int i : buttons()) {
        bool kc = false, ka = false, ks = false; UINT key = 0;
        for (auto& p : split(shortcutOf(list_[i]), L'+')) { if (p == L"Ctrl") kc = true; else if (p == L"Alt") ka = true; else if (p == L"Shift") ks = true; else if (p.size() == 1) key = p[0]; }
        if (key && key == vk && kc == c && ka == a && ks == s) return i;
    }
    return -1;
}
void Extensions::press(int i, HWND over, ICoreWebView2* page, const std::wstring& url, POINT at) {
    if (i < 0 || i >= (int)list_.size()) return;
    auto& e = list_[i];
    // "Only when clicked": this press lets it work on this site, so it starts again with that one site before its button does anything.
    if (auto a = how(e); a.mode == SiteAccess::Clicked && startsWith(url, L"http")) { auto h = hostOf(url); if (startsWith(h, L"www.")) h = h.substr(4); if (size_t c = h.find(L':'); c != std::wstring::npos) h = h.substr(0, c); if (!h.empty() && !a.reaches(h)) {
        a.now = h; thenFor_ = lower(e.folder); ComPtr<ICoreWebView2> v = page; auto folder = e.folder; then_ = [=, this] { if (say) say(L"It can work on " + h + L" now. Reload the page if it needs to."); for (int k = 0; k < (int)list_.size(); k++) if (list_[k].folder == folder) press(k, over, v.Get(), url, at); }; allow(i, a); return; } }
    if (!e.popup.empty()) { openPopup(over, e, url, at); return; }
    if (!page) { if (say) say(L"Open a page first."); return; }
    click(page, e.id, e.name, url, 0);
}
// onClicked only fires from a browser toolbar, which WebView2 lacks. Chromium's event objects can be dispatched directly.
void Extensions::click(ComPtr<ICoreWebView2> page, std::wstring id, std::wstring name, std::wstring url, int tries) {
    inWorker(page.Get(), id, std::wstring(L"(async()=>{const t=await ") + kFindTab + L"(chrome.tabs.query.bind(chrome.tabs)," + jsonQuote(url) + L");if(!t)return 'notab';if(!chrome.action.onClicked.hasListeners())return 'none';chrome.action.onClicked.dispatch(t);return 'ok'})()", true,
        [=, this](const std::wstring& r) {
            if (r == L"ok") note("extension", name + L" button pressed"); else logLine(Level::Warn, "extension", name + L" button: " + (r.empty() ? L"no answer" : r) + L", try " + std::to_wstring(tries + 1));
            if (r == L"ok" || !profile_) return;
            // Its worker may still be starting and not listening yet. Nothing was pressed, so trying again is safe.
            if (tries < 12) { after(200, [=, this] { click(page, id, name, url, tries + 1); }); return; }
            if (say) say(r == L"none" ? name + L" has nothing to do here." : name + L" didn't answer."); });
}
void Extensions::refreshBadges(ICoreWebView2* page, const std::wstring& url) {
    if (page) for (int i : buttons()) { std::wstring id = list_[i].id;
        inWorker(page, id, std::wstring(L"(async()=>{const t=await ") + kFindTab + L"(chrome.tabs.query.bind(chrome.tabs)," + jsonQuote(url) + L");return await chrome.action.getBadgeText(t?{tabId:t.id}:{})})()", false,
            [this, id](std::wstring b) { if (startsWith(b, L"<<")) b.clear();   // Chromium's stand-in for a blocked-request count it never tells us
                for (auto& e : list_) if (e.id == id && e.badge != b) { e.badge = b; if (changed) changed(); } }); }
}

// ---- the bridge ----
// WebView2 ignores an extension that asks for another tab, calls every tab a pop-up window and can't open one
// behind the current. This wraps those calls. It has to be there before the extension's own first line: a worker is
// often woken by the very click that wants another tab. So Peek runs its own copy of each extension, with the bridge
// loaded first (see prepare). News reaches Peek through a door on this PC only (app/ear), never as a tab (with another
// window in front the engine opened one of its own for that) and never as a request the engine should pass on (it left out
// those of background workers, so downloads went missing). The secret stops a website from steering tabs. It is kept, not remade each run: Chromium caches worker scripts.
void Extensions::makeBridge() {
    std::string s; std::wstring file = data_ + L"\\bridge.txt";
    if (!readFile(file, s) || s.size() != 32) { unsigned char b[16]; BCryptGenRandom(nullptr, b, sizeof b, BCRYPT_USE_SYSTEM_PREFERRED_RNG); s.clear(); for (auto c : b) { char h[3]; sprintf_s(h, "%02x", c); s += h; } writeFile(file, s); }
    bridgeUrl_ = L"http://127.0.0.1:" + std::to_wstring(door) + L"/" + toWide(s) + L"/";
    bridge_ = L"(()=>{if(self.__peekBridge||!self.location||location.protocol!=='chrome-extension:'||!self.chrome||!chrome.tabs||!chrome.windows)return;self.__peekBridge=1;const PEEK='" + bridgeUrl_ + L"';"
        L"const T=chrome.tabs,W=chrome.windows,up=T.update.bind(T),mk=T.create.bind(T),wu=W.update.bind(W);"
        L"const tell=(what,o,body)=>{try{fetch(PEEK+what+'?'+new URLSearchParams({...o,z:Math.random().toString(36).slice(2)}),{mode:'no-cors',cache:'no-store',...(body?{method:'POST',body}:{keepalive:true})}).catch(()=>{})}catch(e){}};"
        L"const back=(p,cb)=>{if(cb){p.then(cb,()=>cb());return}return p};const last=a=>typeof a[a.length-1]==='function'?a.pop():null;const set=(o,k,f)=>{try{o[k]=f}catch(e){}if(o[k]!==f)try{Object.defineProperty(o,k,{value:f})}catch(e){}};"
        L"set(T,'update',(...a)=>{const cb=last(a),[id,o]=typeof a[0]==='number'?a:[null,a[0]];return back((async()=>{const was=id!=null&&o&&o.active?(await T.get(id)).url:'';const t=id!=null?await up(id,o):await up(o);if(was)tell('tab',{u:was,n:o.url||''});if(o&&'muted' in o){const g=t||(id!=null?await T.get(id):null);if(g)tell('sound',{u:g.url,m:o.muted?1:0})}return t})(),cb)});"
        L"set(T,'create',(...a)=>{const cb=last(a),o=a[0]||{};return back((async()=>{if(o.active===false&&o.url)tell('behind',{u:new URL(o.url,location.href).href});const had=new Set((await T.query({})).map(t=>t.id));let t=await mk(o);for(let i=0;!t&&i<60;i++){t=(await T.query({})).find(x=>!had.has(x.id)&&!(x.url||'').startsWith('peek://home'));if(!t)await new Promise(r=>setTimeout(r,50))}return t})(),cb)});"
        L"set(W,'update',(...a)=>{const cb=last(a),[id,o]=a;return back((async()=>{const w=await wu(id,o);if(o&&o.focused){const t=(await T.query({windowId:id}))[0];if(t)tell('tab',{u:t.url,n:''})}return w})(),cb)});"
        L"const plain=w=>Array.isArray(w)?w.map(plain):w&&w.type==='popup'?{...w,type:'normal'}:w;for(const k of ['get','getAll','getCurrent','getLastFocused']){const f=W[k].bind(W);set(W,k,(...a)=>{const cb=last(a);return back(f(...a).then(plain),cb)})}"
        L"const D=chrome.downloads;if(D&&D.download){const dl=D.download.bind(D),find=D.search.bind(D),news=(id,state)=>find({id}).then(([f])=>{if(f&&f.filename)tell('saved',{p:f.filename,s:state,u:f.url.slice(0,3000),f:(f.finalUrl||'').slice(0,3000),r:(f.referrer||'').slice(0,3000)})},()=>{});"
        L"set(D,'download',(...a)=>{const cb=last(a);return back(dl(" + std::wstring(askFirst_ ? L"{...a[0],saveAs:true}" : L"a[0]") + L"),cb)});"
        L"try{D.onChanged.addListener(c=>{if(c.filename&&c.filename.current)news(c.id,'in_progress');if(c.state&&c.state.current!=='in_progress')news(c.id,c.state.current)})}catch(e){}}"
        L"if(typeof document==='undefined'&&chrome.runtime.id==='" + std::wstring(kRedDot) + L"'&&chrome.storage){const L=chrome.storage.local,N=chrome.storage.session;"
        // Which tabs it is downloading on: Peek keeps those awake. Said again when it changes, and when its worker wakes.
        L"let turn=Promise.resolve(),said='',when=0;const busy=j=>{turn=turn.then(async()=>{const o=[];for(const v of Object.values(j||{})){if(!v||!v.phase||['saved','error','cancelled','skipped'].includes(v.phase)||Date.now()-v.at>36e5)continue;const i=v.tabId??v.from;if(i==null)continue;const t=await T.get(i).catch(()=>null);if(t&&t.url)o.push({i,u:t.url,n:String(v.title||v.name||'').slice(0,200)})}const s=JSON.stringify(o);if(s!==said||(o.length&&Date.now()-when>6e5)){said=s;when=Date.now();tell('busy',{},s)}}).catch(()=>{})};N.get('jobs').then(o=>busy(o.jobs)).catch(()=>{});"
        // Once for each start of the engine: what it saved lately, in case Peek missed some of it.
        L"N.get('peekTold').then(async o=>{if(o.peekTold)return;await N.set({peekTold:1});const h=(await L.get('history')).history;if(!Array.isArray(h))return;const o2=h.slice(0,300).filter(x=>x&&x.path&&Date.now()-x.at<12096e5).map(x=>({p:x.path,d:x.folder?1:0,l:String(x.link||'').slice(0,3000),t:x.at}));if(o2.length)tell('past',{},JSON.stringify(o2))}).catch(()=>{});"
        L"chrome.storage.onChanged.addListener((c,area)=>{if(area==='session'&&c.jobs)busy(c.jobs.newValue);const n=area==='local'&&c.history&&c.history.newValue,was=(c.history&&c.history.oldValue)||[];if(!Array.isArray(n)||was.length>n.length)return;for(const h of n.slice(0,20)){if(was[0]&&h.id===was[0].id)break;if(h.path&&Date.now()-h.at<60000)tell('kept',{p:h.path,d:h.folder?1:0,l:(h.link||'').slice(0,3000)})}})}"
        L"set(chrome.runtime,'reload',()=>tell('reload',{u:chrome.runtime.id}))})()";
}
// Where an extension really runs from. Store downloads are Peek's already; a folder of the user's is copied, never edited.
std::wstring Extensions::runFolder(const std::wstring& folder) const {
    if (startsWith(lower(folder), lower(data_ + L"\\"))) return folder;
    unsigned h = 2166136261u; for (wchar_t c : lower(folder)) h = (h ^ c) * 16777619u;
    return data_ + L"\\Loaded\\" + std::to_wstring(h);
}
static void listFiles(const std::wstring& dir, const std::wstring& rel, std::map<std::wstring, ULONGLONG>& out) {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + rel + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do { std::wstring n = f.cFileName; if (n == L"." || n == L".." || n == L".git" || n == L"node_modules" || (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) listFiles(dir, rel + L"\\" + n, out); else out[rel + L"\\" + n] = ((ULONGLONG)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime) ^ f.nFileSizeLow; } while (FindNextFileW(h, &f));
    FindClose(h);
}
// The blocking engine is uBlock Origin Lite, as its maker publishes it. Peek gives it Peek's name and adds a counter;
// the panel, the levels and the settings are Peek's own (app/shield).
void Extensions::dress(const std::wstring& folder, bool& fresh) {
    static const char* const kCounter = R"JS(// Added by Peek: counts what was blocked, for the shield's panel. Everything stays on this PC.
const own=chrome.runtime.getURL(''),S=chrome.storage;let T={},D={},timer=0;
const day=()=>{const d=new Date;return d.getFullYear()+'-'+String(d.getMonth()+1).padStart(2,'0')+'-'+String(d.getDate()).padStart(2,'0')};
const ready=Promise.all([S.session.get('peekTabs'),S.local.get('peekDays')]).then(([a,b])=>{T=a.peekTabs||{};D=b.peekDays||{}});
const save=()=>{if(!timer)timer=setTimeout(()=>{timer=0;const k=Object.keys(D).sort();while(k.length>62)delete D[k.shift()];S.session.set({peekTabs:T});S.local.set({peekDays:D})},400)};
const hit=d=>ready.then(()=>{let h='';try{h=new URL(d.url).hostname}catch{}if(d.tabId>=0){const t=T[d.tabId]||(T[d.tabId]={u:'',n:0,by:{}});t.n++;if(h&&(t.by[h]||Object.keys(t.by).length<200))t.by[h]=(t.by[h]||0)+1}const k=day();D[k]=(D[k]||0)+1;save()});
const page=d=>ready.then(()=>{T[d.tabId]={u:d.redirectUrl||d.url,n:0,by:{}};save()}),all={urls:['<all_urls>']},main={urls:['<all_urls>'],types:['main_frame']};
chrome.webRequest.onBeforeRequest.addListener(page,main);
chrome.webRequest.onErrorOccurred.addListener(d=>{if(d.error==='net::ERR_BLOCKED_BY_CLIENT')hit(d)},all);
chrome.webRequest.onBeforeRedirect.addListener(d=>{if(d.type==='main_frame')page(d);else if(d.redirectUrl.startsWith(own)||d.redirectUrl.startsWith('data:'))hit(d)},all);
chrome.tabs.onRemoved.addListener(id=>ready.then(()=>{delete T[id];save()}));
)JS";
    fresh = false; std::string stamp = "shield 1 " + std::to_string(strlen(kCounter)), old, text; if (readFile(folder + L"\\peek-stamp.txt", old) && old == stamp) return; Json m; if (!readFile(folder + L"\\manifest.json", text) || !Json::parse(text, m)) return;
    auto word = [](const wchar_t* t) { Json j; j.kind = Json::String; j.text = t; return j; }; auto& perms = m.fields[L"permissions"].items; for (auto p : { L"webRequest", L"tabs" }) if (std::none_of(perms.begin(), perms.end(), [&](auto& x) { return x.text == p; })) perms.push_back(word(p));
    m.fields[L"name"] = word(L"Peek Shield"); m.fields[L"short_name"] = word(L"Peek Shield"); m.fields[L"description"] = word(L"Blocks ads and trackers. Built on uBlock Origin Lite by Raymond Hill (GPL-3.0)."); m.fields[L"background"].fields[L"service_worker"] = word(L"/js/peek-worker.js");
    writeFile(folder + L"\\js\\peek-shield.js", kCounter); writeFile(folder + L"\\js\\peek-worker.js", "import './peek-shield.js';\nimport './background.js';\n");
    if (HRSRC k = FindResourceW(nullptr, MAKEINTRESOURCEW(22), RT_RCDATA)) { std::string png((const char*)LockResource(LoadResource(nullptr, k)), SizeofResource(nullptr, k)); for (auto n : { L"16", L"32", L"64", L"128" }) writeFile(folder + L"\\img\\icon_" + n + L".png", png); }
    writeFile(folder + L"\\manifest.json", toUtf8(jsonText(m))); writeFile(folder + L"\\peek-stamp.txt", stamp); fresh = true;
}
// Brings the copy up to date and puts the bridge in front of its worker. `fresh`: the engine must load it again.
bool Extensions::prepare(const std::wstring& folder, bool& fresh) {
    std::wstring run = runFolder(folder), stampFile = run + L"\\peek-stamp.txt"; std::map<std::wstring, ULONGLONG> files; fresh = false;
    if (run != folder) listFiles(folder, L"", files); else files[L"\\manifest.json"] = 0;
    std::string manifest, old; Json m; if (!readFile(folder + L"\\manifest.json", manifest)) return false;
    ULONGLONG sum = 1469598103934665603ull; auto mix = [&](ULONGLONG v) { sum = (sum ^ v) * 1099511628211ull; }; for (auto& [n, t] : files) { for (wchar_t c : n) mix(c); mix(t); } for (wchar_t c : bridge_) mix(c);
    SiteAccess a; if (auto h = how_.find(lower(folder)); h != how_.end()) a = h->second; if (a.narrow()) { mix(a.mode * 2 + a.files); for (wchar_t c : a.now) mix(c); if (a.mode == SiteAccess::Sites) for (auto& x : a.sites) { mix(7); for (wchar_t c : x) mix(c); } }
    std::string stamp = std::to_string(sum); if (readFile(stampFile, old) && old == stamp) return true;
    if (run != folder) {
        wipe(run); SHCreateDirectoryExW(nullptr, run.c_str(), nullptr);
        for (auto& [n, t] : files) { std::wstring to = run + n; SHCreateDirectoryExW(nullptr, to.substr(0, to.find_last_of(L'\\')).c_str(), nullptr); if (!CopyFileW((folder + n).c_str(), to.c_str(), FALSE)) return false; SetFileAttributesW(to.c_str(), FILE_ATTRIBUTE_NORMAL); }
    }
    if (!Json::parse(manifest, m)) return false;
    if (run == folder && (a.narrow() || GetFileAttributesW((run + kAsked).c_str()) != INVALID_FILE_ATTRIBUTES)) {
        if (GetFileAttributesW((run + kAsked).c_str()) == INVALID_FILE_ATTRIBUTES) { Json keep; keep.kind = Json::Object; for (auto k : { L"permissions", L"host_permissions", L"optional_host_permissions", L"content_scripts" }) if (m.fields.count(k)) keep.fields[k] = m.fields[k]; if (!writeFile(run + kAsked, toUtf8(jsonText(keep)))) return false; }
        asItWas(run, m); }
    const bool narrowed = run != folder && GetFileAttributesW((folder + kAsked).c_str()) != INVALID_FILE_ATTRIBUTES; if (narrowed) asItWas(folder, m);   // a copy of one that was narrowed in place starts from what it first asked for
    limitManifest(m, a); if (a.narrow() || narrowed || run == folder) writeFile(run + L"\\manifest.json", toUtf8(jsonText(m)));
    std::wstring worker = m[L"background"][L"service_worker"].text; while (startsWith(worker, L"/") || startsWith(worker, L"./")) worker.erase(0, worker[0] == L'/' ? 1 : 2);
    if (!worker.empty() && worker.find(L"peek-worker.js") == std::wstring::npos) {
        // Beside the original, so a classic worker's relative importScripts still resolve.
        size_t cut = worker.rfind(L'/'); std::wstring dir = cut == std::wstring::npos ? L"" : worker.substr(0, cut + 1), name = worker.substr(dir.size()), wdir = run + L"\\" + dir; std::replace(wdir.begin(), wdir.end(), L'/', L'\\');
        bool module = m[L"background"][L"type"].text == L"module"; auto q = [](const std::wstring& s) { return jsonQuote(s); };
        writeFile(wdir + L"peek-bridge.js", toUtf8(bridge_)); writeFile(wdir + L"peek-worker.js", toUtf8(module ? L"import './peek-bridge.js';\nimport " + q(L"./" + name) + L";\n" : L"importScripts('peek-bridge.js', " + q(name) + L");\n"));
        m.fields[L"background"].fields[L"service_worker"].text = dir + L"peek-worker.js"; writeFile(run + L"\\manifest.json", toUtf8(jsonText(m)));
    }
    else if (size_t cut = worker.rfind(L"peek-worker.js"); cut != std::wstring::npos) { auto at = run + L"\\" + worker.substr(0, cut); std::replace(at.begin(), at.end(), L'/', L'\\'); writeFile(at + L"peek-bridge.js", toUtf8(bridge_)); }   // prepared before, in place: only the bridge is newer
    writeFile(stampFile, stamp); fresh = true; return true;
}

// ---- popup ----
namespace {
struct Popup { HWND h = nullptr; ComPtr<ICoreWebView2Controller> c; POINT at{}; } popup;
void shut() { if (!popup.h) return; HWND h = popup.h; auto c = popup.c; popup = {}; if (c) c->Close(); DestroyWindow(h); }
LRESULT CALLBACK popupProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ACTIVATE && LOWORD(w) == WA_INACTIVE && h == popup.h) { PostMessageW(h, WM_CLOSE, 0, 0); return 0; }
    if (m == WM_CLOSE) { if (h == popup.h) shut(); return 0; }
    if (m == WM_SETFOCUS && popup.c) { popup.c->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); return 0; }
    return DefWindowProcW(h, m, w, l);
}
void place(float w, float h) {
    if (!popup.h) return;
    float s = scaleOf(popup.h); w = std::clamp(w, 25.f, 800.f); h = std::clamp(h, 25.f, 600.f); int pw = (int)ceil(w * s), ph = (int)ceil(h * s);
    MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromPoint(popup.at, MONITOR_DEFAULTTONEAREST), &mi);
    int x = std::clamp((int)popup.at.x - pw, (int)mi.rcWork.left, (std::max)((int)mi.rcWork.left, (int)mi.rcWork.right - pw));
    SetWindowPos(popup.h, nullptr, x, popup.at.y, pw, ph, SWP_NOZORDER | SWP_NOACTIVATE); popup.c->put_Bounds({ 0, 0, pw, ph });
}
}
void Extensions::closePopup() { shut(); }
static long long gTurn = 0;   // never the same twice, also after private tabs started over
void Extensions::idle() { if (waker_ && !busy_ && GetTickCount64() - wakerUsed_ > 5000) { waker_->Close(); waker_.Reset(); } }
void Extensions::release() { shut(); queue_.clear(); busy_ = false; turn_ = ++gTurn; broke_ = nullptr; if (waker_) waker_->Close(); waker_.Reset(); for (auto& e : list_) e.live.Reset(); profile_.Reset(); }
void Extensions::openPopup(HWND over, const Extension& e, const std::wstring& url, POINT at) {
    static bool once = [] { WNDCLASSW w{}; w.lpszClassName = L"PeekPopup"; w.lpfnWndProc = popupProc; w.hInstance = GetModuleHandleW(nullptr); w.style = CS_DROPSHADOW; w.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); return RegisterClassW(&w) != 0; }(); (void)once;
    shut(); popup.at = at; HWND h = popup.h = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekPopup", e.name.c_str(), WS_POPUP, at.x - 40, at.y, 40, 25, over, nullptr, GetModuleHandleW(nullptr), nullptr);
    darkFrame(h); ShowWindow(h, SW_SHOW); SetForegroundWindow(h);
    std::wstring page = L"chrome-extension://" + e.id + L"/" + e.popup;
    // The popup must see the page as the current tab, and report the size it wants.
    std::wstring shim = std::wstring(L"(()=>{if(location.protocol!=='chrome-extension:'||!window.chrome||!chrome.tabs)return;const q=chrome.tabs.query.bind(chrome.tabs),find=") + kFindTab + L",u=" + jsonQuote(url) +
        L";const f=(o,cb)=>{const p=o&&o.active&&(o.currentWindow||o.lastFocusedWindow||o.windowId!==undefined)?find(q,u).then(t=>t?[t]:[]):q(o);if(typeof cb==='function'){p.then(cb);return}return p};try{chrome.tabs.query=f}catch(e){}if(chrome.tabs.query!==f)Object.defineProperty(chrome.tabs,'query',{value:f});"
        L"let lw=0,lh=0;const size=()=>{const d=document.documentElement,b=document.body;if(!b)return;const k=d.style.width;d.style.width='max-content';const s=getComputedStyle(b),r=b.getBoundingClientRect();const w=Math.ceil(r.width+parseFloat(s.marginLeft)+parseFloat(s.marginRight));d.style.width=k;const h=Math.ceil(Math.max(b.scrollHeight,r.height)+parseFloat(s.marginTop)+parseFloat(s.marginBottom));if(w!==lw||h!==lh){lw=w;lh=h;window.chrome.webview.postMessage('size '+w+' '+h)}};"
        L"addEventListener('DOMContentLoaded',()=>{size();new ResizeObserver(size).observe(document.body);new MutationObserver(size).observe(document.body,{subtree:true,childList:true,attributes:true})});addEventListener('load',size)})()";
    engine_->createView(h, [this, h, page, shim](HRESULT, ICoreWebView2Controller* c) {
        if (!c) return; if (popup.h != h) { c->Close(); return; }
        popup.c = c; ComPtr<ICoreWebView2> v; c->get_CoreWebView2(&v); c->put_Bounds({ 0, 0, 40, 25 });
        v->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([h](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) { CoText t; if (popup.h == h && SUCCEEDED(a->TryGetWebMessageAsString(&t))) { float w = 0, k = 0; if (swscanf_s(t.str().c_str(), L"size %f %f", &w, &k) == 2) place(w, k); } return S_OK; }).Get(), nullptr);
        v->add_WindowCloseRequested(Callback<ICoreWebView2WindowCloseRequestedEventHandler>([h](ICoreWebView2*, IUnknown*) { PostMessageW(h, WM_CLOSE, 0, 0); return S_OK; }).Get(), nullptr);
        v->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>([this, h](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* a) { CoText u; a->get_Uri(&u); a->put_Handled(TRUE); if (open) open(u.str()); PostMessageW(h, WM_CLOSE, 0, 0); return S_OK; }).Get(), nullptr);
        c->add_AcceleratorKeyPressed(Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>([h](ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* a) { UINT k; a->get_VirtualKey(&k); if (k == VK_ESCAPE) { a->put_Handled(TRUE); PostMessageW(h, WM_CLOSE, 0, 0); } return S_OK; }).Get(), nullptr);
        ComPtr<ICoreWebView2> keep = v;
        v->AddScriptToExecuteOnDocumentCreated(shim.c_str(), Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([keep, page](HRESULT, LPCWSTR) { keep->Navigate(page.c_str()); return S_OK; }).Get());
        c->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    });
}

// ---- talking to an extension from one of its own pages ----
void Extensions::helper(std::function<void(ICoreWebView2*)> f) {
    wakerUsed_ = GetTickCount64();
    if (waker_) { ComPtr<ICoreWebView2> v; waker_->get_CoreWebView2(&v); f(v.Get()); return; }
    engine_->createView(owner_, [this, f](HRESULT, ICoreWebView2Controller* c) { if (!c) return; if (waker_) c->Close(); else { waker_ = c; c->put_IsVisible(FALSE); watch(c); } ComPtr<ICoreWebView2> v; waker_->get_CoreWebView2(&v); f(v.Get()); });
}
// Its process stops now and then (seen in version 159, mostly right after an extension was loaded). Then a new one takes over, and the order that was under way goes again.
void Extensions::watch(ICoreWebView2Controller* c) {
    ComPtr<ICoreWebView2> v; if (FAILED(c->get_CoreWebView2(&v)) || !v) return;
    v->add_ProcessFailed(Callback<ICoreWebView2ProcessFailedEventHandler>([this, c](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs* a) {
        COREWEBVIEW2_PROCESS_FAILED_KIND k{}; a->get_ProcessFailedKind(&k); if (k != COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED || waker_.Get() != c) return S_OK; logLine(Level::Warn, "extension", L"the page that talks to extensions stopped; a new one takes over");
        after(1, [this, c] { if (waker_.Get() != c) return; waker_->Close(); waker_.Reset(); if (broke_) { auto f = std::move(broke_); broke_ = nullptr; f(true); } }); return S_OK; }).Get(), nullptr);
}
// One at a time: they share the hidden page.
void Extensions::message(const std::wstring& id, const std::wstring& expression, std::function<void(const Json&)> done) {
    if (!profile_) return;
    queue_.push_back([=, this] {
        auto next = [this, done](const Json& r) { if (!profile_) return; if (done) done(r); if (!queue_.empty()) queue_.erase(queue_.begin()); if (queue_.empty()) busy_ = false; else queue_.front()(); };
        const auto turn = turn_ = ++gTurn; const bool again = id == kBlocker && !retried_; retried_ = false; auto over = [this, turn, next](const Json& r) { if (turn != turn_) return; turn_ = ++gTurn; broke_ = nullptr; next(r); };   // each order ends once: answered, crashed or given up
        broke_ = [this, turn, again, over](bool) { if (turn != turn_) return; if (again && !queue_.empty()) { turn_ = ++gTurn; retried_ = true; queue_.front()(); } else over(Json()); };   // only the shield's may go twice: doing them again changes nothing
        after(90000, [this, turn, over] { if (turn != turn_) return; logLine(Level::Warn, "extension", L"an order got no answer in 90 seconds"); over(Json()); });
        helper([=](ICoreWebView2* raw) {
            ComPtr<ICoreWebView2> v = raw; auto token = std::make_shared<EventRegistrationToken>();
            v->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([=](ICoreWebView2* w, ICoreWebView2NavigationCompletedEventArgs*) {
                w->remove_NavigationCompleted(*token);
                Engine::cdp(w, L"", L"Runtime.evaluate", L"{\"awaitPromise\":true,\"returnByValue\":true,\"expression\":" + jsonQuote(expression) + L"}", [=](bool good, const std::wstring& o) {
                    if (!good) { after(1500, [this, turn] { if (turn == turn_ && broke_) { auto f = std::move(broke_); broke_ = nullptr; f(true); } }); return; }   // the page is gone: it crashed, or another order took it
                    Json e; Json::parse(toUtf8(o), e); if (auto& x = e[L"exceptionDetails"]; x.kind == Json::Object) logLine(Level::Warn, "extension", L"an order failed: " + (x[L"exception"][L"description"].text.empty() ? x[L"text"].text : x[L"exception"][L"description"].text).substr(0, 160)); v->Navigate(L"about:blank"); over(e[L"result"][L"value"]); });
                return S_OK; }).Get(), token.get());
            v->Navigate((L"chrome-extension://" + id + L"/manifest.json").c_str());
        });
    });
    if (!busy_) { busy_ = true; queue_.front()(); }
}

// ---- Chrome Web Store ----
static void wipe(std::wstring p) { if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) return; p.push_back(0); SHFILEOPSTRUCTW o{}; o.wFunc = FO_DELETE; o.pFrom = p.c_str(); o.fFlags = FOF_NO_UI; SHFileOperationW(&o); }
int Extensions::find(const std::wstring& id) const { for (int i = 0; i < (int)list_.size(); i++) if (list_[i].id == id) return i; return -1; }
bool Extensions::fromStore(const Extension& e) const { return lower(e.folder) == lower(data_ + L"\\Extensions\\" + e.id); }
void Extensions::install(const Fetched& f, bool announce) {
    std::wstring dir = data_ + L"\\Extensions\\" + f.id; int i = find(f.id);
    if (f.update && i >= 0) {   // an update that wants more access is not taken silently
        Extension e; if (!describe(f.folder, e) || e.access != list_[i].access || !list_[i].enabled) { wipe(f.folder); return; }
    }
    wipe(dir); if (!MoveFileW(f.folder.c_str(), dir.c_str())) { if (announce && say) say(L"That extension couldn't be saved."); return; }
    add(dir, announce);
}
static DWORD unpack(const std::wstring& zip, const std::wstring& into) {
    wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); std::wstring cmd = L"\"" + std::wstring(sys) + L"\\tar.exe\" -xf \"" + zip + L"\" -C \"" + into + L"\"";
    STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{}; DWORD code = 1;
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    return code;
}
void Extensions::fetchBuiltIn(HWND notify, UINT message, const std::wstring& id, std::string packed, bool update) {
    std::wstring root = data_ + L"\\Extensions";
    std::thread([=] {
        auto* out = new Fetched{ id, L"", update }; CreateDirectoryW(root.c_str(), nullptr); std::wstring zip = root + L"\\" + id + L".zip", fresh = root + L"\\" + id + L".new"; std::string manifest;
        if (!packed.empty() && writeFile(zip, packed)) {
            wipe(fresh); CreateDirectoryW(fresh.c_str(), nullptr); if (unpack(zip, fresh) == 0 && readFile(fresh + L"\\RedDot\\manifest.json", manifest)) out->folder = fresh + L"\\RedDot"; }
        DeleteFileW(zip.c_str()); if (!PostMessageW(notify, message, 0, (LPARAM)out)) delete out;
    }).detach();
}
void Extensions::fetchFromStore(HWND notify, UINT message, const std::wstring& id, const std::wstring& have) {
    std::wstring root = data_ + L"\\Extensions";
    std::thread([=] {
        auto* out = new Fetched{ id, L"", !have.empty() }; CreateDirectoryW(root.c_str(), nullptr);
        std::wstring crx = root + L"\\" + id + L".crx", zip = root + L"\\" + id + L".zip", fresh = root + L"\\" + id + L".new";
        std::wstring base = L"https://clients2.google.com/service/update2/crx?acceptformat=crx3&prodversion=159.0.0.0&x=id%3D" + id + L"%26installsource%3Dondemand%26uc&response=";
        std::string bytes, manifest; Crx c; HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED); bool wanted = true;
        if (!have.empty()) {
            DeleteUrlCacheEntryW((base + L"updatecheck").c_str());
            wanted = !pretendOffline && SUCCEEDED(URLDownloadToFileW(nullptr, (base + L"updatecheck").c_str(), crx.c_str(), 0, nullptr)) && readFile(crx, bytes) && bytes.find("<updatecheck") != std::string::npos && bytes.find("version=\"" + toUtf8(have) + "\"", bytes.find("<updatecheck")) == std::string::npos;
        }
        // The package must be signed by the key its own ID is made from, or it is not that extension.
        if (wanted && !pretendOffline && SUCCEEDED(URLDownloadToFileW(nullptr, (base + L"redirect").c_str(), crx.c_str(), 0, nullptr)) && readFile(crx, bytes) && readCrx(bytes, c) && c.id == id && writeFile(zip, bytes.substr(c.zipAt))) {
            wipe(fresh); CreateDirectoryW(fresh.c_str(), nullptr);
            DWORD code = unpack(zip, fresh);
            wipe(fresh + L"\\_metadata");   // Chromium refuses it in an unpacked folder
            if (code == 0 && readFile(fresh + L"\\manifest.json", manifest) && writeFile(fresh + L"\\manifest.json", withKey(manifest, c.publicKey))) out->folder = fresh;
        }
        DeleteFileW(crx.c_str()); DeleteFileW(zip.c_str()); if (SUCCEEDED(com)) CoUninitialize();
        if (!PostMessageW(notify, message, 0, (LPARAM)out)) delete out;
    }).detach();
}
