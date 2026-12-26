#include "app/launch.h"
#include "browser/engine.h"
#include "browser/extensions.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/theme.h"
#include <algorithm>
#include <filesystem>
#include <propkey.h>
#include <propvarutil.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
namespace fs = std::filesystem;

static std::wstring known(REFKNOWNFOLDERID id) { PWSTR p = nullptr; std::wstring s; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) s = p; CoTaskMemFree(p); return s; }
static std::wstring self() { wchar_t e[MAX_PATH]; GetModuleFileNameW(nullptr, e, MAX_PATH); return e; }
static bool there(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
std::wstring defaultRoot() { auto p = known(FOLDERID_LocalAppData); return (p.empty() ? L"." : p) + L"\\Peek"; }
Profiles loadProfiles(const std::wstring& root) { std::string s; readFile(root + L"\\profiles.json", s); return readProfiles(s); }
bool saveProfiles(const std::wstring& root, const Profiles& p) { return writeFile(root + L"\\profiles.json", writeProfiles(p)); }
std::wstring lastProfile(const std::wstring& root) { std::string s; readFile(root + L"\\last-profile.txt", s); return trim(toWide(s)); }
void rememberLast(const std::wstring& root, const std::wstring& id) { if (id != kGuest && lastProfile(root) != id) writeFile(root + L"\\last-profile.txt", toUtf8(id)); }
HWND hubOf(const std::wstring& root, const std::wstring& id) { return FindWindowW(hubClass(profileFolder(root, id)).c_str(), nullptr); }
void tellPeek(HWND h, const std::wstring& m) { if (!h) return; COPYDATASTRUCT d{ 0x5045454B, (DWORD)m.size() * 2, (void*)m.data() }; DWORD_PTR r = 0; SendMessageTimeoutW(h, WM_COPYDATA, 0, (LPARAM)&d, SMTO_ABORTIFHUNG, 2000, &r); }
void tellEveryPeek(const std::wstring& root, const std::wstring& m, HWND but) { auto all = loadProfiles(root); all.all.push_back({ kGuest }); for (auto& p : all.all) if (HWND h = hubOf(root, p.id); h && h != but) tellPeek(h, m); }

std::wstring quoted(std::wstring s) { std::wstring o; for (auto ch : s) if (ch == L'"') o += L"%22"; else o += ch; if (!o.empty() && o.back() == L'\\') o += L'\\'; return L" \"" + o + L"\""; }
std::wstring profileArgs(const std::wstring& root, const std::wstring& id) { auto a = id.empty() ? L"" : id == kGuest ? L"--guest" : L"--profile " + id; return lower(root) == lower(defaultRoot()) ? a : a + (a.empty() ? L"--data" : L" --data") + quoted(root); }
static bool run(const std::wstring& args, DWORD flags, const std::wstring&) {
    wchar_t away[MAX_PATH]; GetWindowsDirectoryW(away, MAX_PATH);
    auto exe = self(); std::wstring cmd = L"\"" + exe + L"\" " + args; STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, flags | CREATE_BREAKAWAY_FROM_JOB, nullptr, away, &si, &pi) && !CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, flags, nullptr, away, &si, &pi)) return false;
    AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true;
}
bool openPeek(const std::wstring& root, const std::wstring& id, const std::vector<std::wstring>& open, bool phone, bool reload, bool behind) {
    auto a = profileArgs(root, id); if (behind) a += L" --behind"; if (phone) a += L" --phone"; if (reload) a += L" --reload"; a += L" --"; for (auto& u : open) a += quoted(u); return run(a, 0, root);
}

