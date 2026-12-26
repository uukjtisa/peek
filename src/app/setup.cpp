#include "app/press.h"
#include "app/setup.h"
#include "app/file_types.h"
#include "app/launch.h"
#include "app/move.h"
#include "app/pilot.h"
#include "app/skills.h"
#include "app/version.h"
#include "browser/engine.h"
#include "browser/extensions.h"
#include "common/log.h"
#include "common/text.h"
#include "parts_list.h"
#include <algorithm>
#include <filesystem>
#include <shlobj.h>
#include <shlwapi.h>
#include <softpub.h>
#include <thread>
#include <wincrypt.h>
#include <wintrust.h>
#pragma comment(lib, "wintrust.lib")

namespace fs = std::filesystem;
bool downloadTo(const std::wstring& url, const std::wstring& to, long long most, std::string& print, const std::function<void(long long)>& came = {});   // updater.cpp
static std::wstring selfExe() { wchar_t e[MAX_PATH]; GetModuleFileNameW(nullptr, e, MAX_PATH); return e; }
static std::wstring dirOf(const std::wstring& f) { return f.substr(0, f.find_last_of(L'\\')); }
static bool there(const std::wstring& p) { return !p.empty() && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static std::wstring test(const wchar_t* n) { wchar_t b[600]; DWORD k = GetEnvironmentVariableW(n, b, 600); return k && k < 600 ? b : L""; }
static std::wstring soft() { auto t = test(L"PEEK_TEST_SETUP_KEY"); return t.empty() ? L"Software" : L"Software\\" + t; }   // the tests write their own corner of the registry
static std::wstring appKey() { return soft() + L"\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Peek"; } static std::wstring runKey() { return soft() + L"\\Microsoft\\Windows\\CurrentVersion\\Run"; } static std::wstring envKey() { return soft() == L"Software" ? L"Environment" : soft() + L"\\Environment"; }
static std::wstring regText(const std::wstring& k, const wchar_t* n) { DWORD z = 0; if (RegGetValueW(HKEY_CURRENT_USER, k.c_str(), n, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, nullptr, nullptr, &z) || z < 2) return L""; std::wstring b(z / 2, 0); if (RegGetValueW(HKEY_CURRENT_USER, k.c_str(), n, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, nullptr, b.data(), &z)) return L""; return b.c_str(); }
static void regPut(const std::wstring& k, const wchar_t* n, const std::wstring& v, DWORD type = REG_SZ) { RegSetKeyValueW(HKEY_CURRENT_USER, k.c_str(), n, type, v.c_str(), (DWORD)((v.size() + 1) * 2)); }
static void regNum(const std::wstring& k, const wchar_t* n, DWORD v) { RegSetKeyValueW(HKEY_CURRENT_USER, k.c_str(), n, REG_DWORD, &v, 4); }
static std::wstring packFile(const std::wstring& root, const PartFile& p) { return root + L"\\Parts\\" + p.name + L"-" + toWide(std::string(p.sha256).substr(0, 8)) + L".pack"; }
static bool whole(const std::wstring& file, const PartFile& p) { std::string b; return readFile(file, b) && (long long)b.size() == p.size && printOf(b) == p.sha256; }

// ---- what is here ----
std::vector<SetupPart> setupParts() {
    std::vector<SetupPart> o; for (auto& p : kParts) { SetupPart k; k.id = p.name; k.size = p.size; k.game = *p.game != 0; k.name = k.id == L"media" ? L"More video and music formats" : k.id == L"documents" ? L"Document tools" : k.id == L"reddot" ? L"RedDot" : k.id == L"games" ? L"Games" : p.title; k.about = k.id == L"media" ? L"HEVC from phones, AVI, WMV, AC-3, APE" : k.id == L"documents" ? L"Text, code, Markdown, books, maths" : k.id == L"reddot" ? L"Saves videos and music from pages" : k.id == L"games" ? L"Arena, Peek-a-boo, ragdoll lab, chess, dinosaur" : p.about; if (k.name.empty()) k.name = k.id; o.push_back(k); } return o;
}
// Shortcuts that simply open a peek.exe, with nothing after it. `all`: also those to one profile.
static std::vector<std::pair<std::wstring, std::wstring>> peekLinks(const std::wstring& folder, bool all = false, const std::wstring& with = L"") {   // with: also those with exactly this after it
    std::vector<std::pair<std::wstring, std::wstring>> o; std::error_code e; HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); for (fs::directory_iterator i(folder, e), end; !e && i != end; i.increment(e)) {
        if (lower(i->path().extension().wstring()) != L".lnk") continue; ComPtr<IShellLinkW> l; ComPtr<IPersistFile> f; wchar_t a[1024]{}, p[MAX_PATH]{}; if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) || FAILED(l.As(&f)) || FAILED(f->Load(i->path().c_str(), STGM_READ))) continue;
        l->GetArguments(a, 1024); l->GetPath(p, MAX_PATH, nullptr, SLGP_RAWPATH); if (lower(PathFindFileNameW(p)) == L"peek.exe" && (all || !*a || (!with.empty() && with == a))) o.push_back({ i->path().wstring(), p }); } if (SUCCEEDED(com)) CoUninitialize(); return o;
}
std::wstring versionInFile(const std::wstring& exe);   // updater.cpp: from the file's own bytes, since Windows answers from memory for a program that runs
Installed installedNow() {
    Installed i; auto dir = regText(appKey(), L"InstallLocation"); if (!dir.empty() && there(dir + L"\\peek.exe")) { i.exe = dir + L"\\peek.exe"; i.listed = true; } else for (auto& [link, to] : peekLinks(startFolder())) if (there(to)) { i.exe = to; break; }   // put there by hand or by a script, before there was a setup
    if (!i.exe.empty()) i.version = versionInFile(i.exe); return i;
}
std::wstring usualDir() { if (auto t = test(L"PEEK_TEST_PROGRAMS"); !t.empty()) return t + L"\\Peek"; PWSTR p = nullptr; std::wstring o; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) o = std::wstring(p) + L"\\Programs\\Peek"; CoTaskMemFree(p); return o; }
bool usedHere(const std::wstring& root) { return there(root + L"\\version.txt"); }
bool engineHere() { if (!test(L"PEEK_TEST_NO_ENGINE").empty()) return false; CoText v; return SUCCEEDED(GetAvailableCoreWebView2BrowserVersionString(nullptr, &v)) && !v.str().empty(); }
bool windows10() { if (!test(L"PEEK_TEST_WINDOWS10").empty()) return true; wchar_t b[32]; DWORD z = sizeof b; return !RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuildNumber", RRF_RT_REG_SZ, nullptr, b, &z) && _wtoi(b) < 22000; }
SetupWish wishNow(const std::wstring& root) {
    SetupWish w; w.preset = Preset::Custom; auto i = installedNow(); auto dir = i.exe.empty() ? usualDir() : dirOf(i.exe); w.dir = dir; for (auto& p : kParts) if (there(packFile(root, p))) w.parts.push_back(p.name);
    w.desktop = !peekLinks(desktopFolder(), false, lower(root) == lower(defaultRoot()) ? L"" : profileArgs(root, L"")).empty(); auto path = regText(envKey(), L"Path"); w.word = pathWith(path, dir) == path && !path.empty(); w.open = fileTypesOf(i.exe); w.agents = loadAgentRules(root).on; w.start = !regText(runKey(), L"Peek").empty(); return w;
}

// ---- the work, on a thread of its own ----
Setup::~Setup() { stop_ = true; if (on_) { on_->join(); delete on_; } }
SetupView Setup::view() { std::lock_guard g(m_); return v_; }
int Setup::wait() { if (on_) { on_->join(); delete on_; on_ = nullptr; } auto v = view(); return v.done ? 0 : 1; }
void Setup::part(double k) { std::lock_guard g(m_); v_.percent = (std::max)(v_.percent, (int)((base_ + share_ * std::clamp(k, 0.0, 1.0)) * 100 / all_)); }
void Setup::going(const CopyNow& n) {   // the speed is that of the last three seconds
    if (n.all) part((double)n.bytes / (double)n.all); std::lock_guard g(m_); auto t = GetTickCount64(); if (n.bytes < v_.now.bytes || n.all != v_.now.all) pace_.clear(); v_.now = n; pace_.push_back({ t, n.bytes }); while (pace_.size() > 2 && t - pace_.front().first > 3000) pace_.erase(pace_.begin()); auto& f = pace_.front(); if (t - f.first > 400) { v_.speed = (double)(n.bytes - f.second) * 1000 / (double)(t - f.first); v_.left = v_.speed > 1000 ? (int)((double)(n.all - n.bytes) / v_.speed + .9) : -1; }
}
bool Setup::fail(const std::wstring& why, bool offline) { std::lock_guard g(m_); if (v_.why.empty()) { v_.why = why; v_.offline = offline; } return false; }
void Setup::go(std::vector<Job> jobs) {
    if (on_) { on_->join(); delete on_; } stop_ = false; { std::lock_guard g(m_); v_ = {}; v_.running = true; for (auto& j : jobs) if (v_.steps.empty() || v_.steps.back().name != j.name) v_.steps.push_back({ j.name }); } all_ = 0; for (auto& j : jobs) all_ += j.weight; base_ = 0;
    on_ = new std::thread([this, jobs = std::move(jobs)] {
        HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); bool ok = true; size_t step = 0; for (auto& j : jobs) {
            { std::lock_guard g(m_); while (v_.steps[step].name != j.name) v_.steps[step++].state = 2; v_.steps[step].state = 1; } share_ = j.weight; { std::lock_guard g(m_); v_.now = {}; v_.speed = 0; v_.left = -1; pace_.clear(); } ok = !stop_ && j.run(); if (stop_) { fail(L"Stopped."); ok = false; }
            if (!ok && !j.must && !stop_) { logLine(Level::Warn, "setup", j.name + L" didn't come now: " + view().why); std::lock_guard g(m_); v_.why.clear(); v_.offline = false; ok = true; } if (!ok) break; base_ += j.weight; part(0); }
        if (SUCCEEDED(com)) CoUninitialize(); std::lock_guard g(m_); v_.running = false; v_.done = ok; v_.failed = !ok; if (ok) { for (auto& s : v_.steps) s.state = 2; v_.percent = 100; } });
}
static void setWord(const std::wstring& dir, bool on);
static bool runHidden(std::wstring cmd, DWORD ms, DWORD* code = nullptr) {
    STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{}; if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false; bool ended = WaitForSingleObject(pi.hProcess, ms) == WAIT_OBJECT_0; DWORD c = 1; GetExitCodeProcess(pi.hProcess, &c); if (code) *code = c; CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return ended && (code || !c);
}
// Only a file Microsoft signed is started.
static bool byMicrosoft(const std::wstring& file) {
    WINTRUST_FILE_INFO f{ sizeof f }; f.pcwszFilePath = file.c_str(); WINTRUST_DATA d{ sizeof d }; d.dwUIChoice = WTD_UI_NONE; d.fdwRevocationChecks = WTD_REVOKE_NONE; d.dwUnionChoice = WTD_CHOICE_FILE; d.pFile = &f; d.dwStateAction = WTD_STATEACTION_VERIFY; GUID a = WINTRUST_ACTION_GENERIC_VERIFY_V2; bool ok = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &a, &d) == 0;
    if (ok) { ok = false; if (auto* p = WTHelperProvDataFromStateData(d.hWVTStateData)) if (auto* s = WTHelperGetProvSignerFromChain(p, 0, FALSE, 0)) if (auto* c = WTHelperGetProvCertFromChain(s, 0)) { wchar_t n[256]{}; CertGetNameStringW(c->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, n, 256); ok = !wcscmp(n, L"Microsoft Corporation"); } } d.dwStateAction = WTD_STATEACTION_CLOSE; WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &a, &d); return ok;
}
bool Setup::engine() {
    if (engineHere()) return true; wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); auto file = std::wstring(t) + L"Peek page engine " + std::to_wstring(GetCurrentProcessId()) + L".exe"; std::string print; part(.02);
    if (!downloadTo(L"https://go.microsoft.com/fwlink/p/?LinkId=2124703", file, 32 << 20, print)) return fail(L"The page engine couldn\u2019t be fetched from Microsoft.", true); part(.1);
    if (!byMicrosoft(file)) { DeleteFileW(file.c_str()); return fail(L"What came for the page engine isn\u2019t signed by Microsoft, so it was thrown away."); }
    std::thread run([&] { DWORD code = 0; runHidden(L"\"" + file + L"\" /silent /install", 900000, &code); }); for (double k = .1; !engineHere() && k < .95 && !stop_; k += .002) { part(k); Sleep(1000); } run.join(); DeleteFileW(file.c_str()); return engineHere() || fail(L"The page engine didn\u2019t get installed. Check your connection.", true);
}
bool Setup::program(const std::wstring& dir) {
    exe_ = dir + L"\\peek.exe"; auto from = selfExe(); std::string mine, now; if (lower(from) == lower(exe_)) return true; if (!readFile(from, mine)) return fail(L"This file can\u2019t be read."); if (readFile(exe_, now) && now == mine) return true; part(.2);
    if (int e = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); e && e != ERROR_ALREADY_EXISTS && e != ERROR_FILE_EXISTS) return fail(L"Peek can\u2019t write in " + dir + L"."); auto fresh = dir + L"\\peek.new.exe", old = dir + L"\\peek.previous.exe"; std::string copy;
    if (!writeFile(fresh, mine) || !readFile(fresh, copy) || copy != mine) { DeleteFileW(fresh.c_str()); return fail(L"There isn\u2019t enough room in " + dir + L", or another program is in the way."); } part(.8);
    if (there(exe_)) { if (there(old) && !DeleteFileW(old.c_str())) old = dir + L"\\peek.previous-" + std::to_wstring(GetTickCount64()) + L".exe"; if (!MoveFileW(exe_.c_str(), old.c_str())) { DeleteFileW(fresh.c_str()); return fail(L"The Peek that is there can\u2019t be replaced right now. Close it and try again."); } }   // one that is running can still be renamed
    pressFile(fresh, false);
    if (!MoveFileW(fresh.c_str(), exe_.c_str())) { if (there(old)) MoveFileW(old.c_str(), exe_.c_str()); DeleteFileW(fresh.c_str()); return fail(L"Peek couldn\u2019t be put in its place."); } return true;
}
bool Setup::parts(const SetupWish& w) {
    SHCreateDirectoryExW(nullptr, (root_ + L"\\Parts").c_str(), nullptr); auto at = test(L"PEEK_TEST_PARTS_URL"); std::wstring from = at.empty() ? L"https://github.com/uukjtisa/peek/releases/download/v" PEEK_VERSION L"/" : at, choice; long long all = 1, had = 0; auto wanted = [&](const PartFile& p) { return std::find(w.parts.begin(), w.parts.end(), p.name) != w.parts.end(); }; for (auto& p : kParts) if (wanted(p)) all += p.size;
    for (auto& p : kParts) {
        auto file = packFile(root_, p); if (!wanted(p)) { DeleteFileW(file.c_str()); continue; } if (whole(file, p)) { had += p.size; part((double)had / all); continue; } DeleteFileW(file.c_str()); bool got = false;
        for (auto& near_ : { dirOf(selfExe()) + L"\\Parts\\" + p.name + L".pack", dirOf(selfExe()) + L"\\Parts\\" + packFile(L"", p).substr(7) }) if (!got && whole(near_, p)) { std::string b; got = readFile(near_, b) && writeFile(file, b); }
        std::string print; auto half = file + L".setup"; if (!got && downloadTo(from + p.name + L".pack", half, p.size + 1024, print, [&](long long n) { CopyNow c; c.file = p.title && *p.title ? std::wstring(p.title) : p.name; c.bytes = had + n; c.all = all; going(c); })) { if (print == p.sha256) got = MoveFileExW(half.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0; else { DeleteFileW(half.c_str()); return fail(L"What came for \u201c" + std::wstring(p.name) + L"\u201d isn\u2019t what was published, so it was thrown away."); } } DeleteFileW(half.c_str());
        if (stop_) return false; if (!got) return fail(L"A part couldn\u2019t be fetched.", true); had += p.size; }
    for (auto& p : kParts) choice += std::wstring(p.name) + (wanted(p) ? L"\t1\n" : L"\t0\n"); return writeFile(root_ + L"\\parts.txt", toUtf8(choice)) || fail(L"Peek\u2019s folder can\u2019t be written.");
}
bool Setup::shield() {   // the blocker is there before the first page. When its shop doesn't answer, Peek fetches it at its first start
    auto list = root_ + L"\\extensions.txt"; std::string s; readFile(list, s); if (s.find(toUtf8(kBlocker)) != std::string::npos || !test(L"PEEK_TEST_NO_BLOCKER").empty()) return true; HWND h = CreateWindowExW(0, L"Static", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr); Extensions x; x.load(root_); x.fetchFromStore(h, WM_APP + 7, kBlocker); MSG m; bool ok = false; ULONGLONG from = GetTickCount64();
    while (GetTickCount64() - from < 90000 && !stop_) { if (!PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { part((std::min)(.9, (double)(GetTickCount64() - from) / 20000)); Sleep(50); continue; } if (m.message != WM_APP + 7) { DispatchMessageW(&m); continue; }
        auto* f = (Fetched*)m.lParam; auto dir = root_ + L"\\Extensions\\" + kBlocker; if (!f->folder.empty()) { std::error_code e; fs::remove_all(dir, e); ok = MoveFileW(f->folder.c_str(), dir.c_str()) != 0; if (ok) pressFolder(dir); if (ok) writeFile(list, s + (s.empty() || s.back() == '\n' ? "" : "\n") + toUtf8(std::wstring(kBlocker) + L"\t" + dir + L"\ton\tpin\n")); } delete f; break; } DestroyWindow(h); return ok || fail(L"the shop didn't answer", true);
}
bool Setup::first() { if (there(root_ + L"\\Seed")) return true; std::atomic<bool> over = false; std::thread run([&] { DWORD c = 0; runHidden(L"\"" + exe_ + L"\" --host --seed --data" + quoted(root_), 150000, &c); over = true; }); for (double k = 0; !over; k += .02) { part((std::min)(k, .95)); Sleep(500); } run.join(); return there(root_ + L"\\Seed") || fail(L"the engine's first folder wasn't made"); }
// The program that does the moving can't delete the file it runs from. A hidden command window tries every second, for two minutes, and then takes the folder too, if nothing else is in it.
static void deleteLater(const std::wstring& file, const std::wstring& dir) {
    if (file.find(L'%') != std::wstring::npos || lower(fs::path(file).filename().wstring()).find(L"peek") != 0) return; wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring cmd = L"\"" + std::wstring(sys) + L"\\cmd.exe\" /d /c \"for /l %i in (1,1,120) do (del /f /q \"" + file + L"\" & if not exist \"" + file + L"\" (rd \"" + dir + L"\" & exit) & ping -n 2 127.0.0.1 >nul)\"";
    STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{}; if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, sys, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
bool Setup::wire(const SetupWish& w) {
    std::wstring f = L"start-menu"; if (w.desktop) f += L",desktop"; if (w.word) f += L",word"; if (w.open) f += L",open"; if (w.agents) f += L",agents"; if (w.start) f += L",start"; DWORD code = 1; return (runHidden(L"\"" + exe_ + L"\" --wire " + f + L" --data" + quoted(root_), 60000, &code) && !code) || fail(L"The icons couldn\u2019t be made.");
}
bool Setup::list(const SetupWish&) {   // last: from here on Windows can remove it, so everything has to stand
    auto k = appKey(), exe = L"\"" + exe_ + L"\""; WIN32_FILE_ATTRIBUTE_DATA d{}; GetFileAttributesExW(exe_.c_str(), GetFileExInfoStandard, &d); long long n = d.nFileSizeLow; for (auto& p : kParts) if (there(packFile(root_, p))) n += p.size;
    regPut(k, L"DisplayName", L"Peek"); regPut(k, L"DisplayVersion", PEEK_VERSION); regPut(k, L"Publisher", L"Niccc2007"); regPut(k, L"DisplayIcon", exe_ + L",0"); regPut(k, L"InstallLocation", dirOf(exe_)); regPut(k, L"UninstallString", exe + L" --uninstall"); regPut(k, L"QuietUninstallString", exe + L" --uninstall --silent"); regPut(k, L"ModifyPath", exe + L" --setup"); regPut(k, L"URLInfoAbout", L"https://github.com/uukjtisa/peek"); regNum(k, L"EstimatedSize", (DWORD)(n / 1024)); regNum(k, L"NoRepair", 1);
    note("setup", L"Peek " PEEK_VERSION L" is installed"); return regText(k, L"InstallLocation") == dirOf(exe_) || fail(L"Windows didn\u2019t take Peek into its list of apps.");
}
// The data goes last: the program is in place by then, and what fails here leaves the data where it was.
void Setup::takeData(std::vector<Job>& j, const std::wstring& dir) {
    if (dataGoal(root_, dir) == L"-") return; j.push_back({ L"Your data", 60, true, [this, dir] { if (!close()) return false; auto real = dataHome(root_).real; std::vector<Holder> held; for (int i = 0; i < 12 && !stop_; i++) { held = holdersOf(real); if (held.empty() || std::any_of(held.begin(), held.end(), [](auto& h) { return h.name != L"Peek\u2019s page engine"; })) break; Sleep(500); }   // the engine needs a moment to end by itself
        auto locked = [&](std::vector<Holder> h) { std::lock_guard g(m_); v_.why = L"Your data stayed where it was. Still in use by "; for (size_t i = 0; i < h.size() && i < 5; i++) v_.why += (i ? L", " : L"") + h[i].name; v_.why += L"."; v_.held = std::move(h); return false; }; if (!held.empty()) return locked(held); HRESULT com = OleInitialize(nullptr); auto why = moveNow(root_, dataGoal(root_, dir), [this](const CopyNow& n) { going(n); return !stop_; }); if (SUCCEEDED(com)) OleUninitialize(); if (why.empty()) { note("setup", L"the data moved too"); return true; }
        if (!stop_ && !(held = holdersOf(real)).empty()) return locked(held); return fail(L"Your data stayed where it was, whole. " + why); } });
}
void Setup::bring(const std::wstring& dir) { std::vector<Job> j; exe_ = dir + L"\\peek.exe"; takeData(j, dir); go(std::move(j)); }
std::wstring handOver() {
    auto from = regText(appKey(), L"MovedFrom"), dir = regText(appKey(), L"InstallLocation"), self = selfExe(); if (from.empty() || dir.empty() || lower(dirOf(self)) != lower(from) || lower(dir) == lower(from)) return L""; auto to = dir + L"\\peek.exe"; return there(to) ? to : L"";
}
void Setup::install(const SetupWish& given) {
    auto w = given; if (std::find(w.parts.begin(), w.parts.end(), L"games") == w.parts.end()) std::erase(w.parts, L"chess_engine"); auto was = installedNow(); if (w.dir.empty()) w.dir = was.exe.empty() ? usualDir() : dirOf(was.exe); auto gone = !was.exe.empty() && lower(dirOf(was.exe)) != lower(w.dir) ? was.exe : std::wstring(); std::vector<Job> j; SHCreateDirectoryExW(nullptr, root_.c_str(), nullptr);
    exe_ = w.dir + L"\\peek.exe";   // everything that comes from the internet first: until it is all here, nothing on this PC changes
    if (!engineHere()) j.push_back({ L"Page engine, from Microsoft", 60, true, [this] { return engine(); } }); j.push_back({ w.parts.empty() ? L"Peek" : L"Parts you picked", w.parts.empty() ? 1 : 30, true, [this, w] { return parts(w); } }); if (!w.parts.empty()) j.push_back({ L"Ad shield", 25, false, [this] { return shield(); } });
    j.push_back({ L"Peek", 10, true, [this, w] { return program(w.dir); } }); if (w.parts.empty()) j.push_back({ L"Ad shield", 25, false, [this] { return shield(); } }); auto last = L"Getting the first start ready"; j.push_back({ last, 25, false, [this] { return first(); } }); j.push_back({ last, 4, true, [this, w] { return wire(w); } }); j.push_back({ last, 1, true, [this, w] { return list(w); } });
    if (!gone.empty()) j.push_back({ last, 1, false, [gone] { auto d = dirOf(gone); regPut(appKey(), L"MovedFrom", d); setWord(d, false); std::error_code e; for (auto& f : fs::directory_iterator(d, e)) if (auto n = lower(f.path().filename().wstring()); n == L"peek.exe" || startsWith(n, L"peek.previous")) if (!DeleteFileW(f.path().c_str())) { auto p = f.path().wstring(), aside = d + L"\\peek.previous-" + std::to_wstring(GetTickCount64()) + L".exe"; if (n == L"peek.exe" && MoveFileW(p.c_str(), aside.c_str())) p = aside; /* one that runs can still be renamed, so nothing starts it by mistake */ deleteLater(p, d); } RemoveDirectoryW(d.c_str()); return true; } });
    if (w.data) takeData(j, w.dir); go(std::move(j));
}

// ---- what Windows keeps about Peek ----
// Buttons on the taskbar and in Start are shortcuts Windows keeps for itself. They follow, or they would go on opening the old place.
static void turnPins(const std::wstring& exe) {
    PWSTR p = nullptr; SHGetKnownFolderPath(FOLDERID_UserPinned, 0, nullptr, &p); auto base = test(L"PEEK_TEST_PINS"); if (base.empty() && p) base = p; CoTaskMemFree(p); if (base.empty()) return;
    for (auto& f : { base + L"\\TaskBar", base + L"\\StartMenu" }) for (auto& [link, to] : peekLinks(f, true)) if (lower(to) != lower(exe)) {
        ComPtr<IShellLinkW> l; ComPtr<IPersistFile> k; if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) || FAILED(l.As(&k)) || FAILED(k->Load(link.c_str(), STGM_READWRITE))) continue;
        wchar_t i[MAX_PATH]{}; int n = 0; l->GetIconLocation(i, MAX_PATH, &n); if (lower(i) == lower(to)) l->SetIconLocation(exe.c_str(), n); l->SetPath(exe.c_str()); if (SUCCEEDED(k->Save(nullptr, TRUE))) SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW, link.c_str(), nullptr); }
}
static void dropLinks(const std::wstring& dir, bool profiles) { for (auto& f : { startFolder(), desktopFolder() }) for (auto& [link, to] : peekLinks(f, profiles)) if (lower(dirOf(to)) == lower(dir) || !there(to)) if (DeleteFileW(link.c_str())) SHChangeNotify(SHCNE_DELETE, SHCNF_PATHW, link.c_str(), nullptr); }
static void setWord(const std::wstring& dir, bool on) { if (!on && lower(PathFindFileNameW(dir.c_str())) != L"peek") return;   /* a folder other programs live in too stays */ auto was = regText(envKey(), L"Path"), now = on ? pathWith(was, dir) : pathWithout(was, dir); if (now == was) return; regPut(envKey(), L"Path", now, REG_EXPAND_SZ); DWORD_PTR r; if (soft() == L"Software") SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"Environment", SMTO_ABORTIFHUNG, 2000, &r); }
int wirePeek(const std::wstring& root, const std::vector<std::wstring>& f) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); auto on = [&](const wchar_t* n) { return std::find(f.begin(), f.end(), n) != f.end(); }; auto exe = selfExe(), dir = dirOf(exe); const bool mine = soft() == L"Software" && lower(root) == lower(defaultRoot());
    auto args = lower(root) == lower(defaultRoot()) ? std::wstring() : profileArgs(root, L""); std::vector<std::wstring> old; for (auto& f1 : { startFolder(), desktopFolder() }) for (auto& [link, to] : peekLinks(f1, false, args)) old.push_back(link); for (auto& l : old) DeleteFileW(l.c_str());   // always made new, so there is never a second one, or one that leads to an older place
    Link l{ L"Peek", args, exe, L"A small browser for pages and mockups" }; bool ok = makeShortcut(startFolder(), l); if (on(L"desktop")) ok &= makeShortcut(desktopFolder(), l);
    if (mine) for (auto& p : loadProfiles(root).all) freshShortcuts(root, p); if (mine || !test(L"PEEK_TEST_PINS").empty()) turnPins(exe); setWord(dir, on(L"word")); if (mine) { if (on(L"open")) registerFileTypes(); else if (fileTypesOf(exe)) dropFileTypes(); }
    if (on(L"start")) regPut(runKey(), L"Peek", L"\"" + exe + L"\" --behind"); else RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey().c_str(), L"Peek");
    if (on(L"agents")) { auto r = loadAgentRules(root); if (!r.on) { r.on = true; saveAgentRules(root, r); tellEveryPeek(root, L"agents"); } if (mine) for (auto n : { L"claude", L"codex" }) { PWSTR p = nullptr; SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &p); auto home = std::wstring(p ? p : L"") + L"\\." + n; CoTaskMemFree(p); if (there(home) && skillOf(root, n).is == SkillIs::None) putSkill(root, n); } }
    if (mine) writeFile(root + L"\\exe.txt", toUtf8(exe)); return ok ? 0 : 1;
}

