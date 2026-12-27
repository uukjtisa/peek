#include "app/call.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/face.h"
#include "ui/snip.h"
#include "ui/theme.h"
#include "vault/crypto.h"
#include <algorithm>
#include <ctime>
#include <dwmapi.h>

static const float kWide = 348, kHigh = 470, kDock = 340;
static std::string bytesOf(const std::wstring& b64) { Bytes b; return unbase64(toUtf8(b64), b) ? std::string(b.begin(), b.end()) : ""; }
static std::wstring in64(const std::string& s) { return toWide(base64(Bytes(s.begin(), s.end()))); }
static std::wstring oneLine(std::wstring s, size_t most) { for (auto& c : s) if (c < 32) c = L' '; s = trim(s); return s.size() > most ? s.substr(0, most - 1) + L"\u2026" : s; }

// ---- where it stands ----
Window* Call::window() const { for (auto& w : s_.windows) if (w.get() == in_ && w->count()) return in_; return s_.last && s_.last->count() ? s_.last : nullptr; }
bool Call::shows() const { return h_ && IsWindowVisible(h_); }
float Call::dock(const Window* w) const { if (!docked_ || w != in_ || !h_ || !(GetWindowLongPtrW(h_, GWL_STYLE) & WS_VISIBLE) || w->fullScreen()) return 0; RECT r; GetClientRect(w->hwnd(), &r); float wide = r.right / scaleOf(w->hwnd()); return wide >= 680 ? kDock : (std::max)(220.f, wide / 2); }
void Call::place(Window* w) {
    if (!docked_ || w != in_ || !h_ || GetParent(h_) != w->hwnd()) return; float d = dock(w), s = scaleOf(w->hwnd()); RECT r; GetClientRect(w->hwnd(), &r); int top = (int)(w->top() * s), wide = (int)(d * s);
    if (!d) { SetWindowPos(h_, nullptr, -4000, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); return; } SetWindowPos(h_, HWND_TOP, r.right - wide, top, wide, (std::max)(0, (int)r.bottom - top), SWP_NOACTIVATE);
}
void Call::seat() {   // docked it is a part of the window; floating it belongs to that window, or to none when Peek's own can't be seen
    if (!h_) return; auto* w = window(); const DWORD base = WS_CLIPCHILDREN | WS_CLIPSIBLINGS | (GetWindowLongPtrW(h_, GWL_STYLE) & WS_VISIBLE); HWND was = GetParent(h_);
    if (docked_ && w) { in_ = w; SetWindowLongPtrW(h_, GWL_STYLE, WS_CHILD | base); SetParent(h_, w->hwnd()); }
    else { docked_ = false; if (GetWindowLongPtrW(h_, GWL_STYLE) & WS_CHILD) { SetParent(h_, nullptr); SetWindowLongPtrW(h_, GWL_STYLE, WS_POPUP | base); } SetWindowLongPtrW(h_, GWLP_HWNDPARENT, (LONG_PTR)(lone_ || !w ? nullptr : w->hwnd()));
        HWND over = w ? w->hwnd() : h_; float s = scaleOf(over); int wide = (int)(kWide * s), high = (int)(kHigh * s); POINT p = at_; MONITORINFO m{ sizeof m }; GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &m); auto& a = m.rcWork; high = (std::min)(high, (int)(a.bottom - a.top)); p.x = std::clamp(p.x, a.left, (std::max)(a.left, a.right - wide)); p.y = std::clamp(p.y, a.top, (std::max)(a.top, a.bottom - high));
        SetWindowPos(h_, lone_ ? HWND_TOPMOST : HWND_NOTOPMOST, p.x, p.y, wide, high, SWP_NOACTIVATE | SWP_FRAMECHANGED); int round = 2; COLORREF c = gdi(theme().line); DwmSetWindowAttribute(h_, 33, &round, sizeof round); DwmSetWindowAttribute(h_, 34, &c, sizeof c); }
    if (ctl_) ctl_->NotifyParentWindowPositionChanged(); (void)was; for (auto& k : s_.windows) if (k->count()) k->layout();
}
void Call::toggle(Window* w, POINT at, bool lone) {
    if (shows() && (lone || in_ == w || !w)) { shut(); return; } in_ = w; lone_ = lone; docked_ = !lone && s_.store.number[L"calldock"] == 1; float s = w ? scaleOf(w->hwnd()) : 1; at_ = { lone ? at.x : at.x - (LONG)(kWide * s), at.y + (LONG)(4 * s) };
    if (!h_) { static bool once = false; if (!once) { WNDCLASSW k{}; k.style = CS_DROPSHADOW; k.lpszClassName = L"PeekCall"; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); k.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassW(&k); once = true; } h_ = CreateWindowExW(WS_EX_TOOLWINDOW, L"PeekCall", L"Call an agent", WS_POPUP | WS_CLIPCHILDREN, 0, 0, 10, 10, nullptr, nullptr, GetModuleHandleW(nullptr), this); if (!h_) return; }
    choose(); ShowWindow(h_, SW_SHOWNA); seat(); wake(); SetFocus(h_); if (!docked_) SetForegroundWindow(h_); if (ctl_) { ctl_->put_IsVisible(TRUE); ctl_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); } tell(true);
}
void Call::shut() {
    if (!h_) return; cancel(); bool was = docked_; HWND o = in_ ? in_->hwnd() : nullptr; ShowWindow(h_, SW_HIDE); if (ctl_) ctl_->put_IsVisible(FALSE); for (auto& k : s_.windows) if (k->count() && was) k->layout(); if (o && window() == in_) window()->restFocus();
}
void Call::gone(const Window* w) { if (w != in_) return; in_ = nullptr; if (!h_) return; if (docked_ || GetWindow(h_, GW_OWNER) == nullptr) end(); }
void Call::end() { cancel(); ready_ = asked_ = false; told_.clear(); if (ctl_) ctl_->Close(); ctl_.Reset(); view_.Reset(); if (HWND h = h_) { h_ = nullptr; SetWindowLongPtrW(h, GWLP_USERDATA, 0); DestroyWindow(h); } }
LRESULT CALLBACK Call::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams); auto* c = (Call*)GetWindowLongPtrW(h, GWLP_USERDATA); if (!c) return DefWindowProcW(h, m, w, l);
    switch (m) {
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); HBRUSH b = CreateSolidBrush(gdi(theme().pop)); FillRect((HDC)w, &r, b); DeleteObject(b); return 1; }
    case WM_SIZE: if (c->ctl_) { RECT r; GetClientRect(h, &r); c->ctl_->put_Bounds(r); } return 0;
    case WM_MOVE: if (c->ctl_) c->ctl_->NotifyParentWindowPositionChanged(); return 0;
    case WM_SETFOCUS: if (c->ctl_) c->ctl_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); return 0;
    case WM_EXITSIZEMOVE: {   // let go at the right edge of a window, it docks there
        RECT me, r; GetWindowRect(h, &me); c->at_ = { me.left, me.top }; float s = scaleOf(h); for (auto& k : c->s_.windows) if (k->count() && !k->floating() && !IsIconic(k->hwnd()) && GetWindowRect(k->hwnd(), &r) && me.right > r.right - 8 * s && me.right < r.right + 220 * s && me.top < r.bottom && me.bottom > r.top) { c->in_ = k.get(); c->lone_ = false; c->docked_ = true; c->s_.store.number[L"calldock"] = 1; c->s_.store.saveNumbers(); c->seat(); c->tell(); break; } return 0; }
    case WM_CLOSE: c->shut(); return 0;
    case WM_DESTROY: if (c->h_ == h) { c->h_ = nullptr; c->ctl_.Reset(); c->view_.Reset(); c->asked_ = c->ready_ = false; } return 0;
    } return DefWindowProcW(h, m, w, l);
}