// ---- faces and icons ----
static std::wstring faces(const std::wstring& root) { auto f = root + L"\\Faces"; CreateDirectoryW(f.c_str(), nullptr); return f; }
Face faceOf(const std::wstring& root, const Profile& p) {
    Face f; f.color = p.color; f.letter = firstLetter(p.name); if (!p.pic.empty() && p.pic[0] == L'@') { if (auto x = root + L"\\Faces\\" + p.pic.substr(1); there(x)) f.file = x; } else if (!p.pic.empty()) f.symbol = (wchar_t)wcstoul(p.pic.c_str(), nullptr, 16); return f;
}
Face guestFace() { Face f; f.color = 7; f.symbol = 0xE77B; return f; }
std::wstring profileIcon(const std::wstring& root, const Profile& p) {   // a new face gets a new file name, because Windows remembers an icon by its file
    auto key = std::to_wstring(p.color) + L"|" + p.pic + L"|" + firstLetter(p.name); unsigned h = 2166136261u; for (wchar_t c : key) h = (h ^ c) * 16777619u; auto f = faces(root) + L"\\" + p.id + L"-" + std::to_wstring(h) + L".ico"; if (there(f)) return f;
    std::error_code e; for (fs::directory_iterator i(faces(root), e), end; !e && i != end; i.increment(e)) if (startsWith(i->path().filename().wstring(), p.id + L"-") && i->path().extension() == L".ico") { std::error_code x; fs::remove(i->path(), x); }
    return badgeIcon(faceOf(root, p), f) ? f : L"";
}
static void setText(IPropertyStore* s, REFPROPERTYKEY k, const std::wstring& v) { PROPVARIANT p; if (v.empty()) PropVariantInit(&p); else if (FAILED(InitPropVariantFromString(v.c_str(), &p))) return; s->SetValue(k, p); PropVariantClear(&p); }
static std::wstring appId(const std::wstring& id) { return L"uukjtisa.Peek." + id; }
void wearProfile(HWND h, const std::wstring& root, const Profile* p, bool guest) {
    static std::wstring made; std::wstring file; if (guest) { Profile g{ kGuest, L"Guest", L"E77B", 7 }; file = profileIcon(root, g); } else if (p) file = profileIcon(root, *p);
    auto get = [&](int px) { return (HICON)(file.empty() ? LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, px, px, LR_SHARED) : LoadImageW(nullptr, file.c_str(), IMAGE_ICON, px, px, LR_LOADFROMFILE)); };
    float s = scaleOf(h); SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)get((int)(16 * s))); SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)get((int)(32 * s)));
    ComPtr<IPropertyStore> k; if (FAILED(SHGetPropertyStoreForWindow(h, IID_PPV_ARGS(&k)))) return;
    // Pinning the window then pins this profile. The name of the app goes last: Windows reads the others when it changes.
    setText(k.Get(), PKEY_AppUserModel_RelaunchCommand, p ? L"\"" + self() + L"\" " + profileArgs(root, p->id) : L""); setText(k.Get(), PKEY_AppUserModel_RelaunchDisplayNameResource, p ? L"Peek - " + p->name : L""); setText(k.Get(), PKEY_AppUserModel_RelaunchIconResource, p && !file.empty() ? file + L",0" : L"");
    setText(k.Get(), PKEY_AppUserModel_ID, p ? appId(p->id) : guest ? appId(kGuest) : L""); k->Commit();
}

