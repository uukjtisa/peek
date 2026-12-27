#include "app/makeover.h"
#include "app/shared.h"
#include "app/window.h"
#include "app/xray.h"
#include "common/log.h"
#include "ui/flyout.h"
#include "vault/crypto.h"
#include <algorithm>
#include <ctime>

static std::wstring folder(const Shared& s) { return s.data + L"\\Makeovers"; }
static std::wstring body(const LookBody& b) { std::wstring o = L"{\"css\":" + jsonQuote(b.css) + L",\"js\":" + jsonQuote(b.js) + L",\"at\":" + std::to_wstring(b.at) + L",\"ops\":["; for (size_t i = 0; i < b.ops.size(); i++) o += (i ? L"," : L"") + jsonText(b.ops[i]); return o + L"]}"; }
static LookBody body(const Json& j) { LookBody b; b.css = j[L"css"].text; b.js = j[L"js"].text; b.at = (long long)j[L"at"].number; b.ops = j[L"ops"].items; return b; }
void Makeovers::begin() {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((folder(s_) + L"\\*.json").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do { std::string t; Json j; if (!readFile(folder(s_) + L"\\" + f.cFileName, t) || !Json::parse(t, j)) continue; Makeover l; l.id = std::wstring(f.cFileName).substr(0, std::wstring(f.cFileName).size() - 5); l.site = j[L"site"].text; l.path = j[L"path"].text; l.name = j[L"name"].text; l.by = j[L"by"].text; l.on = j[L"on"].flag; l.now = body(j[L"now"]); for (auto& o : j[L"older"].items) l.older.push_back(body(o)); if (!l.site.empty()) all_.push_back(std::move(l)); } while (FindNextFileW(h, &f)); FindClose(h); }
    // Before 0.25 an agent's small changes for a site were kept in one file. They become makeovers.
    std::string t; Json k; auto old = s_.data + L"\\agent-edits.json"; if (readFile(old, t) && Json::parse(t, k) && MoveFileExW(old.c_str(), (old + L".moved").c_str(), MOVEFILE_REPLACE_EXISTING)) { for (auto& [site, v] : k.fields) { Makeover l; l.site = shieldHost(L"https://" + site); l.name = L"Small changes"; l.now.ops.clear(); for (auto& o : v.items) if (o[L"kind"].text == L"css") l.now.css += o[L"value"].text + L"\n"; else l.now.ops.push_back(o); if (!l.site.empty() && !l.now.empty()) keep(l); } }
    std::sort(all_.begin(), all_.end(), [](auto& a, auto& b) { return a.now.at > b.now.at; });
}
void Makeovers::save(const Makeover& l) { CreateDirectoryW(folder(s_).c_str(), nullptr); std::wstring o = L"{\"site\":" + jsonQuote(l.site) + L",\"path\":" + jsonQuote(l.path) + L",\"name\":" + jsonQuote(l.name) + L",\"by\":" + jsonQuote(l.by) + L",\"on\":" + (l.on ? L"true" : L"false") + L",\"now\":" + body(l.now) + L",\"older\":["; for (size_t i = 0; i < l.older.size(); i++) o += (i ? L"," : L"") + body(l.older[i]); writeFile(folder(s_) + L"\\" + l.id + L".json", toUtf8(o + L"]}")); }
static bool under(const std::wstring& host, const std::wstring& site) { return !site.empty() && (host == site || (host.size() > site.size() && host.compare(host.size() - site.size() - 1, std::wstring::npos, L"." + site) == 0)); }
std::vector<int> Makeovers::of(const std::wstring& url) const { std::vector<int> o; auto h = shieldHost(url); if (!h.empty()) for (int i = 0; i < (int)all_.size(); i++) if (under(h, all_[i].site)) o.push_back(i); return o; }

// ---- into the page ----
std::vector<std::wstring> Makeovers::scripts(const Tab& t) const {   // the looks in one, and each script on its own: a mistake in one can't stop the others
    std::vector<std::wstring> all; std::wstring o = L"["; auto add = [&](const Makeover& l) { if (!l.now.js.empty()) all.push_back(L"(()=>{if(self!==top||!(h=>h=='" + l.site + L"'||h.endsWith('." + l.site + L"'))(location.hostname)||!location.pathname.startsWith(" + jsonQuote(l.path) + L"))return;const go=()=>{" + l.now.js + L"\n};document.readyState=='loading'?document.addEventListener('DOMContentLoaded',go,{once:true}):go()})()"); if (l.now.css.empty() && l.now.ops.empty()) return; o += (o.size() > 1 ? L"," : L"") + std::wstring(L"{\"s\":") + jsonQuote(l.site) + L",\"p\":" + jsonQuote(l.path) + L",\"css\":" + jsonQuote(l.now.css) + L",\"ops\":["; for (size_t i = 0; i < l.now.ops.size(); i++) o += (i ? L"," : L"") + jsonText(l.now.ops[i]); o += L"]}"; };
    auto k = trial_.find(t.id); for (auto& l : all_) if (l.on && !(k != trial_.end() && k->second.site == l.site && k->second.name == l.name)) add(l); if (k != trial_.end()) add(k->second); if (o.size() > 1) { auto js = pilotText(123); all.insert(all.begin(), L"(" + trim(js.substr(js.find(L'\n') + 1)) + L")(" + o + L"])"); } return all;
}
void Makeovers::dress(const TabRef& t) {   // the engine keeps the script for every page this tab opens from now on
    if (!t->view) return; auto& d = ids_[t->id]; const int turn = ++d.turn; for (auto& id : d.on) Engine::cdp(t->view.Get(), L"", L"Page.removeScriptToEvaluateOnNewDocument", L"{\"identifier\":" + jsonQuote(id) + L"}"); d.on.clear(); auto w = scripts(*t); if (w.empty()) return; std::weak_ptr<Tab> k = t; Engine::cdp(t->view.Get(), L"", L"Page.enable", L"{}");
    for (auto& js : w) Engine::cdp(t->view.Get(), L"", L"Page.addScriptToEvaluateOnNewDocument", L"{\"worldName\":\"peek looks\",\"source\":" + jsonQuote(js) + L"}", [this, k, turn, n = t->id](bool ok, const std::wstring& r) { Json j; auto t = k.lock(); if (!ok || !t || !Json::parse(toUtf8(r), j)) return; auto& id = j[L"identifier"].text; auto i = ids_.find(n); if (i == ids_.end()) return; if (i->second.turn == turn) i->second.on.push_back(id); else if (t->view) Engine::cdp(t->view.Get(), L"", L"Page.removeScriptToEvaluateOnNewDocument", L"{\"identifier\":" + jsonQuote(id) + L"}"); });
}
void Makeovers::changed(const std::wstring& site) {
    for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) { auto t = w->tab(i); if (!t->view) continue; dress(t); if (under(shieldHost(t->url), site)) { std::weak_ptr<Tab> k = t; w->after(150, [k] { if (auto t = k.lock(); t && t->view && t->win) t->view->Reload(); }); } } s_.pilot.tell();
}