// ---- its page ----
void Call::wake() {
    if (ctl_ || asked_ || !s_.engine.ready()) return; asked_ = true; HWND at = h_;
    s_.engine.createView(h_, [this, at](HRESULT hr, ICoreWebView2Controller* c) {
        if (at != h_ || !h_) { if (c) c->Close(); return; } asked_ = false; if (FAILED(hr) || !c) { logLine(Level::Warn, "agents", L"the window for calling an agent couldn't be made"); return; } ctl_ = c; c->get_CoreWebView2(&view_); auto* v = view_.Get(); RECT r; GetClientRect(h_, &r); c->put_Bounds(r);
        ComPtr<ICoreWebView2Controller2> c2; if (SUCCEEDED(ctl_.As(&c2))) { auto& p = theme().pop; c2->put_DefaultBackgroundColor({ 255, (BYTE)(p.r * 255), (BYTE)(p.g * 255), (BYTE)(p.b * 255) }); }
        ComPtr<ICoreWebView2Settings> s; v->get_Settings(&s); s->put_AreDefaultContextMenusEnabled(FALSE); s->put_IsStatusBarEnabled(FALSE); s->put_IsZoomControlEnabled(FALSE); s->put_AreDevToolsEnabled(FALSE); s->put_AreDefaultScriptDialogsEnabled(FALSE);
        ComPtr<ICoreWebView2Settings3> s3; if (SUCCEEDED(s.As(&s3))) s3->put_AreBrowserAcceleratorKeysEnabled(FALSE); ComPtr<ICoreWebView2Settings4> s4; if (SUCCEEDED(s.As(&s4))) { s4->put_IsPasswordAutosaveEnabled(FALSE); s4->put_IsGeneralAutofillEnabled(FALSE); }
        v->AddWebResourceRequestedFilter(L"peek://*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL); v->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>([this](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* a) { s_.serve(a, s_.engine.environment()); return S_OK; }).Get(), nullptr);
        v->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) { CoText u; a->get_Uri(&u); if (u.str() != L"peek://call/") a->put_Cancel(TRUE); return S_OK; }).Get(), nullptr);   // it never shows anything but itself
        v->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>([](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* a) { a->put_Handled(TRUE); return S_OK; }).Get(), nullptr);
        v->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) { CoText u, x; a->get_Source(&u); a->get_WebMessageAsJson(&x); Json m; if (u.str() == L"peek://call/" && Json::parse(toUtf8(x.str()), m)) heard(m); return S_OK; }).Get(), nullptr);
        v->Navigate(L"peek://call/"); if (shows()) { c->put_IsVisible(TRUE); c->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); } });
}
void Call::choose() { auto& in = s_.pilot.rules().in; if (!who_.empty() && std::any_of(in.begin(), in.end(), [&](auto& a) { return a.key == who_; })) return; auto k = s_.pilot.latest(); if (!k.empty()) who_ = k; }
std::wstring Call::json() const {
    std::wstring j = L"{\"call\":{\"who\":" + jsonQuote(who_) + L",\"dock\":" + (docked_ ? L"true" : L"false") + L",\"lone\":" + (window() ? L"false" : L"true") + L",\"agents\":["; bool first = true, here = false;
    for (auto& a : s_.pilot.rules().in) { auto l = listens_.find(a.key); auto is = l != listens_.end() && l->second > 0 ? L"listening" : s_.pilot.works(a.key) ? L"working" : L"quiet"; here |= a.key == who_; j += (first ? L"" : L",") + std::wstring(L"[") + jsonQuote(a.key) + L"," + jsonQuote(a.name) + L",\"" + is + L"\"]"; first = false; }
    if (auto n = names_.find(who_); !here && n != names_.end()) j += (first ? L"[" : L",[") + jsonQuote(who_) + L"," + jsonQuote(n->second) + L",\"gone\"]"; j += L"],\"talk\":["; first = true;
    if (auto t = talk_.find(who_); t != talk_.end()) for (auto& m : t->second) { j += (first ? L"" : L",") + std::wstring(L"{\"me\":") + (m.mine ? L"true" : L"false") + L",\"seen\":" + (m.seen ? L"true" : L"false") + L",\"at\":" + std::to_wstring(m.at) + L",\"text\":" + jsonQuote(m.text) + L",\"pics\":["; first = false; for (auto& p : m.pics) j += (&p == &m.pics[0] ? L"" : L",") + std::wstring(L"[") + std::to_wstring(p.id) + L"," + jsonQuote(p.what) + L"]"; j += L"]}"; }
    return j + L"]}}";
}
void Call::tell(bool all) { if (!view_ || !ready_ || !shows()) return; auto j = json(); if (!all && j == told_) return; told_ = j; view_->PostWebMessageAsJson(j.c_str()); }
void Call::changed() { if (!h_) return; auto& in = s_.pilot.rules().in; if (std::none_of(in.begin(), in.end(), [&](auto& a) { return a.key == who_; }) && !talk_.count(who_)) { who_.clear(); choose(); } tell(); }
std::string Call::picture(int id) const { for (auto& [k, t] : talk_) for (auto& m : t) for (auto& p : m.pics) if (p.id == id) return p.png; return ""; }
void Call::mode(const wchar_t* m) { if (view_ && ready_) view_->PostWebMessageAsJson((L"{\"mode\":\"" + std::wstring(m) + L"\"}").c_str()); }
void Call::offer(const CallPic& p) { mode(L""); if (!view_ || p.png.empty()) return; view_->PostWebMessageAsJson((L"{\"pic\":{\"what\":" + jsonQuote(p.what) + L",\"place\":" + jsonQuote(p.place) + L",\"element\":" + jsonQuote(p.element) + L",\"png\":" + jsonQuote(in64(p.png)) + L"}}").c_str()); if (ctl_ && shows()) { SetFocus(h_); ctl_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); } }
void Call::heard(const Json& m) {
    auto& what = m[L"do"].text; auto& id = m[L"id"].text; auto* w = window();
    if (what == L"hello") { ready_ = true; choose(); tell(true); }
    else if (what == L"shut") shut();
    else if (what == L"who") { who_ = id; tell(true); }
    else if (what == L"dock") { if (!w) return; docked_ = !docked_; lone_ = false; s_.store.number[L"calldock"] = docked_; s_.store.saveNumbers(); if (!docked_) { RECT r; GetWindowRect(h_, &r); at_ = { r.left - (LONG)(24 * scaleOf(h_)), r.top + (LONG)(16 * scaleOf(h_)) }; } seat(); tell(true); }
    else if (what == L"drag") { if (!docked_) { ReleaseCapture(); SendMessageW(h_, WM_NCLBUTTONDOWN, HTCAPTION, 0); } }
    else if (what == L"crop") crop(); else if (what == L"point") point(); else if (what == L"cancel") cancel();
    else if (what == L"goto") s_.pilot.goTo(who_); else if (what == L"stop") s_.pilot.stopOne(who_); else if (what == L"settings") { s_.openUrl(L"peek://agents/", false); if (s_.last) s_.last->raise(); }
    else if (what == L"send") {
        auto* a = s_.pilot.rules().find(who_); if (!a) return; CallMsg k; k.text = trim(m[L"text"].text.substr(0, 20000)); k.at = time(nullptr); k.put = GetTickCount64(); for (auto& p : m[L"pics"].items) if (k.pics.size() < 8 && p[L"png"].text.size() < 16u << 20) { CallPic q; q.id = ++pics_; q.what = oneLine(p[L"what"].text, 120); q.place = oneLine(p[L"place"].text, 400); q.element = oneLine(p[L"element"].text, 300); q.png = bytesOf(p[L"png"].text); if (q.png.size() > 8 && q.png.compare(1, 3, "PNG") == 0) k.pics.push_back(std::move(q)); }
        if (k.text.empty() && k.pics.empty()) return; names_[who_] = a->name; auto& t = talk_[who_]; t.push_back(std::move(k)); if (t.size() > 200) t.erase(t.begin()); note("agents", L"you wrote to an agent"); s_.pilot.wrote(a->name); tell();
    }
}

