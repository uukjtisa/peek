// Teaching the shield by hand: pointing at a thing, also inside an embedded player, and the rules people and agents give it for one site.
// Something new is tried in its own tab first, and kept only when somebody says so.
#include "app/shared.h"
#include "app/shield.h"
#include "app/window.h"
#include "app/xray.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/flyout.h"
#include <algorithm>
#include <condition_variable>
#include <ctime>
#include <mutex>
#include <optional>
#include <thread>

// ---- eyes on one page, on a thread of their own, for as long as somebody points at it ----
struct Shield::Eye {
    std::shared_ptr<bool> stop = std::make_shared<bool>(false); std::mutex m; std::condition_variable cv; std::optional<std::pair<double, double>> at; bool click = false, end = false;
};
static std::wstring show(const Thing& t) { wchar_t b[120]; swprintf_s(b, L"[%.1f,%.1f,%.1f,%.1f],", t.x, t.y, t.w, t.h); return b + jsonQuote(t.name); }
void Shield::watch(const TabRef& t) {
    auto e = std::make_shared<Eye>(); eye_ = e; std::weak_ptr<Tab> w = t; auto token = t->picking;
    std::thread([this, e, w, token, &s = s_, call = pageCall(s_, t, e->stop)] {
        try { Xray x(call, token); x.open(); for (;;) {
            std::pair<double, double> p; bool click; { std::unique_lock l(e->m); e->cv.wait(l, [&] { return e->end || e->at; }); if (e->end) break; p = *e->at; click = e->click; e->at.reset(); e->click = false; } auto u = x.at(p.first, p.second);
            auto* go = new std::function<void()>([this, e, w, token, u, click] { auto t = w.lock(); if (*e->stop || !t || !t->view || t->picking != token) return; if (u.pick < 0) return; outline(t, u.list[u.pick]); if (click) picked(t, u); });
            if (!PostMessageW(s.hub, kLater, 0, (LPARAM)go)) { delete go; break; } } } catch (std::exception&) { logLine(Level::Warn, "shield", L"this page can't be looked through"); } }).detach();
}
void Shield::unwatch() { if (!eye_) return; *eye_->stop = true; { std::lock_guard l(eye_->m); eye_->end = true; } eye_->cv.notify_all(); eye_.reset(); }
void Shield::pointed(double x, double y, bool click) { if (!eye_) return; { std::lock_guard l(eye_->m); eye_->at = { x, y }; eye_->click |= click; } eye_->cv.notify_all(); }
void Shield::outline(const TabRef& t, const Thing& k) { if (t->view && !t->picking.empty()) t->view->ExecuteScript((L"document.getElementById(" + jsonQuote(t->picking) + L")?.peekShow?.(" + show(k) + L")").c_str(), nullptr); }
void Shield::picked(const TabRef& t, const Under& u) { if (s_.teach.on(t)) { s_.teach.picked(t, u); return; } auto& k = u.list[u.pick]; auto c = std::make_shared<Caught>(); c->clicked = true; c->selector = k.sel; c->name = k.name; c->cover = k.clear; c->host = k.host; t->caught = c; judge(t); }

