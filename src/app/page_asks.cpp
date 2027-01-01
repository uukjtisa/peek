// What a website may put in front of its reader, drawn by Peek: messages, its login, "open this app?", and the right-click menu.
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/flyout.h"
#include "ui/site_box.h"
#include <map>
#include <set>
#include <shellapi.h>
#include <shlwapi.h>

static std::wstring schemeOf(const std::wstring& u) { auto n = u.find(L':'); return n == std::wstring::npos || n > 60 ? L"" : lower(u.substr(0, n)); }
bool Window::outside(const std::wstring& u) {   // an address only another program can open
    static const std::set<std::wstring> own = { L"", L"http", L"https", L"file", L"peek", L"about", L"data", L"blob", L"chrome-extension", L"extension", L"chrome", L"edge", L"devtools", L"view-source", L"javascript", L"ftp", L"filesystem", L"ws", L"wss" }; return !own.count(schemeOf(u));
}
static std::wstring appFor(const std::wstring& scheme) { wchar_t n[300], x[MAX_PATH]{}; DWORD k = MAX_PATH; AssocQueryStringW(ASSOCF_IS_PROTOCOL, ASSOCSTR_EXECUTABLE, scheme.c_str(), nullptr, x, &k); const bool any = lower(PathFindFileNameW(x)) == L"openwith.exe"; k = 300; /* any: Windows would ask which one */ return !any && SUCCEEDED(AssocQueryStringW(ASSOCF_IS_PROTOCOL, ASSOCSTR_FRIENDLYAPPNAME, scheme.c_str(), nullptr, n, &k)) && *n ? n : RegGetValueW(HKEY_CLASSES_ROOT, scheme.c_str(), L"URL Protocol", RRF_RT_ANY, nullptr, nullptr, nullptr) == ERROR_SUCCESS ? L"another app" : L""; }
void Window::placeBoxes() {
    for (auto& t : tabs_) if (t->box) { RECT r = viewRect(t); MapWindowPoints(h_, nullptr, (POINT*)&r, 2); t->box->place(h_, r, shows(t) && !IsIconic(h_) && IsWindowVisible(h_) && !(t->secret && s_.priv.locked())); }
}
void Window::askOn(const TabPtr& t, SiteAsk a, std::function<void(int, std::vector<std::wstring>)> done) {
    t->box.reset(); std::weak_ptr<Tab> w = t; t->box = std::make_shared<SiteBox>(h_, std::move(a), [w, done](SiteBox::How how, std::vector<std::wstring> said) {
        done(how, std::move(said)); if (auto k = w.lock(); k && k->win) k->win->after(0, [k] { if (k->box && !k->box->hwnd()) k->box.reset(); }); });
    placeBoxes(); if (shows(t) && !s_.quiet && GetForegroundWindow() == h_) t->box->focus();
}
void Window::wireAsks(const TabPtr& t) {
    std::weak_ptr<Tab> weak = t; ComPtr<ICoreWebView2Settings> s; if (SUCCEEDED(t->view->get_Settings(&s))) s->put_AreDefaultScriptDialogsEnabled(FALSE);
    t->view->add_ScriptDialogOpening(Callback<ICoreWebView2ScriptDialogOpeningEventHandler>([weak](ICoreWebView2*, ICoreWebView2ScriptDialogOpeningEventArgs* a) {
        auto k = weak.lock(); if (!k || !k->win) return S_OK; COREWEBVIEW2_SCRIPT_DIALOG_KIND kind; a->get_Kind(&kind); CoText u, m, d; a->get_Uri(&u); a->get_Message(&m); a->get_DefaultText(&d); const bool leave = kind == COREWEBVIEW2_SCRIPT_DIALOG_KIND_BEFOREUNLOAD, line = kind == COREWEBVIEW2_SCRIPT_DIALOG_KIND_PROMPT;
        if (!leave && k->askQuiet && k->askQuiet == k->went) return S_OK;   // told to be quiet until the next page
        if (k->askFrom != k->went) { k->askFrom = k->went; k->asked = 0; } k->asked++; ComPtr<ICoreWebView2Deferral> wait; if (FAILED(a->GetDeferral(&wait))) return S_OK; ComPtr<ICoreWebView2ScriptDialogOpeningEventArgs> args = a; auto host = hostOf(u.str()); SiteAsk q;
        if (leave) { q.title = L"Leave this page?"; q.body = L"What you typed on it may be lost."; q.yes = L"Leave"; q.no = L"Stay"; } else { q.title = (startsWith(u.str(), L"file:") || host.empty() ? std::wstring(L"This page") : host) + L" says"; q.body = m.str(); if (kind != COREWEBVIEW2_SCRIPT_DIALOG_KIND_ALERT) q.no = L"Cancel"; if (line) q.fields.push_back({ L"", d.str() }); if (k->asked > 1) q.extra = L"No more messages from this page"; }
        k->win->after(0, [k, q, args, wait, line] { if (!k->win) { wait->Complete(); return; } k->win->askOn(k, q, [weak = std::weak_ptr<Tab>(k), args, wait, line](int how, std::vector<std::wstring> said) { if (how == SiteBox::Yes) { if (line && !said.empty()) args->put_ResultText(said[0].c_str()); args->Accept(); } else if (how == SiteBox::Extra) if (auto t = weak.lock()) t->askQuiet = t->went; wait->Complete(); }); });
        return S_OK; }).Get(), nullptr);
    if (ComPtr<ICoreWebView2_10> v; SUCCEEDED(t->view.As(&v))) v->add_BasicAuthenticationRequested(Callback<ICoreWebView2BasicAuthenticationRequestedEventHandler>([weak](ICoreWebView2*, ICoreWebView2BasicAuthenticationRequestedEventArgs* a) {
        auto k = weak.lock(); if (!k || !k->win) return S_OK; CoText u, c; a->get_Uri(&u); a->get_Challenge(&c); ComPtr<ICoreWebView2Deferral> wait; if (FAILED(a->GetDeferral(&wait))) return S_OK; ComPtr<ICoreWebView2BasicAuthenticationRequestedEventArgs> args = a; SiteAsk q; q.title = L"Sign in to " + hostOf(u.str());
        auto r = c.str(); if (auto at = lower(r).find(L"realm=\""); at != std::wstring::npos) { r = r.substr(at + 7); r = r.substr(0, r.find(L'"')); if (!r.empty()) q.body = L"The site calls this place \u201c" + r.substr(0, 120) + L"\u201d."; } if (notSecure(u.str())) q.body += (q.body.empty() ? L"" : L"\n") + std::wstring(L"The connection isn\u2019t secure, so others could read what you type.");
        q.yes = L"Sign in"; q.no = L"Cancel"; q.fields = { { L"Name", L"" }, { L"Password", L"", true } };
        k->win->after(0, [k, q, args, wait] { if (!k->win) { wait->Complete(); return; } k->win->uncover(k); k->win->askOn(k, q, [args, wait](int how, std::vector<std::wstring> said) { ComPtr<ICoreWebView2BasicAuthenticationResponse> r; if (how == SiteBox::Yes && said.size() == 2 && SUCCEEDED(args->get_Response(&r))) { r->put_UserName(said[0].c_str()); r->put_Password(said[1].c_str()); } else args->put_Cancel(TRUE); wait->Complete(); }); });
        return S_OK; }).Get(), nullptr);
    if (ComPtr<ICoreWebView2_18> v; SUCCEEDED(t->view.As(&v))) v->add_LaunchingExternalUriScheme(Callback<ICoreWebView2LaunchingExternalUriSchemeEventHandler>([weak](ICoreWebView2*, ICoreWebView2LaunchingExternalUriSchemeEventArgs* a) {
        a->put_Cancel(TRUE); auto k = weak.lock(); if (!k || !k->win) return S_OK; CoText u, o; a->get_Uri(&u); a->get_InitiatingOrigin(&o); std::wstring to; for (wchar_t c : u.str()) to += c == L'"' ? L"%22" : c == L' ' ? L"%20" : std::wstring(1, c); auto scheme = schemeOf(to), app = appFor(scheme), from = hostOf(o.str());
        k->win->after(0, [k, to, scheme, app, from] { if (!k->win) return; if (app.empty()) { k->win->say(L"No app on this PC opens \u201c" + scheme + L"\u201d links."); return; } if (k->askQuiet && k->askQuiet == k->went) return; SiteAsk q; q.title = L"Open " + app + L"?"; q.body = (from.empty() ? L"This page" : from) + L" wants to open another program on this PC."; q.yes = L"Open it"; q.no = L"Cancel"; if (k->askFrom != k->went) { k->askFrom = k->went; k->asked = 0; } if (++k->asked > 1) q.extra = L"Don\u2019t ask again on this page";
            k->win->askOn(k, q, [weak = std::weak_ptr<Tab>(k), to](int how, std::vector<std::wstring>) { if (how == SiteBox::Yes) ShellExecuteW(nullptr, L"open", to.c_str(), nullptr, nullptr, SW_SHOWNORMAL); else if (how == SiteBox::Extra) if (auto t = weak.lock()) t->askQuiet = t->went; }); });
        return S_OK; }).Get(), nullptr);
}

