#include "app/keeper.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "net/http.h"
#include "ui/flyout.h"
#include "vault/crypto.h"
#include <algorithm>
#include <ctime>
#include <set>
#include <thread>
#include <commdlg.h>
#include <roapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <userconsentverifierinterop.h>
#include <windows.security.credentials.ui.h>
#include <wincred.h>
#include <wincrypt.h>
#include <wrl/wrappers/corewrappers.h>

namespace Ui = ABI::Windows::Security::Credentials::UI; namespace Wf = ABI::Windows::Foundation;
namespace {
const std::string kTag = "Peek accounts 1";
bool lock(const std::string& in, std::string& out, bool open) {   // tied to this Windows user on this PC
    DATA_BLOB a{ (DWORD)in.size(), (BYTE*)in.data() }, t{ (DWORD)kTag.size(), (BYTE*)kTag.data() }, o{}; BOOL ok = open ? CryptUnprotectData(&a, nullptr, &t, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o) : CryptProtectData(&a, L"Peek accounts", &t, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o);
    if (!ok) return false; out.assign((char*)o.pbData, o.cbData); SecureZeroMemory(o.pbData, o.cbData); LocalFree(o.pbData); return true;
}
SyncServer server() { SyncServer s; wchar_t t[200]; if (GetEnvironmentVariableW(L"PEEK_TEST_BITWARDEN", t, 200) && startsWith(t, L"http://127.0.0.1:")) s.identity = std::wstring(t) + L"/identity", s.api = std::wstring(t) + L"/api"; return s; }   // the tests' own server, only ever on this PC
Http caller() { return [](const std::string& m, const std::wstring& u, const std::vector<std::pair<std::wstring, std::wstring>>& h, const std::string& b) { auto a = webCall(m, u, h, b); return HttpAnswer{ a.status, std::move(a.body) }; }; }
// For a PC without a PIN, fingerprint or face: the Windows password.
bool windowsPassword(HWND h, const std::wstring& why) {
    CREDUI_INFOW i{ sizeof i, h, why.c_str(), L"Is it you?", nullptr }; ULONG pack = 0, size = 0; void* out = nullptr; BOOL keep = FALSE; if (CredUIPromptForWindowsCredentialsW(&i, 0, &pack, nullptr, 0, &out, &size, &keep, CREDUIWIN_ENUMERATE_CURRENT_USER) != ERROR_SUCCESS) return false;
    wchar_t u[514], d[256], p[514]; DWORD a = 514, b = 256, c = 514; bool ok = false; if (CredUnPackAuthenticationBufferW(CRED_PACK_PROTECTED_CREDENTIALS, out, size, u, &a, d, &b, p, &c)) { std::wstring user = u, dom = d; if (size_t k = user.find(L'\\'); k != std::wstring::npos) { dom = user.substr(0, k); user = user.substr(k + 1); }
        HANDLE t = nullptr; ok = LogonUserW(user.c_str(), dom.empty() ? L"." : dom.c_str(), p, LOGON32_LOGON_INTERACTIVE, LOGON32_PROVIDER_DEFAULT, &t) != 0; if (t) { BYTE x[256], y[256]; DWORD n; HANDLE me = nullptr; ok = ok && OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &me) && GetTokenInformation(t, TokenUser, x, 256, &n) && GetTokenInformation(me, TokenUser, y, 256, &n) && EqualSid(((TOKEN_USER*)x)->User.Sid, ((TOKEN_USER*)y)->User.Sid); if (me) CloseHandle(me); CloseHandle(t); } }
    SecureZeroMemory(p, sizeof p); SecureZeroMemory(out, size); CoTaskMemFree(out); return ok;
}
}