// ---- shortcuts ----
static std::wstring testDesk() { wchar_t t[MAX_PATH]; return GetEnvironmentVariableW(L"PEEK_TEST_DESKTOP", t, MAX_PATH) ? t : L""; }
std::wstring desktopFolder() { auto t = testDesk(); return t.empty() ? known(FOLDERID_Desktop) : t; }
std::wstring startFolder() { auto t = testDesk(); if (t.empty()) return known(FOLDERID_Programs); t += L"\\Start"; CreateDirectoryW(t.c_str(), nullptr); return t; }
bool makeShortcut(const std::wstring& dir, const Link& k) {
    std::wstring n = k.name.substr(0, 80); for (auto& c : n) if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) c = L' '; n = trim(n); if (n.empty()) n = L"Page"; if (dir.empty()) return false;
    std::wstring at = dir + L"\\" + n + L".lnk"; for (int i = 2; there(at) && i < 50; i++) at = dir + L"\\" + n + L" (" + std::to_wstring(i) + L").lnk";
    ComPtr<IShellLinkW> l; ComPtr<IPersistFile> f; ComPtr<IPropertyStore> s; if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)))) return false;
    l->SetPath(self().c_str()); l->SetArguments(k.args.c_str()); l->SetDescription(k.about.c_str()); if (!k.icon.empty()) l->SetIconLocation(k.icon.c_str(), 0); if (!k.app.empty() && SUCCEEDED(l.As(&s))) { setText(s.Get(), PKEY_AppUserModel_ID, k.app); s->Commit(); }
    bool ok = SUCCEEDED(l.As(&f)) && SUCCEEDED(f->Save(at.c_str(), TRUE)); if (ok) SHChangeNotify(SHCNE_CREATE, SHCNF_PATHW, at.c_str(), nullptr); return ok;
}
// Peek's own shortcuts to a profile, whatever they were renamed to: only links to a peek.exe that open that profile and nothing else.
static std::vector<std::wstring> shortcuts(const std::wstring& root, const std::wstring& id, bool start) {
    std::vector<std::wstring> o; auto want = profileArgs(root, id); std::error_code e; for (fs::directory_iterator i(start ? startFolder() : desktopFolder(), e), end; !e && i != end; i.increment(e)) {
        if (lower(i->path().extension().wstring()) != L".lnk") continue; ComPtr<IShellLinkW> l; ComPtr<IPersistFile> f; wchar_t a[1024]{}, p[MAX_PATH]{};
        if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) || FAILED(l.As(&f)) || FAILED(f->Load(i->path().c_str(), STGM_READ)) || FAILED(l->GetArguments(a, 1024)) || want != a) continue;
        l->GetPath(p, MAX_PATH, nullptr, SLGP_RAWPATH); if (startsWith(lower(PathFindFileNameW(p)), L"peek")) o.push_back(i->path().wstring()); }
    return o;
}
bool hasShortcut(const std::wstring& root, const std::wstring& id, bool start) { return !shortcuts(root, id, start).empty(); }
void setShortcut(const std::wstring& root, const Profile& p, bool start, bool on) {
    auto had = shortcuts(root, p.id, start); if (on == !had.empty()) return;
    if (on) makeShortcut(start ? startFolder() : desktopFolder(), { L"Peek - " + p.name, profileArgs(root, p.id), profileIcon(root, p), L"Peek as " + p.name, appId(p.id) });
    else for (auto& f : had) if (DeleteFileW(f.c_str())) SHChangeNotify(SHCNE_DELETE, SHCNF_PATHW, f.c_str(), nullptr);
}
void freshShortcuts(const std::wstring& root, const Profile& p) { for (bool s : { false, true }) if (hasShortcut(root, p.id, s)) { setShortcut(root, p, s, false); setShortcut(root, p, s, true); } }

