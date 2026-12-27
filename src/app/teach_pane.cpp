#include "app/teach_pane.h"
#include "app/shared.h"
#include "app/window.h"
#include "common/log.h"
#include "ui/theme.h"
#include <algorithm>
#include <thread>

static const float kWide = 376;
TabRef TeachPane::front() const { return in_ && in_->count() ? in_->current() : nullptr; }
bool TeachPane::on(const TabRef& t) const { return shows() && t && t == front(); }

// ---- where it stands: a part of its window, left of the window for calling an agent when that is docked too ----
float TeachPane::dock(const Window* w) const { if (w != in_ || !h_ || !(GetWindowLongPtrW(h_, GWL_STYLE) & WS_VISIBLE) || w->fullScreen()) return 0; RECT r; GetClientRect(w->hwnd(), &r); float wide = r.right / scaleOf(w->hwnd()) - s_.call.dock(w); return wide >= 760 ? kWide : (std::max)(240.f, wide / 2); }
void TeachPane::place(Window* w) {
    if (w != in_ || !h_) return; float d = dock(w), s = scaleOf(w->hwnd()); RECT r; GetClientRect(w->hwnd(), &r); int top = (int)(w->top() * s), wide = (int)(d * s), side = (int)(s_.call.dock(w) * s);
    if (!d) { SetWindowPos(h_, nullptr, -4000, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); return; } SetWindowPos(h_, HWND_TOP, r.right - side - wide, top, wide, (std::max)(0, (int)r.bottom - top), SWP_NOACTIVATE);
}
void TeachPane::open(Window* w) {
    if (!w || w->floating()) return; if (shows() && in_ == w) { shut(); return; } auto* was = in_; if (h_ && was != w) { end(); if (was) was->layout(); } in_ = w; tab_ = w->current(); note_.clear(); found_ = {}; under_ = {}; seen_ = false;
    if (!h_) { static bool once = false; if (!once) { WNDCLASSW k{}; k.lpszClassName = L"PeekTeach"; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); k.hCursor = LoadCursorW(nullptr, IDC_ARROW); RegisterClassW(&k); once = true; } h_ = CreateWindowExW(0, L"PeekTeach", L"Teach the shield", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 10, 10, w->hwnd(), nullptr, GetModuleHandleW(nullptr), this); if (!h_) return; }
    ShowWindow(h_, SW_SHOWNA); w->layout(); w->refresh(); wake(); if (ctl_) ctl_->put_IsVisible(TRUE); look(0);
}
void TeachPane::shut() { if (!h_) return; run_++; if (auto t = front()) { mark(t, nullptr); s_.shield.stopPicking(t); } points_ = false; ShowWindow(h_, SW_HIDE); if (ctl_) ctl_->put_IsVisible(FALSE); if (in_) { in_->layout(); in_->restFocus(); } }
void TeachPane::gone(const Window* w) { if (w == in_) { end(); in_ = nullptr; } }
void TeachPane::end() { run_++; ready_ = asked_ = points_ = false; if (ctl_) ctl_->Close(); ctl_.Reset(); view_.Reset(); if (HWND h = h_) { h_ = nullptr; SetWindowLongPtrW(h, GWLP_USERDATA, 0); DestroyWindow(h); } }
LRESULT CALLBACK TeachPane::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams); auto* c = (TeachPane*)GetWindowLongPtrW(h, GWLP_USERDATA); if (!c) return DefWindowProcW(h, m, w, l);
    switch (m) {
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); HBRUSH b = CreateSolidBrush(gdi(theme().bar)); FillRect((HDC)w, &r, b); DeleteObject(b); return 1; }
    case WM_SIZE: if (c->ctl_) { RECT r; GetClientRect(h, &r); c->ctl_->put_Bounds(r); } return 0;
    case WM_MOVE: if (c->ctl_) c->ctl_->NotifyParentWindowPositionChanged(); return 0;
    case WM_SETFOCUS: if (c->ctl_) c->ctl_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); return 0;
    case WM_DESTROY: if (c->h_ == h) { c->h_ = nullptr; c->ctl_.Reset(); c->view_.Reset(); c->asked_ = c->ready_ = false; } return 0;
    } return DefWindowProcW(h, m, w, l);
}
void TeachPane::wake() {
    if (ctl_ || asked_ || !s_.engine.ready()) return; asked_ = true; HWND at = h_;
    s_.engine.createView(h_, [this, at](HRESULT hr, ICoreWebView2Controller* c) {
        if (at != h_ || !h_) { if (c) c->Close(); return; } asked_ = false; if (FAILED(hr) || !c) { logLine(Level::Warn, "shield", L"the panel for teaching couldn't be made"); return; } ctl_ = c; c->get_CoreWebView2(&view_); auto* v = view_.Get(); RECT r; GetClientRect(h_, &r); c->put_Bounds(r);
        ComPtr<ICoreWebView2Controller2> c2; if (SUCCEEDED(ctl_.As(&c2))) { auto& p = theme().bar; c2->put_DefaultBackgroundColor({ 255, (BYTE)(p.r * 255), (BYTE)(p.g * 255), (BYTE)(p.b * 255) }); }
        ComPtr<ICoreWebView2Settings> s; v->get_Settings(&s); s->put_AreDefaultContextMenusEnabled(FALSE); s->put_IsStatusBarEnabled(FALSE); s->put_IsZoomControlEnabled(FALSE); s->put_AreDevToolsEnabled(FALSE); s->put_AreDefaultScriptDialogsEnabled(FALSE);
        ComPtr<ICoreWebView2Settings3> s3; if (SUCCEEDED(s.As(&s3))) s3->put_AreBrowserAcceleratorKeysEnabled(FALSE); ComPtr<ICoreWebView2Settings4> s4; if (SUCCEEDED(s.As(&s4))) { s4->put_IsPasswordAutosaveEnabled(FALSE); s4->put_IsGeneralAutofillEnabled(FALSE); }
        v->AddWebResourceRequestedFilter(L"peek://*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL); v->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>([this](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* a) { s_.serve(a, s_.engine.environment()); return S_OK; }).Get(), nullptr);
        v->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) { CoText u; a->get_Uri(&u); if (u.str() != L"peek://teach/") a->put_Cancel(TRUE); return S_OK; }).Get(), nullptr);
        v->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>([](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* a) { a->put_Handled(TRUE); return S_OK; }).Get(), nullptr);
        v->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) { CoText u, x; a->get_Source(&u); a->get_WebMessageAsJson(&x); Json m; if (u.str() == L"peek://teach/" && Json::parse(toUtf8(x.str()), m)) heard(m); return S_OK; }).Get(), nullptr);
        v->Navigate(L"peek://teach/"); if (shows()) c->put_IsVisible(TRUE); });
}

