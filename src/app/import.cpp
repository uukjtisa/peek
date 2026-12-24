#include "app/import.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "import/snss.h"
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <functional>
#include <set>
#include <shellapi.h>
#include <shlobj_core.h>
#include <thread>
#include <uiautomation.h>
#include <winsqlite/winsqlite3.h>
#pragma warning(disable: 4456 4458)
namespace fs = std::filesystem;

namespace {
struct Kind { const wchar_t* name; bool roaming; const wchar_t* folder; const wchar_t* exe; const wchar_t* passwords; };
const Kind kKinds[] = { { L"Chrome", false, L"Google\\Chrome\\User Data", L"chrome.exe", L"chrome://password-manager/settings" }, { L"Edge", false, L"Microsoft\\Edge\\User Data", L"msedge.exe", L"edge://wallet/passwords/settings" }, { L"Brave", false, L"BraveSoftware\\Brave-Browser\\User Data", L"brave.exe", L"brave://password-manager/settings" },
    { L"Vivaldi", false, L"Vivaldi\\User Data", L"vivaldi.exe", L"chrome://password-manager/settings" }, { L"Opera", true, L"Opera Software\\Opera Stable", L"opera.exe", L"opera://password-manager/settings" }, { L"Opera GX", true, L"Opera Software\\Opera GX Stable", L"opera.exe", L"opera://password-manager/settings" }, { L"Chromium", false, L"Chromium\\User Data", L"chromium.exe", L"chrome://password-manager/settings" } };
fs::path base(const Kind& k) { wchar_t test[MAX_PATH]; if (GetEnvironmentVariableW(L"PEEK_TEST_BROWSERS", test, MAX_PATH)) return fs::path(test) / k.folder; PWSTR p = nullptr; SHGetKnownFolderPath(k.roaming ? FOLDERID_RoamingAppData : FOLDERID_LocalAppData, 0, nullptr, &p); fs::path o = p ? p : L""; CoTaskMemFree(p); return o / k.folder; }
const Kind* kindOf(const std::wstring& n) { for (auto& k : kKinds) if (n == k.name) return &k; return nullptr; }
// One of their databases, read as it lies there. Nothing is written or locked, so the other browser may be open.
struct Book {
    sqlite3* db = nullptr; explicit Book(const fs::path& f) { std::string u = "file:///"; for (char c : toUtf8(f.wstring())) { if (c == '\\') u += '/'; else if (c == '%' || c == '#' || c == '?' || c == ' ' || (unsigned char)c > 126) { char b[4]; sprintf_s(b, "%%%02X", (unsigned char)c); u += b; } else u += c; } if (sqlite3_open_v2((u + "?immutable=1").c_str(), &db, SQLITE_OPEN_READONLY | SQLITE_OPEN_URI, nullptr) != SQLITE_OK) { sqlite3_close(db); db = nullptr; } }
    ~Book() { if (db) sqlite3_close(db); }
    bool each(const char* sql, const std::function<bool(sqlite3_stmt*)>& row, long long first = 0) { sqlite3_stmt* q = nullptr; if (!db || sqlite3_prepare_v2(db, sql, -1, &q, nullptr) != SQLITE_OK) return false; if (sqlite3_bind_parameter_count(q)) sqlite3_bind_int64(q, 1, first); int r; while ((r = sqlite3_step(q)) == SQLITE_ROW) if (!row(q)) break; sqlite3_finalize(q); return r == SQLITE_DONE || r == SQLITE_ROW; }
    int count(const char* sql) { int n = 0; return each(sql, [&](auto* q) { n = sqlite3_column_int(q, 0); return true; }) ? n : -1; }
    static std::wstring text(sqlite3_stmt* q, int i) { auto* t = (const char*)sqlite3_column_text(q, i); return t ? toWide(std::string(t, sqlite3_column_bytes(q, i))) : L""; } };
constexpr long long k1601 = 11644473600LL; long long unixOf(long long t) { return t / 1000000 - k1601; }
fs::path newestSession(const fs::path& dir) { fs::path o; fs::file_time_type best{}; std::error_code e; for (auto& f : fs::directory_iterator(dir / L"Sessions", e)) if (startsWith(f.path().filename().wstring(), L"Session_")) { std::error_code x; auto t = f.last_write_time(x); if (o.empty() || t > best) { best = t; o = f.path(); } } return o; }
std::vector<OtherTab> tabsOf(const fs::path& dir) { std::string b; auto f = newestSession(dir); if (f.empty()) return {}; HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return {}; LARGE_INTEGER n{}; GetFileSizeEx(h, &n); if (n.QuadPart > 0 && n.QuadPart < 200 << 20) { b.resize((size_t)n.QuadPart); DWORD r = 0; if (!ReadFile(h, b.data(), (DWORD)b.size(), &r, nullptr)) r = 0; b.resize(r); } CloseHandle(h); return readSession(b); }
// The extensions that came from Chrome's store, with the names people know them by
std::vector<std::pair<std::wstring, std::wstring>> extensionsOf(const fs::path& dir) {
    std::vector<std::pair<std::wstring, std::wstring>> o; std::error_code e; for (auto& d : fs::directory_iterator(dir / L"Extensions", e)) { auto id = d.path().filename().wstring(); if (id.size() != 32) continue; std::error_code x; fs::path at; for (auto& v : fs::directory_iterator(d.path(), x)) if (v.is_directory(x)) at = v.path(); if (at.empty()) continue;
        std::string s; Json m; if (!readFile((at / L"manifest.json").wstring(), s) || !Json::parse(s, m) || m[L"theme"].kind == Json::Object || m[L"app"].kind == Json::Object || m[L"update_url"].text.find(L"google.com") == std::wstring::npos) continue; auto name = m[L"name"].text;
        if (startsWith(name, L"__MSG_") && name.size() > 8) { auto key = lower(name.substr(6, name.size() - 8)); auto lang = m[L"default_locale"].text; Json k; std::string t; if (readFile((at / L"_locales" / (lang.empty() ? L"en" : lang) / L"messages.json").wstring(), t) && Json::parse(t, k)) for (auto& [n, v] : k.fields) if (lower(n) == key) { name = v[L"message"].text; break; } }
        if (!name.empty() && !startsWith(name, L"__MSG_")) o.push_back({ id, name.substr(0, 80) }); } std::sort(o.begin(), o.end(), [](auto& a, auto& b) { return lower(a.second) < lower(b.second); }); return o;
}
}
bool Importer::any() { std::error_code e; for (auto& k : kKinds) if (fs::exists(base(k) / L"Local State", e) || fs::exists(base(k) / L"History", e)) return true; return false; }
void Importer::begin() { std::string s; Json j; if (readFile(s_.data + L"\\import.json", s) && Json::parse(s, j)) for (auto& [k, v] : j[L"follow"].fields) follow_[k] = _wtoll(v.text.c_str()); }
void Importer::save() const { std::wstring o = L"{\"follow\":{"; bool one = false; for (auto& [k, v] : follow_) { o += (one ? L"," : L"") + jsonQuote(k) + L":\"" + std::to_wstring(v) + L"\""; one = true; } writeFile(s_.data + L"\\import.json", toUtf8(o + L"}}")); }
std::wstring Importer::json() const {
    std::wstring o = L"{\"import\":{\"looking\":" + std::wstring(looking_ ? L"true" : L"false") + L",\"step\":" + jsonQuote(step_) + L",\"percent\":" + std::to_wstring(percent_) + L",\"result\":" + (result_.empty() ? L"null" : result_) + L",\"who\":["; bool one = false;
    for (auto& w : found_) { o += (one ? L",{" : L"{") + std::wstring(L"\"b\":") + jsonQuote(w.browser) + L",\"dir\":" + jsonQuote(w.dir) + L",\"name\":" + jsonQuote(w.name) + L",\"visits\":" + std::to_wstring(w.visits) + L",\"downloads\":" + std::to_wstring(w.downloads) + L",\"marks\":" + std::to_wstring(w.marks) + L",\"tabs\":" + std::to_wstring(w.tabs) + L",\"follow\":" + (follow_.count(w.browser + L"|" + w.dir) ? L"true" : L"false") + L",\"ext\":["; bool two = false; for (auto& [id, n] : w.extensions) { o += (two ? L",[" : L"[") + jsonQuote(id) + L"," + jsonQuote(n) + L"," + (s_.ext.find(id) >= 0 ? L"true" : L"false") + L"]"; two = true; } o += L"]}"; one = true; }
    auto d = s_.store.number.find(L"histdays"); return o + L"],\"days\":" + std::to_wstring(d == s_.store.number.end() ? 0 : d->second) + L"}}";
}
void Importer::tell() { auto j = json(); for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && (startsWith(t->url, L"peek://import") || startsWith(t->url, L"peek://welcome"))) t->view->PostWebMessageAsJson(j.c_str()); }
static void later(HWND hub, std::function<void()> f) { auto* go = new std::function<void()>(std::move(f)); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }
void Importer::look() {
    if (looking_) return; looking_ = true; looked_ = true; found_.clear(); tell();
    std::thread([this, hub = s_.hub] {
        std::vector<Who> all; std::error_code e;
        for (auto& k : kKinds) { auto root = base(k); std::string s; Json j; if (readFile((root / L"Local State").wstring(), s) && Json::parse(s, j)) for (auto& [dir, p] : j[L"profile"][L"info_cache"].fields) if (fs::exists(root / dir / L"History", e)) { Who w; w.browser = k.name; w.dir = dir; w.name = p[L"name"].text; w.path = (root / dir).wstring(); all.push_back(w); }
            if (std::none_of(all.begin(), all.end(), [&](auto& w) { return w.browser == k.name; }) && fs::exists(root / L"History", e)) { Who w; w.browser = k.name; w.path = root.wstring(); all.push_back(w); } }
        later(hub, [this, all] { found_ = all; tell(); });
        for (size_t i = 0; i < all.size(); i++) { auto w = all[i]; fs::path d = w.path; { Book b(d / L"History"); w.visits = b.count("SELECT count(*) FROM visits"); w.downloads = b.count("SELECT count(*) FROM downloads WHERE state=1"); } std::string s; w.marks = readFile((d / L"Bookmarks").wstring(), s) ? (int)readChromeMarks(s).size() : 0; w.tabs = (int)tabsOf(d).size(); w.extensions = extensionsOf(d); later(hub, [this, i, w] { if (i < found_.size() && found_[i].path == w.path) { found_[i] = w; tell(); } }); }
        later(hub, [this] { looking_ = false; tell(); }); }).detach();
}
void Importer::run(const std::wstring& json, bool quiet) {
    Json j; if (percent_ >= 0 || !Json::parse(toUtf8(json), j)) return; const bool history = j[L"history"].flag, downloads = j[L"downloads"].flag, marks = j[L"marks"].flag, tabs = j[L"tabs"].flag, follow = j[L"follow"].flag; if (j[L"all"].flag && history) { s_.store.number[L"histdays"] = 3; s_.store.saveNumbers(); s_.memory.asked(nullptr, L"days", L"3"); }
    struct From { std::wstring browser, dir; fs::path path; long long since; std::wstring name; }; std::vector<From> from; for (auto& w : j[L"who"].items) if (w.items.size() == 2) if (auto* k = kindOf(w.items[0].text)) { auto dir = w.items[1].text; if (dir.find(L"..") != std::wstring::npos) continue; auto f = follow_.find(w.items[0].text + L"|" + dir); from.push_back({ w.items[0].text, dir, dir.empty() ? base(*k) : base(*k) / dir, quiet && f != follow_.end() ? f->second : 0 }); int same = 0; for (auto& k : found_) same += k.browser == from.back().browser; if (same > 1) for (auto& k : found_) if (k.browser == from.back().browser && k.dir == dir) from.back().name = k.name; }
    std::set<std::wstring> ids; for (auto& i : j[L"ext"].items) if (i.text.size() == 32 && i.text.find_first_not_of(L"abcdefghijklmnop") == std::wstring::npos) ids.insert(i.text); if (from.empty()) return; result_.clear(); if (!quiet) { percent_ = 0; step_ = L"Reading"; tell(); } stop_ = std::make_shared<std::atomic<bool>>(false);
    std::thread([this, from, history, downloads, marks, tabs, follow, quiet, ids, stop = stop_, hub = s_.hub, start = GetTickCount64()] {
        auto sum = std::make_shared<std::map<std::wstring, int>>(); const int parts = (int)from.size(); auto at = [&](int i, double q, const std::wstring& what) { if (quiet) return; int k = (int)((i + q) * 100 / parts); later(hub, [this, k, what] { percent_ = (std::min)(99, k); step_ = what; tell(); }); };
        for (int i = 0; i < parts && !*stop; i++) { auto& f = from[i]; auto key = f.browser + L"|" + f.dir; long long newest = f.since;
            { Book b(f.path / L"History"); if (history) { int all = b.count("SELECT count(*) FROM visits"), n = 0; at(i, .02, L"History from " + f.browser); auto v = std::make_shared<std::vector<Visit>>();
                b.each("SELECT v.visit_time,u.url,u.title,v.transition FROM visits v JOIN urls u ON u.id=v.url WHERE v.visit_time>?1 AND (v.transition&255) NOT IN (3,4) AND (v.transition&536870912)!=0 ORDER BY v.visit_time", [&](auto* q) { auto t = sqlite3_column_int64(q, 0); newest = (std::max)(newest, t); v->push_back({ unixOf(t), Book::text(q, 1), Book::text(q, 2), (sqlite3_column_int(q, 3) & 255) == 1 }); if (++n % 4000 == 0) at(i, .05 + .55 * n / (std::max)(all, 1), L"History from " + f.browser); return !*stop; }, f.since);
                if (!v->empty() && !*stop) later(hub, [this, v, sum] { (*sum)[L"visits"] += s_.memory.bring(std::move(*v)); }); }
              if (downloads && !*stop) { at(i, .65, L"Downloads from " + f.browser); auto d = std::make_shared<std::vector<Saved>>(); auto want = quiet ? f.since : 0;
                b.each("SELECT d.target_path,d.tab_url,d.referrer,d.start_time,(SELECT c.url FROM downloads_url_chains c WHERE c.id=d.id ORDER BY c.chain_index DESC LIMIT 1) FROM downloads d WHERE d.state=1 AND d.start_time>?1 ORDER BY d.start_time DESC LIMIT 5000", [&](auto* q) { Saved k; k.path = Book::text(q, 0); if (k.path.size() < 4) return true; k.state = 1; k.at = unixOf(sqlite3_column_int64(q, 3)); auto page = Book::text(q, 1); if (page.empty()) page = Book::text(q, 2); k.cameFrom(L"page", page); k.cameFrom(L"file", Book::text(q, 4)); d->push_back(std::move(k)); return !*stop; }, want);
                if (!d->empty() && !*stop) later(hub, [this, d, sum] { (*sum)[L"downloads"] += s_.bringDownloads(std::move(*d)); }); } }
            if (marks && !*stop) { at(i, .8, L"Bookmarks from " + f.browser); std::string s; if (readFile((f.path / L"Bookmarks").wstring(), s)) { auto m = std::make_shared<std::vector<Mark>>(readChromeMarks(s)); later(hub, [this, m, sum] { (*sum)[L"marks"] += s_.memory.bringMarks(*m); }); } }
            if (tabs && !*stop) { at(i, .9, L"Open tabs from " + f.browser); auto t = std::make_shared<std::vector<OtherTab>>(tabsOf(f.path)); if (!t->empty()) later(hub, [this, t, sum, name = L"From " + f.browser + (f.name.empty() ? L"" : L", " + f.name)] { Group* g = nullptr; for (auto& k : s_.store.groups) if (k->name == name && !k->open) g = k.get(); if (g ? (g->tabs.clear(), true) : (g = s_.store.addGroup()) != nullptr) { g->name = name; g->open = false; for (auto& k : *t) if (g->tabs.size() < 200) g->tabs.push_back({ k.url, k.title }); (*sum)[L"tabs"] += (int)g->tabs.size(); s_.store.saveGroups(); s_.refreshAll(); s_.tellHome(); } }); }
            later(hub, [this, key, newest, follow, quiet] { if (follow || quiet) follow_[key] = newest ? newest : (time(nullptr) + k1601) * 1000000; else follow_.erase(key); save(); }); }
        later(hub, [this, sum, ids, quiet, start, stopped = stop->load()] {
            if (!quiet) for (auto& id : ids) if (s_.ext.find(id) < 0) { s_.agreed.insert(id); s_.ext.fetchFromStore(s_.hub, kStoreDone, id); (*sum)[L"ext"]++; }
            note("import", (quiet ? L"kept up: " : stopped ? L"stopped: " : L"brought in ") + std::to_wstring((*sum)[L"visits"]) + L" visits, " + std::to_wstring((*sum)[L"downloads"]) + L" downloads, " + std::to_wstring((*sum)[L"marks"]) + L" bookmarks, " + std::to_wstring((*sum)[L"tabs"]) + L" tabs, " + std::to_wstring((*sum)[L"ext"]) + L" extensions in " + std::to_wstring(GetTickCount64() - start) + L" ms"); if (quiet) return;
            result_ = L"{"; for (auto k : { L"visits", L"downloads", L"marks", L"tabs", L"ext" }) result_ += (result_.size() > 1 ? L",\"" : L"\"") + std::wstring(k) + L"\":" + std::to_wstring((*sum)[k]); result_ += L",\"stopped\":" + std::wstring(stopped ? L"true" : L"false") + L"}"; percent_ = -1; step_.clear(); tell(); }); }).detach();
}
void Importer::tick() {
    if (follow_.empty() || GetTickCount64() < next_ || s_.guest()) return; next_ = GetTickCount64() + 1800000; std::wstring who; for (auto& [k, v] : follow_) { auto cut = k.find(L'|'); who += (who.empty() ? L"[" : L",[") + jsonQuote(k.substr(0, cut)) + L"," + jsonQuote(k.substr(cut + 1)) + L"]"; } run(L"{\"history\":true,\"downloads\":true,\"who\":[" + who + L"]}", true);
}
void Importer::asked(Tab*, const std::wstring& what, const std::wstring& id) {
    if (what == L"hello") { if (!looked_) look(); else tell(); } else if (what == L"look") look(); else if (what == L"run") run(id, false); else if (what == L"stop") { if (stop_) *stop_ = true; } else if (what == L"again") { result_.clear(); tell(); }
    else if (what == L"unfollow") { follow_.erase(id); save(); tell(); } else if (what == L"passwords") exportPasswords(id, L""); else if (what == L"apps") ShellExecuteW(nullptr, L"open", L"ms-settings:appsfeatures", nullptr, nullptr, SW_SHOWNORMAL); else if (what == L"group") { for (auto& g : s_.store.groups) if (startsWith(g->name, L"From ") && !g->open) { s_.openGroup(g->id); break; } }
}
// ---- passwords: the other browser only gives them to its own user, through its own button. Peek opens that page and presses it; the PIN is asked by Windows, and only he can give it ----
void Importer::exportPasswords(const std::wstring& browser, const std::wstring& dir) {
    auto* k = kindOf(browser); if (!k) return; wchar_t exe[MAX_PATH]; DWORD n = sizeof exe; auto key = std::wstring(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\") + k->exe; if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, exe, &n) != ERROR_SUCCESS) { n = sizeof exe; if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, exe, &n) != ERROR_SUCCESS) { if (s_.last) s_.last->say(browser + L" isn't installed on this PC."); return; } }
    note("import", L"asking " + browser + L" for its passwords"); std::thread([this, hub = s_.hub, exe = std::wstring(exe), page = std::wstring(k->passwords), browser, dir] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED); auto windows = [&] { struct S { std::set<HWND> all; std::wstring exe; } s; s.exe = lower(exe.substr(exe.find_last_of(L'\\') + 1)); EnumWindows([](HWND h, LPARAM l) -> BOOL { auto& s = *(S*)l; wchar_t c[64]; GetClassNameW(h, c, 64); if (!IsWindowVisible(h) || wcscmp(c, L"Chrome_WidgetWin_1")) return TRUE; DWORD pid = 0; GetWindowThreadProcessId(h, &pid); if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { wchar_t f[MAX_PATH]; DWORD n = MAX_PATH; if (QueryFullProcessImageNameW(p, 0, f, &n)) { auto name = lower(f); if (name.size() >= s.exe.size() && name.compare(name.size() - s.exe.size(), s.exe.size(), s.exe) == 0) s.all.insert(h); } CloseHandle(p); } return TRUE; }, (LPARAM)&s); return s.all; };
        auto before = windows(); auto args = std::wstring(L"--new-window about:blank") + (dir.empty() ? L"" : L" --profile-directory=\"" + dir + L"\""); ShellExecuteW(nullptr, L"open", exe.c_str(), args.c_str(), nullptr, SW_SHOWNORMAL); HWND w = nullptr; for (int i = 0; i < 100 && !w; i++) { Sleep(150); for (HWND h : windows()) if (!before.count(h)) w = h; }
        std::wstring why; auto said = [&](const wchar_t* t) { why = t; }; ComPtr<IUIAutomation> ui; ComPtr<IUIAutomationElement> top; if (!w) said(L"Its window didn't open."); else if (FAILED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&ui))) || FAILED(ui->ElementFromHandle(w, &top)) || !top) said(L"Windows didn't let Peek look at that window.");
        else {
            auto all = [&](long type) { ComPtr<IUIAutomationCondition> c; ComPtr<IUIAutomationElementArray> a; VARIANT v; v.vt = VT_I4; v.lVal = type; std::vector<ComPtr<IUIAutomationElement>> o; if (FAILED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId, v, &c)) || FAILED(top->FindAll(TreeScope_Descendants, c.Get(), &a)) || !a) return o; int n = 0; a->get_Length(&n); for (int i = 0; i < n; i++) { ComPtr<IUIAutomationElement> e; if (SUCCEEDED(a->GetElement(i, &e)) && e) o.push_back(e); } return o; }; auto name = [](IUIAutomationElement* e) { BSTR b = nullptr; e->get_CurrentName(&b); std::wstring s = b ? b : L""; SysFreeString(b); return s; };
            bool went = false; for (int i = 0; i < 40 && !went; i++) { Sleep(200); for (auto& e : all(UIA_EditControlTypeId)) { ComPtr<IUIAutomationValuePattern> v; if (FAILED(e->GetCurrentPatternAs(UIA_ValuePatternId, IID_PPV_ARGS(&v))) || !v) continue; SetForegroundWindow(w); e->SetFocus(); BSTR t = SysAllocString(page.c_str()); bool put = SUCCEEDED(v->SetValue(t)); SysFreeString(t); if (!put) continue; Sleep(250); if (GetForegroundWindow() != w) { said(L"Another window was in front."); break; } INPUT k[2]{}; k[0].type = k[1].type = INPUT_KEYBOARD; k[0].ki.wVk = k[1].ki.wVk = VK_RETURN; k[1].ki.dwFlags = KEYEVENTF_KEYUP; SendInput(2, k, sizeof(INPUT)); went = true; break; } }
            bool pressed = false; for (int i = 0; went && i < 60 && !pressed; i++) { Sleep(250); for (auto& e : all(UIA_ButtonControlTypeId)) { auto t = lower(name(e.Get())); if (t.find(L"download file") == std::wstring::npos && t.find(L"export passwords") == std::wstring::npos && t != L"download" && t != L"export") continue; ComPtr<IUIAutomationInvokePattern> p; if (SUCCEEDED(e->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&p))) && p && SUCCEEDED(p->Invoke())) { pressed = true; break; } } }
            if (!pressed && why.empty()) said(went ? L"Peek didn't find its export button." : L"Peek couldn't open its password page."); }
        later(hub, [this, why, browser] { note("import", why.empty() ? L"pressed the export button" : why); if (s_.last) s_.last->say(why.empty() ? L"Now your Windows PIN, then Save. Peek picks the file up by itself." : why + L" The steps on the page show it by hand."); }); CoUninitialize(); }).detach();
}
