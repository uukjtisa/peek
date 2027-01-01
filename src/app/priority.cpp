#include "app/priority.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "browser/engine.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/flyout.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <random>
#pragma warning(disable: 4456 4458)

namespace {
double some(double a, double b) { static std::mt19937 r((unsigned)GetTickCount64()); return a + (b - a) * (r() % 100000) / 100000.0; }
std::wstring num(double v) { wchar_t b[40]; swprintf_s(b, L"%.1f", v); return b; }
std::wstring yes(bool b) { return b ? L"true" : L"false"; }
std::wstring text(const Prior& p) { return L"{\"kind\":" + std::to_wstring(p.kind) + L",\"life\":" + std::to_wstring(p.life) + L",\"often\":" + std::to_wstring(p.often) + L",\"vary\":" + std::to_wstring(p.vary) + L",\"quit\":" + std::to_wstring(p.quit) + L",\"scroll\":" + yes(p.scroll) + L",\"pan\":" + yes(p.pan) + L",\"clicks\":" + yes(p.clicks) + L",\"rec\":" + jsonQuote(p.rec) + L"}"; }
Prior from(Json j) { Prior p; p.kind = std::clamp((int)j[L"kind"].number, 0, 2); p.life = std::clamp((int)j[L"life"].number, 0, 2); int o = (int)j[L"often"].number; p.often = o ? std::clamp(o, 5, 7200) : 60; p.vary = j[L"vary"].kind == Json::Number ? std::clamp((int)j[L"vary"].number, 0, 90) : 30; p.quit = std::clamp((int)j[L"quit"].number, 0, 1440); p.scroll = j[L"scroll"].flag; p.pan = j[L"pan"].flag; p.clicks = j[L"clicks"].flag; p.rec = j[L"rec"].text; return p; }
std::wstring plain(const std::wstring& url) { return url.substr(0, url.find_first_of(L"?#")); }
const wchar_t* kLives[] = { L"Until Peek closes", L"After a restart too", L"Always for this site" };
}
std::wstring Priority::folder() const { return s_.data + L"\\Recordings"; }
Priority::TabRef Priority::tab(int id) const { for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (w->tab(i)->id == id) return w->tab(i); return nullptr; }
void Priority::begin() {
    std::string s; Json j; if (!readFile(s_.data + L"\\priority.json", s) || !Json::parse(s, j)) return; if (auto& n = j[L"new"]; n.kind == Json::Object) { first_ = from(n); first_.kind = (std::max)(1, first_.kind); wake_ = n[L"wake"].flag; front_ = n[L"front"].flag; }
    for (auto& k : j[L"sites"].items) sites_[k[L"site"].text] = from(k); for (auto& k : j[L"tabs"].items) kept_.push_back({ k[L"url"].text, from(k) }); for (auto& k : j[L"takes"].items) takes_.push_back({ k[L"name"].text, k[L"site"].text, (int)k[L"sec"].number, (long long)k[L"at"].number });
}
void Priority::save() {
    std::wstring o = L"{\"new\":" + text(first_); o.pop_back(); o += L",\"wake\":" + yes(wake_) + L",\"front\":" + yes(front_) + L"},\"sites\":["; bool one = false; auto add = [&](const std::wstring& head, const Prior& p) { auto t = text(p); o += (one ? L",{" : L"{") + head + L"," + t.substr(1); one = true; };
    for (auto& [h, p] : sites_) add(L"\"site\":" + jsonQuote(h), p); o += L"],\"tabs\":["; one = false; for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); !t->secret && !t->url.empty()) if (auto k = tabs_.find(t->id); k != tabs_.end() && k->second.life == 1 && k->second.kind) add(L"\"url\":" + jsonQuote(plain(t->url)), k->second);
    for (auto& [u, p] : kept_) add(L"\"url\":" + jsonQuote(u), p); o += L"],\"takes\":["; one = false; for (auto& t : takes_) { o += (one ? L",{" : L"{") + std::wstring(L"\"name\":") + jsonQuote(t.name) + L",\"site\":" + jsonQuote(t.site) + L",\"sec\":" + std::to_wstring(t.sec) + L",\"at\":" + std::to_wstring(t.at) + L"}"; one = true; } saveLater(s_.data + L"\\priority.json", toUtf8(o + L"]}"));
}
Prior Priority::of(const Tab& t) const { if (t.url.empty()) return {}; if (auto k = tabs_.find(t.id); k != tabs_.end()) return k->second; if (!sites_.empty() && !t.secret) if (auto k = sites_.find(hostOf(t.url)); k != sites_.end()) return k->second; return {}; }
void Priority::set(const TabRef& t, Prior p) {
    auto site = hostOf(t->url); const bool was = on(*t); if (p.life == 2 && (site.empty() || t->secret)) p.life = 1; if (t->secret) p.life = 0;
    if (p.kind && p.life == 2) { sites_[site] = p; tabs_.erase(t->id); } else { if (sites_.count(site) && (!p.kind || p.life != 2)) sites_.erase(site); if (p.kind) tabs_[t->id] = p; else tabs_.erase(t->id); }
    note("priority", L"tab " + std::to_wstring(t->id) + (p.kind ? p.kind == 2 ? L" runs at full speed, as if it was never left" : L" runs at full speed" : L" is an ordinary tab again")); life_.erase(t->id); if (!p.kind) focus(t, false);
    if (t->win && !t->win->shows(t) && t->ctl && (p.kind != 0) != was) t->win->showView(t, false); save(); changed(); if (p.kind) SetTimer(s_.hub, kPriorityTimer, 500, nullptr);
}
void Priority::changed() { s_.refreshAll(); for (auto& w : s_.windows) InvalidateRect(w->hwnd(), nullptr, FALSE); s_.tellMonitor(json()); }
void Priority::restored(const TabRef& t) { if (kept_.empty() || t->url.empty()) return; auto u = plain(t->url); for (auto i = kept_.begin(); i != kept_.end(); ++i) if (i->first == u) { tabs_[t->id] = i->second; kept_.erase(i); return; } }
void Priority::fresh(const TabRef& t) { life_.erase(t->id); }
void Priority::remember() { for (auto& [id, p] : tabs_) if (p.life == 1) { save(); return; } }
void Priority::closing(const Tab& t) { tabs_.erase(t.id); life_.erase(t.id); if (recording_ == t.id) recording_ = 0; }
void Priority::settle() {
    if (!s_.last) return; s_.last->after(4000, [this] {
        kept_.clear(); int wait = 0; if (!tabs_.empty() || !sites_.empty()) SetTimer(s_.hub, kPriorityTimer, 500, nullptr); if (!wake_) return;   // one after another, so the start stays quick
        for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); !t->ctl && !t->creating && on(*t)) { w->after(100 + wait, [t] { if (t->win && !t->ctl && !t->creating) { t->returns = true; t->win->ensureView(t); } }); wait += 2500; } });
}
void Priority::menu(Window* w, const TabRef& t, POINT at) {
    auto p = of(*t); auto site = hostOf(t->url); std::vector<Row> r; auto head = [&](const wchar_t* s) { Row k; k.id = -1; k.text = s; r.push_back(k); }; auto row = [&](int id, std::wstring s, bool on, wchar_t icon = 0) { Row k; k.id = id; k.text = std::move(s); k.on = on; k.icon = icon; r.push_back(k); };
    head(L"How this tab runs"); row(1, L"Off", !p.kind); row(2, L"Full speed", p.kind == 1); row(3, L"Full speed, and I never left", p.kind == 2);
    if (p.kind) { r.push_back({}); head(L"For how long"); row(10, kLives[0], p.life == 0); if (!t->secret) { row(11, kLives[1], p.life == 1); if (!site.empty()) row(12, L"Always for " + (startsWith(site, L"www.") ? site.substr(4) : site), p.life == 2); } r.push_back({}); if (p.kind == 2) row(20, p.rec.empty() ? L"Record my movements" : L"Record my movements again", false, 0xE7C8); }
    if (r.back().id) r.push_back({}); row(21, L"All priority options", false, 0xE713);
    for (auto& k : r) k.stays = (k.id >= 1 && k.id <= 3) || (k.id >= 10 && k.id <= 12);
    showMenu(w->hwnd(), 78, at, false, 300, r, [this, w, t, at, p](int id) mutable { if (!t->win) return; if (id >= 1 && id <= 3) { if (id > 1 && !p.kind) { p = first_; } p.kind = id - 1; set(t, p); menu(w, t, at); } else if (id >= 10 && id <= 12) { p.life = id - 10; set(t, p); menu(w, t, at); } else if (id == 20) record(t); else if (id == 21) s_.openUrl(L"peek://monitoring/#priority", false); });   // it stays open while things are ticked
}
// ---- staying awake ----
// A page beside the window, out of sight, runs as if it were in front: no slow timers, and it never hears that it was hidden.
bool Priority::keep(const TabRef& t) {
    auto p = of(*t); if (!p.kind || !t->ctl || !t->win) return false; RECT r = t->win->pageRect(); if (r.right - r.left < 200 || r.bottom - r.top < 200) r = { 0, 0, 1200, 800 }; t->ctl->put_Bounds(Window::aside(r)); t->ctl->put_IsVisible(TRUE); t->suspended = false; if (p.kind == 2) focus(t, true); return true;
}
void Priority::focus(const TabRef& t, bool on) { auto& l = life_[t->id]; if (l.focus == on || !t->view) return; l.focus = on; Engine::cdp(t->view.Get(), L"", L"Emulation.setFocusEmulationEnabled", on ? L"{\"enabled\":true}" : L"{\"enabled\":false}", {}); }
// Where the mouse is, and when it last moved: a hand on a page counts as being there, also when another program has the keyboard.
void Priority::look() { POINT m; if (GetCursorPos(&m) && (m.x != mouse_.x || m.y != mouse_.y)) { mouse_ = m; moved_ = GetTickCount64(); } }
bool Priority::away(const TabRef& t) {
    if (!t->win || !t->win->shows(t)) return true; HWND w = t->win->hwnd(); if (IsIconic(w)) return true; HWND f = GetForegroundWindow(); if (f && GetAncestor(f, GA_ROOTOWNER) == w) return false;   // also with one of its own menus or lists open
    look(); if (GetTickCount64() - moved_ < 3000) if (HWND under = WindowFromPoint(mouse_); under && GetAncestor(under, GA_ROOTOWNER) == w) return false; return true;
}
void Priority::here(const TabRef& t) { auto l = life_.find(t->id); if (l == life_.end()) return; l->second.turn++; l->second.next = 0; l->second.left = 0; }
void Priority::tick() {
    if (tabs_.empty() && sites_.empty() && raised_.empty()) { KillTimer(s_.hub, kPriorityTimer); return; } auto now = GetTickCount64();
    for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) { auto t = w->tab(i); auto p = of(*t); if (p.kind != 2 || !t->view || t->loading || t->waking) continue; focus(t, true); auto& l = life_[t->id];
        if (!away(t)) { l.next = l.left = 0; continue; } if (!l.left) l.left = now; if (p.quit && now - l.left > p.quit * 60000ull) continue; auto wait = [&] { return (ULONGLONG)(p.often * 1000 * some(1 - p.vary / 100., 1 + p.vary / 100.)); };
        if (!l.next || l.next > now + p.often * 2000ull) { l.next = now + wait(); continue; } if (now < l.next || l.busy) continue; l.next = now + wait(); alive(t, p); }
    if (now - ranked_ > 20000) { ranked_ = now; rank(); }
}
// One small sign of life: a scroll and back, a wander of the pointer, or their own recording.
void Priority::alive(const TabRef& t, const Prior& p) {
    std::string s; Json j; if (!p.rec.empty() && some(0, 1) < .55 && readFile(folder() + L"\\" + p.rec + L".json", s) && Json::parse(s, j)) { std::vector<std::vector<double>> v; for (auto& k : j.items) { std::vector<double> o; for (auto& n : k.items) o.push_back(n.number); if (o.size() >= 4) v.push_back(o); } if (!v.empty()) { walk(t, v, p.clicks, false); return; } }
    std::vector<std::vector<double>> v; double at = 0, x = some(.2, .8), y = some(.2, .8); const bool scroll = p.scroll && (!p.pan || some(0, 1) < .5); if (!scroll && !p.pan) return;
    if (scroll) { double dir = some(0, 1) < .6 ? 1 : -1; int n = (int)some(3, 9); for (int i = 0; i < n; i++) v.push_back({ at += some(40, 130), 1, x, y, dir * 60 }); at += some(900, 2600); if (some(0, 1) < .7) for (int i = 0; i < n - 1; i++) v.push_back({ at += some(40, 140), 1, x, y, -dir * 60 }); }
    else for (int legs = (int)some(1, 4); legs > 0; legs--) { double tx = some(.12, .88), ty = some(.12, .88), bx = (x + tx) / 2 + some(-.16, .16), by = (y + ty) / 2 + some(-.16, .16); int n = (int)some(12, 26); for (int i = 1; i <= n; i++) { double q = i / (double)n, e = q * q * (3 - 2 * q), u = 1 - e; v.push_back({ at += some(18, 44), 0, u * u * x + 2 * u * e * bx + e * e * tx + some(-.002, .002), u * u * y + 2 * u * e * by + e * e * ty + some(-.002, .002) }); } x = tx; y = ty; at += some(200, 1200); }
    walk(t, v, false, false);
}
// Each step: when (ms), what (0 move, 1 wheel, 2 click), where (parts of the page), how much. It ends the moment the user comes back.
void Priority::walk(const TabRef& t, std::vector<std::vector<double>> v, bool clicks, bool show) {
    auto& l = life_[t->id]; l.busy++; const int turn = l.turn; look(); const POINT from = mouse_; auto all = std::make_shared<std::vector<std::vector<double>>>(std::move(v)); auto go = std::make_shared<std::function<void(size_t)>>(); const auto start = GetTickCount64(); int id = t->id;
    if (show) { std::wstring o = L"["; for (auto& s : *all) { o += (o.size() > 1 ? L",[" : L"[") + num(s[0]) + L"," + num(s[1]) + L"," + num(s[2] * 100) + L"," + num(s[3] * 100) + L"]"; } t->view->ExecuteScript((L"(v=>{const d=document.createElement('div');d.dataset.peekReplay='';d.style.cssText='position:fixed;z-index:2147483647;width:22px;height:22px;margin:-11px;border-radius:50%;background:#35d07f;opacity:.85;pointer-events:none;box-shadow:0 0 0 7px #35d07f44,0 0 18px #35d07f;transition:left .05s linear,top .05s linear';document.documentElement.append(d);const s=performance.now();let i=0;const f=()=>{const n=performance.now()-s;if(!d.isConnected)return;while(i<v.length&&v[i][0]<=n){d.style.left=v[i][2]+'%';d.style.top=v[i][3]+'%';if(v[i][1]==2)d.animate([{scale:1},{scale:.5},{scale:1}],260);i++}i<v.length?requestAnimationFrame(f):setTimeout(()=>d.remove(),700)};f()})(" + o + L"])").c_str(), nullptr); }
    *go = [this, t, all, go, start, clicks, show, id, turn, from](size_t i) {
        auto end = [&] { if (auto k = life_.find(id); k != life_.end()) k->second.busy = 0; *go = nullptr; }; look(); auto k = life_.find(id); const bool ours = k != life_.end() && k->second.turn == turn;
        // Watching a replay: a press or a real move of the mouse means the user takes over. Otherwise it ends the moment the user opens the tab.
        const bool took = show ? std::abs(mouse_.x - from.x) + std::abs(mouse_.y - from.y) > 40 || (GetAsyncKeyState(VK_LBUTTON) & 0x8000) || (GetAsyncKeyState(VK_RBUTTON) & 0x8000) : !away(t);
        if (!t->win || !t->view || i >= all->size() || !ours || took) { if (show && t->view && i < all->size()) t->view->ExecuteScript(L"document.querySelectorAll('[data-peek-replay]').forEach(d=>d.remove())", nullptr); auto hold = go; end(); return; }
        RECT r; t->ctl->get_Bounds(&r); double z = 1; t->ctl->get_ZoomFactor(&z); const double w = (r.right - r.left) / scaleOf(t->win->hwnd()), h = (r.bottom - r.top) / scaleOf(t->win->hwnd());
        while (i < all->size() && start + (ULONGLONG)(*all)[i][0] <= GetTickCount64() + 8) { auto& s = (*all)[i]; auto x = num(std::clamp(s[2], 0., 1.) * w), y = num(std::clamp(s[3], 0., 1.) * h); int what = (int)s[1]; auto send = [&](const wchar_t* type, const std::wstring& more) { Engine::cdp(t->view.Get(), L"", L"Input.dispatchMouseEvent", L"{\"type\":\"" + std::wstring(type) + L"\",\"x\":" + x + L",\"y\":" + y + more + L"}", {}); };
            if (what == 0) send(L"mouseMoved", L""); else if (what == 1) send(L"mouseWheel", L",\"deltaX\":0,\"deltaY\":" + num(s.size() > 4 ? s[4] : 0)); else if (what == 2 && clicks) { send(L"mousePressed", L",\"button\":\"left\",\"buttons\":1,\"clickCount\":1"); send(L"mouseReleased", L",\"button\":\"left\",\"clickCount\":1"); } i++; }
        if (i >= all->size()) { auto hold = go; end(); return; } auto next = start + (ULONGLONG)(*all)[i][0], now = GetTickCount64(); t->win->after((UINT)std::clamp((long long)(next - now), 10LL, 60LL),   /* looks up often, so it ends within a blink */ [go, i] { if (*go) (*go)(i); }); };
    (*go)(0);
}
// ---- their own movements ----
void Priority::record(const TabRef& t) {
    if (!t->win || t->url.empty()) return; auto* w = t->win; w->raise(); w->select(w->indexOf(t.get())); if (!t->view || t->loading) { w->after(900, [this, t] { if (t->win) record(t); }); return; } recording_ = t->id; note("priority", L"recording in tab " + std::to_wstring(t->id));
    t->view->ExecuteScript(L"(()=>{if(window.__peekRec)return;window.__peekRec=1;const w=chrome.webview,post=w.postMessage.bind(w),v=[],s=performance.now(),at=()=>Math.round(performance.now()-s),r=n=>Math.round(n*1000)/1000;let last=0;"
        L"const host=document.createElement('div');host.style.cssText='position:fixed;left:50%;bottom:22px;transform:translateX(-50%);z-index:2147483647';const q=host.attachShadow({mode:'closed'});q.innerHTML='<style>div{display:flex;align-items:center;gap:13px;background:#1f1f1f;color:#fff;border:1px solid #fff3;border-radius:12px;padding:9px 12px 9px 16px;box-shadow:0 12px 40px #0007;white-space:nowrap;font:14px \"Segoe UI\"}button{font:inherit;color:#fff;background:none;border:1px solid #fff4;border-radius:7px;padding:5px 12px}button:hover{background:#fff2}i{width:10px;height:10px;border-radius:50%;background:#ff4d4d;animation:b 1.1s infinite}@keyframes b{50%{opacity:.25}}</style><div><i></i><span>Recording your movements <b>0:00</b></span><button>Done</button><button>Throw away</button></div>';document.documentElement.append(host);"
        L"const mv=e=>{const n=at();if(n-last<33||v.length>2600)return;last=n;v.push([n,0,r(e.clientX/innerWidth),r(e.clientY/innerHeight)])},wh=e=>{if(v.length<2600)v.push([at(),1,r(e.clientX/innerWidth),r(e.clientY/innerHeight),Math.round(e.deltaY)])},dn=e=>{if(e.composedPath().includes(host)||e.button)return;v.push([at(),2,r(e.clientX/innerWidth),r(e.clientY/innerHeight)])};"
        L"const t=setInterval(()=>{const n=Math.round(at()/1000);q.querySelector('b').textContent=Math.floor(n/60)+':'+String(n%60).padStart(2,'0');if(n>=120)end(1)},500),end=ok=>{clearInterval(t);removeEventListener('mousemove',mv,true);removeEventListener('wheel',wh,true);removeEventListener('pointerdown',dn,true);host.remove();delete window.__peekRec;post({do:'rec-'+(ok?'done':'off'),id:JSON.stringify(v)})};"
        L"addEventListener('mousemove',mv,true);addEventListener('wheel',wh,{capture:true,passive:true});addEventListener('pointerdown',dn,true);const b=q.querySelectorAll('button');b[0].onclick=()=>end(1);b[1].onclick=()=>end(0)})()", nullptr);
}
void Priority::heard(const TabRef& t, const std::wstring& what, const std::wstring& json) {
    if (recording_ != t->id) return; recording_ = 0; Json j; if (what != L"rec-done" || !Json::parse(toUtf8(json), j) || j.items.size() < 5) { if (what == L"rec-done" && t->win) t->win->say(L"Nothing moved, so nothing was kept."); return; }
    std::wstring o = L"["; double end = 0; for (auto& k : j.items) { if (k.items.size() < 4) continue; end = k.items[0].number; o += o.size() > 1 ? L",[" : L"["; for (size_t i = 0; i < k.items.size() && i < 5; i++) { wchar_t b[32]; swprintf_s(b, L"%s%.4g", i ? L"," : L"", i == 0 ? std::floor(k.items[i].number) : k.items[i].number); if (!i) swprintf_s(b, L"%.0f", k.items[0].number); o += b; } o += L"]"; } o += L"]";
    CreateDirectoryW(folder().c_str(), nullptr); auto p = of(*t); auto name = std::to_wstring(time(nullptr)); if (!writeFile(folder() + L"\\" + name + L".json", toUtf8(o))) return; if (!p.rec.empty()) { DeleteFileW((folder() + L"\\" + p.rec + L".json").c_str()); std::erase_if(takes_, [&](auto& k) { return k.name == p.rec; }); }
    takes_.push_back({ name, hostOf(t->url), (std::max)(1, (int)(end / 1000)), (long long)time(nullptr) }); if (!p.kind) p = first_; p.kind = 2; p.rec = name; set(t, p); if (t->win) t->win->say(L"Kept. This is how it looks played back."); play(t);
}
void Priority::play(const TabRef& t) {
    if (!t->win) return; auto p = of(*t); std::string s; Json j; if (p.rec.empty() || !readFile(folder() + L"\\" + p.rec + L".json", s) || !Json::parse(s, j)) return; t->win->raise(); t->win->select(t->win->indexOf(t.get()));
    std::vector<std::vector<double>> v; for (auto& k : j.items) { std::vector<double> o; for (auto& n : k.items) o.push_back(n.number); if (o.size() >= 4) v.push_back(o); } if (!v.empty()) t->win->after(900, [this, t, v] { if (t->win && t->view) walk(t, v, false, true); });
}
// ---- first in line: Windows gives their pages the processor before other programs ----
void Priority::rank() {
    ComPtr<ICoreWebView2Environment13> env; if (!s_.engine.environment() || FAILED(s_.engine.environment()->QueryInterface(IID_PPV_ARGS(&env)))) return; if (!front_ && raised_.empty()) return;
    env->GetProcessExtendedInfos(Callback<ICoreWebView2GetProcessExtendedInfosCompletedHandler>([this](HRESULT hr, ICoreWebView2ProcessExtendedInfoCollection* all) {
        if (FAILED(hr) || !all) return S_OK; std::set<UINT32> frames; if (front_) for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) { auto t = w->tab(i); ComPtr<ICoreWebView2_20> v; UINT32 id = 0; if (t->view && on(*t) && SUCCEEDED(t->view.As(&v)) && SUCCEEDED(v->get_FrameId(&id))) frames.insert(id); }
        std::set<DWORD> now; UINT32 n = 0; all->get_Count(&n); for (UINT32 i = 0; i < n; i++) { ComPtr<ICoreWebView2ProcessExtendedInfo> x; ComPtr<ICoreWebView2ProcessInfo> p; INT32 pid = 0; ComPtr<ICoreWebView2FrameInfoCollection> fs; ComPtr<ICoreWebView2FrameInfoCollectionIterator> it; BOOL more = FALSE; if (FAILED(all->GetValueAtIndex(i, &x)) || FAILED(x->get_ProcessInfo(&p))) continue; p->get_ProcessId(&pid);
            if (SUCCEEDED(x->get_AssociatedFrameInfos(&fs)) && fs && SUCCEEDED(fs->GetIterator(&it))) for (it->get_HasCurrent(&more); more; it->MoveNext(&more)) { ComPtr<ICoreWebView2FrameInfo> f; ComPtr<ICoreWebView2FrameInfo2> f2; UINT32 id = 0; if (SUCCEEDED(it->GetCurrent(&f)) && SUCCEEDED(f.As(&f2)) && SUCCEEDED(f2->get_FrameId(&id)) && frames.count(id)) now.insert((DWORD)pid); } }
        auto put = [](DWORD pid, DWORD level) { if (HANDLE h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid)) { SetPriorityClass(h, level); CloseHandle(h); } }; for (DWORD p : now) put(p, ABOVE_NORMAL_PRIORITY_CLASS); for (DWORD p : raised_) if (!now.count(p)) put(p, NORMAL_PRIORITY_CLASS); raised_ = now; return S_OK; }).Get());
}
// ---- Monitoring's list of tabs ----
std::wstring Priority::json() const {
    std::wstring o = L"{\"prio\":{\"tabs\":{"; bool one = false; for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); on(*t)) { o += (one ? L",\"" : L"\"") + std::to_wstring(t->id) + L"\":" + text(of(*t)); one = true; }
    o += L"},\"sites\":["; one = false; for (auto& [h, p] : sites_) { o += (one ? L"," : L"") + jsonQuote(h); one = true; } o += L"],\"takes\":{"; one = false; for (auto& t : takes_) { o += (one ? L"," : L"") + jsonQuote(t.name) + L":[" + std::to_wstring(t.sec) + L"," + std::to_wstring(t.at) + L"]"; one = true; } auto n = text(first_); n.pop_back(); return o + L"},\"new\":" + n + L",\"wake\":" + yes(wake_) + L",\"front\":" + yes(front_) + L"}}}";
}
void Priority::asked(Tab*, const std::wstring& what, const std::wstring& id) {
    if (what == L"hello") { s_.tellMonitor(json()); return; } auto cut = id.find(L'\n'); auto a = id.substr(0, cut), b = cut == std::wstring::npos ? L"" : id.substr(cut + 1);
    if (what == L"new") { Json j; if (!Json::parse(toUtf8(id), j)) return; first_ = from(j); first_.kind = (std::max)(1, first_.kind); wake_ = j[L"wake"].flag; const bool was = front_; front_ = j[L"front"].flag; save(); if (was != front_) rank(); s_.tellMonitor(json()); return; }
    if (what == L"site") { sites_.erase(id); save(); changed(); return; } auto t = tab(_wtoi(a.c_str())); if (!t) return;
    if (what == L"flip") { auto p = of(*t); if (p.kind) p.kind = 0; else p = first_; set(t, p); } else if (what == L"set") { Json j; if (Json::parse(toUtf8(b), j)) { auto p = from(j); p.rec = of(*t).rec; set(t, p); } }
    else if (what == L"reset") { auto p = first_; set(t, p); } else if (what == L"record") record(t); else if (what == L"play") play(t);
    else if (what == L"unrec") { auto p = of(*t); DeleteFileW((folder() + L"\\" + p.rec + L".json").c_str()); std::erase_if(takes_, [&](auto& k) { return k.name == p.rec; }); p.rec.clear(); set(t, p); }
}
