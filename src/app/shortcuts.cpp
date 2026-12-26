#include "app/shortcuts.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "browser/zoom.h"
#include "common/log.h"
#include "common/text.h"

static std::wstring file(const Shared& s) { return s.data + L"\\shortcuts.json"; }
static std::wstring runAddress(int id) { return L"peek://run/" + std::to_wstring(id); }
static Combo held(UINT vk) {
    Combo c; c.vk = vk == VK_ADD ? VK_OEM_PLUS : vk == VK_SUBTRACT ? VK_OEM_MINUS : vk == VK_NUMPAD0 ? '0' : vk; c.ctrl = GetKeyState(VK_CONTROL) < 0; c.alt = GetKeyState(VK_MENU) < 0; c.shift = GetKeyState(VK_SHIFT) < 0; if (c.ctrl && !c.alt && (vk == VK_OEM_PLUS || vk == VK_ADD)) c.shift = false;   // the plus of some keyboards needs Shift
    return c;
}
static bool altGr() { return GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_RMENU) < 0; }   // that types letters on many keyboards

void Shortcuts::begin() {
    std::string t; if (readFile(file(s_), t)) keys_.read(t); auto& n = s_.store.number;
    if (auto k = n.find(L"privpanic"); k != n.end() && k->second) { wipeKeys(k->second); n.erase(L"privpanic"); s_.store.saveNumbers(); }   // before 0.25 this one key had a place of its own
    keysOf = [this](const wchar_t* act) { return label(act); }; hotKeys(true);
}
void Shortcuts::end() { hotKeys(false); }
void Shortcuts::wipeKeys(int code) {   // as Settings sends it: the key, and 100, 200, 400 for Ctrl, Alt, Shift. Below 0: none. 0: as it was at first
    if (!code) keys_.back(L"privateclose"); else if (code < 0) while (!keys_.of(L"privateclose").empty()) keys_.drop(L"privateclose", 0); else { Combo c; c.vk = code & 0xFF; c.ctrl = code & 0x100; c.alt = code & 0x200; c.shift = code & 0x400; if (comboText(c).empty() || !comboTaken(c).empty()) return; keys_.give(L"privateclose", 0, c); } save();
}
void Shortcuts::restore(const std::string& json) { if (!keys_.read(json)) return; save(); }
void Shortcuts::save() { if (!writeFile(file(s_), keys_.text())) s_.failed("shortcuts", L"Your shortcuts couldn't be saved", L"The disk may be full. Peek tries again with the next change.", s_.data); hotKeys(true); tell(); s_.refreshAll(); }
void Shortcuts::hotKeys(bool on) {
    for (int id : hot_) UnregisterHotKey(s_.hub, kHotKeys + id); hot_.clear(); if (!on || s_.guest()) return; failed_.clear();
    for (auto& o : keys_.all()) if (o.everywhere && !o.keys.empty()) { auto& c = o.keys[0]; if (RegisterHotKey(s_.hub, kHotKeys + o.id, (c.ctrl ? MOD_CONTROL : 0) | (c.alt ? MOD_ALT : 0) | (c.shift ? MOD_SHIFT : 0) | MOD_NOREPEAT, c.vk)) hot_.insert(o.id); else failed_.insert(o.id); }
}
std::wstring Shortcuts::label(const std::wstring& act) const { auto k = keys_.of(act); return k.empty() ? L"" : comboText(k[0]); }

std::wstring Shortcuts::named(const std::wstring& act) const { auto k = label(act); if (!k.empty()) return k; auto* a = actOf(act); return a ? L"\u201c" + std::wstring(a->name) + L"\u201d" : L""; }

