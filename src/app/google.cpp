#include "app/google.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "net/http.h"
#include "ui/face.h"
#include <algorithm>
#include <shlwapi.h>
#include <thread>
#include <wincrypt.h>

namespace {
struct App { const wchar_t *name, *url, *icon; };
const App kApps[] = {
    { L"Gmail", L"https://mail.google.com/", L"https://ssl.gstatic.com/ui/v1/icons/mail/rfr/gmail.ico" }, { L"Drive", L"https://drive.google.com/", L"https://ssl.gstatic.com/images/branding/product/2x/drive_2020q4_48dp.png" }, { L"Classroom", L"https://classroom.google.com/", L"https://ssl.gstatic.com/classroom/favicon.png" },
    { L"Calendar", L"https://calendar.google.com/", L"https://ssl.gstatic.com/calendar/images/dynamiclogo_2020q4/calendar_31_2x.png" }, { L"Docs", L"https://docs.google.com/document/", L"https://ssl.gstatic.com/docs/documents/images/kix-favicon-2023q4.ico" }, { L"Sheets", L"https://docs.google.com/spreadsheets/", L"https://ssl.gstatic.com/docs/spreadsheets/spreadsheets_2023q4.ico" },
    { L"Slides", L"https://docs.google.com/presentation/", L"https://ssl.gstatic.com/docs/presentations/images/favicon-2023q4.ico" }, { L"Meet", L"https://meet.google.com/", L"https://t1.gstatic.com/faviconV2?client=SOCIAL&type=FAVICON&fallback_opts=TYPE,SIZE,URL&url=http://meet.google.com&size=64" }, { L"YouTube", L"https://www.youtube.com/", L"https://t1.gstatic.com/faviconV2?client=SOCIAL&type=FAVICON&fallback_opts=TYPE,SIZE,URL&url=http://www.youtube.com&size=64" },
    { L"Maps", L"https://www.google.com/maps", L"https://t1.gstatic.com/faviconV2?client=SOCIAL&type=FAVICON&fallback_opts=TYPE,SIZE,URL&url=http://maps.google.com&size=64" }, { L"Photos", L"https://photos.google.com/", L"https://t1.gstatic.com/faviconV2?client=SOCIAL&type=FAVICON&fallback_opts=TYPE,SIZE,URL&url=http://photos.google.com&size=64" }, { L"Keep", L"https://keep.google.com/", L"https://ssl.gstatic.com/keep/keep_2023q4.ico" } };
const wchar_t* const kLanguages[][2] = { { L"en", L"English" }, { L"fil", L"Filipino" }, { L"es", L"Spanish" }, { L"ja", L"Japanese" }, { L"ko", L"Korean" }, { L"zh-CN", L"Chinese" }, { L"fr", L"French" }, { L"de", L"German" }, { L"it", L"Italian" }, { L"pt", L"Portuguese" }, { L"id", L"Indonesian" }, { L"vi", L"Vietnamese" }, { L"th", L"Thai" }, { L"hi", L"Hindi" }, { L"ar", L"Arabic" }, { L"ru", L"Russian" }, { L"nl", L"Dutch" }, { L"pl", L"Polish" }, { L"tr", L"Turkish" }, { L"uk", L"Ukrainian" }, { L"sv", L"Swedish" }, { L"ms", L"Malay" }, { L"bn", L"Bengali" } };   // a choice is kept by its place here, so new ones go at the end; the page shows them by name
constexpr int kLanguageCount = (int)std::size(kLanguages);
std::wstring percent(const std::wstring& s) { std::wstring o; for (unsigned char c : toUtf8(s)) if (isalnum(c) || strchr("-_.~", c)) o += (wchar_t)c; else { wchar_t b[4]; swprintf_s(b, L"%%%02X", c); o += b; } return o; }
std::wstring keyOf(const std::wstring& name) { return L"https://" + lower(name) + L".apps.peek.invalid/"; }   // three of them share an address, and icons are kept by address
std::string plain(const std::wstring& b64) { DWORD n = 0; if (!CryptStringToBinaryW(b64.c_str(), (DWORD)b64.size(), CRYPT_STRING_BASE64, nullptr, &n, nullptr, nullptr)) return ""; std::string o(n, 0); CryptStringToBinaryW(b64.c_str(), (DWORD)b64.size(), CRYPT_STRING_BASE64, (BYTE*)o.data(), &n, nullptr, nullptr); o.resize(n); return o; }
int windowsLanguage() { static const int at = [] { wchar_t n[LOCALE_NAME_MAX_LENGTH]{}; if (!LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), n, LOCALE_NAME_MAX_LENGTH, 0)) return 0; std::wstring is = n; is = is.substr(0, is.find(L'-')); for (int i = 0; i < kLanguageCount; i++) { std::wstring l = kLanguages[i][0]; if (l.substr(0, l.find(L'-')) == is) return i; } return 0; }(); return at; }
int languageAt(const Shared& s) { auto i = s.store.number.find(L"tolang"); return i == s.store.number.end() ? windowsLanguage() : std::clamp(i->second, 0, kLanguageCount - 1); }
bool isOn(const Shared& s, const wchar_t* k) { auto i = s.store.number.find(k); return i != s.store.number.end() && i->second == 1; }
ICoreWebView2* someView(Shared& s) { for (auto& w : s.windows) if (auto* v = w->anyView()) return v; return nullptr; }
}

