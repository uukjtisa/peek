#include "app/monitor.h"
#include "net/standards.h"
#include "app/version.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/text.h"
#include <psapi.h>
#include <shellapi.h>
#include <algorithm>
#include <filesystem>
#include <set>
#include <thread>

namespace {
struct Use { double mb = 0, cpu = 0; };
ULONGLONG ticks(const FILETIME& f) { return (ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime; }
ULONGLONG now() { FILETIME f; GetSystemTimePreciseAsFileTime(&f); return ticks(f); }
std::wstring num(double v, int places = 1) { wchar_t b[40]; swprintf_s(b, L"%.*f", places, v); return b; }
std::wstring use(const Use& u) { return L"[" + num(u.mb) + L"," + num(u.cpu, 2) + L"]"; }
// Work on another thread answers through the hub window, which outlives every tab.
Tell teller(HWND hub) { return [hub](const std::wstring& j) { auto* s = new std::wstring(j); if (!PostMessageW(hub, kPageNews, 0, (LPARAM)s)) delete s; }; }
double folderMb(const std::filesystem::path& p) {
    double n = 0; std::error_code e; for (std::filesystem::recursive_directory_iterator i(p, std::filesystem::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) { std::error_code f; if (i->is_regular_file(f)) { auto k = i->file_size(f); if (!f) n += (double)k; } }
    return n / 1048576;
}
}

void Monitor::loaded(const std::wstring& url, int ms) {
    if (opened_ < 0) { FILETIME a, b, c, d; GetProcessTimes(GetCurrentProcess(), &a, &b, &c, &d); opened_ = (int)((now() - ticks(a)) / 10000); }
    if (startsWith(url, L"peek://") || url == L"about:blank") return; auto h = hostOf(url); loads_.push_back({ h.empty() ? L"A file" : h, ms }); if (loads_.size() > 50) loads_.erase(loads_.begin());
}

static long long clockMs() { return (long long)((now() - 116444736000000000ull) / 10000); }
void Monitor::beat(double mb, double cpu) { past_.add(clockMs(), mb, cpu); }
std::wstring Monitor::beats() const {
    std::wstring j = L"{\"every\":" + std::to_wstring(past_.width) + L",\"beat\":["; bool first = true; for (auto* l : { &past_.old, &past_.fine }) for (auto& b : *l) { j += (first ? L"[" : L",[") + std::to_wstring(b.at) + L"," + num(b.mb) + L"," + num(b.cpu, 2); first = false; if (b.n > 1) j += L"," + num(b.mbLo) + L"," + num(b.mbHi) + L"," + num(b.cpuLo, 2) + L"," + num(b.cpuHi, 2); j += L"]"; } return j + L"]}";
}
double ownMemory(HANDLE h) {
    PROCESS_MEMORY_COUNTERS_EX2 m{}; m.cb = sizeof m; if (GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS*)&m, sizeof m)) return m.PrivateWorkingSetSize / 1048576.0;
    PROCESS_MEMORY_COUNTERS_EX e{}; e.cb = sizeof e; return GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS*)&e, sizeof e) ? (std::min)(e.WorkingSetSize, e.PrivateUsage) / 1048576.0 : 0;
}
static std::vector<DWORD> processesOf(const Engine& e, bool pages = false) {
    std::vector<DWORD> o; ComPtr<ICoreWebView2Environment8> env; ComPtr<ICoreWebView2ProcessInfoCollection> all; UINT n = 0; if (!e.environment() || FAILED(e.environment()->QueryInterface(IID_PPV_ARGS(&env))) || FAILED(env->GetProcessInfos(&all)) || !all || FAILED(all->get_Count(&n))) return o;
    for (UINT i = 0; i < n; i++) { ComPtr<ICoreWebView2ProcessInfo> p; INT32 pid = 0; COREWEBVIEW2_PROCESS_KIND kind; if (SUCCEEDED(all->GetValueAtIndex(i, &p)) && SUCCEEDED(p->get_ProcessId(&pid)) && SUCCEEDED(p->get_Kind(&kind)) && (!pages || kind == COREWEBVIEW2_PROCESS_KIND_RENDERER)) o.push_back((DWORD)pid); } return o;
}
void Monitor::pulse() {
    if (!past_.fine.empty() && clockMs() - past_.fine.back().at < 5000) { beatWhen_ = 0; return; }   // the page is open and asks far more often
    ComPtr<ICoreWebView2Environment8> env; ComPtr<ICoreWebView2ProcessInfoCollection> all; UINT n = 0; if (!s_.engine.environment() || FAILED(s_.engine.environment()->QueryInterface(IID_PPV_ARGS(&env))) || FAILED(env->GetProcessInfos(&all)) || !all || FAILED(all->get_Count(&n))) return;
    SYSTEM_INFO si; GetSystemInfo(&si); auto t = now(); double span = beatWhen_ ? (double)(t - beatWhen_) * si.dwNumberOfProcessors : 0, mb = 0, cpu = 0; std::map<DWORD, ULONGLONG> spent;
    auto read = [&](DWORD pid, HANDLE h) {
        mb += ownMemory(h);
        FILETIME a, b, k, w; if (GetProcessTimes(h, &a, &b, &k, &w)) { auto c = ticks(k) + ticks(w); spent[pid] = c; if (auto was = beatSpent_.find(pid); span > 0 && was != beatSpent_.end() && c >= was->second) cpu += (double)(c - was->second) * 100 / span; } };
    read(GetCurrentProcessId(), GetCurrentProcess());
    for (DWORD pid : processesOf(s_.engine)) if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { read(pid, h); CloseHandle(h); }
    if (s_.room.on()) for (DWORD pid : processesOf(s_.room.engine)) if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { read(pid, h); CloseHandle(h); }
    bool known = beatWhen_ != 0; beatSpent_ = std::move(spent); beatWhen_ = t; if (known) beat(mb, cpu); else if (s_.hub) SetTimer(s_.hub, kPulseSoon, 1500, nullptr);   // the processor needs two readings
}
void Monitor::processes(std::function<void(const std::vector<PageProcess>&)> done) {
    ComPtr<ICoreWebView2Environment13> env; if (!s_.engine.environment() || FAILED(s_.engine.environment()->QueryInterface(IID_PPV_ARGS(&env)))) return;
    env->GetProcessExtendedInfos(Callback<ICoreWebView2GetProcessExtendedInfosCompletedHandler>([this, done](HRESULT hr, ICoreWebView2ProcessExtendedInfoCollection* all) {
        if (FAILED(hr) || !all) return S_OK; std::vector<PageProcess> out; std::map<UINT32, Tab*> frames;
        for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) { auto t2 = w->tab(i); ComPtr<ICoreWebView2_20> v; UINT32 id = 0; if (t2->view && SUCCEEDED(t2->view.As(&v)) && SUCCEEDED(v->get_FrameId(&id))) frames[id] = t2.get(); }
        UINT32 n = 0; all->get_Count(&n);
        for (UINT32 i = 0; i < n; i++) {
            ComPtr<ICoreWebView2ProcessExtendedInfo> x; ComPtr<ICoreWebView2ProcessInfo> p; INT32 pid = 0; COREWEBVIEW2_PROCESS_KIND kind; if (FAILED(all->GetValueAtIndex(i, &x)) || FAILED(x->get_ProcessInfo(&p))) continue; p->get_ProcessId(&pid); p->get_Kind(&kind);
            PageProcess k; k.pid = (DWORD)pid; k.page = kind == COREWEBVIEW2_PROCESS_KIND_RENDERER; if (!k.page) { out.push_back(k); continue; }
            ComPtr<ICoreWebView2FrameInfoCollection> fs; ComPtr<ICoreWebView2FrameInfoCollectionIterator> it; BOOL more = FALSE;
            if (SUCCEEDED(x->get_AssociatedFrameInfos(&fs)) && fs && SUCCEEDED(fs->GetIterator(&it))) for (it->get_HasCurrent(&more); more; it->MoveNext(&more)) {
                ComPtr<ICoreWebView2FrameInfo> f; if (FAILED(it->GetCurrent(&f))) break;
                for (int up = 0; f && up < 32; up++) { ComPtr<ICoreWebView2FrameInfo2> f2; UINT32 id = 0; if (FAILED(f.As(&f2))) break; if (SUCCEEDED(f2->get_FrameId(&id))) if (auto q = frames.find(id); q != frames.end()) { k.tabs.insert(q->second); break; } ComPtr<ICoreWebView2FrameInfo> parent; if (FAILED(f2->get_ParentFrameInfo(&parent))) break; f = parent; }
            }
            out.push_back(std::move(k)); }
        if (s_.room.on()) {   // the private engine: which process holds which page is not asked there, so its pages count for all private tabs together
            std::set<Tab*> in; for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto k = w->tab(i); k->room && k->ctl) in.insert(k.get()); auto pages = processesOf(s_.room.engine, true);
            for (DWORD pid : processesOf(s_.room.engine)) { PageProcess k; k.pid = pid; k.page = std::find(pages.begin(), pages.end(), pid) != pages.end(); k.tabs = in; out.push_back(std::move(k)); } }
        done(out); return S_OK; }).Get());
}
void Monitor::measure() {
    processes([this](const std::vector<PageProcess>& all) {
        // Memory is what only that process uses (its private working set), the number that comes back when it ends.
        std::map<DWORD, ULONGLONG> spent; ULONGLONG t = now(); SYSTEM_INFO si; GetSystemInfo(&si); double span = when_ ? (double)(t - when_) * si.dwNumberOfProcessors : 0;
        auto read = [&](DWORD pid) {
            Use u; HANDLE h = pid == GetCurrentProcessId() ? GetCurrentProcess() : OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!h) return u;
            u.mb = ownMemory(h);
            FILETIME a, b, k, w; if (GetProcessTimes(h, &a, &b, &k, &w)) { ULONGLONG c = ticks(k) + ticks(w); spent[pid] = c; auto was = spent_.find(pid); if (span > 0 && was != spent_.end() && c >= was->second) u.cpu = (double)(c - was->second) * 100 / span; }
            if (h != GetCurrentProcess()) CloseHandle(h); return u; };
        std::map<Tab*, Use> tabs; Use ext, eng, me = read(GetCurrentProcessId()); auto plus = [](Use& a, const Use& b, double part = 1) { a.mb += b.mb * part; a.cpu += b.cpu * part; };
        for (auto& p : all) { Use u = read(p.pid); if (!p.tabs.empty()) for (auto* k : p.tabs) plus(tabs[k], u, 1.0 / p.tabs.size()); else plus(p.page ? ext : eng, u); }   // a page process without a tab: an extension at work, or a spare kept ready
        double sumMb = ext.mb + eng.mb + me.mb, sumCpu = ext.cpu + eng.cpu + me.cpu; for (auto& [k, u] : tabs) { sumMb += u.mb; sumCpu += u.cpu; } const bool known = when_ != 0; if (known) beat(sumMb, sumCpu);
        spent_ = std::move(spent); when_ = t;
        auto q = [](const std::wstring& v) { return jsonQuote(v); }; std::wstring j = L"{\"stats\":{\"tabs\":["; bool first = true; ULONGLONG tick = GetTickCount64();
        for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) {
            auto k = w->tab(i); bool front = k == w->current(); BOOL loud = FALSE; ComPtr<ICoreWebView2_8> v8; if (k->view && SUCCEEDED(k->view.As(&v8))) v8->get_IsDocumentPlayingAudio(&loud);
            const wchar_t* state = front ? L"open" : loud ? L"playing" : !k->ctl ? L"let go" : k->suspended ? L"frozen" : L"awake"; auto u = tabs[k.get()];
            j += (first ? L"{\"id\":" : L",{\"id\":") + std::to_wstring(k->id) + L",\"n\":" + q(k->secret ? L"Private tab" : k->title.empty() ? k->url.empty() ? L"New tab" : shortAddress(k->url) : k->title) + L",\"u\":" + q(k->secret ? L"" : k->url) + L",\"s\":\"" + state + L"\",\"m\":" + num(u.mb) + L",\"c\":" + num(u.cpu, 2) + L",\"k\":\"" + (k->pinned ? L"pinned" : !k->url.empty() && isLocalSite(k->url) ? L"local" : L"") + L"\",\"a\":" + std::to_wstring(front ? 0 : (tick - k->seen) / 1000) + L"}"; first = false; }
        MEMORYSTATUSEX ram{ sizeof ram }; GlobalMemoryStatusEx(&ram);
        j += L"],\"t\":" + std::to_wstring(known ? past_.fine.back().at : 0) + L",\"ext\":" + use(ext) + L",\"eng\":" + use(eng) + L",\"peek\":" + use(me) + L",\"free\":" + num(ram.ullAvailPhys / 1073741824.0, 2) + L",\"ram\":" + num(ram.ullTotalPhys / 1073741824.0, 2) + L",\"saver\":" + (s_.store.number[L"saver"] == 1 ? L"true" : L"false") + L",\"keep\":" + (s_.store.number[L"graphslide"] != 1 ? L"true" : L"false") + L",\"tied\":" + (s_.store.number[L"graphsapart"] != 1 ? L"true" : L"false") + L",\"opened\":" + std::to_wstring(opened_) + L",\"undo\":" + std::to_wstring(undo_.size()) + L",\"version\":\"" PEEK_VERSION L"\",\"loads\":[";
        first = true; for (auto& l : loads_) { j += (first ? L"[" : L",[") + q(l.site) + L"," + std::to_wstring(l.ms) + L"]"; first = false; }
        last_ = j + L"]}}"; s_.tellMonitor(last_);
    });
}