// ---- the empty engine folder new profiles start from ----
static std::wstring seedOf(const std::wstring& root) { return root + L"\\Seed"; }
void prepareSeed(const std::wstring& root) { if (!there(seedOf(root))) run(L"--host --seed --data" + quoted(root), DETACHED_PROCESS, root); }
int makeSeed(const std::wstring& root) {
    HANDLE one = CreateMutexW(nullptr, TRUE, (L"Local\\" + hubClass(root) + L".seed").c_str()); if (GetLastError() == ERROR_ALREADY_EXISTS || there(seedOf(root))) return 0;
    auto fresh = root + L"\\Seed.new"; std::error_code e; fs::remove_all(fresh, e); fs::create_directories(fresh, e); if (e) return 1;
    HWND h = CreateWindowExW(WS_EX_TOOLWINDOW, L"Static", L"", WS_POPUP, -4000, 0, 400, 300, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr); Engine engine; ComPtr<ICoreWebView2Controller> c; bool ok = false; UINT32 pid = 0; ULONGLONG from = GetTickCount64(), done = 0;
    engine.start(fresh + L"\\Profile", L"", [&](HRESULT hr) { if (FAILED(hr)) { PostQuitMessage(0); return; } engine.createView(h, [&](HRESULT r, ICoreWebView2Controller* k) {
        ComPtr<ICoreWebView2> v; if (FAILED(r) || !k || FAILED(k->get_CoreWebView2(&v))) { PostQuitMessage(0); return; } c = k; v->get_BrowserProcessId(&pid);
        v->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([&](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*) { ok = true; if (!done) done = GetTickCount64(); return S_OK; }).Get(), nullptr);
        v->Navigate(L"http://127.0.0.1:9/"); }); });   // nothing answers there, and nothing leaves this PC; the engine still sets its network part up for it
    SetTimer(h, 1, 250, nullptr); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { DispatchMessageW(&m); auto now = GetTickCount64(); if ((done && now - done > 5000) || now - from > 120000) break; }
    HANDLE browser = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : nullptr; if (c) c->Close(); c.Reset(); engine.drop(); if (browser) { WaitForSingleObject(browser, 20000); CloseHandle(browser); } DestroyWindow(h);
    auto web = fs::path(fresh) / L"Profile" / L"EBWebView"; for (auto d : { L"Crashpad", L"ShaderCache", L"GrShaderCache", L"GraphiteDawnCache", L"BrowserMetrics", L"GPUPersistentCache", L"component_crx_cache", L"Default\\Cache", L"Default\\Code Cache", L"Default\\GPUCache", L"Default\\DawnGraphiteCache", L"Default\\DawnWebGPUCache" }) fs::remove_all(web / d, e);
    if (ok) MoveFileW(fresh.c_str(), seedOf(root).c_str()); else fs::remove_all(fresh, e);
    ReleaseMutex(one); return ok ? 0 : 1;
}
bool plantSeed(const std::wstring& root, const std::wstring& folder) {
    std::error_code e; if (!there(seedOf(root)) || there(folder + L"\\Profile")) return false; fs::create_directories(folder, e); auto part = folder + L"\\Profile.part"; fs::remove_all(part, e); e.clear();
    fs::copy(seedOf(root) + L"\\Profile", part, fs::copy_options::recursive, e); if (e) { fs::remove_all(part, e); return false; } return MoveFileW(part.c_str(), (folder + L"\\Profile").c_str()) != 0;
}

