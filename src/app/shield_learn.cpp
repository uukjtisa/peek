// The shield, learning: it notices what a click brought, offers to stop it, and remembers the answer. Also the few lines Peek runs in every page.
#include "app/shield.h"
#include "app/shared.h"
#include "app/window.h"
#include "app/xray.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/flyout.h"
#include "vault/crypto.h"
using Microsoft::WRL::Callback;

static bool sure(const ShieldState& s, const wchar_t* kind, const std::wstring& site, const std::wstring& ad = L"") { for (auto& l : s.learned) if (l.kind == kind && l.site == site && (ad.empty() || l.ad == ad)) return true; return false; }
bool Shield::knows(const TabRef& t, const wchar_t* kind, const std::wstring& site, const std::wstring& ad) const { if (sure(st_, kind, site, ad)) return true; if (t->secret) for (auto& l : quiet_) if (l.kind == kind && l.site == site && (ad.empty() || l.ad == ad)) return true; return false; }
// Every answer that is kept says so, and can be taken back on the spot.
static std::wstring inWords(const Lesson& l) {
    if (l.kind == L"twin") return L"Copies of its page are closed by themselves."; if (l.kind == L"twinkeep") return L"Copies of its page stay open."; if (l.kind == L"popup") return L"Its pop-ups are stopped."; if (l.kind == L"redirect") return L"Its jumps to other sites are stopped."; if (l.kind == L"intro") return L"Its intro is skipped."; if (l.kind == L"introkeep") return L"Its intro stays."; if (l.kind == L"fine") return L"It may open " + l.ad + L" without asking."; return L"The same trick is stopped next time.";
}
void Shield::remember(const TabRef& t, const Lesson& l) {
    const bool quiet = t->secret; if (quiet) quiet_.push_back(l); else { learn(st_, l); note("shield", L"learned: " + l.kind); change({}); } if (!t->win) return; std::weak_ptr<Tab> w = t;
    t->win->after(700, [this, w, l, quiet] { auto t = w.lock(); if (!t || !t->win) return; card(t->win->hwnd(), L"Remembered for " + l.site, inWords(l) + (quiet ? L" Until the last private tab closes." : L""), quiet ? std::vector<std::wstring>{ L"Undo" } : std::vector<std::wstring>{ L"Undo", L"All decisions" }, [this, w, l](int i) {
        closeCard(); if (i == 1) { s_.openUrl(L"peek://shield/#learned", false); return; } auto same = [&](auto& k) { return k.kind == l.kind && k.site == l.site && k.ad == l.ad; }; std::erase_if(quiet_, same); if (auto n = st_.learned.size(); std::erase_if(st_.learned, same), st_.learned.size() != n) change({}); if (auto t = w.lock()) { if (l.kind == L"fine") t->goOk.erase(l.site + L" " + l.ad); if (t->win) t->win->say(L"Forgotten. Peek asks again next time."); } }, true); });
}