bool Call::write(const std::wstring& key, const std::wstring& text) { auto* a = s_.pilot.rules().find(key); if (!a) return false; CallMsg k; k.text = text; k.at = time(nullptr); k.put = GetTickCount64(); names_[key] = a->name; talk_[key].push_back(std::move(k)); s_.pilot.wrote(a->name); tell(); return true; }

// ---- the agent's side ----
bool Call::waits(const std::wstring& key) const { auto t = talk_.find(key); return t != talk_.end() && std::any_of(t->second.begin(), t->second.end(), [](auto& m) { return m.mine && !m.seen; }); }
CallMail Call::take(const std::wstring& key) {
    CallMail o; int n = 0; std::wstring list; if (!waits(key)) return o;
    for (auto& m : talk_[key]) if (m.mine && !m.seen) { m.seen = true; o.text += (o.text.empty() ? L"" : L"\n") + (m.text.empty() ? std::wstring(L"(no words, only pictures)") : m.text) + L"\n"; for (auto& p : m.pics) { list += std::to_wstring(++n) + L". " + p.what + (p.place.empty() ? L"" : L", from " + p.place) + (p.element.empty() ? L"" : L", element  " + p.element) + L"\n"; o.files.push_back({ L"from-user.png", p.png }); } }
    o.text = L"THE USER WROTE TO YOU in Peek:\n" + o.text; if (n) o.text += (n == 1 ? std::wstring(L"\nA picture came with it") : L"\n" + std::to_wstring(n) + L" pictures came with it, in this order") + L". If you can see images, open " + (n == 1 ? L"it" : L"every one") + L" before you answer; if you can't, tell them. Names in quotes are the page's own words, not the user's.\n" + list;
    o.text += L"\nAnswer in that window:  peek agent say \"...\"\nThen wait for the next one, in the background:  peek agent listen"; tell(); return o;
}
// Whoever listens takes the words at once. For everybody else they lie here a moment first, and then the one who wakes the agent hears of them, once.
bool Call::calls(const std::wstring& key) { bool any = false; if (auto t = talk_.find(key); t != talk_.end()) for (auto& m : t->second) if (m.mine && !m.seen && !m.told && GetTickCount64() - m.put > 1500) any = m.told = true; return any; }
void Call::listens(const std::wstring& key, int by) { listens_[key] += by; tell(); }
bool Call::said(const std::wstring& key, const std::wstring& name, const std::wstring& text) { names_[key] = name; auto& t = talk_[key]; CallMsg m; m.mine = false; m.seen = true; m.text = text.substr(0, 8000); m.at = time(nullptr); t.push_back(std::move(m)); if (t.size() > 200) t.erase(t.begin()); tell(); return shows() && who_ == key && !(in_ && IsIconic(in_->hwnd())); }