void Monitor::disk() {
    std::thread([tell = teller(s_.hub), data = s_.data] {
        namespace fs = std::filesystem; fs::path root = data, web = root / L"Profile" / L"EBWebView"; double all = folderMb(root), logs = folderMb(root / L"Logs"), ext = folderMb(root / L"Extensions") + folderMb(web / L"Default" / L"Extensions"), cache = 0;
        for (auto n : { L"Cache", L"Code Cache", L"GPUCache", L"DawnGraphiteCache", L"DawnWebGPUCache" }) cache += folderMb(web / L"Default" / n); for (auto n : { L"ShaderCache", L"GrShaderCache", L"GraphiteDawnCache" }) cache += folderMb(web / n);
        tell(L"{\"disk\":[" + num(cache) + L"," + num(ext) + L"," + num((std::max)(0., all - cache - ext - logs)) + L"," + num(logs) + L"]}");
    }).detach();
}
void Monitor::clearCache() {
    ComPtr<ICoreWebView2> v; for (auto& w : s_.windows) if (auto* any = w->anyView()) { v = any; break; } ComPtr<ICoreWebView2_13> v13; ComPtr<ICoreWebView2Profile> p; ComPtr<ICoreWebView2Profile2> p2;
    if (!v || FAILED(v.As(&v13)) || FAILED(v13->get_Profile(&p)) || FAILED(p.As(&p2))) return;
    p2->ClearBrowsingData(COREWEBVIEW2_BROWSING_DATA_KINDS_DISK_CACHE, Callback<ICoreWebView2ClearBrowsingDataCompletedHandler>([this](HRESULT hr) { s_.tellMonitor(SUCCEEDED(hr) ? L"{\"cleared\":true}" : L"{\"cleared\":false}"); disk(); return S_OK; }).Get());
}

