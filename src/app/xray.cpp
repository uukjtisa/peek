#include "app/xray.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/engine.h"
#include "shield/rules.h"
#include <algorithm>
#include <future>
#include <map>
#include <set>
#include <stdexcept>

std::wstring pilotText(int id) { std::string s; if (HRSRC f = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA)) s.assign((const char*)LockResource(LoadResource(nullptr, f)), SizeofResource(nullptr, f)); return toWide(s); }
static std::wstring num(double v) { wchar_t b[40]; swprintf_s(b, L"%.1f", v); return b; }
Xray::Call pageCall(Shared& s, std::weak_ptr<Tab> t, std::shared_ptr<bool> stop) {
    return [&s, t, stop](const wchar_t* method, const std::wstring& params, const std::wstring& session) {
        auto given = std::make_shared<std::promise<std::pair<bool, std::wstring>>>(); auto got = given->get_future(); std::wstring m = method; auto* go = new std::function<void()>([given, t, m, params, session, stop] { auto k = t.lock(); if (*stop || !k || !k->view) { given->set_value({ false, L"" }); return; } Engine::cdp(k->view.Get(), session, m.c_str(), params, [given](bool ok, const std::wstring& r) { given->set_value({ ok, r }); }); });
        if (!PostMessageW(s.hub, kLater, 0, (LPARAM)go)) { delete go; throw std::runtime_error("closing"); } if (got.wait_for(std::chrono::seconds(8)) != std::future_status::ready) throw std::runtime_error("no answer"); auto [ok, r] = got.get(); Json j; if (!ok || !Json::parse(toUtf8(r), j)) throw std::runtime_error("refused"); return j; };
}