// What the page keeps, before a click and after it. Only short things: a page's own notes to itself.
static const wchar_t* const kSnap = L"(()=>{const o={u:location.href,s:{},l:{},c:document.cookie.slice(0,4000)};for(const[k,t]of[['s',()=>sessionStorage],['l',()=>localStorage]])try{const S=t();for(let i=0;i<Math.min(S.length,60);i++){const n=S.key(i),v=S.getItem(n);if(n.length<80&&v.length<=120)o[k][n]=v}}catch{}return o})";
std::wstring Shield::watcher(const TabRef& t) {
    t->asks = L"p" + toWide(hex(randomBytes(12))); t->before.clear();
    return L"(()=>{const w=self.chrome&&chrome.webview;if(!w)return;const post=w.postMessage.bind(w),snap=" + std::wstring(kSnap) + L";let B=null;" LR"JS(const kind=e=>{const P=e.composedPath().filter(n=>n.nodeType==1),a=P.find(n=>n.tagName=='A'&&n.href),big=n=>{const r=n.getBoundingClientRect();return r.width*r.height>innerWidth*innerHeight*.35},words=n=>String(n.innerText||n.value||n.getAttribute('aria-label')||n.title||'').trim();if(a&&!(big(a)&&!words(a)&&!a.querySelector('img,svg,picture,video,canvas')))return'link|'+String(a.href).slice(0,3000);if(document.elementsFromPoint(e.clientX,e.clientY).some(n=>/^(VIDEO|IFRAME)$/.test(n.tagName)&&n.offsetWidth>200&&n.offsetHeight>110))return'bare|';const n=P.find(n=>/^(BUTTON|INPUT|SELECT|TEXTAREA|LABEL|SUMMARY)$/.test(n.tagName)||/^(button|link|menuitem|option|tab|checkbox|radio|switch)$/.test(n.getAttribute('role')||'')||getComputedStyle(n).cursor=='pointer');return n&&!big(n)&&words(n)?'named|':'bare|'},clicked=id=>post({do:'clicked',id});
addEventListener('pointerdown',e=>{if(!e.isTrusted)return;B=snap();let k='bare|';try{k=kind(e)}catch{}clicked(k)},true);addEventListener('keydown',e=>{if(e.isTrusted&&(e.key=='Enter'||e.key==' '))clicked('key|')},true);addEventListener('blur',()=>setTimeout(()=>{if(document.activeElement&&document.activeElement.tagName=='IFRAME')clicked('frame|')}));)JS" L"addEventListener('" + t->asks + L"',()=>post({do:'before',id:JSON.stringify(B)}))})()";
}

// ---- another site opened in a new tab, and it wasn't where the click pointed ----
void Shield::offerStop(const TabRef& t, const std::wstring& url, const std::wstring& from) {
    auto site = shieldHost(t->url), ad = shieldHost(url); if (!st_.notice || site.empty() || ad.empty() || !t->win || t->win->floating() || (!from.empty() && sameOwner(from, url)) || knows(t, L"fine", site, ad) || !told_.insert(site + L" " + ad).second) return;
    readHosts(); std::weak_ptr<Tab> w = t; t->win->after(1200, [this, w, site, ad] {
        auto t = w.lock(); if (!t || !t->win) return; if (hostsLoading_.valid()) hosts_ = hostsLoading_.get(); const bool known = hosts_.has(ad);
        card(t->win->hwnd(), L"An ad popped up when you clicked", ad + L" opened from " + site + L".", { L"Block pop-ups here", L"Allow them" }, [this, w, site, ad, known](int i) {
            closeCard(); auto t = w.lock(); if (!t) return; Lesson l{ i == 0 ? L"popup" : L"fine", site, i == 0 && !known ? L"" : ad, i == 0 ? 1 : 0, false }; remember(t, l); if (i) return;
            if (auto p = t->popped.lock(); p && p->win) { auto* win = p->win; win->closeTab(win->indexOf(p.get())); if (t->win) t->win->showTab(t->win->indexOf(t.get())); } }, true); });
}