void Monitor::close(const std::vector<int>& ids) {
    undo_.clear(); auto listed = [&](int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    for (size_t n = 0; n < s_.windows.size(); n++) {
        auto& w = *s_.windows[n]; if (!w.count() || w.floating()) continue; auto keep = w.current(); bool any = false;
        for (int i = 0; i < w.count(); i++) if (auto t = w.tab(i); t != keep && listed(t->id)) { any = true; if (!t->url.empty() && !t->secret) undo_.push_back({ w.hwnd(), i, { t->url, t->title, t->pinned, t->group } }); }
        if (any) w.closeWhere(keep, [&](int k) { return listed(w.tab(k)->id); });
    }
    measure();
}
void Monitor::bringBack() {
    for (auto& u : undo_) {
        Window* w = nullptr; for (auto& k : s_.windows) if (k->hwnd() == u.window) w = k.get(); if (!w) w = s_.last; if (!w) break;
        auto t = w->addTab(u.page.url, u.page.title, false, (std::min)(u.at, w->count())); if (u.page.pinned) w->pin(t, true); else if (s_.store.group(u.page.group)) { t->group = u.page.group; w->fixGroups(); } w->refresh();
        for (auto k = s_.closed.rbegin(); k != s_.closed.rend(); ++k) if (!k->window && k->page.url == u.page.url) { s_.closed.erase(std::next(k).base()); break; }
    }
    undo_.clear(); s_.saveAll(); measure();
}

void Monitor::network(const std::wstring& what, const std::wstring& id) {
    auto tell = teller(s_.hub); auto file = s_.data + L"\\speed.txt";
    if (what == L"stop") { if (job_) job_->stop = true; return; }
    if (what == L"past") { std::string s; readFile(file, s); s_.tellMonitor(L"{\"past\":" + jsonQuote(toWide(s)) + L"}"); return; }
    if (what == L"rate") {   // [country, download, upload, ping]
        Json j; if (!Json::parse(toUtf8(id), j) || j.items.size() != 4) return; HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(23), RT_RCDATA); if (!r) return; std::string data((const char*)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r));
        s_.tellMonitor(L"{\"rate\":" + standingsJson(data, j.items[0].text, j.items[1].number, j.items[2].number, j.items[3].number) + L"}"); return; }
    if (what == L"keep") { if (id.size() < 8000) writeFile(file, toUtf8(id)); return; }
    if (what == L"speed" || what == L"loss") { if (job_) job_->stop = true; job_ = std::make_shared<NetJob>(); auto job = job_; std::thread([job, tell, what] { if (what == L"speed") netSpeed(job, tell); else netLoss(job, tell); }).detach(); return; }
    std::thread([tell, what, id] { if (what == L"info") netInfo(tell); else if (what == L"path") netPath(tell); else if (what == L"site") netSite(id, tell); else if (what == L"dns") netCompareDns(tell); else if (what == L"flush") netFlushDns(tell); }).detach();
}