Json Xray::eval(const Frame& f, const std::wstring& js, bool page) {
    auto r = call_(L"Runtime.evaluate", L"{\"returnByValue\":true,\"awaitPromise\":true," + (page ? std::wstring() : L"\"contextId\":" + std::to_wstring(f.world) + L",") + L"\"expression\":" + jsonQuote(js) + L"}", f.session); if (r[L"exceptionDetails"].kind == Json::Object) throw std::runtime_error("script"); return r[L"result"][L"value"];
}
void Xray::add(const Json& tree, const std::wstring& session, int up) {
    auto& k = tree[L"frame"]; Frame f; f.id = k[L"id"].text; f.url = k[L"url"].text; f.session = session; f.up = up; f.host = shieldHost(f.url); if (f.host.empty() && up >= 0) f.host = frames_[up].host; int me = -1;
    if (std::none_of(frames_.begin(), frames_.end(), [&](auto& x) { return x.id == f.id; }) && frames_.size() < 60) try {
        f.world = (int)call_(L"Page.createIsolatedWorld", L"{\"worldName\":\"peek shield\",\"frameId\":" + jsonQuote(f.id) + L"}", session)[L"executionContextId"].number; eval(f, script_); if (!skip_.empty()) eval(f, L"SC.skip=" + jsonQuote(skip_));
        me = (int)frames_.size(); frames_.push_back(f); } catch (std::exception&) { return; }   // a frame that is just going away
    if (me >= 0) for (auto& c : tree[L"childFrames"].items) add(c, session, me);
}
// A frame of another site is a page of its own for the engine. It is asked for by the frame it sits in, level by level.
void Xray::open() {
    close(); script_ = pilotText(121); add(call_(L"Page.getFrameTree", L"{}", L"")[L"frameTree"], L"", -1); if (frames_.empty()) throw std::runtime_error("no page");
    std::set<std::wstring> had; for (int round = 0; round < 6; round++) {
        bool more = false; auto all = call_(L"Target.getTargets", L"{}", L""); for (auto& k : all[L"targetInfos"].items) {
            auto& id = k[L"targetId"].text; auto& dad = k[L"parentFrameId"].text; if (k[L"type"].text != L"iframe" || had.count(id)) continue; auto up = std::find_if(frames_.begin(), frames_.end(), [&](auto& f) { return f.id == dad; }); if (up == frames_.end()) continue; had.insert(id); more = true;
            try { auto ses = call_(L"Target.attachToTarget", L"{\"flatten\":true,\"targetId\":" + jsonQuote(id) + L"}", L"")[L"sessionId"].text; sessions_.push_back(ses); add(call_(L"Page.getFrameTree", L"{}", ses)[L"frameTree"], ses, (int)(up - frames_.begin())); } catch (std::exception&) {} }
        if (!more) break; }
    for (int i = 1; i < (int)frames_.size(); i++) try {   // which element on the page above holds it
        auto& f = frames_[i]; auto& up = frames_[f.up]; call_(L"DOM.getDocument", L"{\"depth\":0}", up.session); auto own = (int)call_(L"DOM.getFrameOwner", L"{\"frameId\":" + jsonQuote(f.id) + L"}", up.session)[L"backendNodeId"].number;
        auto o = call_(L"DOM.resolveNode", L"{\"backendNodeId\":" + std::to_wstring(own) + L",\"executionContextId\":" + std::to_wstring(up.world) + L"}", up.session)[L"object"][L"objectId"].text; f.n = (int)call_(L"Runtime.callFunctionOn", L"{\"returnByValue\":true,\"objectId\":" + jsonQuote(o) + L",\"arguments\":[{\"value\":" + std::to_wstring(i) + L"}],\"functionDeclaration\":\"function(i){return SC.tag(this,i)}\"}", up.session)[L"result"][L"value"].number; } catch (std::exception&) {}
}
void Xray::close() { for (auto& s : sessions_) try { call_(L"Target.detachFromTarget", L"{\"sessionId\":" + jsonQuote(s) + L"}", L""); } catch (std::exception&) {} sessions_.clear(); frames_.clear(); }
std::vector<std::wstring> Xray::hosts() const { std::vector<std::wstring> o; for (auto& f : frames_) if (!f.host.empty() && std::find(o.begin(), o.end(), f.host) == o.end()) o.push_back(f.host); return o; }
bool Xray::place(int i, double& x, double& y, double& kx, double& ky) {   // where a frame's own 0,0 is on the whole page
    if (i == 0) { x = y = 0; kx = ky = 1; return true; } auto& f = frames_[i]; if (!f.n || !place(f.up, x, y, kx, ky)) return false; auto r = eval(frames_[f.up], L"SC.where(" + std::to_wstring(f.n) + L")"); if (r.items.size() != 4) return false; x += r.items[0].number * kx; y += r.items[1].number * ky; kx *= r.items[2].number; ky *= r.items[3].number; return kx > 0 && ky > 0;
}
Thing Xray::thing(const Json& v, int i, double x, double y, double kx, double ky) const {
    Thing t; t.frame = i; t.host = frames_[i].host; t.n = (int)v[L"n"].number; t.kind = v[L"kind"].text; t.sel = v[L"sel"].text; t.name = v[L"name"].text.substr(0, 90); t.tag = v[L"tag"].text; t.to = v[L"to"].text; t.z = v[L"z"].text; t.film = v[L"film"].flag; t.clear = v[L"clear"].flag; t.thru = v[L"thru"].flag; auto& r = v[L"r"].items; if (r.size() == 4) { t.x = x + r[0].number * kx; t.y = y + r[1].number * ky; t.w = r[2].number * kx; t.h = r[3].number * ky; } return t;
}
Under Xray::at(double px, double py) {
    Under o; std::vector<Thing> behind; int i = 0; double x = 0, y = 0, kx = 1, ky = 1; bool sure = false;
    for (int deep = 0; deep < 6; deep++) {
        auto r = eval(frames_[i], L"SC.at(" + num((px - x) / kx) + L"," + num((py - y) / ky) + L")"); auto& l = r[L"list"].items; int pick = (int)r[L"pick"].number, down = -1; if (l.empty()) break; std::vector<Thing> rest;
        for (int k = 0; k < (int)l.size(); k++) { auto t = thing(l[k], i, x, y, kx, ky); const int inner = (int)l[k][L"frame"].number; if (down < 0) { o.list.push_back(t); if (k == pick && !sure) { o.pick = (int)o.list.size() - 1; sure = !t.film && !t.clear; } if (inner > 0) down = inner; } else rest.push_back(t); }
        behind.insert(behind.begin(), rest.begin(), rest.end()); if (down < 0 || down >= (int)frames_.size()) break; Thing hold = o.list.back(); const bool chosen = o.pick == (int)o.list.size() - 1; double a, b, c, d; if (!place(down, a, b, c, d)) break;
        o.list.pop_back(); behind.insert(behind.begin(), hold); if (chosen) o.pick = -1; i = down; x = a; y = b; kx = c; ky = d; }   // the frame itself stands behind what is in it
    const int front = (int)o.list.size(); o.list.insert(o.list.end(), behind.begin(), behind.end()); if (o.pick < 0 && !o.list.empty()) o.pick = (std::min)(front, (int)o.list.size() - 1); return o;
}
Thing Xray::of(const std::wstring& sel) { for (int i = 0; i < (int)frames_.size(); i++) { try { auto v = eval(frames_[i], L"SC.of(" + jsonQuote(sel) + L")"); double x, y, kx, ky; if (v.kind == Json::Object && place(i, x, y, kx, ky)) return thing(v, i, x, y, kx, ky); } catch (std::exception&) { if (!i) throw; } } return {}; }
Json Xray::in(const std::wstring& host, const std::wstring& js, bool page) { Json first; bool got = false; for (auto& f : frames_) if (host.empty() || f.host == host || (f.host.size() > host.size() && f.host.compare(f.host.size() - host.size() - 1, std::wstring::npos, L"." + host) == 0)) try { auto r = eval(f, js, page); if (!got) { first = r; got = true; } } catch (std::exception&) {} return first; }
Survey Xray::look() {
    Survey o; std::map<std::wstring, std::map<std::wstring, int>> from; std::map<std::wstring, Listener> ears;
    for (int i = 0; i < (int)frames_.size(); i++) { auto& f = frames_[i]; o.frames.push_back({ f.host, f.url.substr(0, 200) }); double x, y, kx, ky; try {
        if (place(i, x, y, kx, ky)) { const Json over = eval(f, L"SC.layers()"), film = eval(f, L"SC.film()"); for (auto& v : over.items) { auto t = thing(v, i, x, y, kx, ky); if (t.w > 3 && t.h > 3 && o.things.size() < 60) o.things.push_back(t); } for (auto& v : film.items) o.films.push_back(f.host + L": " + std::to_wstring((int)v[L"w"].number) + L"x" + std::to_wstring((int)v[L"h"].number) + (v[L"bad"].text.empty() ? v[L"ready"].number < 2 ? L", nothing loaded yet" : v[L"paused"].flag ? L", ready, paused" : L", playing" : L", broken: " + v[L"bad"].text)); }
        const Json came = eval(f, L"SC.servers()"); for (auto& [h, k] : came.fields) for (auto& [what, n] : k.fields) from[h][what] += (int)n.number;
        std::map<std::wstring, std::wstring> url; if (i && frames_[f.up].session == f.session) continue;   // a frame of the same site is reached from the one above it
        call_(L"Runtime.enable", L"{}", f.session); call_(L"Profiler.enable", L"{}", f.session); const Json ran = call_(L"Profiler.getBestEffortCoverage", L"{}", f.session); call_(L"Profiler.disable", L"{}", f.session); for (auto& s : ran[L"result"].items) url[s[L"scriptId"].text] = s[L"url"].text;
        const std::wstring all = L"(()=>{const o=[],go=w=>{try{const d=w.document;o.push(w,d,d.documentElement,d.body)}catch{return}for(let i=0;i<Math.min(w.length,12);i++)go(w[i])};go(self);return o.filter(Boolean).slice(0,40)})()"; const int many = (int)call_(L"Runtime.evaluate", L"{\"returnByValue\":true,\"expression\":" + jsonQuote(all + L".length") + L"}", f.session)[L"result"][L"value"].number;
        for (int q = 0; q < many; q++) {
            auto id = call_(L"Runtime.evaluate", L"{\"objectGroup\":\"peekears\",\"expression\":" + jsonQuote(all + L"[" + std::to_wstring(q) + L"]") + L"}", f.session)[L"result"][L"objectId"].text; if (id.empty()) continue;
            const Json heard = call_(L"DOMDebugger.getEventListeners", L"{\"objectId\":" + jsonQuote(id) + L"}", f.session); for (auto& l : heard[L"listeners"].items) {
                auto& type = l[L"type"].text; static const std::set<std::wstring> k = { L"click", L"auxclick", L"mousedown", L"mouseup", L"pointerdown", L"pointerup", L"touchstart", L"touchend" }; if (!k.count(type)) continue; auto u = url[l[L"scriptId"].text]; if (startsWith(u, L"chrome-extension://")) continue; auto h = l[L"handler"][L"objectId"].text; bool opens = false;
                if (!h.empty()) opens = call_(L"Runtime.callFunctionOn", L"{\"returnByValue\":true,\"objectId\":" + jsonQuote(h) + L",\"functionDeclaration\":\"function(){return /\\\\bopen\\\\(|_blank|\\\\[.open.\\\\]/.test(String(this))}\"}", f.session)[L"result"][L"value"].flag;
                if (u.empty() && !opens) continue;   // Peek's own, and what the page made up as it went without opening anything
                auto& e = ears[f.host + L" " + u]; e.host = f.host; e.script = u == f.url ? L"" : u; e.opens |= opens; if ((L" " + e.types + L" ").find(L" " + type + L" ") == std::wstring::npos) e.types += (e.types.empty() ? L"" : L" ") + type; } }
        call_(L"Runtime.releaseObjectGroup", L"{\"objectGroup\":\"peekears\"}", f.session); } catch (std::exception&) { if (!i) throw; } }
    for (auto& [k, e] : ears) o.ears.push_back(e); static const std::map<std::wstring, std::pair<const wchar_t*, const wchar_t*>> say = { { L"script", { L"script", L"scripts" } }, { L"image", { L"picture", L"pictures" } }, { L"style", { L"style sheet", L"style sheets" } }, { L"data", { L"request", L"requests" } }, { L"frame", { L"frame", L"frames" } }, { L"media", { L"video or sound", L"videos or sounds" } }, { L"other", { L"other file", L"other files" } } };
    for (auto& [h, k] : from) { Server s; s.host = h; for (auto& [w, n] : k) { s.n += n; auto i = say.find(w); if (i != say.end()) s.what += (s.what.empty() ? L"" : L", ") + std::to_wstring(n) + L" " + (n == 1 ? i->second.first : i->second.second); } o.servers.push_back(s); } return o;
}