// ---- the page opened itself again in a new tab, and this one was being sent to an ad. The new one is where the page goes on ----
void Shield::twins(const TabRef& old, const TabRef& now) {
    auto site = shieldHost(old->url); now->trickSite = site;   /* it tried once, so its next jump is watched more closely */ if (knows(old, L"twinkeep", site)) { old->win->say(L"Peek stopped an ad from taking over the other tab."); return; }
    if (old->view && !old->asks.empty()) old->view->ExecuteScript((L"dispatchEvent(new Event('" + old->asks + L"'))").c_str(), nullptr);   // what it kept before the click, while it is still there
    std::weak_ptr<Tab> a = old, n = now; const bool known = knows(old, L"twin", site), wait = st_.twin == 2 && !known;
    old->win->after(260, [this, a, n, site, known, wait] {
        auto o = a.lock(), t = n.lock(); if (!o || !t || !o->win || o->win != t->win) return; auto* win = o->win; t->before = o->before; auto url = o->url, title = o->title;
        auto shut = [win](const TabRef& x, const TabRef& keep) { int i = win->indexOf(x.get()); if (i >= 0) win->closeTab(i); win->showTab(win->indexOf(keep.get())); };
        if (!wait) shut(o, t); if (known) { win->say(L"Closed a duplicate tab that became an ad."); offerIntro(t); return; }
        card(win->hwnd(), wait ? L"A duplicate tab was turning into an ad" : L"Closed a duplicate tab that became an ad", L"The page opened itself again in this tab, already started.", { L"Always close duplicates", wait ? L"Keep both tabs" : L"Bring it back" }, [this, a, n, site, wait, url, title, shut](int i) {
            closeCard(); auto t = n.lock(); if (!t || !t->win) return; if (i == 0) { if (auto o = a.lock(); wait && o && o->win == t->win) shut(o, t); remember(t, { L"twin", site, L"", 1, false }); offerIntro(t); return; }
            remember(t, { L"twinkeep", site, L"", 0, false }); if (!wait) { if (t->secret) t->win->addSecret(url, t->win->indexOf(t.get()), false); else t->win->addTab(url, title, false, t->win->indexOf(t.get())); } }, true); });
}
void Shield::offerIntro(const TabRef& t, int tries) {
    auto site = shieldHost(t->url); if (!st_.intro || t->secret || t->before.empty() || !t->win || sure(st_, L"intro", site) || sure(st_, L"introkeep", site)) return; std::weak_ptr<Tab> w = t;
    t->win->after(tries ? 500 : 900, [this, w, site, tries] {
        auto t = w.lock(); if (!t || !t->win || !t->view || shieldHost(t->url) != site) return; if (t->loading) { if (tries < 20) offerIntro(t, tries + 1); return; }
        t->view->ExecuteScript((std::wstring(kSnap) + L"()").c_str(), Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this, w, site](HRESULT, LPCWSTR r) {
            auto t = w.lock(); Json was, now; if (!t || !t->win || !r || !Json::parse(toUtf8(t->before), was) || !Json::parse(toUtf8(r), now)) return S_OK; t->before.clear(); auto made = startedState(was, now); note("shield", made.empty() ? L"the click left nothing to set up" : L"the click left something to set up"); if (made.empty()) return S_OK;
            card(t->win->hwnd(), L"Skip this site\u2019s intro and ad next time?", L"Peek saw what that click changed, and can do it for you.", { L"Always skip the intro", L"Keep the intro" }, [this, w, site, made](int i) { closeCard(); if (auto t = w.lock()) { Lesson l{ i == 0 ? L"intro" : L"introkeep", site, L"", 0, false }; if (i == 0) l.data = made; remember(t, l); if (i == 0 && t->win) t->win->say(L"Peek starts " + site + L" for you from now on."); } }, true);
            return S_OK; }).Get()); });
}

