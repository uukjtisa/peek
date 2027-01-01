// Profiles inside an open Peek: the face in the bar, its menu, and the Profiles part of peek://settings.
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "net/http.h"
#include "ui/flyout_tags.h"
#include "ui/theme.h"
#include <algorithm>
#include <commdlg.h>
#include <thread>

Picture Shared::mark() const { static Picture p = appPicture(40); return p; }
Picture Shared::face() { static std::wstring key; static Picture p; auto* m = mine(); auto now = m ? std::to_wstring(m->color) + m->pic + firstLetter(m->name) : L"guest"; if (!p || now != key) { key = now; p = facePicture(m ? faceOf(root, *m) : guestFace(), 40); } return p; }
void Window::wear() { if (float_) return; if (s_.guest()) wearProfile(h_, s_.root, nullptr, true); else if (s_.people.many()) wearProfile(h_, s_.root, s_.mine(), false); }
void Shared::wearAll() { for (auto& w : windows) { if (w->floating()) continue; if (guest() || people.many()) w->wear(); else wearProfile(w->hwnd(), root, nullptr, false); } }
void Shared::peopleChanged(bool tell) {
    if (tell) { saveProfiles(root, people); tellEveryPeek(root, L"profiles", hub); } else people = loadProfiles(root);
    if (!guest() && !mine()) { downloads = 0; quit(); return; }   // this profile was deleted from another one
    wearAll(); for (auto& w : windows) { w->refresh(); w->bar().relayout(); InvalidateRect(w->bar().hwnd(), nullptr, FALSE); } tellSettings();
}

// ---- menus ----
void Window::profileMenu() {
    if (menuJustClosed(kProfileMenu)) return; prepareSeed(s_.root); std::vector<Row> r; int i = 0;
    for (auto& p : s_.people.all) { Row k; k.id = 100 + i++; k.text = p.name; k.picture = facePicture(faceOf(s_.root, p), 48); k.current = p.id == s_.me; k.right = k.current ? L"This window" : p.lock && !hubOf(s_.root, p.id) ? L"Locked" : hubOf(s_.root, p.id) ? L"Open" : L""; r.push_back(k); }
    r.push_back({}); if (!s_.google.on()) { r.push_back({ 4, 0xE8FA, L"Sign in to Google", L"" }); r.push_back({}); } r.push_back({ 1, 0xE710, L"New profile\u2026", L"" }); r.push_back({ 2, 0xE77B, L"Guest window", L"" }); r.push_back({ 3, 0xE713, L"Manage profiles", L"" });
    bool face = bar_.model().face != nullptr;
    showMenu(h_, kProfileMenu, bar_.below(face ? Part::Face : Part::More, 0, true), true, 290, r, [this](int id) {
        if (id == 1) s_.openUrl(s_.guest() ? L"peek://settings/" : L"peek://settings/?new", false); else if (id == 2) openPeek(s_.root, kGuest); else if (id == 4) s_.google.asked(L"signin", L""); else if (id == 3) s_.openUrl(L"peek://settings/?profiles", false);
        else if (id >= 100 && id - 100 < (int)s_.people.all.size() && s_.people.all[id - 100].id != s_.me) openPeek(s_.root, s_.people.all[id - 100].id); });
}
void Window::openAs(const TabPtr& t, POINT at) {
    std::vector<Row> r; int i = 0; for (auto& p : s_.people.all) { int id = 100 + i++; if (p.id == s_.me) continue; Row k; k.id = id; k.text = p.name; k.picture = facePicture(faceOf(s_.root, p), 48); r.push_back(k); }
    if (!s_.guest()) { Row k; k.id = 1; k.text = L"Guest"; k.picture = facePicture(guestFace(), 48); r.push_back(k); }
    showMenu(h_, kProfileList, at, false, 240, r, [this, url = t->url](int id) { std::wstring to = id == 1 ? kGuest : id >= 100 && id - 100 < (int)s_.people.all.size() ? s_.people.all[id - 100].id : L""; if (!to.empty()) openPeek(s_.root, to, { url }); });
}

