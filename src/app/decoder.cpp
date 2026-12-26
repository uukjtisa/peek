#include "app/decoder.h"
#include "app/shared.h"
#include "app/window.h"
#include "app/file_bits.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "parts_list.h"
#include <condition_variable>
#include <mutex>
#include <shlwapi.h>
#include <thread>
using Microsoft::WRL::ComPtr; using namespace files;

namespace {
constexpr size_t kAhead = 24u << 20, kPiece = 3u << 20;   // how much may wait here, and how much goes to the page at once
std::wstring inQuotes(const std::wstring& s) { return L"\"" + s + L"\""; }   // nothing before it: the first word of a command line is the program
HANDLE job() { static HANDLE j = [] { HANDLE k = CreateJobObjectW(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION l{}; l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(k, JobObjectExtendedLimitInformation, &l, sizeof l); return k; }(); return j; }   // they end with Peek, however it ends
}
// One run of the program: what it writes is kept until the page asks, and it waits when the page has enough.
struct Decoder::Run {
    std::mutex m; std::condition_variable cv; std::string out, err; bool end = false, stop = false; DWORD code = 0; HANDLE proc = nullptr; unsigned long long gave = 0;
    ~Run() { if (proc) CloseHandle(proc); }
    void halt() { { std::lock_guard l(m); stop = true; if (proc) TerminateProcess(proc, 1); } cv.notify_all(); }
};
static bool begin(const std::shared_ptr<Decoder::Run>& r, const std::wstring& tool, const std::wstring& args, bool calm) {
    SECURITY_ATTRIBUTES sa{ sizeof sa, nullptr, TRUE }; HANDLE outR, outW, errR, errW; if (!CreatePipe(&outR, &outW, &sa, 1 << 20)) return false; if (!CreatePipe(&errR, &errW, &sa, 0)) { CloseHandle(outR); CloseHandle(outW); return false; }
    SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0); SetHandleInformation(errR, HANDLE_FLAG_INHERIT, 0);
    // only these two pipes go to the program, none of Peek's other handles
    SIZE_T n = 0; InitializeProcThreadAttributeList(nullptr, 1, 0, &n); std::vector<char> room(n); auto list = (LPPROC_THREAD_ATTRIBUTE_LIST)room.data(); HANDLE pass[2]{ outW, errW }; STARTUPINFOEXW si{}; si.StartupInfo.cb = sizeof si; si.StartupInfo.dwFlags = STARTF_USESTDHANDLES; si.StartupInfo.hStdOutput = outW; si.StartupInfo.hStdError = errW;
    InitializeProcThreadAttributeList(list, 1, 0, &n); UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, pass, sizeof pass, nullptr, nullptr); si.lpAttributeList = list; PROCESS_INFORMATION pi{}; std::wstring cmd = inQuotes(tool) + L" -hide_banner -nostdin " + args;
    bool ok = CreateProcessW(tool.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT | (calm ? BELOW_NORMAL_PRIORITY_CLASS : 0), nullptr, nullptr, &si.StartupInfo, &pi); DeleteProcThreadAttributeList(list); CloseHandle(outW); CloseHandle(errW);
    if (!ok) { CloseHandle(outR); CloseHandle(errR); return false; } AssignProcessToJobObject(job(), pi.hProcess); ResumeThread(pi.hThread); CloseHandle(pi.hThread); r->proc = pi.hProcess;
    std::thread([r, errR] { char b[2048]; DWORD g; while (ReadFile(errR, b, sizeof b, &g, nullptr) && g) { std::lock_guard l(r->m); if (r->err.size() < 32768) r->err.append(b, g); } CloseHandle(errR); }).detach();
    std::thread([r, outR] { std::vector<char> b(256 << 10); DWORD g; while (ReadFile(outR, b.data(), (DWORD)b.size(), &g, nullptr) && g) { std::unique_lock l(r->m); r->out.append(b.data(), g); r->cv.notify_all(); r->cv.wait(l, [&] { return r->stop || r->out.size() < kAhead; }); if (r->stop) break; }
        CloseHandle(outR); WaitForSingleObject(r->proc, 5000); std::lock_guard l(r->m); GetExitCodeProcess(r->proc, &r->code); r->end = true; r->cv.notify_all(); }).detach(); return true;
}
Decoder::~Decoder() { for (auto& [v, all] : runs_) for (auto& [n, r] : all) r->halt(); }
void Decoder::stop(const std::wstring& visit) { auto i = runs_.find(visit); if (i == runs_.end()) return; for (auto& [n, r] : i->second) r->halt(); runs_.erase(i); }
// The program lies beside the parts, under the name of its fingerprint, so an old one is never taken for a new one.
std::wstring Decoder::tool() {
    const PartFile* p = nullptr; for (auto& k : kParts) if (std::wstring(k.name) == L"media") p = &k; if (!p) return L""; auto f = s_.parts.folder() + L"\\media-" + toWide(std::string(p->sha256).substr(0, 8)) + L".exe"; if (GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES) return f;
    auto b = s_.parts.read(L"media", "media.exe"); if (b.empty()) return L""; auto half = f + L"." + std::to_wstring(GetCurrentProcessId()); if (!writeFile(half, b) || !MoveFileExW(half.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(half.c_str()); return GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES ? f : L""; } return f;
}
bool Decoder::asked(const std::shared_ptr<Tab>& t, const std::wstring& what, const Json& m) {
    if (what != L"media") return false; std::weak_ptr<Tab> weak = t; auto doc = t->doc; auto& act = m[L"do"].text;
    auto say = [this, weak, doc](const std::wstring& rest) { if (auto k = weak.lock(); k && k->doc == doc && k->view) k->view->PostWebMessageAsJson((L"{\"view\":\"media\"," + rest + L"}").c_str()); };
    if (act == L"stop") { stop(doc->key); return true; }
    if (act == L"why") { note("decoder", L"gave up: " + m[L"why"].text.substr(0, 90)); return true; }   // what the engine said, or the start of what the program said
    auto look = [this, say, path = doc->path, hub = s_.hub] {
        auto exe = tool(); if (exe.empty()) { say(L"\"missing\":true"); return; } auto r = std::make_shared<Run>(); if (!begin(r, exe, L"-i " + inQuotes(L"file:" + path), false)) { say(L"\"failed\":true"); return; }
        std::thread([r, say, hub] { { std::unique_lock l(r->m); r->cv.wait_for(l, std::chrono::seconds(20), [&] { return r->end; }); } r->halt(); std::string text; { std::lock_guard l(r->m); text = r->err; } auto* go = new std::function<void()>([say, text] { say(L"\"text\":" + jsonQuote(toWide(text))); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach(); };
    if (act == L"look") look();
    else if (act == L"get") s_.parts.get(L"media", [say, look](bool ok) { if (ok) look(); else say(L"\"failed\":true"); });
    return true;
}
// media/<visit>/<run>/<piece>?arguments, and for a song /<folder>/<name> behind it. Piece 0 starts a run and ends the one before of the same kind; the numbers come from the page and are only ever read as numbers.
bool Decoder::serve(const std::shared_ptr<Tab>& t, ICoreWebView2WebResourceRequestedEventArgs* a, const std::wstring& rest) {
    auto q = rest.find(L'?'); auto p = split(rest.substr(0, q), L'/'); auto doc = t ? t->doc : nullptr; if (!doc || p.size() < 3 || p[0] != doc->key || p[1].empty() || p[1].size() > 12 || p.size() != (p[1][0] == L'a' ? 5u : 3u)) return false; std::map<std::wstring, double> n; if (q != std::wstring::npos) for (auto& one : split(rest.substr(q + 1), L'&')) if (auto e = one.find(L'='); e != std::wstring::npos) n[one.substr(0, e)] = _wtof(one.c_str() + e + 1);
    auto num = [&](const wchar_t* k, double lo, double hi) { return (std::max)(lo, (std::min)(hi, n[k])); }; auto whole = [&](const wchar_t* k, double lo, double hi) { return std::to_wstring((long long)num(k, lo, hi)); }; wchar_t at[40]; swprintf_s(at, L"%.4f", num(L"t", 0, 1e7)); const wchar_t kind = p[1][0]; const bool still = kind == L's';
    ComPtr<ICoreWebView2Environment> env = s_.engineFor(*t).environment(); ComPtr<ICoreWebView2Deferral> wait; if (!env || FAILED(a->GetDeferral(&wait))) return false; auto& mine = runs_[doc->key]; std::shared_ptr<Run> r;
    if (p[2] == L"0") {
        for (auto i = mine.begin(); i != mine.end();) if (i->first[0] == kind) { i->second->halt(); i = mine.erase(i); } else ++i; auto exe = tool(); std::wstring args, in = L" -i " + inQuotes(L"file:" + doc->path);
        const std::wstring chip = n[L"chip"] ? L" -hwaccel d3d11va" : L"";
        if (kind == L'v') {   // recordings from a TV or a camera can't be entered exactly, so the program starts four seconds early there. All times are one second late, because sound may begin a hair before zero
            const double t0 = num(L"t", 0, 1e7); wchar_t e[40], h[90]; swprintf_s(e, L"%.4f", (std::max)(0.0, t0 - 4)); const std::wstring early = e; if (n[L"loose"] && !n[L"copy"]) swprintf_s(h, L" -ss %.4f -output_ts_offset %.4f", t0, t0 + 1); else wcscpy_s(h, L" -output_ts_offset 1"); const std::wstring shift = h;
            // a video from this moment on, as small pieces of MP4. Every piece carries its true time, so it lands in the right place by itself
            std::wstring fit = L"scale=w='min(iw," + whole(L"w", 320, 3840) + L")':h=-2:flags=fast_bilinear"; if (n[L"lace"]) fit = L"yadif," + fit; if (n[L"hdr"]) fit = L"scale=w='min(iw," + whole(L"w", 320, 3840) + L")':h=-2,format=gbrpf32le,tonemap=hable:desat=0,format=yuv420p";
            args = L"-v error" + std::wstring(n[L"quick"] ? L" -probesize 1M -analyzeduration 200000" : L"") + chip + (n[L"copy"] ? L" -noaccurate_seek" : L"") + L" -copyts -start_at_zero" + (t0 < .05 ? L"" : L" -ss " + (n[L"loose"] ? early : std::wstring(at))) + in + L" -map 0:v:0 -map 0:a:" + whole(L"a", 0, 40) + L"? -sn -dn" + (n[L"copy"] ? std::wstring(L" -c:v copy") : L" -vf \"" + fit + L",format=nv12\" -c:v h264_mf -hw_encoding " + (n[L"hard"] ? L"1" : L"0") + L" -rate_control u_vbr -b:v " + whole(L"b", 500, 40000) + L"k -g 60")
                + L" -c:a aac -b:a 192k -ac 2 -af aresample=async=1" + shift + L" -avoid_negative_ts disabled -movflags frag_keyframe+empty_moov+default_base_moof+frag_discont -frag_duration 500000 -f mp4 pipe:1"; }
        else if (still) args = L"-v error -skip_frame " + std::wstring(n[L"sharp"] ? L"default" : L"nokey") + (n[L"sharp"] ? L"" : L" -noaccurate_seek") + L" -threads 2 -copyts -start_at_zero -ss " + at + in + L" -map 0:v:0 -an -sn -frames:v 1 -vf scale=" + whole(L"w", 16, 1920) + L":" + whole(L"h", 16, 1920) + L":flags=fast_bilinear,format=rgba -f rawvideo pipe:1";
        else if (kind == L'a') {   // a song, whole: of the page's folder, or of one its queue has reached
            wchar_t name[1024]; DWORD z = 1024; if (FAILED(UrlUnescapeW(p[4].data(), name, &z, URL_UNESCAPE_AS_UTF8))) name[0] = 0; std::wstring file = name, dir = p[3] == L"own" ? doc->dir : (size_t)_wtoi(p[3].c_str()) < doc->folders.size() ? doc->folders[_wtoi(p[3].c_str())] : L"";
            if (file.empty() || dir.empty() || file.find_first_of(L"\\/:\"") != std::wstring::npos || viewKind(addressOf(inFolder(dir, file))) != L"sound") { wait->Complete(); return false; } args = L"-v error -i " + inQuotes(L"file:" + inFolder(dir, file)) + L" -map 0:a:0 -vn -sn -dn -c:a pcm_s16le -f wav pipe:1"; }
        else return false;
        r = std::make_shared<Run>(); if (exe.empty() || !begin(r, exe, args, still)) r->end = true, r->code = 1; mine[p[1]] = r; if (!still) note("decoder", std::wstring(kind == L'v' ? L"a video" : L"a song") + L" from " + at + L" s, tab " + std::to_wstring(t->id)); }
    else { auto i = mine.find(p[1]); if (i == mine.end()) { wait->Complete(); return false; } r = i->second; }
    ComPtr<ICoreWebView2WebResourceRequestedEventArgs> held = a;
    std::thread([r, held, wait, env, still, hub = s_.hub]() mutable {
        auto b = std::make_shared<std::string>(); int code = 200; { std::unique_lock l(r->m); r->cv.wait(l, [&] { return r->stop || r->end || r->out.size() >= (still ? SIZE_MAX : r->gave ? 256u << 10 : 1u); }); if (r->stop) code = 409; else if (r->out.empty()) { code = r->code && !r->gave ? 500 : 410; *b = r->err.substr(0, 2000); } else { auto k = (std::min)(r->out.size(), still ? r->out.size() : kPiece); *b = r->out.substr(0, k); r->out.erase(0, k); r->gave += k; } } r->cv.notify_all();
        auto* go = new std::function<void()>([held, wait, env, b, code] { ComPtr<IStream> s; if (!b->empty()) s.Attach(SHCreateMemStream((const BYTE*)b->data(), (UINT)b->size())); ComPtr<ICoreWebView2WebResourceResponse> out; if (SUCCEEDED(env->CreateWebResourceResponse(s.Get(), code, code == 200 ? L"OK" : code == 500 ? L"Failed" : L"Done", L"Content-Type: application/octet-stream\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-store", &out))) held->put_Response(out.Get()); wait->Complete(); });
        held.Reset(); wait.Reset(); env.Reset(); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach(); return true;
}
