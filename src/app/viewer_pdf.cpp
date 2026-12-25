// The PDF viewer's side in Peek: PDFs that come from a website, unsaved marks, the user's signature, and printing. The page itself is res/view/pdf.js.
#include "app/viewer.h"
#include "app/file_bits.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "vault/crypto.h"
#include <ctime>
#include <shlwapi.h>
#include <wincrypt.h>
using namespace files;

static std::wstring bare(const std::wstring& u) { return u.substr(0, u.find(L'#')); }
// Only this Windows login can read it back
static std::string sealed(const std::string& in, bool open) {
    static char tag[] = "Peek signature 1"; DATA_BLOB a{ (DWORD)in.size(), (BYTE*)in.data() }, t{ sizeof tag - 1, (BYTE*)tag }, o{}; if (in.empty() || !(open ? CryptUnprotectData(&a, nullptr, &t, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o) : CryptProtectData(&a, L"Peek", &t, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o))) return "";
    std::string s((char*)o.pbData, o.cbData); LocalFree(o.pbData); return s;
}

// ---- a PDF on a website ----
// The engine has just opened something. Is it a PDF Peek can ask for again under the same address? Then Peek's viewer answers for that address. A PDF that only came as the answer to a form stays with the engine.
void Viewer::landed(const TabRef& t) {
    if (!t->view || !t->win || t->doc || t->next || t->home || !startsWith(t->url, L"http") || bare(t->url) == t->plainAt || bare(t->url) == t->pdfAt) return; std::weak_ptr<Tab> w = t; auto url = bare(t->url);
    static const wchar_t* const ask = L"(async()=>{if(document.contentType!='application/pdf')return 0;try{const r=await fetch(location.href,{headers:{Range:'bytes=0-1023'},credentials:'include'}),k=r.body.getReader(),b=(await k.read()).value;k.cancel();return r.ok&&/%PDF-/.test(String.fromCharCode(...b.slice(0,1024)))?1:0}catch{return 0}})()";
    Engine::cdp(t->view.Get(), L"", L"Runtime.evaluate", L"{\"expression\":" + jsonQuote(ask) + L",\"awaitPromise\":true,\"returnByValue\":true}", [this, w, url](bool ok, const std::wstring& text) { Json r; if (!ok || !Json::parse(toUtf8(text), r)) return;
        auto t = w.lock(); if (!t || !t->view || !t->win || bare(t->url) != url || r[L"result"][L"value"].number != 1) return; t->pdfAt = url; t->view->AddWebResourceRequestedFilter(url.c_str(), COREWEBVIEW2_WEB_RESOURCE_CONTEXT_DOCUMENT); note("viewer", L"a PDF from a website"); t->view->Navigate(t->url.c_str()); });
}
bool Viewer::web(const TabRef& t, const std::wstring& url) {   // true: this visit is the viewer's
    if (t->pdfAt.empty()) return false; if (bare(url) != t->pdfAt) { if (t->view) t->view->RemoveWebResourceRequestedFilter(t->pdfAt.c_str(), COREWEBVIEW2_WEB_RESOURCE_CONTEXT_DOCUMENT); t->pdfAt.clear(); return false; }
    auto d = std::make_shared<ViewDoc>(); d->url = url; d->kind = L"pdf"; d->web = true; d->key = toWide(hex(randomBytes(16))); t->next = d; return true;
}
std::wstring Viewer::webConfig(const ViewDoc& d, bool secret) const {
    auto u = d.url.substr(0, d.url.find_first_of(L"?#")); auto n = u.substr(u.find_last_of(L'/') + 1); wchar_t b[1024]; DWORD z = 1024; if (n.size() < 900 && SUCCEEDED(UrlUnescapeW(n.data(), b, &z, URL_UNESCAPE_AS_UTF8))) n = b; for (auto& c : n) if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) c = L'-'; if (n.empty()) n = L"Document"; if (!lower(n).ends_with(L".pdf")) n += L".pdf";
    Json p; std::wstring own = L"{"; if (Json::parse(toUtf8(prefs()), p)) for (auto& [k, v] : p.fields) if (startsWith(k, L"pdf") || k == L"print") own += (own.size() > 1 ? L"," : L"") + jsonQuote(k) + L":" + jsonText(v);   // the page stands at the site's own address, so it gets nothing about other files
    return L"{\"key\":\"" + d.key + L"\",\"name\":" + jsonQuote(n) + L",\"dir\":" + jsonQuote(hostOf(d.url)) + L",\"base\":\"\",\"kind\":\"pdf\",\"web\":true,\"secret\":" + (secret ? L"true" : L"false") + L",\"size\":0,\"stamp\":\"\",\"time\":0,\"edit\":false,\"at\":0,\"from\":\"\",\"near\":[],\"beside\":[],\"draft\":null,\"words\":null,\"prefs\":" + own + L"}}";
}

// ---- what the viewer asks for ----
std::wstring Viewer::draftPdf(const std::wstring& path) const { auto f = draftFile(path); return f.substr(0, f.size() - 5) + L".pdf"; }
bool Viewer::pdfAsked(const TabRef& t, const std::wstring& what, const Json& m) {
    auto& d = *t->doc; std::weak_ptr<Tab> w = t; auto doc = t->doc; auto tell = [this, w, doc](const std::wstring& j) { if (auto k = w.lock(); k && k->doc == doc) reply(k, j); };
    if (what == L"printers") s_.printBox.printers(tell); else if (what == L"print-go") s_.printBox.go(t, t->view.Get(), m[L"o"], tell); else if (what == L"print-plain") PrintBox::plain(t->view.Get());
    else if (d.kind != L"pdf") return false;
    else if (what == L"plain") { t->plainAt = bare(t->url); auto u = t->url; if (auto* k = t->win) k->after(0, [w, u] { if (auto t = w.lock(); t && t->win) t->win->navigate(t, u); }); }
    else if (what == L"draft-file") { if (t->secret || d.web) return true; auto b = bytes(m[L"data"].text); if (b.size() < 8 || b.size() > 100u << 20) return true; CreateDirectoryW((s_.data + L"\\Drafts").c_str(), nullptr); if (writeFile(draftPdf(d.path), b)) writeFile(draftFile(d.path), "{\"path\":" + toUtf8(jsonQuote(d.path)) + ",\"stamp\":" + toUtf8(jsonQuote(m[L"stamp"].text)) + ",\"at\":" + std::to_string(time(nullptr)) + ",\"text\":\"\"}"); }
    else if (what == L"draft-get") { std::string b; if (readFile(draftPdf(d.path), b) && !b.empty()) tell(L"{\"view\":\"draft-file\",\"data\":\"" + toWide(base64(Bytes(b.begin(), b.end()))) + L"\"}"); }
    else if (what == L"sig-get") { std::string b; readFile(s_.data + L"\\signature.dat", b); tell(L"{\"view\":\"sig\",\"v\":" + jsonQuote(toWide(sealed(b, true))) + L"}"); }
    else if (what == L"sig") { auto f = s_.data + L"\\signature.dat"; auto v = toUtf8(m[L"v"].text); if (v.empty()) DeleteFileW(f.c_str()); else if (v.size() < 1u << 20 && v.compare(0, 22, "data:image/png;base64,") == 0) if (auto b = sealed(v, false); !b.empty()) writeFile(f, b); }
    else return false; return true;
}
