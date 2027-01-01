#include "app/private_room.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include <atomic>
#include <filesystem>
#include <thread>

namespace fs = std::filesystem;
static const wchar_t* const kName = L"Private-"; static const wchar_t* const kNext = L"\\Next private";   // an empty engine folder that waits for the next first private tab. Nothing of anybody is in it
static bool there(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

// Copied ahead of time, slowly and out of the way: on a busy PC those 200 files take seconds
static std::atomic<bool> busy = false;
static void readyNext(const std::wstring& root, const std::wstring& data) {
    if (busy.exchange(true)) return;
    std::thread([root, next = data + kNext] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); std::error_code e; if (!there(next + L"\\Profile") && there(root + L"\\Seed")) { auto part = next + L".part"; fs::remove_all(part, e); fs::remove_all(next, e); auto f = part + L"\\Profile\\EBWebView\\Default\\Preferences"; std::string p; bool ok = plantSeed(root, part); if (ok && readFile(f, p) && quietDevTools(p)) writeFile(f, p); if (!ok || !MoveFileW(part.c_str(), next.c_str())) fs::remove_all(part, e); } busy = false; }).detach();
}
void PrivateRoom::begin() {
    std::vector<std::wstring> old; std::error_code e; for (fs::directory_iterator i(s_.data, e), end; !e && i != end; i.increment(e)) if (startsWith(i->path().filename().wstring(), kName)) old.push_back(i->path().wstring());
    if (!old.empty()) std::thread([old] { for (auto& f : old) for (int i = 0; i < 40 && there(f); i++) { std::error_code x; fs::remove_all(f, x); if (there(f)) Sleep(500); } }).detach();
    if (!s_.guest() && s_.last) s_.last->after(60000, [root = s_.root] { prepareSeed(root); }), s_.last->after(7000, [this] { readyNext(s_.root, s_.data); });   // so the first private tab doesn't wait for a new engine folder, which takes about 25 seconds
}
bool PrivateRoom::wanted() const { auto k = s_.store.number.find(L"privstrict"); if (k != s_.store.number.end() && k->second == 1) return false; return state_ != Down || there(s_.root + L"\\Seed"); }
void PrivateRoom::open(std::function<void(bool)> then) {
    if (state_ == Up) { then(true); return; } waiting_.push_back(std::move(then)); if (state_ == Down) start();
}
void PrivateRoom::start() {
    state_ = Starting; shieldOn_ = guarded_ = false; pid_ = 0; s_.ear.room = 0; int run = ++run_; folder_ = s_.data + L"\\" + kName + std::to_wstring(GetTickCount64()); ULONGLONG from = GetTickCount64(); const bool have = there(s_.data + kNext + L"\\Profile") && MoveFileW((s_.data + kNext).c_str(), folder_.c_str()); if (!have) CreateDirectoryW(folder_.c_str(), nullptr); forgetLater(s_.root, folder_);
    std::thread([this, run, from, have, folder = folder_, root = s_.root, hub = s_.hub, next = s_.data + kNext] {   // the empty engine folder is about 5 MB in 200 files
        bool ok = have; if (!ok && busy) { for (int i = 0; i < 400 && busy; i++) Sleep(50); if (there(next + L"\\Profile")) { RemoveDirectoryW(folder.c_str()); ok = MoveFileW(next.c_str(), folder.c_str()) != 0; if (!ok) CreateDirectoryW(folder.c_str(), nullptr); } }   // one is being made right now: two at once would only slow each other down
        ok = ok || plantSeed(root, folder); note("private", L"its folder stands after " + std::to_wstring(GetTickCount64() - from) + L" ms"); auto f = folder + L"\\Profile\\EBWebView\\Default\\Preferences"; std::string p; if (ok && !have && readFile(f, p) && quietDevTools(p)) writeFile(f, p);
        auto* go = new std::function<void()>([this, run, from, ok] { if (run != run_ || state_ != Starting) return;
            auto done = [this, run](bool good) { if (run != run_) return; state_ = good ? Up : Down; if (!good) { engine.drop(); erase(folder_, 0); } auto all = std::move(waiting_); waiting_.clear(); for (auto& f : all) f(good); };
            if (!ok) { logLine(Level::Warn, "private", L"no engine folder could be made"); done(false); return; }
            std::vector<std::wstring> ids; for (auto& e : s_.ext.all()) if (e.enabled && !e.missing && (e.id == kBlocker || e.id == kRedDot || s_.ext.how(e).priv)) ids.push_back(e.id); ext.onlyLists = s_.shield.listsOn(); ext.borrow(folder_, s_.ext, ids);
            ext.changed = [this] { s_.refreshAll(); }; ext.say = [this](const std::wstring& t) { if (s_.last) s_.last->say(t); }; ext.open = [this](const std::wstring& u) { if (s_.last) s_.last->addSecret(u); }; ext.blockerReady = [this, run](bool) { if (run == run_) guarded_ = true, s_.shield.arm(ext, [this, run] { if (run == run_) ready(); }); };
            wchar_t test[600]; if (GetEnvironmentVariableW(L"PEEK_TEST_ROOM_ARGS", test, 600)) SetEnvironmentVariableW(L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", test);   // the tests look into both engines, each on its own port
            engine.start(folder_ + L"\\Profile", ext.clickless(), [this, run, from, done](HRESULT hr) { if (run != run_) { return; } wchar_t c[80]; swprintf_s(c, L"private engine %s after %llu ms (%08lX)", SUCCEEDED(hr) ? L"ready" : L"did not start", GetTickCount64() - from, (unsigned long)hr); logLine(SUCCEEDED(hr) ? Level::Info : Level::Fail, "private", c); done(SUCCEEDED(hr)); }, s_.store.number[L"dlsplit"] == 1); });
        if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach();
}
void PrivateRoom::attach(ICoreWebView2* v) {
    if (state_ != Up || ext.attached()) return; v->get_BrowserProcessId(&pid_); s_.ear.room = pid_; ext.attach(s_.hub, &engine, v); ext.saveTo(s_.downloadFolder()); int run = run_;
    if (!ext.blocking()) ready(); else if (s_.last) s_.last->after(3000, [this, run] { if (run == run_ && !shieldOn_) { note("private", L"the shield took too long, pages go on without waiting"); ready(); } });
    began_ = GetTickCount64();
    if (s_.last) s_.last->after(1500, [this, run] { if (run == run_ && on()) bringSettings(); }), s_.last->after(9000, [this] { readyNext(s_.root, s_.data); });   // the one after this, already now: somebody who closes the last private tab may open another right away
}
void PrivateRoom::ready() { if (shieldOn_) return; shieldOn_ = true; if (began_) note("private", L"pages may load, " + std::to_wstring(GetTickCount64() - began_) + L" ms after the first view"); auto all = std::move(held_); held_.clear(); for (auto& f : all) f(); }
void PrivateRoom::armed(std::function<void()> then) { if (shieldOn_ || state_ != Up) then(); else held_.push_back(std::move(then)); }
// RedDot works here the way the user set it, but knows nothing of what it did elsewhere. Only settings go in, and nothing ever comes back.
void PrivateRoom::bringSettings() {
    if (ext.find(kRedDot) < 0 || s_.ext.find(kRedDot) < 0) return; int run = run_;
    s_.ext.message(kRedDot, L"(async()=>{const a=await chrome.storage.local.get(null),o={};for(const k in a)if(!/history|typed|trims|geo|reopen|update|recent|jobs/i.test(k))o[k]=a[k];return JSON.stringify(o)})()", [this, run](const Json& r) {
        if (run != run_ || !on() || r.text.size() < 3 || r.text.size() > 400000) return; ext.message(kRedDot, L"chrome.storage.local.set(" + r.text + L").then(()=>1)", [](const Json&) { note("private", L"RedDot has your settings"); }); });
}
void PrivateRoom::allowed(const std::wstring& id, bool on) {
    if (state_ != Up) return; int i = ext.find(id); if (on && i < 0) ext.lend(s_.ext, id); else if (!on && i >= 0) ext.giveBack(i);
}
void PrivateRoom::close() {
    if (state_ == Down) return; note("private", L"the last private tab is gone, so everything from them goes too"); s_.shield.privateGone(); run_++; state_ = Down; waiting_.clear(); held_.clear(); ext.release(); ext = Extensions(); engine.drop(); erase(folder_, pid_); folder_.clear(); if (s_.last) s_.last->after(4000, [this] { readyNext(s_.root, s_.data); });
}
void PrivateRoom::died() {
    if (state_ == Down) return; logLine(Level::Fail, "private", L"the private engine stopped"); for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); t->room) w->dropView(t);
    close(); if (s_.last) s_.last->say(L"The page engine of your private tabs stopped. They start again, signed out."); for (auto& w : s_.windows) if (w->count() && w->current()->room) w->ensureView(w->current());
}
void PrivateRoom::erase(const std::wstring& folder, DWORD pid) {
    if (folder.empty()) return; std::thread([folder, pid] {
        if (HANDLE p = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : nullptr) { WaitForSingleObject(p, 15000); CloseHandle(p); }
        ULONGLONG from = GetTickCount64(); for (int i = 0; i < 240 && there(folder); i++) { std::error_code e; fs::remove_all(folder, e); if (there(folder)) Sleep(250); }
        logLine(there(folder) ? Level::Fail : Level::Info, "private", there(folder) ? L"their folder couldn't be deleted yet; Peek's helper goes on trying" : L"their folder is gone after " + std::to_wstring(GetTickCount64() - from) + L" ms"); }).detach();
}