// Beside the page it is on and behind it, like a link. It is asked for as that page would, because many servers only give a picture to their own pages.
void Window::openPicture(const TabPtr& t, const std::wstring& url) {
    bool behind = GetKeyState(VK_SHIFT) >= 0; int at = indexOf(t.get()) + 1; auto n = t->secret ? addSecret(url, at, !behind) : addTab(url, L"", !behind, at); n->cameFrom = t->url;
    if (auto from = originOf(t->url); !t->room && startsWith(from, L"http") && startsWith(url, L"http") && !(startsWith(from, L"https") && startsWith(url, L"http:"))) n->onView.push_back([n, url, from] {
        // Not with a request of our own: the engine drops this one header from those without a word.
        if (n->view) Engine::cdp(n->view.Get(), L"", L"Page.navigate", L"{\"url\":" + jsonQuote(url) + L",\"referrer\":" + jsonQuote(from + L"/") + L"}", [n, url](bool ok, const std::wstring&) { if (!ok && n->view) n->view->Navigate(url.c_str()); }); });
    if (behind) ensureView(n); if (t->group && !n->group) { n->group = t->group; fixGroups(); refresh(); later(); }
}

// ---- the right-click menu on websites: the engine says what can be done there, Peek shows it ----
void Window::webMenu(const TabPtr& t, ICoreWebView2ContextMenuRequestedEventArgs* a) {
    googleMenu(t, a); ComPtr<ICoreWebView2ContextMenuItemCollection> all; ComPtr<ICoreWebView2Deferral> wait; if (FAILED(a->get_MenuItems(&all)) || FAILED(a->GetDeferral(&wait))) return; a->put_Handled(TRUE);
    static const std::map<std::wstring, std::pair<wchar_t, const wchar_t*>> known = { { L"back", { 0xE72B, L"Back" } }, { L"forward", { 0xE72A, L"Forward" } }, { L"reload", { 0xE72C, L"Reload" } }, { L"saveAs", { 0xE74E, L"Save the page\u2026" } }, { L"print", { 0xE749, L"Print\u2026" } }, { L"openLinkInNewWindow", { 0xE8A7, L"Open link in a new tab" } }, { L"saveLinkAs", { 0xE74E, L"Save link\u2026" } }, { L"copyLinkLocation", { 0xE71B, L"Copy link" } }, { L"saveImageAs", { 0xE74E, L"Save picture\u2026" } }, { L"copyImage", { 0xE8C8, L"Copy picture" } }, { L"copyImageLocation", { 0xE71B, L"Copy the picture\u2019s address" } },
        { L"copy", { 0xE8C8, L"Copy" } }, { L"cut", { 0xE8C6, L"Cut" } }, { L"paste", { 0xE77F, L"Paste" } }, { L"pasteAndMatchStyle", { 0xE77F, L"Paste as plain text" } }, { L"undo", { 0xE7A7, L"Undo" } }, { L"redo", { 0xE7A6, L"Redo" } }, { L"selectAll", { 0xE8B3, L"Select all" } }, { L"emoji", { 0xE76E, L"Emoji" } }, { L"inspectElement", { 0xE943, L"Developer tools" } }, { L"saveMediaAs", { 0xE74E, L"Save it\u2026" } }, { L"copyMediaLocation", { 0xE71B, L"Copy its address" } } };
    static const std::set<std::wstring> never = { L"webSelect", L"webCapture", L"share", L"createQrCode", L"collections", L"writingDirection", L"importPasswords", L"moreTools", L"readAloud", L"translate" };
    std::vector<Row> r; auto ids = std::make_shared<std::vector<INT32>>(); auto prints = std::make_shared<int>(0); auto gap = [&] { if (!r.empty() && r.back().id) r.push_back({}); };
    std::function<void(ICoreWebView2ContextMenuItemCollection*, bool)> take = [&](ICoreWebView2ContextMenuItemCollection* c, bool deep) {
        UINT n = 0; c->get_Count(&n); for (UINT i = 0; i < n && r.size() < 40; i++) { ComPtr<ICoreWebView2ContextMenuItem> k; if (FAILED(c->GetValueAtIndex(i, &k))) continue; COREWEBVIEW2_CONTEXT_MENU_ITEM_KIND kind; k->get_Kind(&kind); if (kind == COREWEBVIEW2_CONTEXT_MENU_ITEM_KIND_SEPARATOR) { gap(); continue; }
            CoText name, label, keys; k->get_Name(&name); k->get_Label(&label); k->get_ShortcutKeyDescription(&keys); std::wstring text; for (size_t q = 0; q < label.str().size(); q++) if (auto ch = label.str()[q]; ch != L'&' || (q + 1 < label.str().size() && label.str()[q + 1] == L'&' && ++q)) text += ch; if (s_.testing) note("menu", name.str() + L" = " + text);
            if (never.count(name.str()) || (name.str() == L"other" && (text == L"Import passwords" || text == L"Writing direction"))) continue; if (kind == COREWEBVIEW2_CONTEXT_MENU_ITEM_KIND_SUBMENU) { if (name.str() == L"extension" && !deep) { ComPtr<ICoreWebView2ContextMenuItemCollection> in; if (SUCCEEDED(k->get_Children(&in)) && in) { gap(); take(in.Get(), true); gap(); } } continue; }
            BOOL on = TRUE, tick = FALSE; k->get_IsEnabled(&on); k->get_IsChecked(&tick); INT32 id = -1; k->get_CommandId(&id); if (text.empty()) continue; auto as = known.find(name.str()); if (!on && as != known.end() && (name.str() == L"back" || name.str() == L"undo" || name.str() == L"redo" || name.str() == L"forward")) continue;
            Row w; w.id = (int)ids->size() + 1; ids->push_back(id); w.text = as == known.end() ? text : as->second.second; w.icon = as == known.end() ? L' ' : as->second.first; if (as == known.end()) for (auto& [has, g] : { std::pair<const wchar_t*, wchar_t>{ L"picture in a new tab", 0xE8A7 }, { L"split view", 0xE89F }, { L"private tab", 0xE727 }, { L"background", 0xE91B }, { L"Translate", 0xE8C1 }, { L"Lens", 0xE721 } }) if (text.find(has) != std::wstring::npos) w.icon = g;
            if (name.str() == L"print") { *prints = w.id; } w.right = name.str() == L"print" ? s_.shortcuts.label(L"print") : keys.str(); if (w.right == L"Alt+Left arrow") w.right = L"Alt+Left"; if (w.right == L"Alt+Right arrow") w.right = L"Alt+Right"; w.off = !on; w.on = tick; r.push_back(std::move(w)); } };
    take(all.Get(), false); while (!r.empty() && !r.back().id) r.pop_back(); if (r.empty()) { wait->Complete(); return; }
    POINT at; GetCursorPos(&at); { POINT p; RECT v = viewRect(t); if (SUCCEEDED(a->get_Location(&p)) && s_.testing) { at = { v.left + p.x, v.top + p.y }; ClientToScreen(h_, &at); } } ComPtr<ICoreWebView2ContextMenuRequestedEventArgs> args = a; auto over = std::make_shared<bool>(false);
    after(0, [this, t, r, at, args, wait, ids, prints, over] { showMenu(h_, 0, at, false, 290, r, [this, t, args, wait, ids, prints, over](int id) { if (*over) return; *over = true; if (id > 0 && id == *prints && t->win && t->win->print(t)) { wait->Complete(); return; } if (id > 0 && id <= (int)ids->size()) args->put_SelectedCommandId((*ids)[id - 1]); wait->Complete(); }, [wait, over] { if (!*over) { *over = true; wait->Complete(); } }); });
}
