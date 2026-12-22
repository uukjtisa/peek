#include "app/command_line.h"
#include "browser/address.h"
#include "browser/crx.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/bar_layout.h"
#include <windows.h>
#include <bcrypt.h>
#include <atomic>
#include <cstdio>
#include <thread>
static int failed, ran;
static void check(bool ok, const char* what, int line) { ran++; if (!ok) { failed++; printf("FAIL line %d: %s\n", line, what); } }
#define CHECK(x) check(!!(x), #x, __LINE__)
static void is(const std::wstring& a, const std::wstring& b, int line) { ran++; if (a != b) { failed++; printf("FAIL line %d: got \"%ls\", want \"%ls\"\n", line, a.c_str(), b.c_str()); } }
#define IS(a, b) is(a, b, __LINE__)

int main() {
    wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); std::wstring dir = std::wstring(t) + L"peek tests"; CreateDirectoryW(dir.c_str(), nullptr);
    writeFile(dir + L"\\a mock #1.html", "x"); writeFile(dir + L"\\plain.html", "x");
    // a save must land while something else keeps opening the file without sharing
    { std::wstring f = dir + L"\\busy.txt"; writeFile(f, "0"); std::atomic<bool> stop = false; int lost = 0;
      std::thread hog([&] { while (!stop) { HANDLE h = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); Sleep(3); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); Sleep(2); } });
      for (int i = 1; i <= 60; i++) { std::string got; if (!writeFile(f, std::to_string(i))) lost++; }
      stop = true; hog.join(); std::string got; readFile(f, got); CHECK(lost == 0 && got == "60"); }
    // addresses
    IS(toUrl(L"  "), L""); IS(toUrl(L"github.com"), L"https://github.com"); IS(toUrl(L"localhost:3000/x"), L"http://localhost:3000/x");
    IS(toUrl(L"127.0.0.1:8788/filet-bundles-mock"), L"http://127.0.0.1:8788/filet-bundles-mock"); IS(toUrl(L"[::1]:80"), L"http://[::1]:80");
    IS(toUrl(L"192.168.1.5"), L"http://192.168.1.5"); IS(toUrl(L"mypc:8080"), L"http://mypc:8080");
    IS(toUrl(L"http://x.y/z w"), L"http://x.y/z w"); IS(toUrl(L"about:blank"), L"about:blank"); IS(toUrl(L"chrome-extension://abc/p.html"), L"chrome-extension://abc/p.html");
    IS(toUrl(L"hello world"), L"https://www.google.com/search?q=hello+world"); IS(toUrl(L"3.14"), L"https://www.google.com/search?q=3.14");
    IS(toUrl(L"javascript:alert(1)"), L"https://www.google.com/search?q=javascript%3Aalert%281%29"); IS(toUrl(L"c++"), L"https://www.google.com/search?q=c%2B%2B");
    IS(toUrl(L"what is node.js?"), L"https://www.google.com/search?q=what+is+node.js%3F"); IS(toUrl(L":"), L"https://www.google.com/search?q=%3A");
    IS(toUrl(L"caf\u00e9"), L"https://www.google.com/search?q=caf%C3%A9");
    auto u = toUrl(L"plain.html", dir); CHECK(startsWith(u, L"file:///") && u.find(L"peek%20tests/plain.html") != std::wstring::npos);
    CHECK(toUrl(L"plain.html?x=1#y", dir).find(L"plain.html?x=1#y") != std::wstring::npos);
    auto odd = toUrl(L"\"" + dir + L"\\a mock #1.html\""); CHECK(odd.find(L"%231.html") != std::wstring::npos); IS(shortAddress(odd), L"a mock #1.html");
    IS(shortAddress(L"https://www.example.com/"), L"example.com"); IS(shortAddress(L"http://127.0.0.1:8788/m"), L"127.0.0.1:8788/m"); IS(shortAddress(L"https://a.b/c/"), L"a.b/c/");
    CHECK(samePage(L"file:///D:/A/b.html", L"file:///d:/a/B.html")); CHECK(!samePage(L"file:///D:/a.html#1", L"file:///D:/a.html#2"));
    CHECK(samePage(L"http://X.com", L"http://x.com/")); CHECK(!samePage(L"http://x.com/A", L"http://x.com/a"));
    CHECK(notSecure(L"http://example.com")); CHECK(!notSecure(L"http://localhost:1/")); CHECK(!notSecure(L"https://example.com")); CHECK(notSecure(L"http://127.0.0.1.evil.com/")); CHECK(notSecure(L"http://localhost@evil.com/"));
    IS(storeId(L"https://chromewebstore.google.com/detail/ublock-origin-lite/ddkjiahejlhfcafbddmgiahcphecmpfh?hl=en"), L"ddkjiahejlhfcafbddmgiahcphecmpfh"); IS(storeId(L"https://evil.com/detail/x/ddkjiahejlhfcafbddmgiahcphecmpfh"), L"");
    IS(originOf(L"HTTPS://u@Ex.com:8/a?b"), L"https://ex.com:8"); IS(originOf(L"chrome-extension://abc/x"), L""); IS(originOf(L"file:///D:/a"), L"");
    IS(toUrl(L"chrome://extensions"), L"peek://extensions/"); IS(toUrl(L"peek://downloads"), L"peek://downloads/"); IS(shortAddress(L"peek://extensions/"), L"peek://extensions"); IS(toUrl(L"peek-extension://abc/p.html"), L"chrome-extension://abc/p.html"); IS(shortAddress(L"chrome-extension://abc/p.html"), L"peek-extension://abc/p.html"); IS(peekName(L"https://a.b"), L"https://a.b");
    CHECK(canShow(L"C:\\a.b\\x.PDF")); CHECK(canShow(L"y.webp")); CHECK(!canShow(L"C:\\a.pdf\\setup")); CHECK(!canShow(L"z.exe")); CHECK(!canShow(L"z.csv")); CHECK(!canShow(L"z.htm.scr")); CHECK(!canShow(L""));
    CHECK(isLocalSite(L"http://127.0.0.1:8912/")); CHECK(isLocalSite(L"https://localhost/x")); CHECK(!isLocalSite(L"file:///C:/x.html")); CHECK(!isLocalSite(L"http://127.0.0.1.evil.com/"));
    // the log must never carry a login
    IS(logUrl(L"https://accounts.google.com/signin/oauth?code=4/SECRET&state=x#tok"), L"<https://accounts.google.com/signin/oauth>"); IS(logUrl(L"https://bob:pw@a.b/x"), L"<https://a.b/x>");
    IS(logUrl(L"https://a.b/reset/9f8a7b6c5d4e3f2a1b0c9d8e/go"), L"<https://a.b/reset/~/go>"); IS(logUrl(L"data:text/html,secret"), L"<data:>"); IS(logUrl(L"https://a.b"), L"<https://a.b>"); CHECK(logUrl(L"javascript:alert('pw')").find(L"pw") == std::wstring::npos);
    IS(logMask(L"go <https://bank.com/me> then <https://x.org/> and <https://bank.com/you>\n<file:///C:/Users/bob/cv.pdf> <http://127.0.0.1:80/a> <peek://log/>"), L"go <https://site-1> then <https://site-2> and <https://site-1>\n<file-1.pdf> <http://127.0.0.1:80> <peek://log/>"); IS(logMask(L"a < b > c"), L"a < b > c");
    { std::wstring d = dir + L"\\Logs"; logStart(d); note("test", L"one\ntwo " + logUrl(L"https://a.b/?q=hidden")); auto kept = logRead(logName()); CHECK(kept.find("one two <https://a.b/>") != std::string::npos && kept.find("hidden") == std::string::npos); CHECK(logRead(L"..\\busy.txt").empty()); logGoodbye(); logDeleteOld(); CHECK(logRuns().size() == 1); }
    // command line
    auto c = parseCommandLine({ L"--phone", L"plain.html", L"github.com" }, dir); CHECK(c.phone && c.open.size() == 2 && c.error.empty());
    CHECK(!parseCommandLine({ L"--nope" }, dir).error.empty()); CHECK(!parseCommandLine({ L"--add-extension" }, dir).error.empty());
    IS(parseCommandLine({ L"--add-extension", L"x\\..\\y" }, L"C:\\w").addExtension, L"C:\\w\\y"); CHECK(parseCommandLine({ L"--", L"-x" }, dir).open.size() == 1);
    for (auto a : { L"gone.html", L"sub/gone.html", L".\\gone.html", L"C:\\no such\\x.html", L"file:///C:/no%20such/x.html", L"gone.html#a" }) CHECK(parseCommandLine({ a }, dir).missing);
    for (auto a : { L"plain.html", L"plain.html?a=1#b", L"example.com/x.html", L"localhost/x.html", L"127.0.0.1:80/x.html", L"https://a.b/x.html", L"two words" }) CHECK(!parseCommandLine({ a }, dir).missing);
    CHECK(parseCommandLine({ L"--reload", L"plain.html" }, dir).reload);
    // json
    Json j; CHECK(Json::parse("\xEF\xBB\xBF{\"a\":[1,-2.5e1,true,null],\"b\":\"x\\u00e9\\n\\\"\"}", j)); CHECK(j[L"a"].items.size() == 4 && j[L"a"].items[1].number == -25); IS(j[L"b"].text, L"x\u00e9\n\""); IS(j[L"zz"][L"y"].text, L"");
    for (auto bad : { "", "{", "{\"a\":}", "[1,]", "{} x", "\"a", "{\"a\" 1}" }) CHECK(!Json::parse(bad, j));
    CHECK(!Json::parse(std::string(5000, '['), j)); CHECK(Json::parse(toUtf8(jsonQuote(L"a\"\\\n\u2028")), j)); IS(j.text, L"a\"\\\n\u2028");
    CHECK(Json::parse("{\"b\":[1,2.5,null,true],\"a\":{\"x\":\"q\\\"\"}}", j)); IS(jsonText(j), L"{\"a\":{\"x\":\"q\\\"\"},\"b\":[1,2.5,null,true]}");
    // bar layout
    auto l = bar::arrange(1120, 4, 0, 0, -1); CHECK(!l.overflow && l.tabs.size() == 4 && l.tabs[0].w > l.tabs[1].w); CHECK(l.close.x + l.close.w == 1120); CHECK(l.drag.w >= bar::kDragMin);
    l = bar::arrange(1120, 1, 0, 0, -1); CHECK(l.tabs[0].w == bar::kActive);
    l = bar::arrange(560, 12, 7, 0, -1); CHECK(l.overflow && l.all.w > 0); CHECK(l.tabs[7].x >= l.strip.x - .5f && l.tabs[7].x + l.tabs[7].w <= l.strip.x + l.strip.w + .5f);
    for (float w = 480; w < 2600; w += 37) for (int n = 1; n < 40; n += 3) for (int e = 0; e < 5; e++) { l = bar::arrange(w, n, n / 2, e, -1);
        if (!(l.drag.w >= bar::kDragMin - .5f && l.close.x + l.close.w <= w + .5f && l.strip.x + l.strip.w <= l.add.x + .5f)) { CHECK(!"bar pieces overlap"); w = 9999; n = 99; break; } }
    for (float w : { 0.f, 10.f, 300.f }) for (int n : { 0, 1, 9 }) bar::arrange(w, n, 0, 3, -1);   // before the first tab, and mid-resize
    ran++;
    // closing with the mouse: widths hold, so the next close button lands where the last one was
    { auto a = bar::arrange(1120, 9, 8, 0, -1); bar::Held k{ a.tabs[8].w, a.tabs[0].w }; auto b = bar::arrange(1120, 8, 7, 0, -1, k); CHECK(b.tabs[2].x == a.tabs[2].x && b.tabs[2].w == a.tabs[2].w); CHECK(bar::arrange(1120, 8, 7, 0, -1).tabs[2].w > b.tabs[2].w);
      auto d = bar::arrange(560, 9, 8, 0, -1, k); CHECK(d.close.x + d.close.w <= 560.5f); CHECK(a.tabs[0].w >= bar::kCloseMin - .1f); CHECK(bar::arrange(1120, 12, 0, 2, -1).tabs[5].w >= bar::kCloseHover - 2); }   // held widths that no longer fit are dropped
    // pinned tabs: icon-sized unless open, and they leave room for the rest
    { auto a = bar::arrange(1120, 8, 5, 0, -1, {}, 3); CHECK(a.tabs[0].w == bar::kPinned && a.tabs[2].w == bar::kPinned && a.tabs[3].w > bar::kCloseMin); auto b = bar::arrange(1120, 8, 1, 0, -1, {}, 3); CHECK(b.tabs[1].w > 150 && b.tabs[0].w == bar::kPinned);
      for (float w : { 500.f, 700.f, 1500.f }) for (int k = 0; k < 6; k++) { auto q = bar::arrange(w, 6, k, 2, -1, { 200, 60 }, 6 - k); CHECK(q.close.x + q.close.w <= w + .5f && q.drag.w >= bar::kDragMin - .5f); } }
    // dragging: a tab passes a neighbour once it covers half of it, and holding still never flips it back
    { std::vector<float> w{ 380, 136, 136, 136 }; CHECK(bar::slot(w, 0, 0) == 0); CHECK(bar::slot(w, 0, 60) == 0); CHECK(bar::slot(w, 0, 80) == 1); CHECK(bar::slot(w, 0, 900) == 3); CHECK(bar::slot(w, 0, -50) == 0); CHECK(bar::slot({ 380 }, -1, 500) == 1); CHECK(bar::slot({}, -1, 5) == 0);
      std::vector<float> after{ 136, 380, 136, 136 }; for (float x = -20; x < 700; x += 7) { int a = bar::slot(w, 0, x), b = bar::slot(after, 1, x); if (a != b) { CHECK(!"slot depends on where the tab already is"); break; } } }
    // store packages: a hand-made CRX3
    std::string key = "not a real key", h(32, 0); BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)key.data(), (ULONG)key.size(), (PUCHAR)h.data(), 32);
    auto field = [](std::string tag, const std::string& v) { return tag + (char)v.size() + v; };
    std::string head = field("\x12", field("\x0a", key) + field("\x12", "sig")) + field("\x82\xf1\x04", field("\x0a", h.substr(0, 16)));
    std::string crx = "Cr24" + std::string("\3\0\0\0", 4) + (char)head.size() + std::string(3, 0) + head + "PK";
    Crx r; CHECK(readCrx(crx, r) && r.publicKey == key && r.id.size() == 32 && crx.substr(r.zipAt) == "PK");
    for (size_t n = 0; n < crx.size() - 2; n++) readCrx(crx.substr(0, n), r);   // must not crash
    crx[20] ^= 1; CHECK(!readCrx(crx, r)); CHECK(base64("ab") == "YWI="); CHECK(base64("abc") == "YWJj");
    CHECK(withKey("{\"name\":\"x\"}", "abc") == "{\"key\":\"YWJj\",\"name\":\"x\"}"); CHECK(withKey("{\"key\":\"k\"}", "abc") == "{\"key\":\"k\"}");
    printf("%d checks, %d failed\n", ran, failed); return failed ? 1 : 0;
}