// ---- a key went down ----
Shortcuts::Did Shortcuts::pressed(Window* w, UINT vk, bool page) {
    if (altGr()) return No; auto c = held(vk); auto h = keys_.holder(c); const bool mine = startsWith(h, L"own") || keys_.changed(h); if (!mine) if (int x = w->ext_.byShortcut(vk); x >= 0) { w->runExtension(x); return Yes; }
    if (h.empty()) {
        if (c.ctrl && !c.alt && !c.shift && vk >= '1' && vk <= '8') { if ((int)(vk - '1') < w->count()) w->select(vk - '1'); return Yes; } if (c.ctrl && c.shift && !c.alt && vk == 'J' && !keys_.changed(L"tools")) return act(w, L"tools") ? Yes : No;
        return keys_.wasEngines(c) ? Off : No; }
    if (startsWith(h, L"own")) { start(w, _wtoi(h.c_str() + 3)); return Yes; }
    auto* a = actOf(h); if (a && a->engine) { bool first = false; for (auto& s : split(a->keys, L'|')) first |= comboOf(s) == c; return engineAct(w, h, first, page) ? Yes : No; }
    return act(w, h) ? Yes : No;
}
// The engine does these by itself when their first keys are pressed in a page. Peek steps in where the engine can't know better, and for any other keys.
bool Shortcuts::engineAct(Window* w, const std::wstring& id, bool first, bool page) {
    auto t = w->current(); const bool leave = first && page;
    if (id == L"back") { if (leave) return !t->past.empty() && w->jump(t, true); w->press(Part::Back, 0); return true; } if (id == L"forward") { if (leave && (!t->view || t->future.empty())) return false; w->press(Part::Forward, 0); return true; }
    if (id == L"reload") { if (leave) return false; w->press(Part::Reload, 0); return true; } if (id == L"print") { return w->print(t); }
    if (t->doc || startsWith(t->url, L"peek://")) {   // Peek's own viewers and pages listen for the keys themselves
        if (leave) return false; static const std::map<std::wstring, std::pair<const wchar_t*, const wchar_t*>> as = { { L"find", { L"f", L"KeyF" } }, { L"larger", { L"+", L"Equal" } }, { L"smaller", { L"-", L"Minus" } }, { L"normal", { L"0", L"Digit0" } } }; auto k = as.find(id); if (k == as.end() || !t->view) return false; if (!t->doc && id != L"find") { w->zoomTo(t, id == L"normal" ? 1 : zoomStep(t->zoom, id == L"larger" ? 1 : -1)); return true; }
        t->view->ExecuteScript((std::wstring(L"dispatchEvent(new KeyboardEvent('keydown',{key:") + jsonQuote(k->second.first) + L",code:" + jsonQuote(k->second.second) + L",ctrlKey:true,bubbles:true,cancelable:true}))").c_str(), nullptr); return true; }
    if (id == L"normal") { if (leave && t->zoom == 1) return false; w->zoomTo(t, 1); return true; } if (id == L"larger" || id == L"smaller") { if (leave) return false; double z = 1; if (t->ctl) t->ctl->get_ZoomFactor(&z); w->zoomTo(t, zoomStep(z, id == L"larger" ? 1 : -1)); return true; }
    if (id == L"find") { if (leave || !t->view) return false; ComPtr<ICoreWebView2_28> v; ComPtr<ICoreWebView2Find> f; ComPtr<ICoreWebView2Environment15> e; ComPtr<ICoreWebView2FindOptions> o; if (FAILED(t->view.As(&v)) || FAILED(v->get_Find(&f)) || FAILED(s_.engineFor(*t).environment()->QueryInterface(IID_PPV_ARGS(&e))) || FAILED(e->CreateFindOptions(&o))) return false; w->focusPage(); f->Start(o.Get(), nullptr); return true; }
    return false;
}
bool Shortcuts::act(Window* w, const std::wstring& id) {
    if (!w->count()) return false; auto t = w->current(); auto page = [&](const wchar_t* p) { s_.openUrl(std::wstring(L"peek://") + p + L"/", false); return true; }; if (auto* a = actOf(id); !a) return false; else if (a->engine) return engineAct(w, id, false, false);
    if (id == L"newtab") w->press(Part::Add, 0); else if (id == L"close") w->closeByHand(w->cur_); else if (id == L"reopen") w->reopen(); else if (id == L"next") w->moveOn(1); else if (id == L"previous") w->moveOn(-1); else if (id == L"last") w->select(w->count() - 1); else if (id == L"split") w->splitPick();
    else if (id == L"pin") w->pin(t, !t->pinned); else if (id == L"mute") { if (!t->view) return false; w->mute(t, !t->muted); w->say(t->muted ? L"Muted." : L"Not muted any more."); } else if (id == L"copytab") { if (t->secret) w->addSecret(t->url == L"peek://private/" ? L"" : t->url, w->cur_ + 1); else w->addTab(t->url, t->title, true, w->cur_ + 1); }
    else if (id == L"address") w->editAddress(); else if (id == L"openfile") w->openFile(); else if (id == L"bookmark") w->starMenu(); else if (id == L"edit") { if (!t->doc && !Viewer::editable(t->url)) return false; s_.viewer.edit(t); }
    else if (id == L"copyaddress") { if (t->url.empty()) return false; copyText(w->hwnd(), t->url); w->say(L"Address copied."); } else if (id == L"hide" || id == L"catch") { if (!startsWith(t->url, L"http")) { w->say(L"This works on websites."); return true; } s_.shield.pick(t, id == L"catch"); }
    else if (id == L"lens") { if (!s_.google.on()) return false; w->searchPart(); } else if (id == L"tools") { if (!t->view) return false; s_.tools.open(t); }
    else if (id == L"window") w->newWindow(); else if (id == L"full") w->setFull(!w->full_); else if (id == L"top") w->setPin(!w->pinned_); else if (id == L"phone") w->setPhone(!w->phone_); else if (id == L"bar") w->setHidden(!w->hidden_);
    else if (id == L"private") w->addSecret(L""); else if (id == L"privateclose") s_.priv.panic(w); else if (id == L"privatelock") s_.priv.lock(); else if (id == L"privateshot") { s_.priv.asked(w, L"shot", L""); w->say(s_.store.number[L"privshot"] == 1 ? L"Private tabs are black in screenshots now." : L"Private tabs show in screenshots now."); }
    else return page(id.c_str()); return true;
}