void Google::check() {
    if (wchar_t t[4]; GetEnvironmentVariableW(L"PEEK_TEST_GOOGLE", t, 4)) { if (!on_) { on_ = true; fetchIcons(); s_.googleChanged(); } return; }
    ICoreWebView2* v = someView(s_); ComPtr<ICoreWebView2_2> v2; ComPtr<ICoreWebView2CookieManager> m; if (!v || FAILED(v->QueryInterface(IID_PPV_ARGS(&v2))) || FAILED(v2->get_CookieManager(&m))) return;
    m->GetCookies(L"https://accounts.google.com/", Callback<ICoreWebView2GetCookiesCompletedHandler>([this, m](HRESULT, ICoreWebView2CookieList* l) {
        UINT n = 0; bool in = false; if (l) l->get_Count(&n); for (UINT i = 0; i < n && !in; i++) { ComPtr<ICoreWebView2Cookie> c; CoText k; if (SUCCEEDED(l->GetValueAtIndex(i, &c)) && SUCCEEDED(c->get_Name(&k))) in = k.str() == L"__Secure-1PSID" || k.str() == L"SID"; }
        if (in != on_) { on_ = in; note("google", in ? L"signed in" : L"signed out"); if (in) fetchIcons(); s_.googleChanged(); } return S_OK; }).Get());
}
void Google::fetchIcons() {
    if (icons_) return; icons_ = true; std::vector<std::pair<std::wstring, std::wstring>> want; for (auto& a : kApps) if (s_.icons.png(keyOf(a.name)).empty()) want.push_back({ keyOf(a.name), a.icon }); if (want.empty()) return;
    std::thread([this, want, to = s_.hub] { for (auto& [key, url] : want) { auto a = webCall("GET", url, {}, "", 1 << 20); if (a.status != 200 || a.body.empty()) continue;
        auto* go = new std::function<void()>([this, key = key, b = std::move(a.body)] { auto p = loadPicture(std::vector<BYTE>(b.begin(), b.end()), 64); auto s = pngOf(p); if (!s.empty()) s_.icons.keep(key, std::vector<BYTE>(s.begin(), s.end())); }); if (!PostMessageW(to, kLater, 0, (LPARAM)go)) { delete go; return; } }
        auto* end = new std::function<void()>([this] { s_.tellHome(); }); if (!PostMessageW(to, kLater, 0, (LPARAM)end)) delete end; }).detach();
}
std::wstring Google::json() const {
    if (!on_ || isOn(s_, L"noapps")) return L"null"; auto* p = s_.mine(); std::wstring j = L"{\"who\":" + jsonQuote(p ? p->name : L"Guest") + L",\"apps\":["; for (auto& a : kApps) j += (&a == kApps ? L"[" : L",[") + jsonQuote(a.name) + L"," + jsonQuote(a.url) + L"," + jsonQuote(keyOf(a.name)) + L"]"; return j + L"]}";
}
std::wstring Google::settings() const {
    auto yes = [](bool b) { return b ? L"true" : L"false"; }; std::wstring j = std::wstring(L"{\"on\":") + yes(on_) + L",\"suggest\":" + yes(isOn(s_, L"suggest")) + L",\"apps\":" + yes(!isOn(s_, L"noapps")) + L",\"lang\":" + std::to_wstring(languageAt(s_)) + L",\"langs\":["; std::vector<std::pair<std::wstring, int>> by; for (int i = 0; i < kLanguageCount; i++) by.push_back({ kLanguages[i][1], i }); std::sort(by.begin(), by.end()); for (auto& [name, i] : by) j += (&name == &by[0].first ? L"[" : L",[") + std::to_wstring(i) + L"," + jsonQuote(name) + L"]"; return j + L"]}";
}
void Google::asked(const std::wstring& what, const std::wstring& id) {
    auto& n = s_.store.number; if (what == L"suggest") n[L"suggest"] = n[L"suggest"] == 1 ? 0 : 1; else if (what == L"apps") { n[L"noapps"] = n[L"noapps"] == 1 ? 0 : 1; s_.tellHome(); } else if (what == L"lang") n[L"tolang"] = std::clamp(_wtoi(id.c_str()), 0, kLanguageCount - 1);
    else if (what == L"signin") { s_.openUrl(L"https://accounts.google.com/", false); return; } s_.store.saveNumbers();
}