// ---- making and removing a profile ----
void fillProfile(const std::wstring& root, const std::wstring& from, const std::wstring& to, bool settings) {
    auto a = profileFolder(root, from), b = profileFolder(root, to); std::error_code e; fs::create_directories(b, e); plantSeed(root, b);
    std::string t; std::wstring list; bool any = false;
    if (readFile(a + L"\\extensions.txt", t)) for (auto& l : split(toWide(t), L'\n')) {
        auto f = split(l, L'\t'); if (f.size() < 3) continue; bool ours = f[0] == kBlocker || f[0] == kRedDot; if (!ours && !settings) continue; auto own = a + L"\\Extensions\\";
        if (startsWith(lower(f[1]), lower(own))) { auto dir = b + L"\\Extensions\\" + f[1].substr(own.size()); fs::create_directories(b + L"\\Extensions", e); std::error_code x; fs::copy(f[1], dir, fs::copy_options::recursive | fs::copy_options::overwrite_existing, x); if (x) continue; f[1] = dir; } else if (ours && !settings) continue;
        if (!settings) f[2] = L"on"; for (size_t i = 0; i < f.size(); i++) list += (i ? L"\t" : L"") + f[i]; list += L"\n"; any = true; }
    if (any) { writeFile(b + L"\\extensions.txt", toUtf8(list)); CopyFileW((a + L"\\bridge.txt").c_str(), (b + L"\\bridge.txt").c_str(), FALSE); }   // the copies already carry that code
    if (!settings) return;
    if (readFile(a + L"\\window.txt", t)) { static const wchar_t* const keep[] = { L"closenext", L"startnew", L"pinsplit", L"nowarn", L"nofetchguard", L"theme", L"nofill", L"nosave", L"noleak", L"noreuse", L"dlask", L"dlextask", L"dlnopics", L"dlcards", L"saver", L"noupdate", L"reddot", L"blocker", L"phone" };
        std::wstring o; for (auto& l : split(toWide(t), L'\n')) for (auto k : keep) if (startsWith(l, std::wstring(k) + L"=")) o += l + L"\n"; writeFile(b + L"\\window.txt", toUtf8(o)); }
    for (auto f : { L"\\viewers.json", L"\\download-folder.txt" }) CopyFileW((a + f).c_str(), (b + f).c_str(), FALSE);
    Json j; if (readFile(a + L"\\home.json", t) && Json::parse(t, j) && j[L"S"].kind == Json::Object) writeFile(b + L"\\home.json", toUtf8(L"{\"S\":" + jsonText(j[L"S"]) + L"}"));   // its look; the shortcuts on it are each profile's own
}
bool dropProfile(const std::wstring& root, const std::wstring& id) {
    if (!goodProfileId(id) || id == kMain || id == kGuest) return false; std::error_code e; auto f = profileFolder(root, id);
    for (int i = 0; i < 40; i++) { e.clear(); fs::remove_all(f, e); if (!there(f)) break; Sleep(500); }   // its engine needs a moment to let go
    std::error_code x; for (fs::directory_iterator i(faces(root), x), end; !x && i != end; i.increment(x)) if (startsWith(i->path().filename().wstring(), id + L"-")) { std::error_code y; fs::remove(i->path(), y); }
    return !there(f);
}
// ---- guest ----
bool startGuest(const std::wstring& root) {
    auto f = profileFolder(root, kGuest); std::error_code e; for (int i = 0; there(f) && i < 40; i++) { fs::remove_all(f, e); if (there(f)) Sleep(250); } if (there(f)) return false;   // never on top of the last guest's data
    fillProfile(root, kMain, kGuest, false); writeFile(f + L"\\window.txt", "nosave=1\nnoupdate=1\n"); run(L"--host --forget-guest --after " + std::to_wstring(GetCurrentProcessId()) + L" --data" + quoted(root), DETACHED_PROCESS, root); return true;
}
int forgetGuest(const std::wstring& root, DWORD after) {   // its own process, so a crash can't leave a guest's data behind
    if (HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, after)) { WaitForSingleObject(p, INFINITE); CloseHandle(p); } auto f = profileFolder(root, kGuest);
    auto next = [&] { HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, (L"Local\\" + hubClass(f)).c_str()); if (m) CloseHandle(m); return m != nullptr; };   // a new guest is already using it, and has a helper of its own
    for (int i = 0; i < 120 && there(f) && !next(); i++) { std::error_code e; fs::remove_all(f, e); if (there(f)) Sleep(500); } return 0;
}
void forgetLater(const std::wstring& root, const std::wstring& folder) { run(L"--host --forget-room" + quoted(folder) + L" --after " + std::to_wstring(GetCurrentProcessId()) + L" --data" + quoted(root), DETACHED_PROCESS, root); }
int forgetFolder(const std::wstring& root, const std::wstring& folder, DWORD after) {
    if (!startsWith(lower(folder), lower(root + L"\\")) || folder.find(L"..") != std::wstring::npos || !startsWith(fs::path(folder).filename().wstring(), L"Private-")) return 2;   // nothing else is ever erased this way
    if (HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, after)) { while (there(folder) && WaitForSingleObject(p, 5000) == WAIT_TIMEOUT) { } CloseHandle(p); }   // gone in time: nothing left to do
    for (int i = 0; i < 240 && there(folder); i++) { std::error_code e; fs::remove_all(folder, e); if (there(folder)) Sleep(500); } return 0;
}
