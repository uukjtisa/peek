// The wait for a page, and what shows when it doesn't come. Members of Window.
#include "app/window.h"
#include "app/shared.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "net/http.h"
#include "ui/theme.h"
#include "vault/crypto.h"
#include <thread>

// Tells Peek the moment a page has drawn something, so it can come forward without a flash of white. "check": only a robot check is there, as on
// TikTok: the words "Please wait..." and nothing to press. It goes on to the real page by itself.
const wchar_t* Window::drawnScript() {
    return L"(()=>{const w=self.chrome&&chrome.webview;if(!w||self!==top||!/^http/.test(location.protocol))return;const post=w.postMessage.bind(w);"
        L"const only=()=>{const b=document.body,x=b&&b.innerText.trim();return !!x&&x.length<40&&/^please wait[\\s.\\u2026]*$/i.test(x)&&!b.querySelector('a[href],button,input,iframe,video,canvas,img')};"
        L"const tell=()=>{if(only()){post({do:'drawn',id:'check'});const t=setInterval(()=>{if(!only()){clearInterval(t);post({do:'drawn',id:''})}},300)}else post({do:'drawn',id:''})};"
        L"try{new PerformanceObserver((l,o)=>{o.disconnect();tell()}).observe({type:'paint',buffered:true})}catch{}})()";
}
// The user's rule (2026-12-24): a tab that comes back doesn't start playing. Until the user has clicked or typed in that page, starting sound or video is refused the way
// the engine itself refuses it, which every player knows how to take: it waits, with its play button showing. Silent decoration written into the page still moves.
const wchar_t* Window::hushScript() {
    return L"(()=>{const P=HTMLMediaElement.prototype,play=P.play,ok=()=>navigator.userActivation&&navigator.userActivation.hasBeenActive,deco=m=>m.muted&&m.hasAttribute('muted')&&m.hasAttribute('autoplay')&&!m.controls;"
        L"P.play=function(){return ok()||deco(this)?play.apply(this,arguments):Promise.reject(new DOMException(\"play() failed because the user didn't interact with the document first.\",'NotAllowedError'))};"
        L"document.addEventListener('play',e=>{const m=e.target;if(m instanceof HTMLMediaElement&&!ok()&&!deco(m))m.pause()},true)})()";
}
// Only the page a tab came back with is hushed; the next one is as usual.
void Window::unhush(const TabPtr& t) { if (!t->hushed) { t->hushed = true; return; } if (t->hush.empty() || !t->view) return; t->view->RemoveScriptToExecuteOnDocumentCreated(t->hush.c_str()); t->hush.clear(); }
static std::wstring siteName(const std::wstring& url) { auto h = hostOf(url); return startsWith(h, L"www.") ? h.substr(4) : h; }
bool Window::behind(const TabPtr& t) const { return t->waking || t->cover == 2 || (s_.waking && t->url.empty() && s_.opensDark()); }