// ---- the user's own ----
bool Shortcuts::typed(Window* w, const std::wstring& text) { std::wstring rest; auto* o = keys_.byWord(text, rest); if (!o) return false; start(w, o->id, rest); return true; }
void Shortcuts::start(Window* w, int id, const std::wstring& rest) {
    auto* o = keys_.own(id); if (!o || !w->count()) return; note("shortcut", o->kind);
    if (o->kind == L"search") { auto u = rest.empty() ? toUrl(o->a.substr(0, o->a.find_first_of(L"/?#", o->a.find(L"://") == std::wstring::npos ? 0 : o->a.find(L"://") + 3))) : toUrl(fillWords(o->a, rest)); if (!u.empty()) { w->bar_.stopEdit(); w->navigate(w->current(), u); } return; }
    if (o->kind == L"steps") { steps(w, o->steps, 0); return; } TabRef made; OwnStep s{ o->kind, o->a, o->how }; w->after(0, [this, w, s]() { TabRef made; step(w, s, made); });
}
bool Shortcuts::step(Window* w, const OwnStep& s, TabRef& opened) {
    if (!w->count()) return false; if (s.kind == L"act") return act(w, s.a); if (s.kind == L"text") { type(s.a); return true; }
    if (s.kind == L"group") { if (!s_.store.group(_wtoi(s.a.c_str()))) { w->say(L"That group is gone."); return false; } s_.openGroup(_wtoi(s.a.c_str())); return true; } if (s.kind != L"site") return false;
    auto u = toUrl(s.a); if (u.empty() || startsWith(u, L"peek://run/")) return false; if (s.how == L"here") { opened = w->current(); w->navigate(opened, u); return true; } if (s.how == L"private") { opened = w->addSecret(u); return true; }
    if (s.how == L"top") { for (auto& k : s_.windows) if (k->floating() && k->count() && k->current()->aside && k->current()->url == u) { k->raise(); return true; } auto t = std::make_shared<Tab>(); t->url = u; t->aside = true; w->floatOut(t, 480, 620); if (t->win) { t->title = shortAddress(u); t->win->refresh(); } opened = t; return true; }
    for (auto& k : s_.windows) if (!k->floating() && k->show(u, false)) { s_.last = k.get(); k->raise(); return true; }   // it is already open
    if (s.how == L"window") { RECT r; GetWindowRect(w->hwnd(), &r); OffsetRect(&r, 40, 40); if (auto* n = s_.open(&r)) { n->addTab(u, L"", true); n->start(true); n->engineReady(); opened = n->current(); } return true; }
    opened = w->blank() ? w->current() : w->addTab(u, L"", true); if (opened->url.empty()) w->navigate(opened, u); return true;
}
void Shortcuts::steps(Window* w, std::vector<OwnStep> list, size_t at) {   // the next one waits until the page of this one is there, ten seconds at most
    if (at >= list.size()) return; auto alive = [this, w] { for (auto& k : s_.windows) if (k.get() == w) return w->count() > 0; return false; };
    w->after(at ? 60 : 0, [this, w, list = std::move(list), at, alive] { if (!alive()) return; TabRef made; step(w, list[at], made); auto* next = s_.last && s_.last->count() && !s_.last->floating() ? s_.last : w; if (at + 1 >= list.size()) return; if (!made) { steps(next, list, at + 1); return; }
        auto wait = std::make_shared<std::function<void(int)>>(); std::weak_ptr<Tab> t = made; std::weak_ptr<std::function<void(int)>> again = wait; auto run = [this, next, list, at] { for (auto& k : s_.windows) if (k.get() == next) { steps(next, list, at + 1); return; } };
        *wait = [this, next, t, run, again](int n) { auto k = t.lock(), dummy = k; if (!k || n > 50 || (n > 1 && k->view && !k->loading && !k->creating)) { run(); return; } if (auto f = again.lock()) next->after(200, [f, n] { (*f)(n + 1); }); }; (*wait)(0); });
}
void Shortcuts::home(const Own& o, bool on) {
    const auto u = runAddress(o.id); std::string t; Json j; auto f = s_.data + L"\\home.json"; if (readFile(f, t) && Json::parse(t, j) && j.fields.count(L"P")) { auto& p = j.fields[L"P"].items; auto n = p.size(); std::erase_if(p, [&](auto& e) { return e.items.size() > 1 && e.items[1].text == u; }); if (p.size() != n) writeFile(f, toUtf8(jsonText(j))); }
    if (std::string add; readFile(s_.data + L"\\home-add.txt", add)) { std::string keep; for (auto& l : split(toWide(add), L'\n')) if (!l.empty() && !startsWith(l, u + L"\t")) keep += toUtf8(l + L"\n"); if (keep != add) writeFile(s_.data + L"\\home-add.txt", keep); }
    if (on) s_.addToHome(o.name, u); else s_.tellHome();
}