// ---- translate ----
std::wstring Google::language() const { return kLanguages[languageAt(s_)][1]; }
bool Google::canTranslate(const std::wstring& u) const {
    if (!on_ || !startsWith(u, L"http") || isLocalSite(u)) return false; auto h = hostOf(u); h = h.substr(0, h.find(L':'));
    return h.find(L'.') != std::wstring::npos && h.find_first_not_of(L"0123456789.") != std::wstring::npos && !(h.size() > 15 && h.compare(h.size() - 15, 15, L".translate.goog") == 0) && h != L"translate.google.com";
}
std::wstring Google::translatePage(const std::wstring& u) const { return std::wstring(L"https://translate.google.com/translate?sl=auto&tl=") + kLanguages[languageAt(s_)][0] + L"&u=" + percent(u); }
std::wstring Google::translateText(const std::wstring& t) const { return std::wstring(L"https://translate.google.com/?sl=auto&op=translate&tl=") + kLanguages[languageAt(s_)][0] + L"&text=" + percent(t.substr(0, 3000)); }

// ---- lens ----
void Google::lensFailed() { if (s_.last) s_.last->say(L"That picture can't be read. Try Search part of the page, in the menu."); }
void Google::lens(const Picture& p) {
    auto png = pngOf(fitPicture(p, 1000)); ComPtr<ICoreWebView2Environment2> e; if (png.empty() || !s_.last || !engineReadyFor(e)) { lensFailed(); return; }
    const std::string cut = "----PeekPicture7d1f"; std::string body = "--" + cut + "\r\nContent-Disposition: form-data; name=\"encoded_image\"; filename=\"picture.png\"\r\nContent-Type: image/png\r\n\r\n" + png + "\r\n--" + cut + "--\r\n";
    ComPtr<IStream> s; s.Attach(SHCreateMemStream((const BYTE*)body.data(), (UINT)body.size())); ComPtr<ICoreWebView2WebResourceRequest> r;
    if (!s || FAILED(e->CreateWebResourceRequest(L"https://lens.google.com/v3/upload", L"POST", s.Get(), toWide("Content-Type: multipart/form-data; boundary=" + cut).c_str(), &r))) { lensFailed(); return; }
    auto t = s_.last->addTab(L"https://lens.google.com/", L"Google Lens", true); auto go = [t, r] { ComPtr<ICoreWebView2_2> v; if (t->view && SUCCEEDED(t->view.As(&v))) v->NavigateWithWebResourceRequest(r.Get()); }; if (t->view) go(); else t->onView.push_back(go);
}
bool Google::engineReadyFor(ComPtr<ICoreWebView2Environment2>& e) const { return s_.engine.environment() && SUCCEEDED(s_.engine.environment()->QueryInterface(IID_PPV_ARGS(&e))); }
void Google::pictureOf(const std::shared_ptr<Tab>& t, const std::wstring& u, std::function<void(const std::string&)> done) {
    if (startsWith(u, L"data:")) { size_t c = u.find(L','); done(c == std::wstring::npos || u.substr(0, c).find(L";base64") == std::wstring::npos ? std::string() : plain(u.substr(c + 1))); return; }
    // The engine already has the picture: asking the site again could give another one, or none.
    ComPtr<ICoreWebView2> v = t->view; if (!v) { done({}); return; }
    Engine::cdp(v.Get(), L"", L"Page.enable", L"{}", [=](bool, const std::wstring&) { Engine::cdp(v.Get(), L"", L"Page.getFrameTree", L"{}", [=](bool ok, const std::wstring& j) {
        Json f; if (!ok || !Json::parse(toUtf8(j), f)) { done({}); return; } auto& id = f[L"frameTree"][L"frame"][L"id"].text;
        Engine::cdp(v.Get(), L"", L"Page.getResourceContent", L"{\"frameId\":" + jsonQuote(id) + L",\"url\":" + jsonQuote(u) + L"}", [=](bool got, const std::wstring& r) { Engine::cdp(v.Get(), L"", L"Page.disable", L"{}"); Json k; done(got && Json::parse(toUtf8(r), k) && k[L"base64Encoded"].flag ? plain(k[L"content"].text) : std::string()); }); }); });
}
void Google::lensOf(const std::shared_ptr<Tab>& t, const std::wstring& u) {
    pictureOf(t, u, [this, u](const std::string& b) { auto p = b.empty() ? nullptr : loadImage(std::vector<BYTE>(b.begin(), b.end())); if (p) { lens(p); return; } if (!startsWith(u, L"http") || isLocalSite(u)) lensFailed(); else s_.openUrl(L"https://lens.google.com/uploadbyurl?url=" + percent(u), false); });
}

