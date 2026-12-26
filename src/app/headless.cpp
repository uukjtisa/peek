#include <winsock2.h>
#include "app/headless.h"
#include "browser/engine.h"
#include "common/text.h"
#include <WebView2EnvironmentOptions.h>
#include <filesystem>
#include <thread>
#include <ws2tcpip.h>
#include <objbase.h>
#include <shlwapi.h>
#include <wincrypt.h>
namespace fs = std::filesystem;

static void tell(const std::string& s) { DWORD n; HANDLE h = GetStdHandle(STD_ERROR_HANDLE); if (h && h != INVALID_HANDLE_VALUE) WriteFile(h, s.data(), (DWORD)s.size(), &n, nullptr); }
static void answer(const std::string& s) { DWORD n; HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE); if (h && h != INVALID_HANDLE_VALUE) for (size_t i = 0; i < s.size() && WriteFile(h, s.data() + i, (DWORD)(s.size() - i), &n, nullptr) && n;) i += n; }
static std::wstring quote(const std::wstring& a) { std::wstring o = L"\""; size_t back = 0; for (wchar_t c : a) { if (c == L'\\') { back++; o += c; continue; } if (c == L'"') o.append(back + 1, L'\\'); back = 0; o += c; } o.append(back, L'\\'); return o + L"\""; }
static bool is(const std::wstring& a, const wchar_t* name, std::wstring* v = nullptr) { std::wstring n = name; if (a == n) { if (v) v->clear(); return true; } if (!startsWith(a, n + L"=")) return false; if (v) *v = a.substr(n.size() + 1); return true; }

int runHeadless(const std::vector<std::wstring>& args) {
    // A page that asks for the pointer, the keyboard or the front would get the user's real one. From another desktop it can't reach them. If that desktop can't be made, nothing is started.
    HDESK d = CreateDesktopW(L"PeekHeadless", nullptr, nullptr, 0, GENERIC_ALL, nullptr); if (!d) { tell("peek --headless: the hidden desktop couldn't be made, so nothing was started\n"); return 1; }
    std::wstring own, exe(MAX_PATH, 0); exe.resize(GetModuleFileNameW(nullptr, exe.data(), MAX_PATH)); std::wstring cmd = quote(exe) + L" --headless-host"; bool has = false; for (auto& a : args) { if (a == L"--remote-debugging-pipe") { tell("peek --headless: --remote-debugging-pipe isn't supported, use --remote-debugging-port=N\n"); return 2; } has |= is(a, L"--user-data-dir"); cmd += L" " + quote(a); }
    if (!has) { GUID g; wchar_t t[64]; if (FAILED(CoCreateGuid(&g)) || !StringFromGUID2(g, t, 64)) return 1; std::error_code e; own = (fs::temp_directory_path(e) / (L"peek-headless-" + std::wstring(t + 1, 36))).wstring(); cmd += L" " + quote(L"--user-data-dir=" + own); }
    HANDLE job = CreateJobObjectW(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION k{}; k.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &k, sizeof k)) return 1;   // stopping this one stops all of it
    STARTUPINFOW si{ sizeof si }; si.lpDesktop = const_cast<wchar_t*>(L"WinSta0\\PeekHeadless"); si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE); si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE); si.hStdError = GetStdHandle(STD_ERROR_HANDLE); PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) return 1; if (!AssignProcessToJobObject(job, pi.hProcess)) { TerminateProcess(pi.hProcess, 1); return 1; }
    ResumeThread(pi.hThread); WaitForSingleObject(pi.hProcess, INFINITE); DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code); TerminateJobObject(job, 0);
    if (!own.empty()) for (int i = 0; i < 25; i++) { std::error_code e; fs::remove_all(own, e); if (!fs::exists(own, e)) break; Sleep(200); }   // the engine lets go of its files a little later
    return (int)code;
}

// Holding the pointer, played by the page itself: games can be tested, and nothing of it reaches Windows' mouse.
static const wchar_t* const kPointer = L"(()=>{let at=null;const D=Document.prototype,E=Element.prototype,say=(d,t)=>setTimeout(()=>d.dispatchEvent(new Event(t,{bubbles:true})));"
    L"E.requestPointerLock=function requestPointerLock(){const d=this.ownerDocument;if(!this.isConnected){say(d,'pointerlockerror');return Promise.reject(new DOMException('The element is not in the page.','WrongDocumentError'))}at=this;say(d,'pointerlockchange');return Promise.resolve()};"
    L"D.exitPointerLock=function exitPointerLock(){if(at){const d=at.ownerDocument;at=null;say(d,'pointerlockchange')}};Object.defineProperty(D,'pointerLockElement',{configurable:true,enumerable:true,get(){return at&&at.isConnected&&at.ownerDocument==this?at:null}});"
    L"addEventListener('keydown',e=>{if(e.key=='Escape'&&at)document.exitPointerLock()},true);if(self.Keyboard)Keyboard.prototype.lock=()=>Promise.resolve()})()";