// ---- text ----
static std::wstring clipText(HWND h) { std::wstring o; if (!OpenClipboard(h)) return o; if (HANDLE m = GetClipboardData(CF_UNICODETEXT)) if (auto* p = (const wchar_t*)GlobalLock(m)) { o = p; GlobalUnlock(m); } CloseClipboard(); return o.substr(0, 20000); }
void Shortcuts::type(const std::wstring& text) {
    wchar_t d[80]{}, h[40]{}; GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, nullptr, nullptr, d, 80, nullptr); GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, nullptr, nullptr, h, 40); auto s = fillText(text, d, h, text.find(L"{clipboard}") == std::wstring::npos ? L"" : clipText(s_.hub));
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid == GetCurrentProcessId() || !GetForegroundWindow()) { auto* w = s_.last; if (!w || !w->count() || !w->current()->view) return; if (w->bar_.editing()) { w->bar_.retype(w->bar_.typed() + s); return; } w->current()->view->CallDevToolsProtocolMethod(L"Input.insertText", (L"{\"text\":" + jsonQuote(s) + L"}").c_str(), nullptr); return; }
    std::vector<INPUT> in; for (wchar_t c : s) { if (c == L'\r') continue; INPUT i{}; i.type = INPUT_KEYBOARD; if (c == L'\n') i.ki.wVk = VK_RETURN; else { i.ki.wScan = c; i.ki.dwFlags = KEYEVENTF_UNICODE; } in.push_back(i); i.ki.dwFlags |= KEYEVENTF_KEYUP; in.push_back(i); }   // another program is in front: typed there
    if (!in.empty()) SendInput((UINT)in.size(), in.data(), sizeof(INPUT));
}
void Shortcuts::hot(int id) {
    auto* o = keys_.own(id); if (!o || !s_.last) return; auto* w = s_.last; if (w->floating()) for (auto& k : s_.windows) if (!k->floating()) w = k.get(); if (o->kind != L"text") { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); if (pid != GetCurrentProcessId() && o->how != L"top") w->raise(); start(w, id); return; }
    auto wait = std::make_shared<std::function<void(int)>>(); std::weak_ptr<std::function<void(int)>> again = wait; auto text = o->a; *wait = [this, w, text, again](int n) { bool down = false; for (int k : { VK_CONTROL, VK_MENU, VK_SHIFT }) down |= GetAsyncKeyState(k) < 0; if (!down || n > 60) { type(text); return; } if (auto f = again.lock()) w->after(30, [f, n] { (*f)(n + 1); }); }; (*wait)(0);   // letting go of the keys first, or they would change what is typed
}