// ---- what is taught ----
static bool atOnce(const std::wstring& k) { return k == L"hide" || k == L"out" || k == L"press" || k == L"free" || k == L"skip" || k == L"scroll"; }   // works on the page as it is. The rest has to be there before the page's own scripts
// Does it to the page that is open, in every frame it belongs to.
void Shield::apply(const TabRef& t, const std::vector<Fix>& fresh) {
    std::wstring css = L"["; for (auto& f : st_.fixes) if (f.kind == L"hide" && f.tab == t->id) css += (css.size() > 1 ? L"," : L"") + std::wstring(L"[") + jsonQuote(f.site) + L"," + jsonQuote(f.what) + L"]"; css += L"]"; for (auto& f : fresh) if (f.kind == L"hide" && f.tab != t->id) css.insert(1, L"[" + jsonQuote(f.site) + L"," + jsonQuote(f.what) + L"]" + (css.size() > 2 ? L"," : L""));
    std::vector<Fix> live; for (auto f : fresh) if (atOnce(f.kind) && f.kind != L"hide") live.push_back(f); auto words = fixWords(live), site = shieldHost(t->url);
    std::thread([css, words, site, call = pageCall(s_, t, std::make_shared<bool>(false))] { try { Xray x(call); x.open(); x.in(L"", L"SC.hide(" + css + L".filter(f=>SC.own==f[0]||SC.own.endsWith('.'+f[0])).map(f=>f[1]))"); if (words.size() > 2) { auto js = pilotText(120); js = js.substr(js.find(L'\n') + 1); x.in(L"", L"(" + trim(js) + L")(" + words + L"," + jsonQuote(site) + L")", true); } } catch (std::exception&) {} }).detach();
}
std::wstring Shield::teach(const TabRef& t, Fix f, bool keep) {
    std::wstring why; if (!t->view || !goodFix(f, &why)) return why.empty() ? L"That tab was closed" : why; if (off(t->url)) return L"The shield is off on this site, so nothing it is taught would work. Turn it on first"; if (keep) std::erase_if(st_.fixes, [&](auto& k) { return k.tab == t->id && sameFix(k, f); }); if (std::any_of(st_.fixes.begin(), st_.fixes.end(), [&](auto& k) { return sameFix(k, f) && (!k.tab || k.tab == t->id || (k.tab < 0 && t->secret)); })) return L"";
    f.at = time(nullptr); f.tab = keep ? (t->secret ? -1 : 0) : t->id; st_.fixes.push_back(f); if (keep && f.kind == L"hide") engineHides(t, f, true); if (keep && !t->secret) save();
    if (f.kind == L"block" || f.kind == L"let") change(t); else if (atOnce(f.kind)) { dressAll(); apply(t, { f }); tell(); } else { dressAll(); tell(); std::weak_ptr<Tab> w = t; if (t->win) t->win->after(120, [w] { if (auto k = w.lock(); k && k->view) k->view->Reload(); }); }
    note("shield", L"taught: " + f.kind + (keep ? L"" : L", being tried")); return L"";
}
void Shield::engineHides(const TabRef& t, const Fix& f, bool on) { (t ? s_.extFor(*t) : s_.ext).message(kBlocker, std::wstring(L"chrome.runtime.sendMessage({what:'") + (on ? L"add" : L"remove") + L"CustomFilters',hostname:" + jsonQuote(f.site) + L",selectors:[" + jsonQuote(f.what) + L"]}).then(()=>1)", {}); }
std::vector<Fix> Shield::tried(const Tab& t) const { std::vector<Fix> o; for (auto& f : st_.fixes) if (f.tab == t.id) o.push_back(f); return o; }
int Shield::keepTried(const TabRef& t, const std::wstring& by) {
    int n = 0; bool net = false; for (auto& f : st_.fixes) if (f.tab == t->id) { f.tab = t->secret ? -1 : 0; f.by = by; n++; net |= f.kind == L"block" || f.kind == L"let"; if (f.kind == L"hide") engineHides(t, f, true); } if (n) { if (!t->secret) save(); dressAll(); tell(); if (net) push({}); note("shield", L"kept " + std::to_wstring(n) + L" things it was taught"); } return n;
}
int Shield::dropTried(const TabRef& t, bool show) {
    bool net = false, back = false; int n = 0; for (auto& f : st_.fixes) if (f.tab == t->id) { n++; net |= f.kind == L"block" || f.kind == L"let"; back |= f.kind != L"hide"; } if (!n) return 0; std::erase_if(st_.fixes, [&](auto& f) { return f.tab == t->id; });
    if (net) change(show ? t : nullptr); else { dressAll(); tell(); if (show && back && t->view) t->view->Reload(); else if (show) apply(t, {}); } return n;
}
void Shield::untry(const TabRef& t, const Fix& f) {
    auto i = std::find_if(st_.fixes.begin(), st_.fixes.end(), [&](auto& k) { return k.tab == t->id && sameFix(k, f); }); if (i == st_.fixes.end()) return; const auto k = i->kind; st_.fixes.erase(i); if (k == L"block" || k == L"let") { change(t); return; } dressAll(); tell(); if (k == L"hide") apply(t, {}); else if (t->view) t->view->Reload();
}
bool Shield::unteach(size_t i, const TabRef& reload) { if (i >= st_.fixes.size()) return false; auto f = st_.fixes[i]; st_.fixes.erase(st_.fixes.begin() + i); if (f.kind == L"hide" && f.tab <= 0) { if (!f.tab) engineHides(nullptr, f, false); else if (reload && reload->secret) engineHides(reload, f, false); } change(reload); return true; }
bool Shield::adHost(const std::wstring& h) { readHosts(); if (hostsLoading_.valid() && hostsLoading_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) hosts_ = hostsLoading_.get(); return isAd(L"https://" + h) || hosts_.has(h); }
// An agent kept something: the user hears of it at once, and can take all of it back.
void Shield::taught(const TabRef& t, const std::wstring& who, std::vector<Fix> l) {
    if (!t->win || l.empty()) return; std::wstring body; for (size_t i = 0; i < l.size() && i < 4; i++) body += (i ? L"\n" : L"") + sayFix(l[i]); if (l.size() > 4) body += L"\nand " + std::to_wstring(l.size() - 4) + L" more"; std::weak_ptr<Tab> w = t;
    card(t->win->hwnd(), who + (l.size() == 1 ? L" taught the shield something here" : L" taught the shield " + std::to_wstring(l.size()) + L" things here"), body, { L"Undo", L"See them" }, [this, w, l](int i) { closeCard(); if (i == 1) { s_.openUrl(L"peek://shield/#learned", false); return; } if (i) return;
        for (auto& f : l) for (size_t k = 0; k < st_.fixes.size(); k++) if (sameFix(st_.fixes[k], f)) { if (f.kind == L"hide") engineHides(w.lock(), f, false); st_.fixes.erase(st_.fixes.begin() + k); break; } change(w.lock()); }, true);
}
void Shield::closing(const Tab& t) { if (std::erase_if(st_.fixes, [&](auto& f) { return f.tab == t.id; })) change({}); }