// ---- peek://settings ----
static int tabsOf(const Shared& s, const std::wstring& id) {
    if (id == s.me) { int n = 0; for (auto& w : s.windows) if (!w->floating()) n += w->count(); return n; }
    std::string t; int n = 0; if (readFile(profileFolder(s.root, id) + L"\\session.txt", t)) for (auto& l : split(toWide(t), L'\n')) n += l.find(L'\t') != std::wstring::npos && !startsWith(l, L"window\t") && !startsWith(l, L"active\t"); return n;
}
static int extensionsOf(const Shared& s, const std::wstring& id) { std::string t; int n = 0; if (readFile(profileFolder(s.root, id) + L"\\extensions.txt", t)) for (auto& l : split(toWide(t), L'\n')) n += l.find(L"\ton") != std::wstring::npos; return n; }
// `first` is done before looking, on the same thread: making or removing one.
void Shared::lookForLinks(std::function<void()> first) {
    if (!first && linksAt && GetTickCount64() - linksAt < 5000) return; linksAt = GetTickCount64(); std::vector<std::wstring> ids; for (auto& p : people.all) ids.push_back(p.id);
    std::thread([this, hub = hub, root = root, ids, first] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); if (first) first(); std::map<std::wstring, std::pair<bool, bool>> now; for (auto& i : ids) now[i] = { hasShortcut(root, i, false), hasShortcut(root, i, true) }; CoUninitialize();
        auto* go = new std::function<void()>([this, now] { if (links == now) return; links = now; tellSettings(); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach();
}
std::wstring Shared::peopleJson() {
    lookForLinks();
    auto yes = [](bool b) { return b ? L"true" : L"false"; }; std::wstring j = L",\"people\":{\"guest\":" + std::wstring(yes(guest())) + L",\"me\":" + jsonQuote(me) + L",\"links\":" + jsonQuote(people.links) + L",\"straight\":" + yes(people.straight) + L",\"list\":[";
    for (auto& p : people.all) j += (&p == &people.all[0] ? L"" : L",") + std::wstring(L"{\"id\":") + jsonQuote(p.id) + L",\"name\":" + jsonQuote(p.name) + L",\"color\":" + std::to_wstring(p.color) + L",\"pic\":" + jsonQuote(p.pic) + L",\"lock\":" + yes(p.lock) + L",\"line\":" + yes(p.line) + L",\"open\":" + yes(hubOf(root, p.id) != nullptr)
        + L",\"tabs\":" + std::to_wstring(tabsOf(*this, p.id)) + L",\"ext\":" + std::to_wstring(extensionsOf(*this, p.id)) + L",\"desk\":" + yes(links[p.id].first) + L",\"start\":" + yes(links[p.id].second) + L"}";
    return j + L"]}";
}
static std::wstring freshPicture(const std::wstring& root, const std::wstring& id, const std::vector<BYTE>& image) {   // a name of its own each time, so no old copy is shown
    CreateDirectoryW((root + L"\\Faces").c_str(), nullptr); auto n = id + L"-" + std::to_wstring(GetTickCount64()) + L".png"; return keepFace(image, root + L"\\Faces\\" + n) ? L"@" + n : L"";
}
void Shared::peopleAsked(Tab* from, const std::wstring& what, const std::wstring& id) {
    auto say = [&](const std::wstring& t) { if (last) last->say(t); }; if (guest()) { say(L"Open one of your profiles to change them."); return; }
    if (what == L"seed") { prepareSeed(root); return; } if (what == L"open") { if (people.find(id)) openPeek(root, id); return; } if (what == L"guest") { openPeek(root, kGuest); return; }
    if (what == L"links") { people.links = people.find(id) ? id : L""; peopleChanged(true); return; } if (what == L"straight") { people.straight = id == L"1"; peopleChanged(true); return; }
    if (what == L"google") {
        auto visit = [this] { pictureFor = me; if (last) { last->say(L"Sign in to Google. Peek takes the picture from your account page."); last->addTab(L"https://myaccount.google.com/", L"", true); } };
        if (!google.on()) visit(); else google.picture([this, visit](std::wstring u) { if (u.empty()) visit(); else usePicture(me, u); }); return; }
    if (what == L"pick") {
        wchar_t f[MAX_PATH] = L""; OPENFILENAMEW o{ sizeof o }; o.hwndOwner = last ? last->hwnd() : nullptr; o.lpstrFilter = L"Pictures\0*.png;*.jpg;*.jpeg;*.webp;*.bmp;*.gif;*.ico\0"; o.lpstrFile = f; o.nMaxFile = MAX_PATH; o.Flags = OFN_NOCHANGEDIR | OFN_DONTADDTORECENT | OFN_FILEMUSTEXIST; if (!GetOpenFileNameW(&o)) return;
        std::string t; std::wstring pic; if (readFile(f, t) && t.size() < 64u << 20) pic = freshPicture(root, L"new", std::vector<BYTE>(t.begin(), t.end())); if (pic.empty()) { say(L"That picture can't be read."); return; }
        if (from && from->view) from->view->PostWebMessageAsJson((L"{\"picked\":" + jsonQuote(pic) + L"}").c_str()); return; }
    if (what == L"delete") {
        auto* p = people.find(id); if (!p || id == kMain || id == me) return; auto gone = *p;
        auto go = [this, gone] { for (bool s : { false, true }) setShortcut(root, gone, s, false); auto& a = people.all; a.erase(std::remove_if(a.begin(), a.end(), [&](auto& k) { return k.id == gone.id; }), a.end()); if (people.links == gone.id) people.links.clear(); note("profiles", L"one deleted"); tellPeek(hubOf(root, gone.id), L"quit"); peopleChanged(true);   // it isn't on the list any more, so it is told by itself
           
            std::thread([root = root, id = gone.id, hub = hub] { for (int i = 0; i < 40 && hubOf(root, id); i++) Sleep(250); bool ok = dropProfile(root, id); auto* then = new std::function<void()>([ok] { if (!ok) logLine(Level::Warn, "profiles", L"some files of a deleted profile are still in use"); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)then)) delete then; }).detach();
            if (last) last->say(gone.name + L" is deleted."); };
        if (gone.lock) keeper.ifOwner(L"Delete the profile " + gone.name, go, true); else go(); return; }
    if (what == L"save") {
        Json j; if (!Json::parse(toUtf8(id), j)) return; Profile p; p.id = j[L"id"].text; const bool fresh = p.id.empty(); if (fresh) { if (people.all.size() >= 50) return; p.id = newProfileId(people); } else if (auto* o = people.find(p.id)) p = *o; else return;
        const bool wasLocked = p.lock; auto old = p; p.name = cleanName(j[L"name"].text); if (p.name.empty()) return; p.color = std::clamp((int)j[L"color"].number, 0, 7); p.pic = j[L"pic"].text; p.lock = j[L"lock"].flag; p.line = j[L"line"].flag;
        if (startsWith(p.pic, L"@new-")) { auto n = L"@" + p.id + p.pic.substr(4); if (MoveFileW((root + L"\\Faces\\" + p.pic.substr(1)).c_str(), (root + L"\\Faces\\" + n.substr(1)).c_str())) p.pic = n; }
        { Profiles k; k.all = { p }; k.all[0].id = kMain; p.pic = readProfiles(writeProfiles(k)).all[0].pic; }   // the page's word is checked like the file's
        const bool copy = j[L"copy"].flag, desk = j[L"desk"].flag, start = j[L"start"].flag, fromGoogle = j[L"google"].flag, hush = j[L"quiet"].flag;
        auto go = [=, this] {
            if (fresh) { people.all.push_back(p); note("profiles", L"one made, " + std::to_wstring(people.all.size()) + L" now"); } else if (auto* o = people.find(p.id)) *o = p; else return;
            peopleChanged(true); const bool anew = !fresh && (old.name != p.name || old.pic != p.pic || old.color != p.color); lookForLinks([root = root, p = p, anew, desk = desk, start = start] { if (anew) freshShortcuts(root, p); setShortcut(root, p, false, desk); setShortcut(root, p, true, start); }); tellSettings();
            if (fromGoogle) { if (p.id == me) peopleAsked(last && last->count() ? last->current().get() : nullptr, L"google", L""); else openPeek(root, p.id, { L"peek://settings/?google" }); } else if (fresh) openPeek(root, p.id, {}, false, false, hush); };
        // A new one's files are copied on another thread: on a slow drive that takes many seconds.
        auto begin = [=, this] { if (!fresh) { go(); return; } if (last) last->say(L"Making " + p.name + L"\u2026"); std::thread([=, this, to = hub] { fillProfile(root, me, p.id, copy); auto* then = new std::function<void()>(go); if (!PostMessageW(to, kLater, 0, (LPARAM)then)) delete then; }).detach(); };
        if (p.lock != wasLocked) keeper.ifOwner(p.lock ? L"Lock the profile " + p.name : L"Unlock the profile " + p.name, begin, true); else begin(); }
}
// The picture of the Google account that is signed in here, from the account page the user can see. Only asked for by the button.
void Shared::lookForPicture(const std::shared_ptr<Tab>& t) {
    if (pictureFor.empty() || !t->view || !startsWith(t->url, L"https://myaccount.google.com/")) return; static int tries = 0; std::weak_ptr<Tab> weak = t;
    t->view->ExecuteScript(kAccountPicture, Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this, weak](HRESULT, LPCWSTR r) {
        auto t = weak.lock(); Json j; if (!t || !t->win || pictureFor.empty()) return S_OK; if (r) Json::parse(toUtf8(r), j); auto url = j.text;
        if (!startsWith(url, L"https://lh3.googleusercontent.com/a")) { if (++tries < 8) t->win->after(1500, [this, weak] { if (auto k = weak.lock()) lookForPicture(k); }); else { tries = 0; pictureFor.clear(); t->win->say(L"No picture was found on your account page."); } return S_OK; }
        tries = 0; auto who = pictureFor; pictureFor.clear();
        usePicture(who, url); return S_OK; }).Get());
}
void Shared::usePicture(const std::wstring& who, const std::wstring& url) {
    std::thread([this, who, url, to = hub] { auto a = webCall("GET", url, {}, "", 8 << 20); auto* go = new std::function<void()>([this, who, a = std::move(a)] {
        auto pic = a.status == 200 ? freshPicture(root, who, std::vector<BYTE>(a.body.begin(), a.body.end())) : L""; auto* p = people.find(who); if (pic.empty() || !p) { if (last) last->say(L"The picture couldn't be loaded."); return; }
        p->pic = pic; auto now = *p; peopleChanged(true); lookForLinks([root = root, now] { freshShortcuts(root, now); }); if (last) last->say(L"Your Google picture is on this profile now."); }); if (!PostMessageW(to, kLater, 0, (LPARAM)go)) delete go; }).detach();
}
