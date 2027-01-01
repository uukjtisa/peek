// peek://settings: one place for what is otherwise spread over Peek's menus and pages. Each switch belongs to the part that uses it; this only shows and turns them.
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/text.h"
#include "ui/theme.h"
#include "app/version.h"
#include <algorithm>
#include <commdlg.h>

static const wchar_t* const kKept[] = { L"closenext", L"startnew", L"pinsplit", L"nowarn", L"nofetchguard", L"theme", L"nofill", L"nosave", L"noleak", L"noreuse", L"dlask", L"dlextask", L"dlnopics", L"dlcards", L"dlsplit", L"saver", L"nosqueeze", L"noopensqueeze", L"limit", L"nolimit", L"hardlimit", L"cpulimit", L"cpulimited", L"squeezetimer", L"squeezetimed", L"nogauge", L"graphsapart", L"privstrict", L"privlook", L"privlock", L"privshot", L"vertical", L"railnarrow", L"marksbar", L"asknotify", L"askplace", L"noupdate", L"suggest", L"noapps", L"graphslide" };   // what a backup holds, besides the home screen and the shield
static int engineOf(const std::wstring& data) { std::string s; Json j; return readFile(data + L"\\home.json", s) && Json::parse(s, j) ? (int)j[L"S"][L"eng"].number : 0; }
std::wstring Shared::settingsJson() const {
    auto n = [&](const wchar_t* k) { auto i = store.number.find(k); return i == store.number.end() ? 0 : i->second; }; auto yes = [](bool b) { return b ? L"true" : L"false"; };
    return L"{\"settings\":{\"closenext\":" + std::to_wstring(n(L"closenext")) + L",\"startnew\":" + std::to_wstring(n(L"startnew")) + L",\"pinsplit\":" + std::to_wstring(n(L"pinsplit")) + L",\"warn\":" + yes(n(L"nowarn") != 1) + L",\"guard\":" + yes(n(L"nofetchguard") != 1) + L",\"theme\":" + std::to_wstring(n(L"theme")) + L",\"engine\":" + std::to_wstring(engineOf(data)) + L",\"level\":" + jsonQuote(levelName(shield.start())) + L",\"fill\":" + yes(n(L"nofill") != 1) + L",\"save\":" + yes(n(L"nosave") != 1) + L",\"leak\":" + yes(n(L"noleak") != 1)
        + L",\"reuse\":" + yes(n(L"noreuse") != 1) + L",\"dlask\":" + yes(n(L"dlask") == 1) + L",\"dlextask\":" + yes(n(L"dlextask") == 1) + L",\"split\":" + yes(n(L"dlsplit") == 1) + L",\"folder\":" + jsonQuote(downloadFolder()) + L",\"saver\":" + yes(n(L"saver") == 1) + L",\"squeeze\":" + yes(n(L"nosqueeze") != 1) + L",\"squeezeopen\":" + yes(n(L"noopensqueeze") != 1) + L",\"gauge\":" + yes(n(L"nogauge") != 1) + L",\"vertical\":" + yes(n(L"vertical") == 1) + L",\"marksbar\":" + yes(n(L"marksbar") == 1) + L",\"perm\":" + permissions.json() + L",\"update\":" + yes(n(L"noupdate") != 1) + L",\"version\":\"" PEEK_VERSION L"\"" + L",\"priv\":" + priv.json() + L",\"google\":" + google.settings() + const_cast<Shared*>(this)->peopleJson() + L"}}";
}
void Shared::tellSettings() { auto j = settingsJson(); for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && startsWith(t->url, L"peek://settings")) t->view->PostWebMessageAsJson(j.c_str()); }
void Shared::applyTheme() {
    chooseTheme(store.number[L"theme"]); refreshTheme(); for (auto& w : windows) { darkFrame(w->hwnd()); InvalidateRect(w->hwnd(), nullptr, FALSE); InvalidateRect(w->bar().hwnd(), nullptr, FALSE); }
    ICoreWebView2* v = nullptr; for (auto& w : windows) if ((v = w->anyView())) break; ComPtr<ICoreWebView2_13> v13; ComPtr<ICoreWebView2Profile> p; if (!v || FAILED(v->QueryInterface(IID_PPV_ARGS(&v13))) || FAILED(v13->get_Profile(&p))) return; int t = store.number[L"theme"];
    p->put_PreferredColorScheme(t == 1 ? COREWEBVIEW2_PREFERRED_COLOR_SCHEME_LIGHT : t == 2 ? COREWEBVIEW2_PREFERRED_COLOR_SCHEME_DARK : COREWEBVIEW2_PREFERRED_COLOR_SCHEME_AUTO);
}
static void searchEngine(Shared& s, int e) {   // the home screen keeps it, with its other choices
    std::string t; Json j; auto f = s.data + L"\\home.json"; if (!readFile(f, t) || !Json::parse(t, j)) j.kind = Json::Object; auto& all = j.fields[L"S"]; all.kind = Json::Object; auto& k = all.fields[L"eng"]; k.kind = Json::Number; k.number = e;
    if (j.fields.count(L"P")) writeFile(f, toUtf8(jsonText(j))); else s.wantEngine = e;   // no home screen yet: it takes this over when it first opens
    searchWith(e); s.tellHome();
}
void Window::settingsAsked(const TabPtr& t, const std::wstring& what, const std::wstring& id) {
    auto& n = store_.number; auto flip = [&](const wchar_t* k) { store_.flip(k); }; int v = std::clamp(_wtoi(id.c_str()), 0, 9);
    if (what == L"closenext" || what == L"startnew") { n[what] = v == 1; store_.saveNumbers(); }
    else if (what == L"pinsplit") splitPins(s_, (std::min)(v, 2)); else if (what == L"warn") flip(L"nowarn"); else if (what == L"guard") flip(L"nofetchguard");
    else if (what == L"theme") { n[L"theme"] = (std::min)(v, 2); store_.saveNumbers(); s_.applyTheme(); }
    else if (what == L"engine") searchEngine(s_, (std::min)(v, 3));
    else if (what == L"level") s_.shield.setStart(levelOf(id, s_.shield.start()));
    else if (what == L"fill" || what == L"save" || what == L"leak" || what == L"reuse") s_.keeper.asked(t.get(), L"toggle", what);
    else if (what == L"vertical") { setUpright(!upright()); return; } else if (what == L"marksbar") { flip(L"marksbar"); s_.memory.changedMarks(); } else if (startsWith(what, L"perm-")) s_.permissions.asked(what.substr(5), id);
    else if (what == L"split") { flip(L"dlsplit"); if (s_.last) s_.last->say(L"This starts the next time you open Peek."); } else if (what == L"saver") flip(L"saver"); else if (what == L"squeeze") flip(L"nosqueeze"); else if (what == L"squeezeopen") flip(L"noopensqueeze"); else if (what == L"gauge") s_.optimizer.hide(n[L"nogauge"] != 1); else if (what == L"update") s_.updater.turn(!s_.updater.automatic());
    else if (startsWith(what, L"priv-")) { s_.priv.asked(this, what.substr(5), id); return; }
    else if (startsWith(what, L"dl-")) s_.downloadAsked(what.substr(3));
    else if (what == L"default") setDefault(); else if (what == L"customize") { s_.customize = true; addTab(L"", L"New tab", true); restFocus(); }
    else if (what == L"signout") askThen(L"Sign out of every site?", L"Sites will ask you to sign in again. Your saved accounts stay.", L"Sign out", [this] { signOutEverywhere(); say(L"Signed out everywhere."); after(1500, [this] { s_.google.check(); }); });
    else if (what == L"recent") { store_.recent.clear(); s_.forgetStart(); s_.saveAll(); s_.tellHome(); say(L"Recent pages cleared."); }
    else if (what == L"page") { s_.monitor.asked(t.get(), L"page", id); return; }
    else if (what == L"backup" || what == L"restore") {
        wchar_t f[MAX_PATH] = L"Peek settings.json"; bool out = what == L"backup"; if (!out) f[0] = 0; OPENFILENAMEW o{ sizeof o }; o.hwndOwner = h_; o.lpstrFilter = L"Peek settings (*.json)\0*.json\0"; o.lpstrFile = f; o.nMaxFile = MAX_PATH; o.lpstrDefExt = L"json"; o.Flags = OFN_NOCHANGEDIR | OFN_DONTADDTORECENT | (out ? OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY : OFN_FILEMUSTEXIST);
        if (out) { if (!GetSaveFileNameW(&o)) return; std::string home, sh, keys = s_.shortcuts.text(); readFile(s_.data + L"\\home.json", home); readFile(s_.data + L"\\shield.json", sh); std::wstring j = L"{\"peek\":1,\"numbers\":{"; bool first = true; for (auto k : kKept) { j += (first ? L"" : L",") + jsonQuote(k) + L":" + std::to_wstring(n[k]); first = false; }
            j += L"},\"folder\":" + jsonQuote(s_.downloadFolder()) + L",\"home\":" + (home.empty() ? L"null" : toWide(home)) + L",\"shield\":" + (sh.empty() ? L"null" : toWide(sh)) + L",\"shortcuts\":" + toWide(keys) + L"}"; say(writeFile(f, toUtf8(j)) ? L"Settings saved. The file holds no passwords." : L"The file couldn't be written."); return; }
        if (!GetOpenFileNameW(&o)) return; std::string t2; Json j; if (!readFile(f, t2) || !Json::parse(t2, j) || j[L"peek"].kind != Json::Number) { say(L"That file isn't a Peek settings file."); return; }
        for (auto k : kKept) if (j[L"numbers"][k].kind == Json::Number) n[k] = std::clamp((int)j[L"numbers"][k].number, 0, 2); store_.saveNumbers(); if (auto& d = j[L"folder"].text; !d.empty() && GetFileAttributesW(d.c_str()) != INVALID_FILE_ATTRIBUTES) writeFile(s_.data + L"\\download-folder.txt", toUtf8(d));
        if (j[L"home"].kind == Json::Object) { writeFile(s_.data + L"\\home.json", toUtf8(jsonText(j[L"home"]))); searchWith((int)j[L"home"][L"S"][L"eng"].number); s_.tellHome(); } if (j[L"shield"].kind == Json::Object) s_.shield.restore(toUtf8(jsonText(j[L"shield"])));
        if (j[L"shortcuts"].kind == Json::Object) s_.shortcuts.restore(toUtf8(jsonText(j[L"shortcuts"]))); s_.applyTheme(); s_.tellPages(); say(L"Settings loaded."); }
    else if (startsWith(what, L"g-")) { s_.google.asked(what.substr(2), id); if (what == L"g-signin") return; }
    else if (startsWith(what, L"prof-")) { s_.peopleAsked(t.get(), what.substr(5), id); return; }
    s_.tellSettings();
}