static ComPtr<ICoreWebView2Environment> env; static ComPtr<ICoreWebView2Controller> ctl; static ComPtr<ICoreWebView2> view; static int code = 0;
// Says where the tools can reach it, in the words other browsers use: programs that start one wait for this line.
static void sayPort(const std::wstring& data, int port) {
    std::string at; if (!port) { for (int i = 0; i < 100 && at.empty(); i++) { std::string s; if (readFile(data + L"\\EBWebView\\DevToolsActivePort", s)) if (auto n = s.find('\n'); n != std::string::npos && s.size() > n + 1) { auto end = s.find_first_of("\r\n", n + 1); at = "ws://127.0.0.1:" + s.substr(0, s.find_first_of("\r\n")) + s.substr(n + 1, end == std::string::npos ? end : end - n - 1); } if (at.empty()) Sleep(50); } }
    else { WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w)) return; for (int i = 0; i < 100 && at.empty(); i++) { SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((u_short)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); DWORD wait = 2000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&wait, sizeof wait);
        if (!connect(s, (sockaddr*)&a, sizeof a)) { std::string q = "GET /json/version HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nConnection: close\r\n\r\n", got; ::send(s, q.data(), (int)q.size(), 0); char b[4096]; for (int n; got.size() < 65536 && got.find("webSocketDebuggerUrl") == std::string::npos && (n = recv(s, b, sizeof b, 0)) > 0;) got.append(b, n); for (int n; got.size() < 65536 && got.find('}') == std::string::npos && (n = recv(s, b, sizeof b, 0)) > 0;) got.append(b, n); if (auto p = got.find("ws://"); p != std::string::npos) if (auto e = got.find('"', p); e != std::string::npos) at = got.substr(p, e - p); }
        closesocket(s); if (at.empty()) Sleep(50); } }
    if (!at.empty()) tell("\nDevTools listening on " + at + "\n");
}
int headlessHost(const std::vector<std::wstring>& args) {
    std::wstring data, size, picture, flags = L"--no-first-run --mute-audio --disable-features=CalculateNativeWinOcclusion", url = L"about:blank", ext, v; bool shot = false, dom = false, dark = false; int w = 1280, h = 720, port = -1;
    for (auto& a : args) {
        if (is(a, L"--headless")) continue; else if (is(a, L"--user-data-dir", &v)) data = v; else if (is(a, L"--window-size", &v)) { auto x = v.find_first_of(L",x"); if (x != std::wstring::npos) { w = _wtoi(v.c_str()); h = _wtoi(v.c_str() + x + 1); } }
        else if (is(a, L"--screenshot", &v)) { shot = true; picture = v.empty() ? L"screenshot.png" : v; } else if (is(a, L"--remote-debugging-port", &v)) port = _wtoi(v.c_str()); else if (is(a, L"--dump-dom")) dom = true; else if (is(a, L"--force-dark-mode")) dark = true; else if (is(a, L"--load-extension", &v)) ext = v; else if (is(a, L"--disable-features", &v)) flags.insert(flags.size(), L"," + v);
        else if (startsWith(a, L"--")) continue; else url = a; }
    for (auto& a : args) if (startsWith(a, L"--") && !is(a, L"--headless") && !is(a, L"--user-data-dir") && !is(a, L"--window-size") && !is(a, L"--screenshot") && !is(a, L"--dump-dom") && !is(a, L"--force-dark-mode") && !is(a, L"--load-extension") && !is(a, L"--disable-features")) flags += L" " + (a.find(L' ') == std::wstring::npos ? a : quote(a));   // the engine knows the rest
    if (data.empty() || w < 1 || h < 1 || w > 16000 || h > 16000) return 2; { std::error_code e; data = fs::absolute(data, e).wstring(); if (shot) picture = fs::absolute(picture, e).wstring(); if (url.find(L':') == std::wstring::npos && fs::exists(url, e)) url = L"file:///" + fs::absolute(url, e).generic_wstring(); fs::create_directories(data, e); }
    if (FAILED(OleInitialize(nullptr))) return 1; WNDCLASSW c{}; c.lpfnWndProc = [](HWND h, UINT m, WPARAM a, LPARAM b) -> LRESULT { if (m == WM_DESTROY) PostQuitMessage(0); return DefWindowProcW(h, m, a, b); }; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"PeekHeadless"; RegisterClassW(&c);
    HWND win = CreateWindowExW(0, c.lpszClassName, L"Peek", WS_POPUP | WS_CLIPCHILDREN, 0, 0, w, h, nullptr, nullptr, c.hInstance, nullptr); if (!win) return 1; ShowWindow(win, SW_SHOWNA);   // never with the focus: a page that has it may hold the pointer, and Windows then fences in the REAL mouse, also from a desktop nobody sees
    auto fail = [](const char* s) { tell(std::string("peek --headless: ") + s + "\n"); code = 1; PostQuitMessage(1); };
    auto o = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>(); o->put_AdditionalBrowserArguments(flags.c_str()); if (!ext.empty()) o->put_AreBrowserExtensionsEnabled(TRUE);
    auto made = [=](HRESULT, ICoreWebView2Controller* k) {
        if (!k) { fail("the page couldn't be made"); return S_OK; } ctl = k; k->get_CoreWebView2(&view); k->put_Bounds({ 0, 0, w, h });
        if (ComPtr<ICoreWebView2Controller3> c3; SUCCEEDED(ctl.As(&c3))) { c3->put_ShouldDetectMonitorScaleChanges(FALSE); c3->put_RasterizationScale(1); }   // the same picture on every PC
        ComPtr<ICoreWebView2_13> v13; ComPtr<ICoreWebView2Profile> p; if (SUCCEEDED(view.As(&v13)) && SUCCEEDED(v13->get_Profile(&p))) { auto to = data + L"\\Downloads"; CreateDirectoryW(to.c_str(), nullptr); p->put_DefaultDownloadFolderPath(to.c_str()); if (dark) p->put_PreferredColorScheme(COREWEBVIEW2_PREFERRED_COLOR_SCHEME_DARK); }
        view->add_WindowCloseRequested(Callback<ICoreWebView2WindowCloseRequestedEventHandler>([](ICoreWebView2*, IUnknown*) { PostQuitMessage(0); return S_OK; }).Get(), nullptr);
        if (shot || dom) view->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([=](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*) {
            static bool once = false; if (std::exchange(once, true)) return S_OK; static int left = (shot ? 1 : 0) + (dom ? 1 : 0); static auto done = [] { if (!--left) PostQuitMessage(code); };
            if (dom) view->ExecuteScript(L"'<!DOCTYPE html>'+document.documentElement.outerHTML", Callback<ICoreWebView2ExecuteScriptCompletedHandler>([](HRESULT, LPCWSTR r) { Json j; if (r && Json::parse(toUtf8(r), j)) answer(toUtf8(j.text) + "\n"); done(); return S_OK; }).Get());
            if (shot) Engine::cdp(view.Get(), L"", L"Page.captureScreenshot", L"{\"format\":\"png\"}", [=](bool ok, const std::wstring& r) { Json j; if (ok && Json::parse(toUtf8(r), j)) { auto& b = j[L"data"].text; DWORD n = 0; CryptStringToBinaryW(b.c_str(), (DWORD)b.size(), CRYPT_STRING_BASE64, nullptr, &n, nullptr, nullptr); std::string s(n, 0); ok = n && CryptStringToBinaryW(b.c_str(), (DWORD)b.size(), CRYPT_STRING_BASE64, (BYTE*)s.data(), &n, nullptr, nullptr) && writeFile(picture, s); } else ok = false; if (!ok) { tell("peek --headless: the picture couldn't be saved\n"); code = 1; } done(); });
            return S_OK; }).Get(), nullptr);
        ctl->put_IsVisible(TRUE); Engine::cdp(view.Get(), L"", L"Emulation.setFocusEmulationEnabled", L"{\"enabled\":true}"); auto go = [url, data, port] { view->AddScriptToExecuteOnDocumentCreated(kPointer, Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([url, data, port](HRESULT hr, LPCWSTR) { if (FAILED(hr)) { tell("peek --headless: the page couldn't be made safe for the mouse\n"); PostQuitMessage(code = 1); } else { if (port >= 0) std::thread(sayPort, data, port).detach(); if (url != L"about:blank") view->Navigate(url.c_str()); } return S_OK; }).Get()); if (url == L"about:blank") view->ExecuteScript(kPointer, nullptr); }; /* an empty page is there already: loading it again would sweep away what a quick test has begun */ ComPtr<ICoreWebView2Profile7> p7; if (ext.empty() || !p || FAILED(p.As(&p7))) { go(); return S_OK; }
        auto list = std::make_shared<std::vector<std::wstring>>(split(ext, L',')); auto next = std::make_shared<std::function<void()>>(); *next = [=] { if (list->empty()) { go(); return; } std::error_code e; auto at = fs::absolute(list->back(), e).wstring(); list->pop_back(); p7->AddBrowserExtension(at.c_str(), Callback<ICoreWebView2ProfileAddBrowserExtensionCompletedHandler>([=](HRESULT hr, ICoreWebView2BrowserExtension*) { if (FAILED(hr)) tell("peek --headless: an extension couldn't be loaded\n"); (*next)(); return S_OK; }).Get()); }; (*next)(); return S_OK; };
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, data.c_str(), o.Get(), Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([=](HRESULT, ICoreWebView2Environment* e) {
        if (!e) { fail("the engine didn't start"); return S_OK; } env = e; if (ComPtr<ICoreWebView2Environment5> e5; SUCCEEDED(env.As(&e5))) e5->add_BrowserProcessExited(Callback<ICoreWebView2BrowserProcessExitedEventHandler>([](ICoreWebView2Environment*, ICoreWebView2BrowserProcessExitedEventArgs*) { PostQuitMessage(code); return S_OK; }).Get(), nullptr);
        if (FAILED(e->CreateCoreWebView2Controller(win, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(made).Get()))) fail("the page couldn't be made"); return S_OK; }).Get());
    if (FAILED(hr)) { tell("peek --headless: the engine didn't start\n"); return 1; }
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } if (ctl) ctl->Close(); TerminateProcess(GetCurrentProcess(), (UINT)code); return code;
}