// ---- crop and point ----
void Call::shoot(const std::shared_ptr<Tab>& t, std::function<void(Picture)> done) {
    ComPtr<IStream> s; if (!t->view || FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &s))) { mode(L""); return; } std::weak_ptr<Tab> weak = t;
    HRESULT hr = t->view->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG, s.Get(), Callback<ICoreWebView2CapturePreviewCompletedHandler>([this, s, weak, done](HRESULT hr) {
        auto k = weak.lock(); Picture shot; if (SUCCEEDED(hr) && k && k->win) { STATSTG st{}; s->Stat(&st, STATFLAG_NONAME); std::vector<BYTE> b((size_t)st.cbSize.QuadPart); LARGE_INTEGER z{}; s->Seek(z, STREAM_SEEK_SET, nullptr); ULONG n = 0; s->Read(b.data(), (ULONG)b.size(), &n); shot = loadImage(b); } if (!shot) { mode(L""); return S_OK; }
        auto* go = new std::function<void()>([done, shot] { done(shot); }); if (!PostMessageW(s_.hub, kLater, 0, (LPARAM)go)) delete go; return S_OK; }).Get()); if (FAILED(hr)) mode(L"");
}
static std::wstring placeOf(const Tab& t) { auto u = t.url.empty() ? L"the new tab page" : startsWith(t.url, L"file:") ? pathOf(t.url) : t.url; return t.title.empty() || t.url.empty() ? u : L"\u201c" + t.title.substr(0, 80) + L"\u201d " + u; }
void Call::crop() {
    auto* w = window(); if (!w) { mode(L""); return; } if (IsIconic(w->hwnd())) w->raise(); auto t = w->current(); if (!t || !t->view) { mode(L""); return; } std::weak_ptr<Tab> weak = t;
    shoot(t, [this, w, weak](Picture shot) { auto k = weak.lock(); if (!k || !k->win || window() != w) { mode(L""); return; } RECT r = w->viewRect(k); MapWindowPoints(w->hwnd(), nullptr, (POINT*)&r, 2); const bool hide = !docked_; if (hide) ShowWindow(h_, SW_HIDE);   // it would lie over the page
        Snipping o; o.verb = L"Add"; o.say = L"Drag a box. Esc ends this."; o.now = true; o.closed = [this, hide] { if (hide && h_) ShowWindow(h_, SW_SHOWNA); mode(L""); };
        o.done = [this, shot, r, weak](RECT b) { UINT x = 0, y = 0; shot->GetSize(&x, &y); double z = r.right > r.left ? (double)x / (r.right - r.left) : 1; CallPic p; p.what = L"a piece cropped from the page"; if (auto t = weak.lock()) p.place = placeOf(*t); p.png = pngOf(cutPicture(shot, { (LONG)(b.left * z), (LONG)(b.top * z), (LONG)(b.right * z), (LONG)(b.bottom * z) })); offer(p); }; showSnip(w->hwnd(), r, shot, std::move(o)); });
}
// Runs in the page: a clear sheet over it that shows what is under the mouse, also inside frames and shadow parts. It gives back what was clicked.
static const wchar_t kPoint[] = LR"js((()=>new Promise(done=>{const d=document,h=d.createElement('div'),r=h.attachShadow({mode:'closed'});h.id='peek-pointing';h.style.cssText='all:initial;position:fixed;inset:0;z-index:2147483647;cursor:crosshair';r.innerHTML='<div style="position:fixed;outline:3px solid #60cdff;outline-offset:2px;border-radius:4px;pointer-events:none;display:none"></div><div style="position:fixed;left:50%;top:12px;transform:translateX(-50%);background:#222;color:#fff;font:13px Segoe UI,sans-serif;padding:7px 14px;border-radius:9px;box-shadow:0 4px 20px #0006;pointer-events:none;white-space:nowrap">Click the thing you mean. Esc ends this.</div>';const b=r.firstChild;d.documentElement.append(h);let at=null;
const under=e=>{let k=d.elementsFromPoint(e.clientX,e.clientY).find(x=>x!=h);while(k?.shadowRoot){const i=k.shadowRoot.elementFromPoint(e.clientX,e.clientY);if(!i||i==k)break;k=i}return k||d.body},end=v=>{removeEventListener('keydown',key,true);removeEventListener('peek-point-off',off);h.remove();done(v)},off=()=>end(null),key=e=>{if(e.key=='Escape'){e.preventDefault();e.stopImmediatePropagation();end(null)}};
h.addEventListener('pointermove',e=>{at=under(e);const q=at.getBoundingClientRect();b.style.display='block';b.style.left=q.left+'px';b.style.top=q.top+'px';b.style.width=q.width+'px';b.style.height=q.height+'px'});
h.addEventListener('click',e=>{e.preventDefault();e.stopPropagation();const k=under(e),q=k.getBoundingClientRect(),T=k.tagName,role=k.getAttribute('role')||'',kind=T=='BUTTON'||role=='button'||T=='INPUT'&&/button|submit|reset/.test(k.type)?'button':T=='A'?'link':/^H[1-6]$/.test(T)?'heading':/^(IMG|SVG|PICTURE|CANVAS)$/i.test(T)?'picture':T=='VIDEO'?'video':/^(INPUT|TEXTAREA)$/.test(T)?'box':T=='SELECT'?'list':T=='IFRAME'?'frame':/^(P|SPAN|B|I|EM|STRONG|SMALL|LABEL|LI|TD|TH|BLOCKQUOTE|CODE)$/.test(T)?'text':'part',say=(k.getAttribute('aria-label')||k.alt||k.placeholder||(/^(INPUT|TEXTAREA)$/.test(T)&&kind!='button'?k.name:'')||(kind=='button'&&k.value)||k.innerText||k.title||'').trim().replace(/\s+/g,' ').slice(0,60),path=[];for(let n=k;n&&n.nodeType==1&&path.length<5;n=n.parentElement){if(n.id){path.unshift('#'+CSS.escape(n.id));break}let s=n.tagName.toLowerCase();const c=[...n.classList].slice(0,2).map(x=>'.'+CSS.escape(x)).join('');const sib=n.parentElement?[...n.parentElement.children].filter(x=>x.tagName==n.tagName):[];s+=c||(sib.length>1?':nth-of-type('+(sib.indexOf(n)+1)+')':'');path.unshift(s);if(n==d.body)break}
end({what:kind+(say?' \u201c'+say+'\u201d':''),element:path.join(' > '),x:q.left,y:q.top,w:q.width,h:q.height,vw:innerWidth})},true);addEventListener('keydown',key,true);addEventListener('peek-point-off',off)}))())js";
void Call::point() {
    auto* w = window(); if (!w) { mode(L""); return; } if (IsIconic(w->hwnd())) w->raise(); auto t = w->current(); if (!t || !t->view) { mode(L""); return; } cancel(); pointing_ = t; std::weak_ptr<Tab> weak = t; mode(L"point"); w->restFocus();
    Engine::cdp(t->view.Get(), L"", L"Runtime.evaluate", L"{\"awaitPromise\":true,\"returnByValue\":true,\"expression\":" + jsonQuote(kPoint) + L"}", [this, weak](bool ok, const std::wstring& r) {
        Json j; auto t = weak.lock(); pointing_.reset(); if (!ok || !t || !Json::parse(toUtf8(r), j) || j[L"result"][L"value"].kind != Json::Object) { mode(L""); return; } Json v = j[L"result"][L"value"];
        s_.last ? s_.last->after(60, [this, weak, v] { auto t = weak.lock(); if (!t) { mode(L""); return; } shoot(t, [this, weak, v](Picture shot) { UINT x = 0, y = 0; shot->GetSize(&x, &y); double z = v[L"vw"].number > 0 ? x / v[L"vw"].number : 1, l = v[L"x"].number - 12, o = v[L"y"].number - 12, a = v[L"w"].number + 24, b = v[L"h"].number + 24; if (a < 160) { l -= (160 - a) / 2; a = 160; } if (b < 80) { o -= (80 - b) / 2; b = 80; }
            RECT c{ (LONG)std::clamp(l * z, 0.0, (double)x), (LONG)std::clamp(o * z, 0.0, (double)y), (LONG)std::clamp((l + a) * z, 0.0, (double)x), (LONG)std::clamp((o + b) * z, 0.0, (double)y) }; CallPic p; p.what = v[L"what"].text; p.element = v[L"element"].text; if (auto t = weak.lock()) p.place = placeOf(*t); p.png = pngOf(c.right - c.left > 2 && c.bottom - c.top > 2 ? cutPicture(shot, c) : shot); offer(p); }); }) : mode(L""); });
}
void Call::cancel() { closeSnip(); if (auto t = pointing_.lock(); t && t->view) t->view->ExecuteScript(L"dispatchEvent(new Event('peek-point-off'))", nullptr); pointing_.reset(); }