void Monitor::asked(Tab* page, const std::wstring& what, const std::wstring& id) {
    if (what == L"stats") return measure(); if (what == L"beat") { s_.tellMonitor(beats()); return; }
    if (startsWith(what, L"prio-")) { s_.priority.asked(page, what.substr(5), id); return; }
    if (what == L"disk") return disk();
    if (startsWith(what, L"net-")) return network(what.substr(4), id);
    if (what == L"cache") return clearCache();
    if (what == L"undo") return bringBack();
    if (what == L"graphs") { auto& slide = s_.store.number[L"graphslide"]; slide = slide != 1; s_.store.saveNumbers(); return; }
    if (what == L"graphs-tie") { auto& apart = s_.store.number[L"graphsapart"]; apart = apart != 1; s_.store.saveNumbers(); return; }
    if (what == L"saver") { auto& on = s_.store.number[L"saver"]; on = on != 1; s_.store.saveNumbers(); return measure(); }
    if (what == L"folder") { ShellExecuteW(nullptr, L"explore", s_.data.c_str(), nullptr, nullptr, SW_SHOWNORMAL); return; }
    if (what == L"page") { if (id == L"passwords") s_.openUrl(L"peek://accounts/#bring", false); else if (id == L"extensions" || id == L"downloads" || id == L"log" || id == L"monitoring" || id == L"accounts" || id == L"about" || id == L"shield" || id == L"settings" || id == L"agents" || id == L"games" || id == L"extras" || id == L"shortcuts" || id == L"import" || id == L"welcome" || id == L"history" || id == L"bookmarks") s_.openUrl(L"peek://" + id + L"/", false); return; }
    std::vector<int> ids; for (auto& f : split(id, L',')) if (int n = _wtoi(f.c_str())) ids.push_back(n);
    if (what == L"close") return close(ids);
    if (what != L"free" && what != L"freeze") return;   // both for the tabs listed; what must stay awake is checked again here
    for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) if (auto t = w->tab(i); std::find(ids.begin(), ids.end(), t->id) != ids.end()) w->rest(t, what == L"free");
    (void)page;
}
