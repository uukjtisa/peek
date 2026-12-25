// Subtitles from OpenSubtitles, only when the user presses the button. It needs their own free key from them, kept tied to the user's Windows login; the site gets the film's fingerprint, its name and the languages.
#include "app/file_bits.h"
#include "app/shared.h"
#include "app/version.h"
#include "app/viewer.h"
#include "app/window.h"
#include "common/log.h"
#include "common/text.h"
#include "net/http.h"
#include <algorithm>
#include <thread>
#include <wincrypt.h>
using namespace files;

static std::wstring pretend() { wchar_t b[200]; return GetEnvironmentVariableW(L"PEEK_TEST_SUBS_URL", b, 200) ? b : L""; }
static std::wstring site() { auto p = pretend(); return p.empty() ? L"https://api.opensubtitles.com/api/v1/" : p; }
static std::wstring keyFile(const std::wstring& root) { return root + L"\\subtitles.dat"; }
static std::wstring readKey(const std::wstring& root) {
    std::string s; if (!readFile(keyFile(root), s) || s.empty()) return L""; DATA_BLOB in{ (DWORD)s.size(), (BYTE*)s.data() }, out{}; if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return L""; std::string k((char*)out.pbData, out.cbData); SecureZeroMemory(out.pbData, out.cbData); LocalFree(out.pbData); return toWide(k);
}
static bool saveKey(const std::wstring& root, const std::wstring& key) {
    if (key.empty()) { DeleteFileW(keyFile(root).c_str()); return true; } auto s = toUtf8(key); DATA_BLOB in{ (DWORD)s.size(), (BYTE*)s.data() }, out{}; if (!CryptProtectData(&in, L"Peek", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false; bool ok = writeFile(keyFile(root), std::string((char*)out.pbData, out.cbData)); LocalFree(out.pbData); return ok;
}
// Their fingerprint of a film: its size plus the first and last 64 KB, added up eight bytes at a time.
static std::wstring filmPrint(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return L""; LARGE_INTEGER z{}; GetFileSizeEx(f, &z); unsigned long long sum = (unsigned long long)z.QuadPart, b[8192]; bool ok = z.QuadPart >= 131072;
    for (long long at : { 0ll, z.QuadPart - 65536 }) { LARGE_INTEGER p; p.QuadPart = at; DWORD n = 0; if (ok) ok = SetFilePointerEx(f, p, nullptr, FILE_BEGIN) && ReadFile(f, b, sizeof b, &n, nullptr) && n == sizeof b; if (ok) for (auto v : b) sum += v; } CloseHandle(f); wchar_t o[20]; swprintf_s(o, L"%016llx", sum); return ok ? o : L"";
}
static std::wstring urlPart(const std::wstring& s) { std::wstring o; for (unsigned char c : toUtf8(lower(s.substr(0, 150)))) { if (isalnum(c) || c == '-' || c == '.') o += (wchar_t)c; else if (c == ' ') o += L'+'; else { wchar_t b[4]; swprintf_s(b, L"%%%02x", c); o += b; } } return o; }
static std::wstring trouble(int status) { return status == 0 ? L"The subtitle site didn\u2019t answer. Check your connection." : status == 401 || status == 403 ? L"The site didn\u2019t take your key. Check it, or make a new one." : status == 406 ? L"That was the last one for today. The site lets you have more tomorrow." : status == 429 ? L"The site is busy. Try again in a moment." : L"The subtitle site answered with error " + std::to_wstring(status) + L"."; }

bool Viewer::subsAsked(const TabRef& t, const std::wstring& what, const Json& m) {
    auto answer = [this, weak = std::weak_ptr<Tab>(t), doc = t->doc, hub = s_.hub](std::wstring j) { auto* go = new std::function<void()>([this, weak, doc, j] { if (auto k = weak.lock(); k && k->doc == doc) reply(k, j); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; };
    auto no = [](const std::wstring& why) { return L"{\"view\":\"subs\",\"why\":" + jsonQuote(why) + L"}"; }; std::vector<std::pair<std::wstring, std::wstring>> head{ { L"User-Agent", L"Peek v" PEEK_VERSION }, { L"Accept", L"application/json" }, { L"Content-Type", L"application/json" } };
    if (what == L"subs-key") { auto k = trim(m[L"text"].text); bool good = k.empty() || (k.size() >= 16 && k.size() < 200 && k.find_first_of(L" \r\n\t:") == std::wstring::npos); if (good) good = saveKey(s_.root, k); reply(t, L"{\"view\":\"subs\",\"keyed\":" + std::wstring(good && !k.empty() ? L"true" : L"false") + L"}"); return true; }
    if (what == L"subs-find") {
        auto key = readKey(s_.root); if (key.empty()) { reply(t, L"{\"view\":\"subs\",\"need\":true}"); return true; } head.push_back({ L"Api-Key", key }); std::wstring langs; for (wchar_t c : lower(m[L"langs"].text.substr(0, 60))) if (iswalnum(c) || c == L',' || c == L'-') langs += c; if (langs.empty()) langs = L"en";
        std::thread([path = t->doc->path, name = m[L"name"].text, langs, head, answer, no] {
            auto print = filmPrint(path); auto ask = [&](const std::wstring& q) { return webCall("GET", site() + L"subtitles?languages=" + langs + q, head, "", 4 << 20); }; auto a = ask((print.empty() ? L"" : L"&moviehash=" + print) + L"&query=" + urlPart(name)); Json j; if (a.status != 200 || !Json::parse(a.body, j)) { answer(no(trouble(a.status))); return; }
            std::wstring o; int n = 0; for (int pass = 0; pass < 2; pass++) for (auto& d : j[L"data"].items) { auto& x = d[L"attributes"]; bool same = x[L"moviehash_match"].flag; if (same != (pass == 0) || n >= 30 || x[L"files"].items.empty()) continue; auto& film = x[L"feature_details"]; o += (n++ ? L"," : L"") + std::wstring(L"{\"id\":") + std::to_wstring((long long)x[L"files"].items[0][L"file_id"].number) + L",\"lang\":" + jsonQuote(x[L"language"].text) + L",\"name\":" + jsonQuote(x[L"release"].text.empty() ? film[L"title"].text : x[L"release"].text.substr(0, 160)) + L",\"film\":" + jsonQuote(film[L"title"].text) + L",\"same\":" + (same ? L"true" : L"false") + L",\"got\":" + std::to_wstring((long long)x[L"download_count"].number) + L"}"; }
            answer(L"{\"view\":\"subs\",\"found\":[" + o + L"]}"); }).detach(); return true; }
    if (what == L"subs-get") {
        head.push_back({ L"Api-Key", readKey(s_.root) }); std::thread([id = (long long)m[L"file"].number, name = m[L"name"].text, head, answer, no] {
            auto a = webCall("POST", site() + L"download", head, "{\"file_id\":" + std::to_string(id) + "}", 1 << 20); Json j; if (a.status != 200 || !Json::parse(a.body, j) || !startsWith(j[L"link"].text, pretend().empty() ? L"https://" : L"http://127.0.0.1")) { answer(no(trouble(a.status == 200 ? 500 : a.status))); return; }
            auto f = webCall("GET", j[L"link"].text, { { L"User-Agent", L"Peek v" PEEK_VERSION } }, "", 6 << 20); if (f.status != 200 || f.body.empty()) { answer(no(trouble(f.status))); return; } note("viewer", L"got subtitles online"); answer(L"{\"view\":\"subs\",\"name\":" + jsonQuote(name) + L",\"left\":" + std::to_wstring((int)j[L"remaining"].number) + L",\"text\":" + jsonQuote(toWide(f.body)) + L"}"); }).detach(); return true; }
    return false;
}