std::wstring Keeper::file() const { return s_.data + L"\\accounts.dat"; }
bool Keeper::on(const wchar_t* off) const { return s_.store.number[off] != 1; }
void Keeper::begin() {
    std::string locked, open; if (!readFile(file(), locked)) return; if (!lock(locked, open, true) || !readVault(open, v_)) { CopyFileW(file().c_str(), (file() + L".unread").c_str(), FALSE); trouble_ = L"The saved accounts couldn't be opened. They belong to another Windows user or PC. A copy is kept as accounts.dat.unread."; logLine(Level::Fail, "accounts", L"the file couldn't be opened"); }
    wipe(open);
}
void Keeper::save(bool changed) { if (changed) edits_++; auto open = writeVault(v_); std::string locked; if (lock(open, locked, false)) writeFile(file(), locked); else logLine(Level::Fail, "accounts", L"couldn't be locked, so nothing was written"); wipe(open); }
void Keeper::tick() { if (!v_.sync.refresh.empty() && time(nullptr) - v_.sync.when > 1800) sync(); if (on(L"noleak") && !v_.all.empty() && time(nullptr) - v_.checked > 86400) check(true); }

// ---- the page ----
std::wstring Keeper::json() const {   // never a password: only what is wrong with it
    auto q = [](const std::wstring& s) { return jsonQuote(s); }; auto yes = [](bool b) { return b ? L"true" : L"false"; }; std::wstring j = L"{\"accounts\":{\"all\":["; bool first = true;
    for (auto& a : v_.all) if (!a.gone) { const wchar_t* flag = a.leaked && on(L"noleak") ? L"leaked" : !on(L"noreuse") ? L"" : isReused(v_, a) ? L"reused" : isWeak(a.pass) ? L"weak" : L""; j += (first ? L"[" : L",[") + q(a.id) + L"," + q(a.name) + L"," + q(siteOf(a.url)) + L"," + q(a.user) + L",\"" + flag + L"\"," + q(a.url) + L"]"; first = false; }
    return j + L"],\"fill\":" + yes(on(L"nofill")) + L",\"save\":" + yes(on(L"nosave")) + L",\"leak\":" + yes(on(L"noleak")) + L",\"reuse\":" + yes(on(L"noreuse")) + L",\"never\":" + std::to_wstring(v_.never.size()) + L",\"checked\":" + std::to_wstring(v_.checked) + L",\"checking\":" + yes(checking_) + L",\"found\":" + q(found_.substr(found_.find_last_of(L'\\') + 1)) + L",\"session\":" + yes(session_) + L",\"unread\":" + q(unread_) + L",\"waiting\":" + std::to_wstring(std::count_if(waiting_.begin(), waiting_.end(), [](auto& a) { return !a.pass.empty(); })) + L",\"trouble\":" + q(trouble_) + L",\"sync\":" + q(v_.sync.refresh.empty() ? L"" : v_.sync.email) + L",\"synced\":" + std::to_wstring(v_.sync.when) + L",\"busy\":" + yes(busy_) + L"}}";
}
void Keeper::answer(const std::wstring& j) { for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && startsWith(t->url, L"peek://accounts")) t->view->PostWebMessageAsJson(j.c_str()); }
void Keeper::tell() { answer(json()); }
void Keeper::ifOwner(const std::wstring& why, std::function<void()> then, bool always) {
    if (!always && unlocked_ && (session_ || GetTickCount64() - unlocked_ < 60000)) { then(); return; }   // once a minute is enough
#ifdef PEEK_TESTING
    unlocked_ = GetTickCount64(); then(); return;
#else
    HWND h = s_.last ? s_.last->hwnd() : nullptr; if (!h) return; auto yes = [this, then] { unlocked_ = GetTickCount64(); then(); };
    using Op = Wf::IAsyncOperation<Ui::UserConsentVerificationResult>; using Done = Wf::IAsyncOperationCompletedHandler<Ui::UserConsentVerificationResult>;
    ComPtr<IUserConsentVerifierInterop> v; ComPtr<Op> op; Microsoft::WRL::Wrappers::HStringReference name(RuntimeClass_Windows_Security_Credentials_UI_UserConsentVerifier); Microsoft::WRL::Wrappers::HString text; text.Set(why.c_str(), (unsigned)why.size());
    if (FAILED(RoGetActivationFactory(name.Get(), IID_PPV_ARGS(&v))) || FAILED(v->RequestVerificationForWindowAsync(h, text.Get(), IID_PPV_ARGS(&op)))) { if (windowsPassword(h, why)) yes(); return; }
    op->put_Completed(Callback<Done>([this, h, why, yes, hub = s_.hub](Op* o, AsyncStatus st) {
        Ui::UserConsentVerificationResult r = Ui::UserConsentVerificationResult_Canceled; if (st == AsyncStatus::Completed) o->GetResults(&r); int how = r == Ui::UserConsentVerificationResult_Verified ? 1 : r == Ui::UserConsentVerificationResult_DeviceNotPresent || r == Ui::UserConsentVerificationResult_NotConfiguredForUser || r == Ui::UserConsentVerificationResult_DisabledByPolicy ? 2 : 0;
        if (how) { auto* go = new std::function<void()>([this, h, why, yes, how] { if (how == 1 || windowsPassword(h, why)) yes(); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; } return S_OK; }).Get());
#endif
}
void Keeper::copy(const std::wstring& text, bool secret) {
    HWND h = s_.hub; if (!OpenClipboard(h)) return; EmptyClipboard(); HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, (text.size() + 1) * 2); if (m) { memcpy(GlobalLock(m), text.c_str(), (text.size() + 1) * 2); GlobalUnlock(m); SetClipboardData(CF_UNICODETEXT, m); }
    if (secret) for (auto f : { L"ExcludeClipboardContentFromMonitorProcessing", L"CanIncludeInClipboardHistory", L"CanUploadToCloudClipboard" }) if (HGLOBAL z = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 4)) SetClipboardData(RegisterClipboardFormatW(f), z);   // Windows' clipboard history and cloud copy leave it alone
    CloseClipboard(); copied_ = GetClipboardSequenceNumber(); if (secret && s_.last) s_.last->after(30000, [this, n = copied_] { if (GetClipboardSequenceNumber() == n && OpenClipboard(s_.hub)) { EmptyClipboard(); CloseClipboard(); } });
}
void Keeper::asked(Tab*, const std::wstring& what, const std::wstring& id) {
    auto say = [&](const wchar_t* t) { if (s_.last) s_.last->say(t); };
    if (what == L"hello") { if (found_.empty()) look(L""); tell(); return; }
    if (what == L"toggle") { const wchar_t* k = id == L"fill" ? L"nofill" : id == L"save" ? L"nosave" : id == L"leak" ? L"noleak" : id == L"reuse" ? L"noreuse" : nullptr; if (!k) return; auto& n = s_.store.number[k]; n = n == 1 ? 0 : 1; s_.store.saveNumbers(); tell(); return; }
    if (what == L"add" || what == L"edit") {
        Json j; if (!Json::parse(toUtf8(id), j)) return; auto url = trim(j[L"u"].text), user = trim(j[L"w"].text), pass = j[L"p"].text; if (siteOf(url).empty()) { say(L"That isn't a site address."); return; }
        if (what == L"add") { if (pass.empty()) { say(L"Type the password too."); return; } v_.all.push_back(newAccount(url, user, pass)); }
        else if (auto* a = findAccount(v_, j[L"id"].text)) { if (siteOf(url) != siteOf(a->url)) { a->url = newAccount(url, L"", L"x").url; a->name = nameFor(siteOf(url)); } a->user = user; if (!pass.empty()) { a->pass = pass; a->leaked = false; } a->changed = time(nullptr); a->dirty = true; }
        save(); tell(); check(false); return; }
    if (what == L"chrome") { wchar_t p[MAX_PATH]; DWORD n = sizeof p; if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\chrome.exe", nullptr, RRF_RT_REG_SZ, nullptr, p, &n) != ERROR_SUCCESS) { say(L"Chrome isn't installed on this PC."); return; } copy(L"chrome://password-manager/settings", false); ShellExecuteW(nullptr, L"open", p, L"--new-window", nullptr, SW_SHOWNORMAL); return; }   // Chrome opens its own pages only when the address is typed there
    if (what == L"look") { look(L""); tell(); return; } if (what == L"pick") { pick(); return; } if (what == L"import") { import(); return; } if (what == L"export") { ifOwner(L"Export every saved account to a file", [this] { exportAll(); }, true); return; }
    if (what == L"session") { if (session_) askAgain(); else ifOwner(L"Remember you until Peek closes", [this] { session_ = true; tell(); }); return; }
    if (what == L"check") { check(true); return; } if (what == L"sync") { sync(); return; } if (what == L"sign-in") { signInTo(id); return; }
    if (what == L"sync-off") { v_.sync = {}; for (auto& a : v_.all) { a.remote.clear(); a.revision.clear(); } v_.all.erase(std::remove_if(v_.all.begin(), v_.all.end(), [](auto& a) { return a.gone; }), v_.all.end()); save(); tell(); return; }
    if (what == L"sign-out") { if (s_.last) s_.last->signOutEverywhere(); return; }
    if (what == L"wipe") { v_.all.clear(); v_.never.clear(); v_.sync = {}; save(); if (s_.last) s_.last->signOutEverywhere(); tell(); return; }   // what is at Bitwarden stays there
    if (what == L"never") { v_.never.clear(); save(); tell(); return; }
    auto* a = findAccount(v_, id); if (!a) return;
    if (what == L"user") { copy(a->user, false); say(L"Username copied."); }
    else if (what == L"copy") ifOwner(L"Copy the password for " + a->name, [this, id] { if (auto* k = findAccount(v_, id)) { copy(k->pass, true); if (s_.last) s_.last->say(L"Password copied. It is cleared in 30 seconds."); } });
    else if (what == L"show") ifOwner(L"Show the password for " + a->name, [this, id] { if (auto* k = findAccount(v_, id)) answer(L"{\"secret\":[" + jsonQuote(id) + L"," + jsonQuote(k->pass) + L"]}"); });
    else if (what == L"change") { auto u = originOf(a->url); if (!u.empty()) s_.openUrl(u + L"/.well-known/change-password", false); }
    else if (what == L"forget") { auto url = a->url; if (a->remote.empty()) v_.all.erase(v_.all.begin() + (a - v_.all.data())); else { a->gone = true; wipe(a->pass); a->note.clear(); } save(); signOut(url); tell(); if (!v_.sync.refresh.empty()) sync(); }
}
void Keeper::signOut(const std::wstring& url) {
    auto origin = originOf(url); ICoreWebView2* v = nullptr; for (auto& w : s_.windows) if ((v = w->anyView())) break; ComPtr<ICoreWebView2_2> v2; ComPtr<ICoreWebView2CookieManager> m; if (origin.empty() || !v || FAILED(v->QueryInterface(IID_PPV_ARGS(&v2))) || FAILED(v2->get_CookieManager(&m))) return;
    m->GetCookies((origin + L"/").c_str(), Callback<ICoreWebView2GetCookiesCompletedHandler>([m](HRESULT, ICoreWebView2CookieList* l) { UINT n = 0; if (l) l->get_Count(&n); for (UINT i = 0; i < n; i++) { ComPtr<ICoreWebView2Cookie> c; if (SUCCEEDED(l->GetValueAtIndex(i, &c))) m->DeleteCookie(c.Get()); } return S_OK; }).Get());
    Engine::cdp(v, L"", L"Storage.clearDataForOrigin", L"{\"origin\":" + jsonQuote(origin) + L",\"storageTypes\":\"cookies,local_storage,indexeddb\"}");
}

// ---- bringing accounts in ----
void Keeper::look(const std::wstring& path) {
    if (path.empty() && !found_.empty() && GetFileAttributesW(found_.c_str()) != INVALID_FILE_ATTRIBUTES) return;   // the page asks every 2 seconds; a file found or picked stays until it is imported
    std::wstring best = path; if (best.empty()) {   // the newest export in Downloads, from the last hour
        PWSTR d = nullptr; SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &d); std::wstring dir = d ? d : L""; CoTaskMemFree(d); wchar_t test[MAX_PATH]; if (GetEnvironmentVariableW(L"PEEK_TEST_DOWNLOADS", test, MAX_PATH)) dir = test; FILETIME now; GetSystemTimeAsFileTime(&now); ULONGLONG top = ((ULONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime) - 36000000000ull;
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*.csv").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do { auto n = lower(f.cFileName); ULONGLONG t = (ULONGLONG)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime; if (t > top && (n.find(L"password") != std::wstring::npos || n.find(L"logins") != std::wstring::npos || n.find(L"bitwarden_export") != std::wstring::npos)) { top = t; best = dir + L"\\" + f.cFileName; } } while (FindNextFileW(h, &f)); FindClose(h); } }
    if (best.empty() && found_.empty()) return; for (auto& a : waiting_) wipe(a.pass); waiting_.clear(); found_.clear(); std::string text; if (best.empty()) return;
    auto name = best.substr(best.find_last_of(L'\\') + 1); bool read = readFile(best, text) && text.size() <= 32 << 20, list = read && readCsv(text, waiting_); wipe(text); auto usable = std::count_if(waiting_.begin(), waiting_.end(), [](auto& a) { return !a.pass.empty(); });
    if (list && usable) { found_ = best; unread_.clear(); return; } waiting_.clear();
    if (!path.empty()) unread_ = !read ? L"Windows wouldn\u2019t let Peek open " + name + L"." : list ? name + L" has no website passwords in it." : name + L" isn\u2019t a password export. It needs columns named url and password.";
}
void Keeper::pick() {
    wchar_t f[MAX_PATH]{}; OPENFILENAMEW o{ sizeof o }; o.hwndOwner = s_.last ? s_.last->hwnd() : nullptr; o.lpstrFilter = L"Password export (*.csv)\0*.csv\0"; o.lpstrFile = f; o.nMaxFile = MAX_PATH; o.lpstrTitle = L"Choose the exported passwords"; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    unread_.clear(); if (GetOpenFileNameW(&o)) look(f); tell();
}
void Keeper::import() {
    if (waiting_.empty()) return; auto r = mergeAccounts(v_, std::move(waiting_)); waiting_.clear(); save(); bool deleted = DeleteFileW(found_.c_str()) != 0; found_.clear(); note("accounts", L"imported " + std::to_wstring(r.added) + L" new, " + std::to_wstring(r.updated) + L" changed"); tell();
    answer(L"{\"imported\":[" + std::to_wstring(r.added) + L"," + std::to_wstring(r.updated) + L"," + std::to_wstring(r.already) + L"," + std::to_wstring(r.skipped) + L"," + (deleted ? L"1" : L"0") + L"]}"); if (on(L"noleak")) check(true); if (!v_.sync.refresh.empty()) sync();
}
void Keeper::exportAll() {
    wchar_t f[MAX_PATH] = L"Peek Passwords.csv"; OPENFILENAMEW o{ sizeof o }; o.hwndOwner = s_.last ? s_.last->hwnd() : nullptr; o.lpstrFilter = L"Password export (*.csv)\0*.csv\0"; o.lpstrFile = f; o.nMaxFile = MAX_PATH; o.lpstrDefExt = L"csv"; o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    if (!GetSaveFileNameW(&o)) return; auto s = writeCsv(v_); bool ok = writeFile(f, s); wipe(s); if (s_.last) s_.last->say(ok ? L"Exported. Anyone who opens that file can read your passwords, so delete it when you're done." : L"The file couldn't be written.");
}

// ---- leaks ----
void Keeper::check(bool all) {   // Have I Been Pwned gets the first 5 of 40 characters of a fingerprint, and answers with every leaked one that starts so
    if (checking_ || !on(L"noleak")) return; std::set<std::string> prints; for (auto& a : v_.all) if (!a.gone && !a.pass.empty() && (all || a.changed > time(nullptr) - 120)) { auto p = toUtf8(a.pass); prints.insert(hex(sha1(p))); wipe(p); } if (prints.empty()) return; checking_ = true; tell();
    std::thread([hub = s_.hub, prints, all] {
        auto* n = new KeeperNews; n->what = KeeperNews::Checked; n->ok = true; std::string last, body; for (auto& p : prints) { if (p.substr(0, 5) != last) { last = p.substr(0, 5); auto a = webCall("GET", L"https://api.pwnedpasswords.com/range/" + toWide(last), { { L"Add-Padding", L"true" } }); if (a.status != 200) { n->ok = false; break; } body = std::move(a.body); Sleep(20); }
            size_t k = body.find(p.substr(5) + ":"); if (k != std::string::npos && atoll(body.c_str() + k + 36) > 0) n->leaked.push_back(toWide(p)); } n->edits = all; if (!PostMessageW(hub, kKeeperNews, 0, (LPARAM)n)) delete n; }).detach();
}

// ---- phone sync ----
void Keeper::sync() { if (busy_ || v_.sync.refresh.empty()) return; busy_ = true; tell(); std::thread([hub = s_.hub, v = v_, e = edits_]() mutable { auto* n = new KeeperNews; n->what = KeeperNews::Synced; n->edits = e; n->sync = syncNow(caller(), server(), v); n->after = std::move(v); if (!PostMessageW(hub, kKeeperNews, 0, (LPARAM)n)) delete n; }).detach(); }
void Keeper::signInTo(const std::wstring& form) {
    Json j; if (busy_ || !Json::parse(toUtf8(form), j)) return; busy_ = true;
    std::thread([hub = s_.hub, email = j[L"email"].text, master = toUtf8(j[L"master"].text), code = j[L"code"].text, dev = j[L"device"].flag, mail = j[L"mail"].flag, login = v_.sync]() mutable { auto* n = new KeeperNews; n->what = KeeperNews::SignedIn; n->in = signIn(caller(), server(), email, master, code, dev, mail, login); wipe(master); n->after.sync = login; if (!PostMessageW(hub, kKeeperNews, 0, (LPARAM)n)) delete n; }).detach();
}
void Keeper::news(KeeperNews n) {
    if (n.what == KeeperNews::Checked) { checking_ = false; if (n.ok) { std::set<std::wstring> bad(n.leaked.begin(), n.leaked.end()); for (auto& a : v_.all) if (n.edits || a.changed > time(nullptr) - 180) { auto p = toUtf8(a.pass); a.leaked = !a.pass.empty() && bad.count(toWide(hex(sha1(p)))); wipe(p); } if (n.edits) v_.checked = time(nullptr); save(false); } else if (s_.last && n.edits) logLine(Level::Warn, "accounts", L"the leak check didn't finish"); tell(); return; }
    busy_ = false;
    if (n.what == KeeperNews::SignedIn) { v_.sync.device = n.after.sync.device; bool in = n.in.state == SignIn::Done; if (in) v_.sync = n.after.sync; save(); note("accounts", in ? L"phone sync is on" : L"phone sync didn't sign in"); answer(L"{\"signed\":[" + std::to_wstring((int)n.in.state) + L"," + jsonQuote(n.in.message) + L"," + (n.in.byEmail ? L"true" : L"false") + L"]}"); tell(); if (in) sync(); return; }
    if (n.edits == edits_) v_ = std::move(n.after); else v_.sync.refresh = n.after.sync.refresh;   // something changed meanwhile: go round once more. What was already sent is matched by site and name
    if (n.sync.signedOut) v_.sync.refresh.clear(); trouble_ = n.sync.why; save(false); if (n.sync.ok) note("accounts", L"synced: " + std::to_wstring(n.sync.down) + L" in, " + std::to_wstring(n.sync.up) + L" out, " + std::to_wstring(n.sync.skipped) + L" left alone"); else logLine(Level::Warn, "accounts", L"sync: " + n.sync.why); bool again = n.edits != edits_ && n.sync.ok; tell(); if (again) sync();
}

// ---- in pages ----
const wchar_t* Keeper::script() {
    return LR"JS((()=>{const w=self.chrome&&chrome.webview;if(!w||self!==top||!/^https?:$/.test(location.protocol))return;const post=w.postMessage.bind(w),seen=e=>{const r=e.getBoundingClientRect(),c=getComputedStyle(e);return r.width>30&&r.height>8&&c.visibility!='hidden'&&c.opacity!='0'};
const all=()=>{const o=[],go=n=>{for(const e of n.querySelectorAll('*')){if(e.tagName=='INPUT')o.push(e);if(e.shadowRoot)go(e.shadowRoot)}};const q=[...document.querySelectorAll('input')];if(q.length)return q;go(document);return o},pw=e=>e&&e.tagName=='INPUT'&&e.type=='password';
const name=e=>{if(!e||e.tagName!='INPUT'||!/^(text|email|tel|)$/.test(e.type))return false;const a=e.autocomplete||'';if(/username|email/.test(a))return true;const t=[e.name,e.id,e.placeholder,e.getAttribute('aria-label')].join(' ');return /user|e-?mail|login|identifier|account|phone/i.test(t)&&!/search|newsletter|subscribe/i.test(t+(e.form?e.form.className+e.form.action:''))};
const at=ev=>ev.composedPath()[0];let shown=false;addEventListener('focusin',ev=>{const e=at(ev);if(!pw(e)&&!name(e))return;if(pw(e)&&e.autocomplete=='new-password')return;const r=e.getBoundingClientRect();shown=true;post({do:'login',id:[r.left,r.top,r.width,r.height].map(Math.round).join()})},true);
const off=()=>{if(shown){shown=false;post({do:'login-off'})}};addEventListener('input',ev=>ev.isTrusted&&off(),true);addEventListener('focusout',off,true);addEventListener('scroll',off,true);
let last='';const sent=()=>{const f=all(),ps=f.filter(e=>pw(e)&&e.value);if(!ps.length){const u=f.find(e=>name(e)&&e.value&&seen(e));if(u&&u.value!=last){last=u.value;post({do:'login-user',id:u.value.slice(0,300)})}return}
 const p=ps.find(e=>e.autocomplete=='new-password')||(ps.length>2?ps[1]:ps.length==2&&ps[0].value!=ps[1].value?ps[1]:ps[0]),i=f.indexOf(ps[0]);let u='';for(let k=i-1;k>=0;k--)if(/^(text|email|tel|)$/.test(f[k].type)&&f[k].value){u=f[k].value;break}const key=u+'\n'+p.value;if(key==last)return;last=key;post({do:'login-sent',id:JSON.stringify([u.slice(0,300),p.value.slice(0,1000)])})};
addEventListener('submit',sent,true);addEventListener('keydown',e=>{if(e.isTrusted&&e.key=='Enter'&&at(e).tagName=='INPUT')sent()},true);addEventListener('click',e=>{if(e.isTrusted&&e.composedPath().some(n=>n.tagName=='BUTTON'||n.type=='submit'||n.getAttribute&&n.getAttribute('role')=='button'))sent()},true)})())JS";
}
void Keeper::field(const std::shared_ptr<Tab>& t, const std::wstring& at) {
    if (at.empty()) { endSuggest(); return; } if (!on(L"nofill") || !t->win || t != t->win->current()) return; auto hits = accountsFor(v_, t->url); if (hits.empty()) return; auto p = split(at, L','); if (p.size() != 4) return;
    std::vector<Row> r; for (int i : hits) { if (r.size() == 6) break; auto& a = v_.all[i]; Row k; k.id = i + 1; k.text = a.user.empty() ? L"(no username)" : a.user; k.right = siteOf(a.url); k.picture = s_.icons.of(a.url); k.letter = (wchar_t)towupper(a.name.empty() ? L'?' : a.name[0]); k.colorKey = siteOf(a.url); r.push_back(k); } Row m; m.id = 1 << 20; m.icon = 0xE713; m.text = L"Manage accounts"; r.push_back({}); r.push_back(m);
    std::vector<std::wstring> ids; for (auto& a : v_.all) ids.push_back(a.id); RECT box = t->win->onScreen({ _wtoi(p[0].c_str()), _wtoi(p[1].c_str()), _wtoi(p[2].c_str()), _wtoi(p[3].c_str()) });
    suggest(t->win->hwnd(), box, r, [this, t, ids](int k) { if (k == 1 << 20) s_.openUrl(L"peek://accounts/", false); else if (k > 0 && k <= (int)ids.size()) fill(t, ids[k - 1]); });
}
void Keeper::fill(const std::shared_ptr<Tab>& t, const std::wstring& id) {
    auto* a = findAccount(v_, id); if (!a || !t->view || !sameSite(a->url, t->url)) return; a->used = time(nullptr); auto origin = originOf(t->url);
    // The page is asked where it is once more: it may have moved on between the click and now.
    std::wstring js = L"((o,u,p)=>{if(location.origin!==o)return 0;const seen=e=>{const r=e.getBoundingClientRect();return r.width>30&&r.height>8},all=[];(function go(n){for(const e of n.querySelectorAll('input'))all.push(e);if(!all.length)for(const e of n.querySelectorAll('*'))if(e.shadowRoot)go(e.shadowRoot)})(document);let f=document.activeElement;while(f&&f.shadowRoot)f=f.shadowRoot.activeElement;"
        L"const set=(e,v)=>{Object.getOwnPropertyDescriptor(HTMLInputElement.prototype,'value').set.call(e,v);for(const n of['input','change'])e.dispatchEvent(new Event(n,{bubbles:true,composed:true}))},text=e=>/^(text|email|tel|)$/.test(e.type),near=f&&f.form?all.filter(e=>e.form===f.form):all,pw=near.find(e=>e.type=='password'&&seen(e));let user=f&&f.tagName=='INPUT'&&text(f)?f:null;"
        L"if(!user&&pw)for(let i=all.indexOf(pw)-1;i>=0;i--)if(text(all[i])&&seen(all[i])){user=all[i];break}if(user&&u)set(user,u);if(pw)set(pw,p);return 1})(" + jsonQuote(origin) + L"," + jsonQuote(a->user) + L"," + jsonQuote(a->pass) + L")";
    t->view->ExecuteScript(js.c_str(), nullptr); wipe(js); save(false);
}
void Keeper::typed(const std::shared_ptr<Tab>& t, const std::wstring& user, const std::wstring& pass) {
    if (pass.empty()) { t->loginUser = user; return; } if (!on(L"nosave")) return; auto name = user.empty() ? t->loginUser : user; auto site = siteOf(t->url); if (site.empty() || std::find(v_.never.begin(), v_.never.end(), site) != v_.never.end()) return;
    for (int i : accountsFor(v_, t->url)) if (v_.all[i].pass == pass && (name.empty() || lower(v_.all[i].user) == lower(name))) { v_.all[i].used = time(nullptr); t->loginSent.clear(); return; }   // known already
    t->loginSent = { t->url, name, pass }; t->loginAt = GetTickCount64(); if (t->win) t->win->after(2500, [this, t] { if (!t->loginSent.empty() && !t->loading) offer(t); });
}
void Keeper::settled(const std::shared_ptr<Tab>& t) { if (t->loginSent.empty()) return; if (GetTickCount64() - t->loginAt > 120000) { wipe(t->loginSent[2]); t->loginSent.clear(); return; } if (t->win) t->win->after(700, [this, t] { if (!t->loginSent.empty() && !t->loading) offer(t); }); }
void Keeper::offer(const std::shared_ptr<Tab>& t) {
    if (!t->win || !t->view || t->win->floating()) return;   // a password box still there usually means the login didn't work: wait
    t->view->ExecuteScript(L"[...document.querySelectorAll('input[type=password]')].some(e=>{const r=e.getBoundingClientRect();return r.width>30&&r.height>8})", Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this, t](HRESULT, LPCWSTR r) {
        if (t->loginSent.empty() || !t->win || !r || !wcscmp(r, L"true")) return S_OK; auto now = std::move(t->loginSent); t->loginSent.clear(); auto site = siteOf(now[0]); std::wstring old; for (int i : accountsFor(v_, now[0])) if (lower(v_.all[i].user) == lower(now[1]) || now[1].empty()) { old = v_.all[i].id; break; }
        HWND h = t->win->hwnd(); auto who = now[1].empty() ? site : now[1] + L" on " + site;
        card(h, old.empty() ? L"Save this account?" : L"Update the saved password?", who, { old.empty() ? L"Save" : L"Update", old.empty() ? L"Never here" : L"Not now" }, [this, now, site, old](int i) {
            if (i == 0) { if (auto* a = findAccount(v_, old)) { a->pass = now[2]; a->changed = time(nullptr); a->dirty = true; a->leaked = false; } else { auto n = newAccount(originOf(now[0]) + L"/", now[1], now[2]); n.used = time(nullptr); v_.all.push_back(std::move(n)); } save(); tell(); check(false); if (!v_.sync.refresh.empty()) sync(); }
            else if (old.empty()) { v_.never.push_back(site); save(); } closeCard(); }, true);
        return S_OK; }).Get());
}
