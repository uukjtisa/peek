#include "browser/engine.h"
#include "WebView2EnvironmentOptions.h"

void Engine::start(const std::wstring& profile, const std::wstring& clickless, std::function<void(HRESULT)> ready) {
    auto o = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
    // process-per-site: many tabs of one site (every local mock) share a process. Sites stay apart.
    std::wstring args = L"--process-per-site --disk-cache-size=268435456";
    if (!clickless.empty()) args += L" --allowlisted-extension-id=" + clickless;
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
