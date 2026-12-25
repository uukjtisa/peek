#include "app/print_box.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/theme.h"
#include <commdlg.h>
#include <shlwapi.h>
#include <thread>
#include <winspool.h>
using Microsoft::WRL::Callback;

static std::wstring test(const wchar_t* n) { wchar_t b[600]; DWORD k = GetEnvironmentVariableW(n, b, 600); return k && k < 600 ? b : L""; }
static const std::wstring kAt = L"https://print.peekfile/";
static std::string bytesIn(IStream* s) { std::string o; char b[65536]; ULONG n = 0; if (!s) return o; s->Seek({}, STREAM_SEEK_SET, nullptr); while (SUCCEEDED(s->Read(b, sizeof b, &n)) && n) o.append(b, n); return o; }
bool PrintBox::plain(ICoreWebView2* v) { ComPtr<ICoreWebView2_16> p; return v && SUCCEEDED(v->QueryInterface(IID_PPV_ARGS(&p))) && SUCCEEDED(p->ShowPrintUI(COREWEBVIEW2_PRINT_DIALOG_KIND_BROWSER)); }

// ---- the window ----
// A window of its own around the page: a new page is put behind the ones that are there, and only its window can be raised.
LRESULT CALLBACK PrintBox::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* b = (PrintBox*)GetWindowLongPtrW(h, GWLP_USERDATA); if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
    if (m == WM_SETFOCUS && b && b->ctl_) { b->ctl_->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); return 0; } if (m == WM_ERASEBKGND) return 1; return DefWindowProcW(h, m, w, l);
}
bool PrintBox::open(const TabRef& t) {
    if (!t || !t->view || !t->win) return false; if (over(t.get())) return true; shut(false); auto env = s_.engineFor(*t).environment(); if (!env) return plain(t->view.Get());
    tab_ = t; in_ = t->win->hwnd(); int mine = ++run_; back_.clear(); ComPtr<IStream> s; CreateStreamOnHGlobal(nullptr, TRUE, &s); std::weak_ptr<Tab> w = t; note("print", L"opens for tab " + std::to_wstring(t->id));
    if (FAILED(t->view->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_JPEG, s.Get(), Callback<ICoreWebView2CapturePreviewCompletedHandler>([this, mine, s, w](HRESULT hr) { auto t = w.lock(); if (mine != run_ || !t || !t->win) return S_OK; if (SUCCEEDED(hr)) back_ = bytesIn(s.Get()); wake(t); return S_OK; }).Get()))) wake(t);   // the page behind it, darkened: two pages can't lie over each other see-through
    return true;
}
void PrintBox::wake(const TabRef& t) {
    static const bool made = [] { WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"PeekPrint"; c.hCursor = LoadCursorW(nullptr, IDC_ARROW); return RegisterClassW(&c) != 0; }(); (void)made;
    host_ = CreateWindowExW(0, L"PeekPrint", L"Print", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 10, 10, in_, nullptr, GetModuleHandleW(nullptr), this); if (!host_) return shut();
    int mine = run_; HWND at = host_; std::weak_ptr<Tab> w = t; auto env = s_.engineFor(*t).environment();
    s_.engineFor(*t).createView(at, [this, mine, w, env](HRESULT hr, ICoreWebView2Controller* c) {
        auto t = w.lock(); if (mine != run_ || !t || !t->win) { if (c) c->Close(); return; } if (FAILED(hr) || !c) { logLine(Level::Warn, "print", L"the print window couldn't be made"); shut(); if (t->view) plain(t->view.Get()); return; }
        ctl_ = c; c->get_CoreWebView2(&view_); auto* v = view_.Get(); ComPtr<ICoreWebView2Controller2> c2; if (SUCCEEDED(ctl_.As(&c2))) c2->put_DefaultBackgroundColor(theme().dark ? COREWEBVIEW2_COLOR{ 255, 15, 15, 14 } : COREWEBVIEW2_COLOR{ 255, 228, 225, 216 });
        ComPtr<ICoreWebView2Settings> s; v->get_Settings(&s); s->put_AreDefaultContextMenusEnabled(FALSE); s->put_IsStatusBarEnabled(FALSE); s->put_IsZoomControlEnabled(FALSE); s->put_AreDefaultScriptDialogsEnabled(FALSE);
        ComPtr<ICoreWebView2Settings3> s3; if (SUCCEEDED(s.As(&s3))) s3->put_AreBrowserAcceleratorKeysEnabled(FALSE); ComPtr<ICoreWebView2Settings4> s4; if (SUCCEEDED(s.As(&s4))) { s4->put_IsPasswordAutosaveEnabled(FALSE); s4->put_IsGeneralAutofillEnabled(FALSE); }
        for (auto f : { L"https://print.peekfile/*", L"https://lib.peekfile/*" }) v->AddWebResourceRequestedFilter(f, COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
        v->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>([this, env](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* a) { serve(a, env); return S_OK; }).Get(), nullptr);
        v->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) { CoText u; a->get_Uri(&u); if (u.str() != kAt) a->put_Cancel(TRUE); return S_OK; }).Get(), nullptr);   // it never shows anything but itself
        v->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>([](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* a) { a->put_Handled(TRUE); return S_OK; }).Get(), nullptr);
        v->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) { CoText u, x; a->get_Source(&u); a->get_WebMessageAsJson(&x); Json m; if (u.str() == kAt && Json::parse(toUtf8(x.str()), m)) heard(m); return S_OK; }).Get(), nullptr);
        v->Navigate(kAt.c_str()); c->put_IsVisible(TRUE); place(t->win); c->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); }, t->secret && !t->room);
}
void PrintBox::place(const Window* w) {
    if (!ctl_) return; auto t = tab_.lock(); if (!t || !t->win) return shut(false); if (w != t->win) return; if (t->win->hwnd() != in_) return shut(false);   // the tab went to another window
    const bool on = t->win->shows(t); if (on) { RECT r = t->win->viewRect(t); SetWindowPos(host_, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW); ctl_->put_Bounds({ 0, 0, r.right - r.left, r.bottom - r.top }); } else ShowWindow(host_, SW_HIDE); ctl_->put_IsVisible(on);
}
void PrintBox::shut(bool focus) {
    run_++; auto t = tab_.lock(); tab_.reset(); back_.clear(); doc_.clear(); view_.Reset(); HWND h = std::exchange(host_, nullptr); if (h) ShowWindow(h, SW_HIDE); auto c = std::move(ctl_); ctl_.Reset(); auto end = [c, h] { if (c) c->Close(); if (h && IsWindow(h)) DestroyWindow(h); }; if (c) c->put_IsVisible(FALSE); if (s_.last) s_.last->after(0, end); else end(); if (focus && t && t->win && t == t->win->current()) t->win->focusPage();
}
void PrintBox::gone(const Tab* t) { if (over(t)) shut(false); }
void PrintBox::serve(ICoreWebView2WebResourceRequestedEventArgs* a, ICoreWebView2Environment* env) {
    ComPtr<ICoreWebView2WebResourceRequest> r; a->get_Request(&r); CoText u; if (!r) return; r->get_Uri(&u); auto url = u.str(); if (startsWith(url, L"https://lib.peekfile/")) { s_.viewer.library(nullptr, a, env, url.substr(21)); return; }
    std::string body; std::wstring type = L"text/html; charset=utf-8"; auto t = tab_.lock(); if (!t || !env) return; if (startsWith(url, kAt + L"back")) { body = back_; type = L"image/jpeg"; } else if (startsWith(url, kAt + L"doc")) { body = doc_; type = L"application/pdf"; } else body = s_.viewer.printPage(t->title.empty() ? shortAddress(t->url) : t->title);
    ComPtr<IStream> m; m.Attach(SHCreateMemStream((const BYTE*)body.data(), (UINT)body.size())); ComPtr<ICoreWebView2WebResourceResponse> out; if (SUCCEEDED(env->CreateWebResourceResponse(m.Get(), body.empty() ? 404 : 200, body.empty() ? L"Not found" : L"OK", (L"Content-Type: " + type + L"\r\nCache-Control: no-store").c_str(), &out))) a->put_Response(out.Get());
}
void PrintBox::heard(const Json& m) {
    auto t = tab_.lock(); if (!t || !t->view || !view_) return; auto& what = m[L"act"].text; int mine = run_; auto tell = [this, mine](const std::wstring& j) { if (mine == run_ && view_) view_->PostWebMessageAsJson(j.c_str()); };
    if (what == L"print-shut") shut(); else if (what == L"print-plain") { auto v = t->view; shut(); plain(v.Get()); } else if (what == L"printers") printers(tell); else if (what == L"tell") { if (t->win) t->win->say(m[L"text"].text.substr(0, 200)); }
    else if (what == L"pref") { if (m[L"k"].text == L"print") s_.viewer.pref(L"print", m[L"v"].text); } else if (what == L"print-go") go(t, t->view.Get(), m[L"o"], tell);
    else if (what == L"print-doc") {   // the page as it would be printed, as a PDF. Every change of paper, direction or margins makes a new one
        auto n = std::to_wstring((int)m[L"n"].number); ComPtr<ICoreWebView2_16> v; auto set = settings(*t, m[L"o"], true); auto no = L"{\"view\":\"doc\",\"ok\":false,\"n\":" + n + L"}"; if (!set || FAILED(t->view.As(&v)) || FAILED(v->PrintToPdfStream(set.Get(), Callback<ICoreWebView2PrintToPdfStreamCompletedHandler>([this, tell, n, no, mine](HRESULT hr, IStream* s) { if (mine != run_) return S_OK; auto b = SUCCEEDED(hr) ? bytesIn(s) : ""; if (b.empty()) { tell(no); return S_OK; } doc_ = std::move(b); tell(L"{\"view\":\"doc\",\"ok\":true,\"n\":" + n + L",\"at\":" + std::to_wstring(++docs_) + L"}"); return S_OK; }).Get()))) tell(no); }
}