// ---- suggestions ----
bool Google::suggests() const { return on_ && !s_.guest() && isOn(s_, L"suggest"); }
void Google::suggest(const std::wstring& words, std::function<void(std::vector<std::wstring>)> done) {
    std::thread([words, done, to = s_.hub] { auto a = webCall("GET", L"https://suggestqueries.google.com/complete/search?client=firefox&ie=utf-8&oe=utf-8&q=" + percent(words), {}, "", 1 << 18); std::vector<std::wstring> all; Json j;
        if (a.status == 200 && Json::parse(a.body, j) && j.items.size() > 1) for (auto& k : j.items[1].items) if (!k.text.empty() && k.text.size() < 200) all.push_back(k.text);
        auto* go = new std::function<void()>([done, all] { done(all); }); if (!PostMessageW(to, kLater, 0, (LPARAM)go)) delete go; }).detach();
}

// ---- the account's picture ----
void Google::picture(std::function<void(std::wstring)> done) {
    if (!on_ || quiet_) { done(L""); return; }
    s_.engine.createView(s_.hub, [this, done](HRESULT hr, ICoreWebView2Controller* c) {
        if (FAILED(hr) || !c) { done(L""); return; } quiet_ = c; c->put_IsVisible(FALSE); ComPtr<ICoreWebView2> v; c->get_CoreWebView2(&v); auto left = std::make_shared<int>(24); auto look = std::make_shared<std::function<void()>>();
        auto end = [this, done, look](const std::wstring& u) { auto k = quiet_; quiet_.Reset(); *look = nullptr; if (k) k->Close(); done(u); };
        *look = [this, v, left, look, end] { auto again = look; v->ExecuteScript(kAccountPicture, Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this, left, again, end](HRESULT, LPCWSTR r) { Json j; if (r) Json::parse(toUtf8(r), j); auto u = j.text; bool found = startsWith(u, L"https://lh3.googleusercontent.com/a"); if (!s_.last) return S_OK;
            s_.last->after(found ? 0 : 500, [again, left, end, u, found] { if (found) end(u); else if (u == L"login" || --*left <= 0) end(L""); else if (*again) { auto f = *again; f(); } }); return S_OK; }).Get()); };
        v->Navigate(L"https://myaccount.google.com/"); (*look)(); });
}