// ---- what it knows ----
void TeachPane::turned(Window* w) { if (w != in_ || !shows()) return; auto t = front(); if (t == tab_.lock()) return; if (auto old = tab_.lock()) { mark(old, nullptr); s_.shield.stopPicking(old); } tab_ = t; points_ = false; found_ = {}; under_ = {}; note_.clear(); seen_ = false; look(0); }
void TeachPane::loaded(const TabRef& t) { if (!on(t)) return; under_ = {}; points_ = false; look(900); }
void TeachPane::look(int wait) {
    auto t = front(); int run = ++run_; if (!t || shieldHost(t->url).empty() || s_.shield.off(t->url)) { looking_ = false; found_ = {}; tell(); return; } looking_ = true; tell(); std::weak_ptr<Tab> w = t;
    in_->after((std::max)(wait, 30), [this, w, run] { auto t = w.lock(); if (run != run_ || !on(t) || !t->view) return;
        std::thread([this, w, run, &s = s_, call = pageCall(s_, t, std::make_shared<bool>(false))] {
            Survey v; bool ok = false; for (int i = 0; i < 3 && !ok; i++) { try { Xray x(call); x.open(); v = x.look(); ok = true; } catch (std::exception&) { Sleep(700); } }
            auto* go = new std::function<void()>([this, w, run, v, ok] { auto t = w.lock(); if (run != run_ || !on(t)) return; looking_ = false; seen_ = ok; found_ = v; tell(); s_.shield.blockedBy(t, [this, run](std::map<std::wstring, int> by) { if (run == run_) { stopped_ = std::move(by); tell(); } }); }); if (!PostMessageW(s.hub, kLater, 0, (LPARAM)go)) delete go; }).detach(); });
}
static std::wstring one(const Thing& k) { return L"{\"host\":" + jsonQuote(k.host) + L",\"kind\":" + jsonQuote(k.kind) + L",\"sel\":" + jsonQuote(k.sel) + L",\"name\":" + jsonQuote(k.name) + L",\"to\":" + jsonQuote(k.to) + L",\"tag\":" + jsonQuote(k.tag) + L",\"film\":" + (k.film ? L"true" : L"false") + L",\"clear\":" + (k.clear ? L"true" : L"false") + L",\"r\":[" + std::to_wstring((int)k.x) + L"," + std::to_wstring((int)k.y) + L"," + std::to_wstring((int)k.w) + L"," + std::to_wstring((int)k.h) + L"]}"; }
static std::wstring one(const Fix& f, int id = -1) { return L"{\"id\":" + std::to_wstring(id) + L",\"kind\":" + jsonQuote(f.kind) + L",\"site\":" + jsonQuote(f.site) + L",\"what\":" + jsonQuote(f.what) + L",\"value\":" + jsonQuote(f.value) + L",\"name\":" + jsonQuote(f.name) + L",\"by\":" + jsonQuote(f.by) + L",\"say\":" + jsonQuote(sayFix(f)) + L",\"at\":" + std::to_wstring(f.at) + L"}"; }
std::wstring TeachPane::json() const {
    auto t = front(); auto yes = [](bool b) { return b ? L"true" : L"false"; }; auto site = t ? shieldHost(t->url) : L""; std::wstring j = L"{\"teach\":{\"site\":" + jsonQuote(site) + L",\"off\":" + yes(t && !site.empty() && s_.shield.off(t->url)) + L",\"secret\":" + yes(t && t->secret) + L",\"looking\":" + yes(looking_) + L",\"seen\":" + yes(seen_) + L",\"points\":" + yes(points_) + L",\"note\":" + jsonQuote(note_) + L",\"high\":" + [&] { RECT r{}; if (in_ && t) r = in_->viewRect(t); return std::to_wstring((int)((r.bottom - r.top) / (in_ ? scaleOf(in_->hwnd()) : 1))); }(); bool first = true; auto put = [&](const std::wstring& x) { j += (first ? L"" : L",") + x; first = false; };
    j += L",\"hosts\":["; std::vector<std::wstring> had; for (auto& [h, u] : found_.frames) if (!h.empty() && std::find(had.begin(), had.end(), h) == had.end()) { had.push_back(h); put(jsonQuote(h)); } j += L"],\"things\":["; first = true; for (auto& k : found_.things) put(one(k)); j += L"],\"pick\":" + std::to_wstring(under_.pick) + L",\"under\":["; first = true; for (auto& k : under_.list) put(one(k));
    j += L"],\"ears\":["; first = true; for (auto& e : found_.ears) if (auto h = shieldHost(e.script); e.opens || (!h.empty() && s_.shield.adHost(h))) put(L"{\"host\":" + jsonQuote(e.host) + L",\"script\":" + jsonQuote(e.script) + L",\"from\":" + jsonQuote(h) + L",\"opens\":" + yes(e.opens) + L"}");
    j += L"],\"servers\":["; first = true; std::map<std::wstring, int> rest = stopped_; auto here = [&](const std::wstring& h) { return !h.empty() && (h == site || (h.size() > site.size() && h.compare(h.size() - site.size() - 1, std::wstring::npos, L"." + site) == 0)); }; auto server = [&](const std::wstring& h, const std::wstring& what, int n, int blocked) { put(L"{\"host\":" + jsonQuote(h) + L",\"what\":" + jsonQuote(what) + L",\"n\":" + std::to_wstring(n) + L",\"blocked\":" + std::to_wstring(blocked) + L",\"own\":" + yes(here(h)) + L",\"ad\":" + yes(s_.shield.adHost(h)) + L"}"); };
    for (auto& k : found_.servers) { int n = 0; if (auto i = rest.find(k.host); i != rest.end()) { n = i->second; rest.erase(i); } server(k.host, k.what, k.n, n); } for (auto& [h, n] : rest) if (!h.empty()) server(h, L"", 0, n);
    j += L"],\"tried\":["; first = true; if (t) for (auto& f : s_.shield.tried(*t)) put(one(f)); j += L"],\"taught\":["; first = true; int id = 0; for (auto& f : s_.shield.fixes()) { if ((!f.tab || (f.tab < 0 && t && t->secret)) && !site.empty() && (fixFor(f, site) || std::any_of(had.begin(), had.end(), [&](auto& h) { return fixFor(f, h); }) || f.site.empty())) put(one(f, id)); id++; }
    j += L"],\"agents\":["; first = true; for (auto& a : s_.pilot.rules().in) put(L"[" + jsonQuote(a.key) + L"," + jsonQuote(a.name) + L"]"); return j + L"]}}";
}
void TeachPane::tell() { if (view_ && ready_ && shows()) view_->PostWebMessageAsJson(json().c_str()); }