// ---- paper ----
ComPtr<ICoreWebView2PrintSettings> PrintBox::settings(const Tab& t, const Json& o, bool preview) const {
    ComPtr<ICoreWebView2PrintSettings> s; ComPtr<ICoreWebView2Environment6> e; auto* env = s_.engineFor(t).environment(); if (!env || FAILED(env->QueryInterface(IID_PPV_ARGS(&e))) || FAILED(e->CreatePrintSettings(&s))) return nullptr;
    auto in = [](double v, double a, double b, double other) { return v >= a && v <= b ? v : other; }; double w = in(o[L"w"].number, 2, 60, 8.27), h = in(o[L"h"].number, 2, 60, 11.69), m = in(o[L"margin"].number, 0, 3, .4);
    s->put_Orientation(o[L"land"].flag ? COREWEBVIEW2_PRINT_ORIENTATION_LANDSCAPE : COREWEBVIEW2_PRINT_ORIENTATION_PORTRAIT); s->put_PageWidth(w); s->put_PageHeight(h); s->put_ScaleFactor(in(o[L"scale"].number, .1, 2, 1)); s->put_MarginTop(m); s->put_MarginBottom(m); s->put_MarginLeft(m); s->put_MarginRight(m); s->put_ShouldPrintBackgrounds(o[L"back"].flag); s->put_ShouldPrintHeaderAndFooter(o[L"head"].flag); if (o[L"head"].flag) { s->put_HeaderTitle(o[L"name"].text.substr(0, 300).c_str()); s->put_FooterUri(t.url.substr(0, 1000).c_str()); }
    ComPtr<ICoreWebView2PrintSettings2> p; if (preview || FAILED(s.As(&p))) return s; int per = (int)o[L"per"].number; if (per == 2 || per == 4) p->put_PagesPerSide(per); if (auto& r = o[L"ranges"].text; !r.empty()) p->put_PageRanges(r.c_str());
    p->put_ColorMode(o[L"color"].flag ? COREWEBVIEW2_PRINT_COLOR_MODE_COLOR : COREWEBVIEW2_PRINT_COLOR_MODE_GRAYSCALE); if (o[L"save"].flag) return s;
    p->put_PrinterName(o[L"printer"].text.c_str()); p->put_Copies((int)in(o[L"copies"].number, 1, 99, 1)); p->put_Collation(COREWEBVIEW2_PRINT_COLLATION_COLLATED); p->put_Duplex(o[L"duplex"].number == 1 ? (o[L"land"].flag ? COREWEBVIEW2_PRINT_DUPLEX_TWO_SIDED_SHORT_EDGE : COREWEBVIEW2_PRINT_DUPLEX_TWO_SIDED_LONG_EDGE) : COREWEBVIEW2_PRINT_DUPLEX_ONE_SIDED); p->put_MediaSize(COREWEBVIEW2_PRINT_MEDIA_SIZE_CUSTOM); return s;
}
void PrintBox::go(const TabRef& t, ICoreWebView2* v, const Json& o, std::function<void(const std::wstring&)> tell) {
    auto said = [tell](bool ok, const std::wstring& why, const std::wstring& name = L"") { tell(L"{\"view\":\"printed\",\"ok\":" + std::wstring(ok ? L"true" : L"false") + L",\"save\":" + (name.empty() ? L"false" : L"true") + L",\"why\":" + jsonQuote(why) + L",\"name\":" + jsonQuote(name) + L"}"); }; auto set = settings(*t, o, false); if (!set || !t->win) return said(false, L"");
    if (o[L"save"].flag) {
        auto name = trim(o[L"name"].text).substr(0, 120); for (auto& c : name) if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) c = L'-'; if (name.empty()) name = L"Page"; if (lower(name).ends_with(L".pdf")) name.resize(name.size() - 4); wchar_t f[1024]{}; wcsncpy_s(f, (name + L".pdf").c_str(), _TRUNCATE); auto dir = t->doc && !t->doc->dir.empty() ? t->doc->dir : s_.downloadFolder();
        OPENFILENAMEW x{ sizeof x }; x.hwndOwner = t->win->hwnd(); x.lpstrFile = f; x.nMaxFile = 1024; x.lpstrFilter = L"PDF\0*.pdf\0"; x.lpstrDefExt = L"pdf"; x.lpstrInitialDir = dir.c_str(); x.lpstrTitle = L"Save as PDF"; x.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_HIDEREADONLY; std::wstring path; std::weak_ptr<Tab> w = t; if (auto to = test(L"PEEK_TEST_SAVE"); !to.empty()) path = to; else if (GetSaveFileNameW(&x)) path = f; if (path.empty()) return said(false, L"cancelled"); if (!w.lock()) return;
        ComPtr<ICoreWebView2_7> p; if (FAILED(v->QueryInterface(IID_PPV_ARGS(&p))) || FAILED(p->PrintToPdf(path.c_str(), set.Get(), Callback<ICoreWebView2PrintToPdfCompletedHandler>([said, path](HRESULT hr, BOOL ok) { note("print", SUCCEEDED(hr) && ok ? L"saved as a PDF" : L"couldn't be saved as a PDF"); said(SUCCEEDED(hr) && ok, L"It couldn\u2019t be saved.", path.substr(path.find_last_of(L'\\') + 1)); return S_OK; }).Get()))) said(false, L"It couldn\u2019t be saved."); return; }
    ComPtr<ICoreWebView2_16> p; if (FAILED(v->QueryInterface(IID_PPV_ARGS(&p))) || FAILED(p->Print(set.Get(), Callback<ICoreWebView2PrintCompletedHandler>([said](HRESULT hr, COREWEBVIEW2_PRINT_STATUS s) { bool ok = SUCCEEDED(hr) && s == COREWEBVIEW2_PRINT_STATUS_SUCCEEDED; note("print", ok ? L"sent to the printer" : L"the printer didn't take it"); said(ok, s == COREWEBVIEW2_PRINT_STATUS_PRINTER_UNAVAILABLE ? L"That printer can\u2019t be reached. Is it on?" : L"The printer didn\u2019t take it."); return S_OK; }).Get()))) said(false, L"The printer didn\u2019t take it.");
}
void PrintBox::printers(std::function<void(const std::wstring&)> tell) const {
    std::thread([tell, hub = s_.hub] {
        DWORD need = 0, n = 0; EnumPrintersW(PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS, nullptr, 2, nullptr, 0, &need, &n); std::vector<BYTE> b(need + 16); wchar_t def[512]{}; DWORD z = 512; GetDefaultPrinterW(def, &z); std::wstring j = L"{\"view\":\"printers\",\"list\":["; bool first = true;
        if (need && EnumPrintersW(PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS, nullptr, 2, b.data(), need, &need, &n)) for (DWORD i = 0; i < n; i++) {
            auto& p = ((PRINTER_INFO_2W*)b.data())[i]; std::wstring name = p.pPrinterName ? p.pPrinterName : L""; if (name.empty() || name == L"Microsoft Print to PDF") continue;   // Peek saves PDFs itself
            const bool off = (p.Attributes & PRINTER_ATTRIBUTE_WORK_OFFLINE) || (p.Status & (PRINTER_STATUS_OFFLINE | PRINTER_STATUS_NOT_AVAILABLE)); auto info = off ? L"Not reachable" : p.Status & PRINTER_STATUS_PAPER_OUT ? L"Out of paper" : p.Status & PRINTER_STATUS_PAPER_JAM ? L"Paper is stuck" : p.Status & PRINTER_STATUS_DOOR_OPEN ? L"Its door is open" : p.Status & PRINTER_STATUS_NO_TONER ? L"Out of toner" : p.Status & (PRINTER_STATUS_ERROR | PRINTER_STATUS_USER_INTERVENTION) ? L"Needs your help" : p.cJobs ? L"Printing" : L"Ready";
            j += (first ? L"" : L",") + std::wstring(L"{\"name\":") + jsonQuote(name) + L",\"info\":" + jsonQuote(info) + L",\"off\":" + (off ? L"true" : L"false") + L",\"def\":" + (name == def ? L"true" : L"false") + L"}"; first = false; }
        wchar_t s[8]{}; GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IPAPERSIZE, s, 8); int k = _wtoi(s); j += L"],\"paper\":\"" + std::wstring(k == 1 ? L"Letter" : k == 5 ? L"Legal" : k == 8 ? L"A3" : L"A4") + L"\"}";
        auto* go = new std::function<void()>([tell, j] { tell(j); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach();
}