// ---- trying, keeping, going back ----
void Makeovers::attempt(const TabRef& t, Makeover l) { l.now.at = time(nullptr); trial_[t->id] = std::move(l); dress(t); std::weak_ptr<Tab> k = t; if (t->win) t->win->after(150, [k] { if (auto t = k.lock(); t && t->view) t->view->Reload(); }); }
const Makeover* Makeovers::trial(const Tab& t) const { auto i = trial_.find(t.id); return i == trial_.end() ? nullptr : &i->second; }
void Makeovers::drop(const TabRef& t) { if (!trial_.erase(t->id)) return; dress(t); std::weak_ptr<Tab> k = t; if (t->win) t->win->after(150, [k] { if (auto t = k.lock(); t && t->view) t->view->Reload(); }); }
int Makeovers::keep(Makeover l) {
    l.now.at = time(nullptr); int at = -1; for (int i = 0; i < (int)all_.size(); i++) if (all_[i].site == l.site && all_[i].name == l.name) at = i;
    if (at < 0) { l.id = toWide(hex(randomBytes(8))); l.older.clear(); all_.push_back(l); at = (int)all_.size() - 1; } else { auto& o = all_[at]; o.older.insert(o.older.begin(), o.now); if (o.older.size() > 10) o.older.resize(10); o.now = l.now; o.path = l.path; o.by = l.by; o.on = true; } save(all_[at]); note("agents", L"a makeover was kept"); return at;
}
void Makeovers::set(size_t i, bool on) { if (i >= all_.size() || all_[i].on == on) return; all_[i].on = on; save(all_[i]); changed(all_[i].site); }
void Makeovers::remove(size_t i) { if (i >= all_.size()) return; auto l = all_[i]; all_.erase(all_.begin() + i); DeleteFileW((folder(s_) + L"\\" + l.id + L".json").c_str()); changed(l.site); }
void Makeovers::back(size_t i, size_t v) { if (i >= all_.size() || v >= all_[i].older.size()) return; auto& l = all_[i]; auto was = l.older[v]; l.older.erase(l.older.begin() + v); l.older.insert(l.older.begin(), l.now); l.now = was; l.on = true; save(l); changed(l.site); }
void Makeovers::rename(size_t i, const std::wstring& n) { auto k = trim(n).substr(0, 60); if (i >= all_.size() || k.empty()) return; all_[i].name = k; save(all_[i]); s_.pilot.tell(); }
// Something was kept: the user hears of it at once and can take it back.
void Makeovers::told(const TabRef& t, const std::wstring& who, int i, bool fresh) {
    trial_.erase(t->id); if (i < 0 || i >= (int)all_.size()) return; auto id = all_[i].id, site = all_[i].site, name = all_[i].name; for (auto& w : s_.windows) for (int k = 0; k < w->count(); k++) dress(w->tab(k)); s_.pilot.tell(); if (!t->win) return;
    card(t->win->hwnd(), who + (fresh ? L" gave " + site + L" a makeover" : L" changed your makeover of " + site), L"\u201c" + name + L"\u201d is put on each time you open it. The \u22EF menu switches it off and on.", { L"Undo", L"All makeovers" }, [this, id, fresh](int b) { closeCard(); if (b == 1) { s_.openUrl(L"peek://agents/#makeovers", false); return; } if (b) return; for (size_t k = 0; k < all_.size(); k++) if (all_[k].id == id) { if (fresh) remove(k); else { back(k, 0); if (k < all_.size() && !all_[k].older.empty()) { all_[k].older.erase(all_[k].older.begin()); save(all_[k]); } } break; } }, true);
}
std::wstring Makeovers::json() const {
    std::wstring o = L"["; for (size_t i = 0; i < all_.size(); i++) { auto& l = all_[i]; o += (i ? L",{" : L"{") + std::wstring(L"\"i\":") + std::to_wstring(i) + L",\"site\":" + jsonQuote(l.site) + L",\"path\":" + jsonQuote(l.path) + L",\"name\":" + jsonQuote(l.name) + L",\"by\":" + jsonQuote(l.by) + L",\"on\":" + (l.on ? L"true" : L"false") + L",\"js\":" + (l.now.js.empty() ? L"false" : L"true") + L",\"at\":" + std::to_wstring(l.now.at) + L",\"older\":["; for (size_t k = 0; k < l.older.size(); k++) o += (k ? L"," : L"") + std::to_wstring(l.older[k].at); o += L"]}"; } return o + L"]";
}