// ---- peek://shortcuts ----
bool Shortcuts::records(const TabRef& t, UINT vk) {
    if (!recMode_ || rec_.lock() != t) return false; if (vk == VK_CONTROL || vk == VK_MENU || vk == VK_SHIFT || vk == VK_LWIN || vk == VK_RWIN) return false; auto c = held(vk); if (altGr() || comboText(c).empty() || (vk == VK_ESCAPE && !c.ctrl && !c.alt)) return false; if (!c.ctrl && !c.alt && !(vk >= VK_F1 && vk <= VK_F24)) return false; auto why = comboTaken(c); if (recMode_ == 2 && !why.empty()) return false;
    std::wstring h = keys_.holder(c), by; if (auto* o = keys_.own(startsWith(h, L"own") ? _wtoi(h.c_str() + 3) : 0)) by = o->name; else if (auto* a = actOf(h)) by = a->name; else if (int x = s_.ext.byShortcut(vk); x >= 0) by = s_.ext.all()[x].name; else if (c.ctrl && !c.alt && !c.shift && vk >= '1' && vk <= '8') by = L"Go to tab " + std::to_wstring(vk - '0');
    t->view->PostWebMessageAsJson((L"{\"pressed\":{\"text\":" + jsonQuote(comboText(c)) + L",\"why\":" + jsonQuote(why) + L",\"by\":" + jsonQuote(by) + L",\"id\":" + jsonQuote(h) + L"}}").c_str()); return true;
}
void Shortcuts::left(const Tab* t) { if (recMode_ && rec_.lock().get() == t) { recMode_ = 0; rec_.reset(); hotKeys(true); } }
std::wstring Shortcuts::json() const {
    auto list = [](const std::vector<Combo>& k) { std::wstring o = L"["; for (auto& c : k) o += (o.size() > 1 ? L"," : L"") + jsonQuote(comboText(c)); return o + L"]"; }; std::wstring j = L"{\"keys\":{\"acts\":["; bool first = true;
    for (auto& a : acts()) { if (std::wstring(L"lens") == a.id && !s_.google.on()) continue; j += (first ? L"[" : L",[") + jsonQuote(a.id) + L"," + jsonQuote(a.group) + L"," + jsonQuote(a.name) + L"," + std::to_wstring(a.icon) + L"," + list(keys_.of(a.id)) + L"," + (keys_.changed(a.id) ? L"true" : L"false") + L"]"; first = false; }
    Json mine; Json::parse(keys_.text(), mine); j += L"],\"own\":" + jsonText(mine[L"own"]) + L",\"failed\":["; first = true; for (int f : failed_) { j += (first ? L"" : L",") + std::to_wstring(f); first = false; } j += L"],\"groups\":["; first = true; for (auto& g : s_.store.groups) { j += (first ? L"[" : L",[") + std::to_wstring(g->id) + L"," + jsonQuote(g->name.empty() ? L"Group of " + std::to_wstring(g->tabs.size()) : g->name) + L"]"; first = false; }
    return j + L"]}}";
}
void Shortcuts::tell(Tab* only) { auto j = json(); for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && (!only || t.get() == only) && startsWith(t->url, L"peek://shortcuts")) t->view->PostWebMessageAsJson(j.c_str()); }
void Shortcuts::asked(Tab* page, const std::wstring& what, const std::wstring& id) {
    if (what == L"hello") { tell(page); return; }
    if (what == L"record") { TabRef t; for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (w->tab(i).get() == page) t = w->tab(i); int m = std::clamp(_wtoi(id.c_str()), 0, 2); if ((m != 0) != (recMode_ != 0)) hotKeys(m == 0); recMode_ = m; if (m) rec_ = t; else rec_.reset(); return; }
    Json j; if (what == L"back") { keys_.back(id); save(); return; } if (what == L"backall") { keys_.backAll(); save(); return; }
    if (what == L"remove") { if (auto* o = keys_.own(_wtoi(id.c_str()))) { if (o->home) home(*o, false); keys_.remove(_wtoi(id.c_str())); save(); } return; } if (!Json::parse(toUtf8(id), j)) return;
    if (what == L"give" && j.items.size() == 3) { auto c = comboOf(j.items[2].text); if (c && comboTaken(c).empty()) { keys_.give(j.items[0].text, (size_t)j.items[1].number, c); save(); } return; } if (what == L"drop" && j.items.size() == 2) { keys_.drop(j.items[0].text, (size_t)j.items[1].number); save(); return; }
    if (what != L"put") return; Own o; o.id = (int)j[L"id"].number; if (o.id && !keys_.own(o.id)) o.id = 0; o.name = trim(j[L"name"].text).substr(0, 80); o.kind = j[L"kind"].text; o.a = j[L"a"].text.substr(0, 8000); o.how = j[L"how"].text; o.word = j[L"word"].text; o.everywhere = j[L"everywhere"].flag; o.home = j[L"home"].flag; for (auto& k : j[L"keys"].items) if (auto c = comboOf(k.text)) o.keys.push_back(c);
    for (auto& s : j[L"steps"].items) if (o.steps.size() < 20) o.steps.push_back({ s[L"kind"].text, s[L"a"].text.substr(0, 8000), s[L"how"].text }); if (o.kind == L"search") { auto u = toUrl(o.a); u = u.empty() ? o.a : u; o.a = searchTemplate(o.a.find(L"%s") != std::wstring::npos ? o.a : u); if (o.a.empty()) { page->view->PostWebMessageAsJson(L"{\"bad\":\"Peek can\u2019t find the place for your words in that address. Put %s there yourself.\"}"); return; } }
    if (o.name.empty()) o.name = o.kind == L"text" ? L"My text" : o.kind == L"steps" ? L"My steps" : L"My shortcut"; const Own* was = keys_.own(o.id); const bool had = was && was->home; const std::wstring name = was ? was->name : L""; int k = keys_.put(o); auto now = *keys_.own(k); if (had != now.home || (had && name != now.name)) home(now, now.home); save(); page->view->PostWebMessageAsJson(L"{\"saved\":true}");
}