// ---- pointing ----
void TeachPane::picked(const TabRef& t, const Under& u) { if (!on(t)) return; under_ = u; points_ = false; note_.clear(); tell(); }
void TeachPane::size(const TabRef& t, int by) { if (!on(t) || under_.list.empty()) return; under_.pick = std::clamp(under_.pick + by, 0, (int)under_.list.size() - 1); s_.shield.outline(t, under_.list[under_.pick]); tell(); }
void TeachPane::pointing(const TabRef& t, bool on1) { if (!on(t)) return; points_ = on1; if (!on1) under_ = {}; tell(); }
// The outline on the page while the mouse is on a row of the panel.
void TeachPane::mark(const TabRef& t, const Thing* k) {
    if (!t || !t->view) return; if (!k) { t->view->ExecuteScript(L"document.getElementById('peek-pointing')?.remove()", nullptr); return; } wchar_t r[120]; swprintf_s(r, L"%.1f,%.1f,%.1f,%.1f,", k->x, k->y, k->w, k->h);
    t->view->ExecuteScript((LR"JS(((x,y,w,h,n)=>{let e=document.getElementById('peek-pointing');if(!e){e=document.createElement('div');e.id='peek-pointing';e.style.cssText='all:initial;position:fixed;inset:0;z-index:2147483647;pointer-events:none';const r=e.attachShadow({mode:'open'});r.innerHTML='<div style="position:fixed;box-sizing:border-box;border:2px solid #ff6b5e;border-radius:4px;box-shadow:0 0 0 1px #0009,0 0 0 9999px #0006"></div><span style="position:fixed;background:#ff6b5e;color:#2b0500;font:600 12px/21px Segoe UI,sans-serif;padding:0 8px;border-radius:4px;white-space:nowrap"></span>';document.documentElement.append(e)}const[b,s]=e.shadowRoot.children;Object.assign(b.style,{left:x+'px',top:y+'px',width:w+'px',height:h+'px'});s.textContent=n;Object.assign(s.style,{left:Math.max(4,x)+'px',top:(y>27?y-24:y+4)+'px'})})()JS" + std::wstring(r) + jsonQuote(k->name) + L")").c_str(), nullptr);
}
static Fix fixOf(const Json& v) { Fix f; f.kind = v[L"kind"].text; f.site = v[L"site"].text; f.what = v[L"what"].text; f.value = v[L"value"].text; f.name = v[L"name"].text.substr(0, 90); for (auto& h : v[L"in"].items) if (h.text != f.site) f.in.push_back(h.text); return f; }
void TeachPane::heard(const Json& m) {
    auto& what = m[L"do"].text; auto t = front(); note_.clear();
    if (what == L"hello") { ready_ = true; tell(); return; } if (what == L"shut") { shut(); return; } if (what == L"agents") { s_.openUrl(L"peek://agents/", false); return; } if (what == L"forget") { s_.shield.unteach((size_t)m[L"id"].number, t); return; } if (!t || shieldHost(t->url).empty()) return;
    if (what == L"mark") { Thing k; k.name = m[L"name"].text; auto& r = m[L"r"].items; if (r.size() == 4) { k.x = r[0].number; k.y = r[1].number; k.w = r[2].number; k.h = r[3].number; mark(t, &k); } }
    else if (what == L"unmark") mark(t, nullptr);
    else if (what == L"point") { mark(t, nullptr); if (points_ || !t->picking.empty()) { s_.shield.stopPicking(t); points_ = false; under_ = {}; } else { under_ = {}; points_ = true; s_.shield.pointAt(t); } tell(); }
    else if (what == L"choose") { int i = (int)m[L"id"].number; if (i >= 0 && i < (int)under_.list.size()) { under_.pick = i; s_.shield.outline(t, under_.list[i]); tell(); } }
    else if (what == L"try") { mark(t, nullptr); if (!t->picking.empty()) s_.shield.stopPicking(t); under_ = {}; points_ = false; for (auto& v : m[L"fixes"].items) { auto f = fixOf(v); if (auto no = s_.shield.teach(t, f, false); !no.empty()) note_ = no; } tell(); }
    else if (what == L"untry") { s_.shield.untry(t, fixOf(m[L"fix"])); tell(); }
    else if (what == L"rule") { std::vector<Fix> l; std::wstring why; if (!readRule(m[L"text"].text.substr(0, 1500), shieldHost(t->url), l, why)) note_ = why; else for (auto& f : l) { if (f.kind != L"hide" && !f.site.empty()) for (auto& [h, u] : found_.frames) if (!h.empty() && h != f.site) f.in.push_back(h); if (auto no = s_.shield.teach(t, f, false); !no.empty()) note_ = no; } tell(); }
    else if (what == L"keep") { s_.shield.keepTried(t, L""); look(400); }
    else if (what == L"undo") { s_.shield.dropTried(t, true); look(700); }
    else if (what == L"agent") { auto k = m[L"key"].text; auto text = trim(m[L"text"].text.substr(0, 4000)); if (!text.empty() && s_.call.write(k, text + L"\n\n(About tab " + std::to_wstring(t->id) + L", " + t->url.substr(0, 300) + L" . Teach the ad shield: peek agent help shield)")) note_ = L"Sent. The agent's answer comes in its own window."; else note_ = L"That agent isn't connected any more."; tell(); }
}