// ---- taking it away ----
bool Setup::close() {   // every open Peek is asked to close, which saves its tabs. None is ever stopped by force
    auto open = [&] { auto all = loadProfiles(root_); all.all.push_back({ kGuest }); return std::any_of(all.all.begin(), all.all.end(), [&](auto& p) { return hubOf(root_, p.id) != nullptr; }); }; if (!open()) return true; tellEveryPeek(root_, L"quit"); for (int i = 0; i < 150 && open(); i++) { part(i / 150.0); Sleep(100); } if (open()) return fail(L"Peek is still open. Close its windows, then try again."); Sleep(800); return true;
}
void Setup::remove(bool keep) {
    auto was = installedNow(); auto dir = was.exe.empty() ? L"" : dirOf(was.exe); std::vector<Job> j; j.push_back({ L"Closing Peek", 5, true, [this] { return close(); } });
    j.push_back({ L"Icons and file types", 2, true, [this, dir, exe = was.exe] { RegDeleteTreeW(HKEY_CURRENT_USER, appKey().c_str()); if (dir.empty()) return true; const bool mine = soft() == L"Software" && lower(root_) == lower(defaultRoot()); dropLinks(dir, true); setWord(dir, false); if (mine && fileTypesOf(exe)) dropFileTypes(); RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey().c_str(), L"Peek"); if (mine) for (auto n : { L"claude", L"codex" }) if (auto k = skillOf(root_, n).is; k == SkillIs::Current || k == SkillIs::Old) dropSkill(root_, n); return true; } });
    j.push_back({ L"The program", 3, true, [this, dir] { if (dir.empty()) return true; std::error_code e; std::vector<std::wstring> stay; for (auto& f : fs::directory_iterator(dir, e)) if (auto n = lower(f.path().filename().wstring()); n == L"peek.exe" || n == L"peek.new.exe" || startsWith(n, L"peek.previous")) { auto p = f.path().wstring(); bool ok = false; for (int i = 0; i < 20 && !(ok = DeleteFileW(p.c_str()) != 0); i++) Sleep(150); if (!ok) { wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); if (!MoveFileW(p.c_str(), (std::wstring(t) + L"Peek old " + std::to_wstring(GetTickCount64()) + L".exe").c_str())) stay.push_back(p); } }
        fs::remove_all(root_ + L"\\Parts", e); RemoveDirectoryW(dir.c_str()); return stay.empty() || fail(L"Another program is still using Peek\u2019s file. Close it and try again."); } });
    if (!keep) j.push_back({ L"Your data", 10, true, [this] {
        auto at = dataHome(root_); if (at.lost) return fail(L"Your data is on a drive that isn\u2019t connected."); std::error_code e; if (!there(root_)) return true; if (!there(root_ + L"\\window.txt") && !there(root_ + L"\\version.txt") && !there(root_ + L"\\parts.txt")) return fail(L"That folder doesn\u2019t look like Peek\u2019s, so nothing in it was touched.");   // never a folder that only happens to stand there
        if (at.moved) RemoveDirectoryW(root_.c_str()); for (int i = 0; i < 20; i++) { e.clear(); fs::remove_all(at.real, e); if (!there(at.real)) return true; Sleep(400); } return fail(L"Some of your data couldn\u2019t be deleted. It is in " + at.real + L"."); } });
    go(std::move(j));
}
