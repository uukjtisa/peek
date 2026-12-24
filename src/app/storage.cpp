// Settings, "Storage and parts": what takes room on the disk, cleaning it, and moving Peek's folder to another drive.
#include "app/launch.h"
#include "app/move.h"
#include "app/shared.h"
#include "app/window.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/flyout.h"
#include <filesystem>
#include <shellapi.h>
#include <shobjidl_core.h>
#include <thread>
namespace fs = std::filesystem; using Microsoft::WRL::Callback; using Microsoft::WRL::ComPtr;

static unsigned long long weigh(const fs::path& p) { unsigned long long n = 0; std::error_code e; if (fs::is_regular_file(p, e)) return fs::file_size(p, e); for (fs::recursive_directory_iterator i(p, fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) { std::error_code x; if (i->is_regular_file(x)) n += i->file_size(x); } return n; }
static void drop(const fs::path& dir, int days, const std::function<bool(const fs::path&)>& which) { std::error_code e; auto now = fs::file_time_type::clock::now(); std::vector<fs::path> all; for (fs::recursive_directory_iterator i(dir, fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) { std::error_code x; if (i->is_regular_file(x) && now - i->last_write_time(x) > std::chrono::hours(24 * days) && which(i->path())) all.push_back(i->path()); } for (auto& f : all) DeleteFileW(f.c_str()); }
void Shared::tellSettingsPages(const std::wstring& j) { for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->view && startsWith(t->url, L"peek://settings")) t->view->PostWebMessageAsJson(j.c_str()); }
void Shared::weighStorage() {
    std::thread([this, hub = hub, root = root, data = data] {
        fs::path r = root, d = data, web = d / L"Profile" / L"EBWebView", def = web / L"Default"; auto sum = [&](const fs::path& in, std::initializer_list<const wchar_t*> n) { unsigned long long k = 0; for (auto* x : n) k += weigh(in / x); return k; };
        auto real = dataHome(root); auto all = weigh(real.real), pages = sum(def, { L"Cache", L"Code Cache", L"GPUCache", L"DawnGraphiteCache", L"DawnWebGPUCache" }) + sum(web, { L"ShaderCache", L"GrShaderCache", L"GraphiteDawnCache", L"GPUPersistentCache" }), offline = weigh(def / L"Service Worker" / L"CacheStorage"), ext = sum(d, { L"Extensions", L"Loaded" }), parts = weigh(r / L"Parts"), left = weigh(web / L"Crashpad") + sum(d, { L"Logs" }), people = weigh(r / L"Profiles"), safe = sum(d, { L"Backup", L"Before saving", L"Backgrounds" });
        auto known = pages + offline + ext + parts + left + people + safe; std::wstring j = L"{\"storage\":{\"all\":" + std::to_wstring(all) + L",\"at\":" + jsonQuote(real.real) + L",\"moved\":" + (real.moved ? L"true" : L"false") + L",\"rows\":["; bool one = false;
        for (auto& [k, v] : std::initializer_list<std::pair<const wchar_t*, unsigned long long>>{ { L"pages", pages }, { L"offline", offline }, { L"sites", all > known ? all - known : 0 }, { L"ext", ext }, { L"parts", parts }, { L"people", people }, { L"safe", safe }, { L"left", left } }) { j += (one ? L",[\"" : L"[\"") + std::wstring(k) + L"\"," + std::to_wstring(v) + L"]"; one = true; }
        j += L"],\"drives\":["; one = false; DWORD mask = GetLogicalDrives(); for (int i = 0; i < 26; i++) if (mask & 1 << i) { wchar_t top[] = { (wchar_t)(L'A' + i), L':', L'\\', 0 }; if (GetDriveTypeW(top) != DRIVE_FIXED) continue; ULARGE_INTEGER f{}, a{}; if (!GetDiskFreeSpaceExW(top, &f, &a, nullptr) || !a.QuadPart) continue; j += (one ? L",{" : L"{") + std::wstring(L"\"d\":\"") + top[0] + L"\",\"free\":" + std::to_wstring(f.QuadPart) + L",\"all\":" + std::to_wstring(a.QuadPart) + L"}"; one = true; }
        auto* go = new std::function<void()>([this, j = j + L"]}}"] { tellSettingsPages(j); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach();
}
void Shared::storageAsked(Window* w, const std::wstring& what) {
    if (what == L"look") { weighStorage(); return; }
    if (what == L"setup") { wchar_t e[MAX_PATH]; GetModuleFileNameW(nullptr, e, MAX_PATH); auto cmd = L"--setup --root \"" + root + L"\""; ShellExecuteW(w->hwnd(), nullptr, e, cmd.c_str(), nullptr, SW_SHOWNORMAL); return; }
    ComPtr<ICoreWebView2> v; for (auto& k : windows) if (auto* any = k->anyView()) { v = any; break; } ComPtr<ICoreWebView2_13> v13; ComPtr<ICoreWebView2Profile> p; ComPtr<ICoreWebView2Profile2> p2; if (v && SUCCEEDED(v.As(&v13)) && SUCCEEDED(v13->get_Profile(&p))) p.As(&p2);
    if (what == L"clean" || what == L"offline") {   // never site data as a whole: it holds RedDot's recordings
        auto kind = what == L"clean" ? COREWEBVIEW2_BROWSING_DATA_KINDS_DISK_CACHE : COREWEBVIEW2_BROWSING_DATA_KINDS_CACHE_STORAGE; if (what == L"clean") std::thread([data = data] { fs::path d = data; drop(d / L"Profile" / L"EBWebView" / L"Crashpad", 3, [](auto& f) { return lower(f.extension().wstring()) == L".dmp"; }); drop(d / L"Logs", 14, [](auto&) { return true; }); }).detach();
        if (p2) p2->ClearBrowsingData(kind, Callback<ICoreWebView2ClearBrowsingDataCompletedHandler>([this, w](HRESULT hr) { note("storage", SUCCEEDED(hr) ? L"cleaned" : L"couldn't clean"); if (last) last->say(SUCCEEDED(hr) ? L"Cleaned." : L"The engine couldn't clean that now."); weighStorage(); return S_OK; }).Get()); }
    else if (what == L"move" || what == L"back") {
        std::wstring to; if (what == L"move") { ComPtr<IFileOpenDialog> d; ComPtr<IShellItem> got; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return; DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); d->SetTitle(L"Choose a drive or folder for Peek"); if (FAILED(d->Show(w->hwnd())) || FAILED(d->GetResult(&got))) return; CoText path; if (FAILED(got->GetDisplayName(SIGDN_FILESYSPATH, &path))) return; to = path.str(); while (!to.empty() && to.back() == L'\\') to.pop_back(); to += L"\\Peek data"; }
        moveTo(w, to); }
}
void Shared::moveTo(Window* w, const std::wstring& to) {
    if (guest()) { w->say(L"Do this from your own profile."); return; } if (auto why = moveProblem(root, to); !why.empty()) { w->say(why); return; } if (downloads > 0) { w->say(L"A download is still running. Move it when that's done."); return; }
    ask(w->hwnd(), to.empty() ? L"Move Peek\u2019s folder back?" : L"Move Peek\u2019s folder to " + to.substr(0, 2) + L"?", L"Peek closes, copies everything, checks the copy and opens again. The old copy is deleted a minute later.", L"Move it", [this, to] {
        std::wstring exe(MAX_PATH, 0); exe.resize(GetModuleFileNameW(nullptr, exe.data(), MAX_PATH)); auto line = L"\"" + exe + L"\" --host --move" + quoted(to.empty() ? L"back" : to) + L" --after " + std::to_wstring(GetCurrentProcessId()) + (lower(root) == lower(defaultRoot()) ? L"" : L" --data" + quoted(root));
        for (auto& k : people.all) if (k.id != me) tellPeek(hubOf(root, k.id), L"quit");
        STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION pi{}; wchar_t temp[MAX_PATH]; GetTempPathW(MAX_PATH, temp); if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, temp, &si, &pi)) { if (last) last->say(L"Windows didn't let Peek start the move."); return; } CloseHandle(pi.hThread); CloseHandle(pi.hProcess); note("storage", L"moving the folder"); quit(); });
}
