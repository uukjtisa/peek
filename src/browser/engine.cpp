#include "browser/engine.h"
#include "WebView2EnvironmentOptions.h"
#include <algorithm>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

void Engine::start(const std::wstring& profile, const std::wstring& clickless, std::function<void(HRESULT)> ready, bool split) {
    auto o = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
    // process-per-site: many tabs of one site (every local mock) share a process. Sites stay apart.
    std::wstring args = L"--process-per-site --disk-cache-size=268435456";
    if (!clickless.empty()) args += L" --allowlisted-extension-id=" + clickless;
    // Measured on three fast servers: one connection 12 MB/s, several 1 to 11. Where a server slows each connection down, three took 20 s instead of 50. So it is the user's choice.
    args += split ? L" --enable-features=ParallelDownloading" : L" --disable-features=ParallelDownloading";
    o->put_AdditionalBrowserArguments(args.c_str());
    o->put_AreBrowserExtensionsEnabled(TRUE);
    o->put_ScrollBarStyle(COREWEBVIEW2_SCROLLBAR_STYLE_FLUENT_OVERLAY);   // thin, rounded, over the page. A site with its own keeps it.
    // peek:// is for Peek's own pages. No site may load anything from it.
    auto own = Microsoft::WRL::Make<CoreWebView2CustomSchemeRegistration>(L"peek"); own->put_TreatAsSecure(TRUE); own->put_HasAuthorityComponent(TRUE);
    ICoreWebView2CustomSchemeRegistration* schemes[] = { own.Get() }; o->SetCustomSchemeRegistrations(1, schemes);
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, profile.c_str(), o.Get(),
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([this, ready](HRESULT h, ICoreWebView2Environment* e) { env_ = e; ready(e ? S_OK : h); return S_OK; }).Get());
    if (FAILED(hr)) ready(hr);
}
void Engine::ahead(const std::wstring& data) {
    if (wchar_t t[4]; GetEnvironmentVariableW(L"PEEK_TEST_NO_AHEAD", t, 4)) return;
    // Eight at a time, in any order. One sweep in the order they lie on the disk reads them a quarter faster by itself, but made real starts a second slower: the engine then waits its turn.
    std::thread([data] {
        auto files = std::make_shared<std::vector<std::wstring>>(); auto take = [&](const std::wstring& dir) { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileExW((dir + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH); if (h == INVALID_HANDLE_VALUE) return; do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !f.nFileSizeHigh && f.nFileSizeLow && f.nFileSizeLow < 6 << 20) files->push_back(dir + L"\\" + f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); };
        for (auto n : { L"\\history.txt", L"\\bookmarks.json" }) files->push_back(data + n);   // Peek's own, read right after the window shows
        const auto web = data + L"\\Profile\\EBWebView", d = web + L"\\Default\\"; take(web); take(d.substr(0, d.size() - 1)); for (auto n : { L"Local Storage\\leveldb", L"Session Storage", L"Extension State", L"Extension Rules", L"Extension Scripts", L"Local Extension Settings", L"Service Worker\\Database", L"GPUCache", L"DawnWebGPUCache", L"DawnGraphiteCache", L"shared_proto_db", L"shared_proto_db\\metadata", L"Sync Data\\LevelDB" }) take(d + n);
        std::erase_if(*files, [](auto& f) { return f.find(L"Cookies") != std::wstring::npos || f.find(L"lock") != std::wstring::npos || f.find(L"LOCK") != std::wstring::npos; });   // these are opened for one reader only: never in the engine's way
        auto at = std::make_shared<std::atomic<size_t>>(0); for (int i = 0; i < 8; i++) std::thread([files, at] {
            std::vector<char> b(256 << 10); for (size_t k; (k = (*at)++) < files->size();) { HANDLE h = CreateFileW((*files)[k].c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr); if (h == INVALID_HANDLE_VALUE) continue; DWORD n = 0; while (ReadFile(h, b.data(), (DWORD)b.size(), &n, nullptr) && n) {} CloseHandle(h); } }).detach();
    }).detach();
}
void Engine::early() {
    if (!env_ || early_) return; early_ = 1;   // a real window, out of sight: made under HWND_MESSAGE the page says it is ready and is never drawn, also after it has moved
    if (!porch_) porch_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"Static", L"", WS_POPUP, -4000, 0, 800, 600, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (FAILED(env_->CreateCoreWebView2Controller(porch_, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([this](HRESULT h, ICoreWebView2Controller* c) {
        if (waits_) { early_ = 0; auto f = std::move(waits_); waits_ = {}; f(h, c); } else if (FAILED(h) || !c) early_ = 0; else { first_ = c; early_ = 2; } return S_OK; }).Get()))) early_ = 0;
}
void Engine::createView(HWND parent, std::function<void(HRESULT, ICoreWebView2Controller*)> done, bool secret) {
    if (!env_) { done(E_FAIL, nullptr); return; }
    if (secret) {   // never falls back to the normal profile: a private tab that isn't private is worse than none
        ComPtr<ICoreWebView2Environment10> e; ComPtr<ICoreWebView2ControllerOptions> o; HRESULT hr = env_.As(&e); if (SUCCEEDED(hr)) hr = e->CreateCoreWebView2ControllerOptions(&o); if (SUCCEEDED(hr)) hr = o->put_IsInPrivateModeEnabled(TRUE);
        if (SUCCEEDED(hr)) hr = e->CreateCoreWebView2ControllerWithOptions(parent, o.Get(), Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([done](HRESULT h, ICoreWebView2Controller* c) { done(h, c); return S_OK; }).Get()); if (FAILED(hr)) done(hr, nullptr); return; }
    if (early_ == 1 && !waits_) { waits_ = std::move(done); return; } if (early_ == 2) { early_ = 0; auto c = std::move(first_); first_.Reset(); done(S_OK, c.Get()); return; }   // whoever gets it gives it a window
    HRESULT hr = env_->CreateCoreWebView2Controller(parent, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([done](HRESULT h, ICoreWebView2Controller* c) { done(h, c); return S_OK; }).Get());
    if (FAILED(hr)) done(hr, nullptr);
}
void Engine::cdp(ICoreWebView2* v, const std::wstring& session, const wchar_t* method, const std::wstring& params, std::function<void(bool, const std::wstring&)> done) {
    ComPtr<ICoreWebView2_11> v11;
    if (!v || FAILED(v->QueryInterface(IID_PPV_ARGS(&v11)))) { if (done) done(false, L""); return; }
    v11->CallDevToolsProtocolMethodForSession(session.c_str(), method, params.c_str(),
        Callback<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>([done](HRESULT h, LPCWSTR j) { if (done) done(SUCCEEDED(h), j ? j : L""); return S_OK; }).Get());
}