// A page is on its way. When there is one to look at already it stays until the new one draws, as in every browser. Otherwise the site's icon shows, unless the page is quick.
void Window::waits(const TabPtr& t, const std::wstring& url, bool fresh, bool sentOn) {
    if (!t->stands) t->failed = false;   // the engine tries a failed page again by itself, after 1, 5 and 30 s. When that fails too nothing new comes: Peek's page still stands there, and its buttons have to work
    if (float_ || t == spare_ || !startsWith(url, L"http")) { uncover(t); return; } if (t->cover == 2) { if (!sentOn && !t->checking) { t->since = GetTickCount64(); placeWaits(); } return; }
    if (!fresh && t->drew) return; if (!t->cover) t->since = GetTickCount64(); t->cover = 1; after(250, [t] { if (t->win && t->cover == 1) t->win->coverUp(t); });
}
void Window::coverUp(const TabPtr& t) {
    if (s_.waking) { after(250, [t] { if (t->win && t->cover == 1) t->win->coverUp(t); }); return; } t->cover = 2; if (!t->icon) t->icon = s_.icons.of(t->url);
    if (!t->icon && !t->secret && !isLocalSite(t->url)) {   // never seen before: its icon is asked for right away, not only once the page has it
        auto from = originOf(t->url); std::thread([hub = s_.hub, from, weak = std::weak_ptr<Tab>(t)] { auto a = webCall("GET", from + L"/favicon.ico", {}, "", 256 << 10); if (a.status != 200) return;
            auto* go = new std::function<void()>([from, weak, b = std::vector<BYTE>(a.body.begin(), a.body.end())] { auto k = weak.lock(); if (!k || !k->win || k->icon || k->cover != 2 || originOf(k->url) != from) return; if ((k->icon = loadPicture(b))) { k->win->refresh(); k->win->placeWaits(); } }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach(); }
    if (shows(t)) showView(t, true); placeWaits();
}
void Window::uncover(const TabPtr& t) {
    t->checking = 0; if (!t->cover) return; bool was = t->cover == 2; t->cover = 0; if (!was) return; if (t->win == this && shows(t)) { showView(t, true); placeWaits(); if (t == current() && !bar_.editing()) focusPage(); }
}
void Window::drawn(const TabPtr& t, bool check) {
    if (!check) { if (!t->failed) t->tries = 0; t->drew = true; t->checking = 0; uncover(t); return; }
    auto now = GetTickCount64(); if (!t->checking) { t->checking = now; after(12000, [t, now] { if (t->win && t->checking == now) { t->drew = true; t->win->uncover(t); } }); } else if (now - t->checking > 12000) return;   // however it ends, the user sees the page by then
    if (t->cover != 2) { t->since = now; coverUp(t); }
}
// One pane for each side of a split.
void Window::placeWaits() {
    if (tabs_.empty()) { for (auto& w : wait_) w.hide(); return; } TabPtr at[2] = { current(), besideNow() };
    for (int i = 0; i < 2; i++) { auto& t = at[i]; auto& w = wait_[i]; const bool wakes = t && t->waking && !t->ghost.empty() && GetTickCount64() - t->wokeAt > 380; if (!t || s_.waking || !(t->cover == 2 || wakes)) { w.hide(); continue; }
        WaitLook k; k.name = siteName(t->url); k.icon = t->icon; k.letter = k.name.empty() ? L"?" : std::wstring(1, (wchar_t)towupper(k.name[0])); k.color = colorOf(t->icon, letterColor(k.name)); k.since = t->since;
        if (wakes) { if (!t->shown) t->shown = loadImage(t->ghost); k.ghost = t->shown; }
        w.pressed = [this, weak = std::weak_ptr<Tab>(t)](bool again) { auto k = weak.lock(); if (!k || !k->view || k->win != this) return; if (again) { k->since = GetTickCount64(); k->checking = 0; k->view->Navigate(k->url.c_str()); placeWaits(); } else { k->view->Stop(); k->cover = 0; goHome(k); placeWaits(); } };
        w.show(h_, bar_.hwnd(), viewRect(t), k); }
}

// ---- the page didn't come ----
// Written into the engine's own empty error page, so the address, Back and Refresh go on working as they should.
static std::wstring hexOf(const D2D1_COLOR_F& c) { wchar_t b[8]; swprintf_s(b, L"#%02x%02x%02x", (int)(c.r * 255 + .5f), (int)(c.g * 255 + .5f), (int)(c.b * 255 + .5f)); return b; }
void Window::oops(const TabPtr& t, int why, int code) {
    if (!t->view) return; std::string page; if (HRSRC f = FindResourceW(nullptr, MAKEINTRESOURCEW(87), RT_RCDATA)) page.assign((const char*)LockResource(LoadResource(nullptr, f)), SizeofResource(nullptr, f)); t->failed = true; t->stands = true; t->drew = true; auto icon = s_.icons.png(t->url); auto yes = [](bool b) { return b ? L"true" : L"false"; };
    BOOL back = FALSE; t->view->get_CanGoBack(&back); std::wstring facts = L"{\"url\":" + jsonQuote(t->url) + L",\"host\":" + jsonQuote(siteName(t->url)) + L",\"why\":" + std::to_wstring(why) + L",\"code\":" + std::to_wstring(code) + L",\"tries\":" + std::to_wstring(t->tries++) + L",\"local\":" + yes(isLocalSite(t->url)) + L",\"games\":" + yes(s_.parts.have(L"games")) + L",\"secret\":" + yes(t->secret) + L",\"back\":" + yes(back) + L",\"color\":\"" + hexOf(colorOf(s_.icons.of(t->url), letterColor(siteName(t->url)))) + L"\",\"icon\":\"" + toWide(base64(Bytes(icon.begin(), icon.end()))) + L"\"}";
    auto at = page.find("/*facts*/null"); if (at != std::string::npos) page.replace(at, 13, toUtf8(facts)); t->view->ExecuteScript((L"document.open();document.write(" + jsonQuote(toWide(page)) + L");document.close()").c_str(), nullptr); uncover(t);
}
void Window::oopsSaid(const TabPtr& t, const std::wstring& what, const std::wstring& id) {
    if (!t->failed || !t->view) return; if (what == L"oops-retry") t->view->Reload();
    else if (what == L"oops-online") {   // its page shows the plug going in, and then what the waiting page looks like. That one takes over when the site isn't there by then
        t->view->Reload(); after(1500, [t, this] { if (t->win == this && t->stands && t->loading && !t->cover) { t->since = GetTickCount64() - 1100; coverUp(t); } }); } 
    else if (what == L"oops-proceed") { s_.trusted.insert(hostOf(t->url)); note("page", L"let through once, despite its certificate"); t->view->Reload(); }
    else if (what == L"oops-back") { BOOL can = FALSE; t->view->get_CanGoBack(&can); if (can) t->view->GoBack(); else goHome(t); } else if (what == L"oops-old") s_.openUrl(L"https://web.archive.org/web/" + t->url, false);
    else if (what == L"oops-play") { t->plays = true; s_.openUrl(L"peek://games/" + (id.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz") == std::wstring::npos ? L"#" + id : L""), false); }
}