// ---- in every page, before its own scripts ----
std::wstring Shield::pageScript(const Tab& t) const {
    auto yes = [](bool b) { return b ? L"true" : L"false"; }; std::wstring o = L"{d:" + std::to_wstring((int)st_.start) + L",g:" + yes(st_.gpc) + L",h:" + yes(st_.hide) + L",s:{"; bool first = true; for (auto& [h, l] : st_.sites) { o += (first ? L"" : L",") + jsonQuote(h) + L":" + std::to_wstring((int)l); first = false; }
    o += L"},i:{"; first = true; for (auto& l : st_.learned) if (l.kind == L"intro" && !l.data.empty()) { o += (first ? L"" : L",") + jsonQuote(l.site) + L":" + l.data; first = false; } o += L"}}"; std::vector<Fix> own; for (auto& f : st_.fixes) if (!f.tab || f.tab == t.id || (f.tab < 0 && t.secret)) own.push_back(f); auto words = fixWords(own); if (words.size() > 2) { auto js = pilotText(120); words = L"(" + trim(js.substr(js.find(L'\n') + 1)) + L")(" + words + L",h);"; } else words.clear();
    return LR"JS((C=>{if(!/^http/.test(location.protocol))return;let h='';const A=location.ancestorOrigins;try{h=(self===top?location:new URL(A[A.length-1])).hostname.replace(/^www\./,'')}catch{return}
let L=C.d;for(let k=h;k;k=k.includes('.')?k.slice(k.indexOf('.')+1):'')if(k in C.s){L=C.s[k];break}if(L<1)return;)JS" + words + LR"JS(
const give=(o,k,v)=>{const p=o&&o.prototype,d=p&&Object.getOwnPropertyDescriptor(p,k);if(d&&d.get)Object.defineProperty(p,k,{...d,get:{[k](){d.get.call(this);return v}}[k]})};
if(C.g&&!('globalPrivacyControl'in navigator))Object.defineProperty(Navigator.prototype,'globalPrivacyControl',{get(){return true},enumerable:true,configurable:true});
if(C.h&&L>2){give(self.Screen,'width',1920);give(self.Screen,'height',1080);give(self.Screen,'availWidth',1920);give(self.Screen,'availHeight',1040);give(self.Screen,'colorDepth',24);give(self.Screen,'pixelDepth',24);give(Navigator,'hardwareConcurrency',8);give(Navigator,'deviceMemory',8);for(const k of['vendor','architecture','device','description'])give(self.GPUAdapterInfo,k,'');
for(const G of[self.WebGLRenderingContext,self.WebGL2RenderingContext])if(G){const f=G.prototype.getParameter;G.prototype.getParameter={getParameter(p){const v=f.call(this,p);return v&&p===37445?'Google Inc. (Intel)':v&&p===37446?'ANGLE (Intel, Intel(R) UHD Graphics Direct3D11 vs_5_0 ps_5_0, D3D11)':v}}.getParameter}
if(self.queryLocalFonts)self.queryLocalFonts={async queryLocalFonts(){throw new DOMException('Failed to execute','NotAllowedError')}}.queryLocalFonts}
const I=self===top&&C.i[h];if(I)try{for(const[k,S]of[['s',sessionStorage],['l',localStorage]])for(const n in I[k]||{})if(S.getItem(n)!==I[k][n])S.setItem(n,I[k][n]);for(const n in I.c||{})if(!document.cookie.split('; ').includes(n+'='+I.c[n]))document.cookie=n+'='+I.c[n]+'; path=/';
if(I.p===location.pathname){const U=new URL(location.href);for(const n in I.q||{})if(!U.searchParams.has(n))U.searchParams.set(n,I.q[n]);if(I.h&&!U.hash)U.hash=I.h;if(U.href!==location.href)history.replaceState(history.state,'',U)}}catch{}})JS" + std::wstring(L")(") + o + L")";
}
void Shield::dress(const TabRef& t) {
    if (!t->view) return; if (!t->pageScript.empty()) t->view->RemoveScriptToExecuteOnDocumentCreated(t->pageScript.c_str()); t->pageScript.clear(); std::weak_ptr<Tab> w = t;
    t->view->AddScriptToExecuteOnDocumentCreated(pageScript(*t).c_str(), Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([w](HRESULT, LPCWSTR id) { if (auto k = w.lock(); k && id) k->pageScript = id; return S_OK; }).Get());
}
void Shield::dressAll() { for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) { dress(w->tab(i)); strictness(w->tab(i)->view.Get()); } }
void Shield::strictness(ICoreWebView2* v) const {   // the engine has one setting for all sites of a profile
    ComPtr<ICoreWebView2_13> a; ComPtr<ICoreWebView2Profile> p; ComPtr<ICoreWebView2Profile3> p3; if (!v || FAILED(v->QueryInterface(IID_PPV_ARGS(&a))) || FAILED(a->get_Profile(&p)) || FAILED(p.As(&p3))) return;
    auto want = st_.strict && st_.start >= Guard::Strong ? COREWEBVIEW2_TRACKING_PREVENTION_LEVEL_STRICT : COREWEBVIEW2_TRACKING_PREVENTION_LEVEL_BALANCED, now = want; p3->get_PreferredTrackingPreventionLevel(&now); if (now != want) p3->put_PreferredTrackingPreventionLevel(want);
}
