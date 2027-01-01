#include "app/viewer.h"
#include "app/shared.h"
#include "app/file_bits.h"
#include <filesystem>
#include "app/thumbs.h"
#include "app/version.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "net/http.h"
#include "vault/crypto.h"
#include <algorithm>
#include <commdlg.h>
#include <ctime>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <wincrypt.h>

using namespace files;
namespace {
const std::wstring kEnd = L".peekfile";
std::wstring urlOf(const std::wstring& path) { return addressOf(path); }
long long seconds(const std::wstring& stamp) { return (long long)((_wcstoui64(stamp.c_str(), nullptr, 10) - 116444736000000000ull) / 10000000); }
std::string piece(int id) { HRSRC f = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA); return f ? std::string((const char*)LockResource(LoadResource(nullptr, f)), SizeofResource(nullptr, f)) : ""; }
void put(std::string& s, const char* mark, const std::string& with) { size_t i = s.find(mark); if (i != std::string::npos) s.replace(i, strlen(mark), with); }
std::string viewPage(const std::wstring& kind, const std::string& j) {   // the page of a viewer, with what it has to know
    std::string body, safe; for (char c : j) if (c == '<') safe += "\\u003c"; else safe += c;
    body = piece(40); static const std::map<std::wstring, int> code = { { L"text", 43 }, { L"markdown", 43 }, { L"web", 43 }, { L"picture", 44 }, { L"video", 45 }, { L"sound", 46 }, { L"book", 47 }, { L"comic", 47 }, { L"pdf", 115 }, { L"print", 117 } }; auto own = code.find(kind);
                put(body, "/*css*/", piece(41)); put(body, "/*core*/", piece(42)); if (own != code.end()) put(body, "/*own*/", (kind == L"pdf" || kind == L"print" ? piece(116) + "\n" : "") + (kind == L"sound" || kind == L"video" ? piece(118) + "\n" + piece(90) + "\n" + piece(104) + "\n" : "") + (kind == L"sound" ? piece(119) + "\n" + piece(49) + "\n" + piece(106) + "\n" + piece(48) + "\n" + piece(102) + "\n" + piece(103) + "\n" + piece(105) + "\n" + piece(112) + "\n" : kind == L"video" ? piece(49) + "\n" : "") + piece(own->second)); put(body, "/*view*/null", safe); return body;
}
// A file keeps the way it was written: UTF-8 with or without a mark, UTF-16, or the old Windows letters. False when it holds a letter that way can't write.
bool encode(const std::wstring& t, const std::wstring& how, std::string& o) {
    if (how == L"utf-8-bom") o = "\xEF\xBB\xBF" + toUtf8(t); else if (how == L"utf-16le") { o = "\xFF\xFE"; o.append((const char*)t.data(), t.size() * 2); }
    else if (how == L"utf-16be") { o = "\xFE\xFF"; for (wchar_t c : t) { o += (char)(c >> 8); o += (char)c; } }
    else if (how == L"windows-1252") { BOOL lost = FALSE; int n = WideCharToMultiByte(1252, WC_NO_BEST_FIT_CHARS, t.data(), (int)t.size(), nullptr, 0, nullptr, &lost); if (lost) return false; o.assign(n, 0); WideCharToMultiByte(1252, WC_NO_BEST_FIT_CHARS, t.data(), (int)t.size(), o.data(), n, nullptr, nullptr); }
    else o = toUtf8(t);
    return true;
}
}

// Lyrics and subtitles the user brought in, and which ones the user picked: kept by the name and size of the song or video, so they stay when it moves to another folder.
std::wstring Viewer::wordsFile(const std::wstring& path, unsigned long long size) const { return s_.data + L"\\Words\\" + toWide(hex(sha256(toUtf8(lower(nameOf(path)) + L"|" + std::to_wstring(size)))).substr(0, 24)) + L".json"; }
std::wstring Viewer::trackFile(const std::wstring& track) const { return s_.data + L"\\Words\\t" + toWide(hex(sha256(toUtf8(lower(track.substr(0, 400)))))).substr(0, 24) + L".json"; }
// The song's lyrics from LRCLIB, a free collection. Only when the user pressed the button; it gets the title, artist, album and length. Lyrics with times win, and a length that differs too much is another recording.
void Viewer::findLyrics(const TabRef& t, const std::wstring& title, const std::wstring& artist, const std::wstring& album, const std::wstring& name, const std::wstring& by, int length, int n) {
    std::thread([this, title, artist, album, name, by, length, n, doc = t->doc, weak = std::weak_ptr<Tab>(t), hub = s_.hub] {
        auto part = [](const std::wstring& s) { std::wstring o; for (unsigned char c : toUtf8(s.substr(0, 200))) { if (isalnum(c)) o += (wchar_t)c; else { wchar_t b[4]; swprintf_s(b, L"%%%02X", c); o += b; } } return o; };
        std::wstring best; int points = -1; bool heard = false; auto weigh = [&](const Json& x) { auto& timed = x[L"syncedLyrics"].text; auto& flat = x[L"plainLyrics"].text; if (timed.empty() && flat.empty()) return; int off = length > 0 && x[L"duration"].number > 0 ? std::abs((int)x[L"duration"].number - length) : 3; if (off > 12) return; int p = (timed.empty() ? 0 : off > 4 ? 40 : 100) + 12 - off; if (p > points) { points = p; best = timed.empty() ? flat : timed; } };
        auto ask = [&](const std::wstring& url) { auto a = webCall("GET", L"https://lrclib.net/api/" + url, { { L"User-Agent", L"Peek/" PEEK_VERSION L" (web browser)" } }, "", 8 << 20); if (a.status) heard = true; Json j; if (a.status != 200 || !Json::parse(a.body, j)) return; if (j.kind == Json::Array) for (auto& x : j.items) weigh(x); else weigh(j); };
        // the tags first, then the file's name, then both as plain words
        std::vector<std::pair<std::wstring, std::wstring>> ways; for (auto& w : { std::pair{ title, artist }, std::pair{ name, by } }) if (!w.first.empty() && std::find(ways.begin(), ways.end(), w) == ways.end()) ways.push_back(w);
        for (auto& [a, b] : ways) if (points < 100 && !b.empty()) { ask(L"get?track_name=" + part(a) + L"&artist_name=" + part(b) + (album.empty() ? L"" : L"&album_name=" + part(album)) + (length > 0 ? L"&duration=" + std::to_wstring(length) : L"")); if (points < 100) ask(L"search?track_name=" + part(a) + L"&artist_name=" + part(b)); }
        for (auto& [a, b] : ways) if (points < 100) ask(L"search?q=" + part(b.empty() ? a : b + L" " + a));
        auto* go = new std::function<void()>([this, best, heard, points, n, doc, weak] { note("viewer", best.empty() ? heard ? L"no lyrics found online" : L"the lyrics site didn't answer" : points >= 40 ? L"found lyrics with times online" : L"found lyrics online, without times"); if (auto k = weak.lock(); k && k->doc == doc) reply(k, L"{\"view\":\"lyrics\",\"n\":" + std::to_wstring(n) + L",\"off\":" + std::wstring(heard ? L"false" : L"true") + L",\"text\":" + jsonQuote(best) + L"}"); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach();
}
std::wstring Viewer::words(const std::wstring& path, unsigned long long size) const { std::string s; Json j; return readFile(wordsFile(path, size), s) && Json::parse(s, j) && j.kind == Json::Object ? toWide(s) : L"null"; }
std::wstring Viewer::draftFile(const std::wstring& path) const { return s_.data + L"\\Drafts\\" + toWide(hex(sha256(toUtf8(lower(path)))).substr(0, 24)) + L".json"; }
std::string Viewer::printPage(const std::wstring& title) const { return viewPage(L"print", toUtf8(L"{\"key\":\"print\",\"name\":" + jsonQuote(title) + L",\"dir\":\"\",\"kind\":\"web\",\"from\":\"\",\"near\":[],\"beside\":[],\"draft\":null,\"prefs\":" + prefs() + L"}")); }
std::wstring Viewer::prefs() const { std::string t; Json j; return readFile(s_.data + L"\\viewers.json", t) && Json::parse(t, j) && j.kind == Json::Object ? toWide(t) : L"{}"; }
void Viewer::pref(const std::wstring& k, const std::wstring& v) {   // small things only: a look, a speed, where a book was left
    if (k.empty() || k.size() > 300 || v.size() > (k == L"looks" || k == L"queue" ? 120000u : 4000u)) return; std::string t; Json j; if (!readFile(s_.data + L"\\viewers.json", t) || !Json::parse(t, j) || j.kind != Json::Object) { j = {}; j.kind = Json::Object; } Json x; if (!v.empty() && !Json::parse(toUtf8(v), x)) return; if (v.empty()) j.fields.erase(k); else j.fields[k] = x;
    if (j.fields.size() > 500) for (auto i = j.fields.begin(); i != j.fields.end();) if ((startsWith(i->first, L"at:") || startsWith(i->first, L"song:")) && i->first != k) { i = j.fields.erase(i); if (j.fields.size() < 400) break; } else ++i;
    saveLater(s_.data + L"\\viewers.json", toUtf8(jsonText(j)));
}
bool Viewer::editable(const std::wstring& url) { return startsWith(lower(url), L"file:") && viewKind(url) == L"web"; }
void Viewer::edit(const TabRef& t) { if (t->doc) { tell(t, L"edit"); return; } if (!editable(t->url) || !t->win) return; auto u = t->url.substr(0, t->url.find_first_of(L"?#")); from_.clear(); t->win->navigate(t, u + L"?peek-edit"); }

static std::wstring bare(const std::wstring& u) { return u.substr(0, u.find(L'#')); }
void Viewer::starts(const TabRef& t, const std::wstring& url, bool again) {
    t->next.reset(); auto from = std::move(from_); from_.clear(); bool plays = plays_; plays_ = false; if (web(t, url)) return; if (bare(url) != t->plainAt) t->plainAt.clear(); else return; if (!startsWith(lower(url), L"file:")) return; auto kind = viewKind(url); auto q = url.find(L'?'); bool code = q != std::wstring::npos && startsWith(url.substr(q), L"?peek-edit"); if (kind.empty() || (kind == L"web" && !code)) return;
    auto p = pathOf(url); if (p.empty()) return; if (code && kind != L"markdown" && kind != L"web") kind = L"text";   // the drive isn't asked here: a phone or a server that sleeps would hold the whole window
      // bigger: the engine shows it plain
    auto d = std::make_shared<ViewDoc>(); d->url = url; if (again && t->songFrom == url && kind == L"sound") { p = t->songNow; d->real = addressOf(p); } else t->songFrom.clear(); d->path = p; d->dir = folderOf(p); d->kind = kind; d->key = toWide(hex(randomBytes(16))); d->from = from; d->plays = plays; if (t->playPath == p) d->at = t->playAt; else t->playPath.clear(); t->next = d;
}
void Viewer::arrived(const TabRef& t) {
    if (t->doc && t->view) { ComPtr<ICoreWebView2_3> v; if (SUCCEEDED(t->view.As(&v))) { for (auto k : { L"v", L"p" }) v->ClearVirtualHostNameToFolderMapping((k + t->doc->key + kEnd).c_str()); } }
    if (t->doc && t->doc->dirty && t->win && !t->secret && !t->doc->web) t->win->say(L"Your unsaved edits are kept. Open the file again to get them back.");
    t->doc = std::move(t->next); t->next.reset();
}
// A song from another folder, whole. rest: this visit's key, which folder, its name
bool Viewer::song(const TabRef& t, ICoreWebView2WebResourceRequestedEventArgs* a, const std::wstring& rest) {
    auto d = t->doc; auto p = split(rest.substr(0, rest.find(L'?')), L'/'); size_t n = p.size() == 3 ? (size_t)_wtoi(p[1].c_str()) : 0; if (!d || p.size() != 3 || p[0] != d->key || n >= d->folders.size()) return false; wchar_t name[1024]; DWORD z = 1024; if (FAILED(UrlUnescapeW(p[2].data(), name, &z, URL_UNESCAPE_AS_UTF8))) return false; std::wstring file = name; if (file.find_first_of(L"\\/:") != std::wstring::npos || viewKind(addressOf(inFolder(d->folders[n], file))) != L"sound") return false;
    ComPtr<ICoreWebView2Environment> env = s_.engineFor(*t).environment(); ComPtr<ICoreWebView2Deferral> wait; if (!env || FAILED(a->GetDeferral(&wait))) return false; ComPtr<ICoreWebView2WebResourceRequestedEventArgs> held = a;
    std::thread([held, wait, env, path = inFolder(d->folders[n], file), hub = s_.hub]() mutable { auto b = std::make_shared<std::string>(); unsigned long long size = 0; stamp(path, &size); bool ok = size && size < 300ull << 20 && readFile(path, *b); auto* go = new std::function<void()>([held, wait, env, b, ok] { ComPtr<IStream> s; if (ok) s.Attach(SHCreateMemStream((const BYTE*)b->data(), (UINT)b->size())); ComPtr<ICoreWebView2WebResourceResponse> out; if (SUCCEEDED(env->CreateWebResourceResponse(s.Get(), ok ? 200 : 404, ok ? L"OK" : L"Not found", L"Content-Type: application/octet-stream\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-store", &out))) held->put_Response(out.Get()); wait->Complete(); }); held.Reset(); wait.Reset(); env.Reset(); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach(); return true;
}
// .ts and .mts are TypeScript, or films from a camera or a TV box. Such a film has the letter G at the start of every packet.
static bool isFilm(const std::wstring& path) {
    auto l = lower(path); if (!l.ends_with(L".ts") && !l.ends_with(L".mts")) return false; HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
    unsigned char b[400]{}; DWORD n = 0; ReadFile(f, b, sizeof b, &n, nullptr); CloseHandle(f); return n == sizeof b && ((b[0] == 0x47 && b[188] == 0x47 && b[376] == 0x47) || (b[4] == 0x47 && b[196] == 0x47 && b[388] == 0x47));
}
// How the picture of an MP4 is packed, when that is something the engine may not know: "hevc" from most phones, or "other". The file says so in its table of contents,
// which phones put at the very end. Waiting for the engine to find out takes many seconds from a phone or a server.
static std::wstring oddFilm(const std::wstring& path) {
    auto l = lower(path); if (!l.ends_with(L".mp4") && !l.ends_with(L".mov") && !l.ends_with(L".m4v")) return L""; HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return L"";
    auto read = [f](unsigned long long at, void* to, DWORD n) { OVERLAPPED o{}; o.Offset = (DWORD)at; o.OffsetHigh = (DWORD)(at >> 32); DWORD got = 0; return ReadFile(f, to, n, &got, &o) && got == n; }; auto big = [](const unsigned char* p) { return (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; };
    std::wstring odd; unsigned long long at = 0; for (int i = 0; i < 24; i++) {
        unsigned char h[16]{}; if (!read(at, h, 16)) break; unsigned long long n = big(h); if (n == 1) n = (unsigned long long)big(h + 8) << 32 | big(h + 12); if (n < 8) break;
        if (!memcmp(h + 4, "moov", 4)) { if (n > 12u << 20) break; std::string b((size_t)n, 0); if (!read(at, b.data(), (DWORD)n)) break; for (size_t k = b.find("stsd"); k != std::string::npos && k + 20 <= b.size(); k = b.find("stsd", k + 4)) { auto c = b.substr(k + 16, 4); if (c == "hvc1" || c == "hev1" || c == "dvh1" || c == "dvhe") odd = L"hevc"; else if (c == "mp4v" || c == "s263" || c == "mp2v" || startsWith(toWide(c), L"apc") || c == "ap4h") odd = L"other"; } break; }
        at += n; }
    CloseHandle(f); return odd;
}
Look Viewer::lookAround(const std::wstring& path, const std::wstring& given) {
    const std::wstring kind = given == L"text" && isFilm(path) ? L"video" : given;
    Look k; DWORD a = GetFileAttributesW(path.c_str()); if (kind != L"lists" && (a == INVALID_FILE_ATTRIBUTES || a & FILE_ATTRIBUTE_DIRECTORY)) return k; k.kind = kind; std::vector<std::wstring> plays; k.at = stamp(path, &k.size); if ((kind == L"text" || kind == L"markdown" || kind == L"web") && k.size > 64u << 20) return k;   // bigger: the engine shows it plain
    k.ok = true; if (kind == L"video") k.odd = oddFilm(path); auto me = nameOf(path), dir = folderOf(path), base = lower(stem(me)); auto &near_ = k.near_, &beside = k.beside;
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileExW((dir + (dir.back() == L'\\' ? L"*" : L"\\*")).c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH); bool list = kind == L"picture" || kind == L"video" || kind == L"sound" || kind == L"comic";
    if (h != INVALID_HANDLE_VALUE) { int seen = 0; do { if (f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN)) continue; std::wstring n = f.cFileName, l = lower(n); if (list && viewKind(addressOf(L"C:\\" + n)) == kind) near_.push_back(n); if ((kind == L"sound" || kind == L"lists") && (l.ends_with(L".m3u8") || l.ends_with(L".m3u"))) plays.push_back(n); auto ext = l.substr((std::min)(l.size(), l.find_last_of(L'.') == std::wstring::npos ? l.size() : l.find_last_of(L'.'))); if ((ext.size() > 3 && std::wstring(L".lrc.elrc.srt.vtt.ass.ssa.sub.sbv.smi.sami.ttml.dfxp.txt.").find(ext + L".") != std::wstring::npos) && startsWith(l, base)) beside.push_back(n); } while (++seen < 20000 && FindNextFileW(h, &f)); FindClose(h); }
    std::sort(near_.begin(), near_.end(), [](auto& a, auto& b) { return StrCmpLogicalW(a.c_str(), b.c_str()) < 0; });
    if (near_.size() > 2000) { auto own = std::find(near_.begin(), near_.end(), me) - near_.begin(); auto from = (std::max)((ptrdiff_t)0, own - 1000); near_ = { near_.begin() + from, near_.begin() + (std::min)((ptrdiff_t)near_.size(), from + 2000) }; }
    findLists(k, dir, plays); return k;
}
std::wstring Viewer::config(const ViewDoc& d, const Look& k) const {
    auto &near_ = k.near_, &beside = k.beside; auto &at = k.at; auto size = k.size; auto me = nameOf(d.path), dir = folderOf(d.path);
    auto array = [](const std::vector<std::wstring>& v) { std::wstring o = L"["; for (auto& x : v) o += (o.size() > 1 ? L"," : L"") + jsonQuote(x); return o + L"]"; };
    std::string draft; Json j; bool has = readFile(draftFile(d.path), draft) && Json::parse(draft, j) && j[L"text"].kind == Json::String; auto q = d.url.find(L'?');
    return L"{\"key\":\"" + d.key + L"\",\"name\":" + jsonQuote(me) + L",\"dir\":" + jsonQuote(dir) + L",\"base\":" + jsonQuote(urlOf(dir)) + L",\"kind\":\"" + d.kind + L"\",\"size\":" + std::to_wstring(size) + L",\"stamp\":\"" + at + L"\",\"time\":" + std::to_wstring(seconds(at)) + L",\"edit\":" + (q != std::wstring::npos && startsWith(d.url.substr(q), L"?peek-edit") ? L"true" : L"false")
        + L",\"at\":" + std::to_wstring(d.at) + L",\"from\":" + jsonQuote(d.from) + L",\"odd\":\"" + k.odd + L"\",\"near\":" + array(near_) + L",\"beside\":" + array(beside) + L",\"draft\":" + (has ? L"{\"text\":" + jsonQuote(j[L"text"].text) + L",\"stamp\":" + jsonQuote(j[L"stamp"].text) + L",\"at\":" + std::to_wstring((long long)j[L"at"].number) + L"}" : std::wstring(L"null")) + L",\"words\":" + words(d.path, size) + (d.kind == L"sound" ? songExtras(d.path, size, k) : L"") + L",\"prefs\":" + prefs() + L"}";
}
// Some MP4s say their sound is HE-AAC while it is plain AAC. Windows' own players don't mind; the engine believes it, and voices come out low and buzzing.
// With the user's yes, the four bytes at that place get the right label, if they really are the wrong one: HE-AAC (5) whose second rate is no higher than its first, over plain AAC (2). Nothing else in the file changes.
static bool relabel(const std::wstring& path, long long at) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
    unsigned char b[4]{}; DWORD r = 0; OVERLAPPED o{}; o.Offset = (DWORD)at; o.OffsetHigh = (DWORD)(at >> 32); bool ok = at > 0 && ReadFile(f, b, 4, &r, &o) && r == 4;
    unsigned v = (unsigned)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3], rate = v >> 23 & 15, ch = v >> 19 & 15; ok = ok && v >> 27 == 5 && rate <= 12 && (v >> 15 & 15) == rate && (v >> 10 & 31) == 2;
    if (ok) { unsigned w = 2u << 11 | rate << 7 | ch << 3; unsigned char n[4] = { (unsigned char)(w >> 8), (unsigned char)w, 0, 0 }; OVERLAPPED x{}; x.Offset = o.Offset; x.OffsetHigh = o.OffsetHigh; ok = WriteFile(f, n, 4, &r, &x) && r == 4; } CloseHandle(f); return ok;
}
bool Viewer::library(const TabRef& t, ICoreWebView2WebResourceRequestedEventArgs* a, ICoreWebView2Environment* envNow, const std::wstring& name) {
    ComPtr<ICoreWebView2Environment> env = envNow; std::string body; std::wstring head;
        static const std::map<std::wstring, int> parts = { { L"anton.woff2", 80 }, { L"instrument.woff2", 81 }, { L"syne.woff2", 82 }, { L"bricolage.woff2", 83 }, { L"archivo.woff2", 84 } }; head = L"Content-Type: application/octet-stream\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: ";
        if (startsWith(name, L"media/")) return t && s_.decoder.serve(t, a, name.substr(6));
        if (startsWith(name, L"song/")) return t && song(t, a, name.substr(5));
        if (name == L"gm.dls") { wchar_t d[MAX_PATH]; UINT n = GetSystemDirectoryW(d, MAX_PATH); if (!n || n >= MAX_PATH || !readFile(std::wstring(d) + L"\\drivers\\gm.dls", body)) return false; head += L"no-store"; }   // the instruments every Windows has, for MIDI files
        else if (startsWith(name, L"own-back.jpg")) { if (!readFile(s_.data + L"\\Player back.jpg", body)) return false; head = L"Content-Type: image/jpeg\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-store"; }   // the picture the user chose for behind the user's songs
        else if (auto k = parts.find(name); k != parts.end()) { body = piece(k->second); head += L"max-age=3600"; }
        else {   // from the document tools
            auto f = toUtf8(name.substr(0, name.find(L'?'))); if (f.find_first_not_of("abcdefghijklmnopqrstuvwxyz.") != std::string::npos) return false; head += L"no-store"; auto look = [this](const std::string& f) { auto b = s_.parts.read(L"documents", f + ".gz"); return b.empty() ? s_.parts.read(L"documents", f) : b; }; body = look(f);   // a few are kept as they are: the part as a whole is pressed anyway
            if (body.empty()) { ComPtr<ICoreWebView2Deferral> wait; if (FAILED(a->GetDeferral(&wait))) return false; ComPtr<ICoreWebView2WebResourceRequestedEventArgs> held = a;
                s_.parts.get(L"documents", [look, held, wait, f, head, env](bool ok) { auto b = ok ? look(f) : ""; ComPtr<IStream> s; s.Attach(SHCreateMemStream((const BYTE*)b.data(), (UINT)b.size())); ComPtr<ICoreWebView2WebResourceResponse> out;
                    if (env && SUCCEEDED(env->CreateWebResourceResponse(s.Get(), b.empty() ? 503 : 200, b.empty() ? L"Not here" : L"OK", head.c_str(), &out))) held->put_Response(out.Get()); wait->Complete(); }); return true; } }
    ComPtr<IStream> s; s.Attach(SHCreateMemStream((const BYTE*)body.data(), (UINT)body.size())); ComPtr<ICoreWebView2WebResourceResponse> out; if (!env || FAILED(env->CreateWebResourceResponse(s.Get(), 200, L"OK", head.c_str(), &out))) return false; a->put_Response(out.Get()); return true;
}
bool Viewer::serve(const TabRef& t, ICoreWebView2* view, ICoreWebView2WebResourceRequestedEventArgs* a, const std::wstring& url) {
    if (!t || (!t->doc && !t->next)) return false; ComPtr<ICoreWebView2Environment> env = s_.engineFor(*t).environment(); if (startsWith(url, L"https://lib" + kEnd + L"/")) return library(t, a, env.Get(), url.substr(kEnd.size() + 12));
    {
        if (!t->next) return false; auto d = t->next; if (d->served || url.substr(0, url.find(L'#')) != d->url.substr(0, d->url.find(L'#'))) return false; d->served = true; if (d->web) { std::string page = viewPage(L"pdf", toUtf8(webConfig(*d, t->secret))); ComPtr<IStream> m; m.Attach(SHCreateMemStream((const BYTE*)page.data(), (UINT)page.size())); ComPtr<ICoreWebView2WebResourceResponse> out; if (env && SUCCEEDED(env->CreateWebResourceResponse(m.Get(), 200, L"OK", L"Content-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nX-Frame-Options: DENY\r\nCross-Origin-Opener-Policy: same-origin\r\nReferrer-Policy: no-referrer", &out))) a->put_Response(out.Get()); note("viewer", L"pdf for tab " + std::to_wstring(t->id)); return true; }   // cut off from the site's other pages, though it has their address
        // once a visit: a frame inside the page gets the plain file
        struct Held { ComPtr<ICoreWebView2WebResourceRequestedEventArgs> a; ComPtr<ICoreWebView2> view; ComPtr<ICoreWebView2Deferral> wait; }; auto held = std::make_shared<Held>(); held->a = a; held->view = view; if (FAILED(a->GetDeferral(&held->wait))) return false;
        std::weak_ptr<Tab> weak = t; auto done = [this, held, weak, d, env](const Look* k) {   // null: the drive hasn't answered
            if (!held->wait) return; auto wait = std::move(held->wait); held->wait.Reset(); auto t = weak.lock(); std::string body;
            if (!k) { body = "<!doctype html><meta charset=utf-8><title>Not answering</title><style>body{background:#111214;color:#eee;font:15px/1.5 'Segoe UI';display:grid;place-content:center;height:95vh;text-align:center}button{font:inherit;padding:9px 20px;border:0;border-radius:99px;background:#60cdff;color:#000}p{opacity:.7;max-width:420px}</style><h2>The drive isn't answering</h2><p>This file is on a phone, a server or another drive that didn't reply. Wake it up or check the connection, then try again.</p><div><button onclick=location.reload()>Try again</button></div>"; if (t && t->next == d) t->next.reset(); note("viewer", L"the drive didn't answer"); }
            else if (!k->ok || !t || (t->next != d && t->doc != d)) { if (t && t->next == d) t->next.reset(); wait->Complete(); return; }   // gone, a folder or very big: the engine deals with it
            else {
                ComPtr<ICoreWebView2_3> v; if (FAILED(held->view.As(&v))) { wait->Complete(); return; } auto dir = folderOf(d->path);
                v->SetVirtualHostNameToFolderMapping((L"v" + d->key + kEnd).c_str(), dir.c_str(), COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);
                if (d->kind == L"web") v->SetVirtualHostNameToFolderMapping((L"p" + d->key + kEnd).c_str(), dir.c_str(), COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);   // the preview shows the page's own files, but its scripts can't read them
                d->kind = k->kind; if (d->kind == L"video" || d->kind == L"sound") d->gone = [this, key = d->key, hub = s_.hub] { auto* go = new std::function<void()>([this, key] { s_.decoder.stop(key); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }; d->size = k->size; body = viewPage(d->kind, toUtf8(config(*d, *k))); note("viewer", d->kind + L" for tab " + std::to_wstring(t->id)); }
            ComPtr<IStream> m; m.Attach(SHCreateMemStream((const BYTE*)body.data(), (UINT)body.size())); ComPtr<ICoreWebView2WebResourceResponse> out;
            if (env && SUCCEEDED(env->CreateWebResourceResponse(m.Get(), 200, L"OK", L"Content-Type: text/html; charset=utf-8\r\nCache-Control: no-store", &out))) held->a->put_Response(out.Get()); wait->Complete(); };
        std::thread([done, path = d->path, kind = d->kind, hub = s_.hub] { auto k = std::make_shared<Look>(lookAround(path, kind)); auto* go = new std::function<void()>([done, k] { done(k.get()); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach();
        if (t->win) t->win->after(7000, [done] { done(nullptr); }); return true; }
}

void Viewer::reply(const TabRef& t, const std::wstring& json) { if (t->view) t->view->PostWebMessageAsJson(json.c_str()); }
void Viewer::tell(const TabRef& t, const std::wstring& what) { reply(t, L"{\"view\":" + jsonQuote(what) + L"}"); }
bool Viewer::heard(const TabRef& t, const std::wstring& json) {
    if (!t->doc || !t->win || json.find(t->doc->key) == std::wstring::npos) return false; Json m; if (!Json::parse(toUtf8(json), m) || m[L"key"].text != t->doc->key) return false; asked(t, m); return true;
}
// The version from before a save: the last ten of each file, for 60 days. Files over 64 MB are left out.
std::wstring Viewer::beforeDir(const std::wstring& path) const { return s_.data + L"\\Before saving\\" + toWide(hex(sha256(toUtf8(lower(path)))).substr(0, 16)); }
void Viewer::keepBefore(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA a{}; if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a) || a.nFileSizeHigh || a.nFileSizeLow > 64u << 20) return; auto dir = beforeDir(path); CreateDirectoryW((s_.data + L"\\Before saving").c_str(), nullptr); CreateDirectoryW(dir.c_str(), nullptr);
    SYSTEMTIME n; GetLocalTime(&n); wchar_t at[32]; swprintf_s(at, L"%04d-%02d-%02d %02d.%02d.%02d ", n.wYear, n.wMonth, n.wDay, n.wHour, n.wMinute, n.wSecond); if (!CopyFileW(path.c_str(), (dir + L"\\" + at + nameOf(path)).c_str(), FALSE)) note("viewer", L"the version from before couldn't be kept");
    std::error_code e; std::vector<std::filesystem::path> all; for (auto& f : std::filesystem::directory_iterator(dir, e)) all.push_back(f.path()); std::sort(all.begin(), all.end()); while (all.size() > 10) { DeleteFileW(all.front().c_str()); all.erase(all.begin()); }
}
void Viewer::save(const TabRef& t, const Json& m, bool as) {
    auto d = t->doc; auto path = d->path; auto n = std::to_wstring((int)m[L"n"].number); auto say = [&](const wchar_t* what, const std::wstring& more = L"") { reply(t, L"{\"view\":\"" + std::wstring(what) + L"\",\"n\":" + n + more + L"}"); }; std::string data;
    if (m[L"data"].kind == Json::String) { data = bytes(m[L"data"].text); if (data.empty()) { say(L"failed"); return; } } else if (m[L"text"].kind != Json::String) { say(L"failed"); return; }   /* never an empty file by mistake */ else if (!encode(m[L"text"].text, m[L"enc"].text, data)) { say(L"letters"); return; }
    if (as) {
        auto name = m[L"name"].text.empty() ? nameOf(path) : m[L"name"].text; for (auto& c : name) if (wcschr(L"\\/:*?\"<>|", c)) c = L'-'; wchar_t f[1024]{}; wcsncpy_s(f, name.c_str(), _TRUNCATE); auto dir = path.empty() ? s_.downloadFolder() : folderOf(path); auto dot = name.find_last_of(L'.'); auto ext = dot == std::wstring::npos ? L"" : name.substr(dot + 1); std::wstring kinds = (ext.empty() ? std::wstring(L"All files") : L"." + ext + L" file") + L'\0' + (ext.empty() ? L"*.*" : L"*." + ext) + L'\0' + L"All files" + L'\0' + L"*.*" + L'\0' + L'\0';
        OPENFILENAMEW o{ sizeof o }; o.hwndOwner = t->win->hwnd(); o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrFilter = kinds.c_str(); o.lpstrInitialDir = dir.c_str(); o.lpstrDefExt = ext.empty() ? nullptr : ext.c_str(); o.lpstrTitle = L"Save as"; o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_HIDEREADONLY; if (!GetSaveFileNameW(&o)) { say(L"cancelled"); return; } path = f; if (t->doc != d) return; }
    else if (!m[L"force"].flag && !m[L"stamp"].text.empty() && stamp(path) != m[L"stamp"].text) { say(L"changed"); return; }   // someone else wrote to it since it was opened
    DWORD a = GetFileAttributesW(path.c_str()); if (a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_READONLY) { say(L"readonly"); return; }
    keepBefore(path);
    if (!writeFile(path, data)) { say(L"failed"); return; } bool same = lower(path) == lower(d->path); if (same || m[L"data"].kind != Json::String) { DeleteFileW(draftFile(d->path).c_str()); d->dirty = false; } note("viewer", L"saved a file"); say(L"saved", L",\"same\":" + std::wstring(same ? L"true" : L"false") + L",\"stamp\":\"" + stamp(path) + L"\",\"name\":" + jsonQuote(nameOf(path)) + L",\"url\":" + jsonQuote(urlOf(path)));
}
bool Viewer::isFileAct(const std::wstring& a) { return a == L"reveal" || a == L"earlier" || a == L"openwith" || a == L"details" || a == L"copyfile"; }
// Copying goes through Peek: the engine refuses it to a page on a file address whenever it isn't in front.
static bool putClip(HWND h, UINT kind, const void* data, size_t n, bool first) { if (!OpenClipboard(h)) return false; if (first) EmptyClipboard(); HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, n); bool ok = false; if (g) { memcpy(GlobalLock(g), data, n); GlobalUnlock(g); ok = SetClipboardData(kind, g) != nullptr; if (!ok) GlobalFree(g); } CloseClipboard(); return ok; }
static bool copyPicture(HWND h, const std::string& png) {   // as PNG for what knows it, and as a plain bitmap for everything else
    ComPtr<IWICImagingFactory> w; ComPtr<IStream> s; ComPtr<IWICBitmapDecoder> d; ComPtr<IWICBitmapFrameDecode> f; ComPtr<IWICFormatConverter> c; UINT x = 0, y = 0; s.Attach(SHCreateMemStream((const BYTE*)png.data(), (UINT)png.size()));
    if (!s || FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&w))) || FAILED(w->CreateDecoderFromStream(s.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetFrame(0, &f)) || FAILED(w->CreateFormatConverter(&c)) || FAILED(c->Initialize(f.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || FAILED(c->GetSize(&x, &y)) || !x || !y || (unsigned long long)x * y > 200000000ull) return false;
    std::vector<BYTE> b(sizeof(BITMAPINFOHEADER) + (size_t)x * y * 4); auto* i = (BITMAPINFOHEADER*)b.data(); *i = { sizeof(BITMAPINFOHEADER), (LONG)x, (LONG)y, 1, 32, BI_RGB }; std::vector<BYTE> row((size_t)x * 4); for (UINT k = 0; k < y; k++) { WICRect r{ 0, (INT)k, (INT)x, 1 }; if (FAILED(c->CopyPixels(&r, x * 4, x * 4, row.data()))) return false; memcpy(b.data() + sizeof(BITMAPINFOHEADER) + (size_t)(y - 1 - k) * x * 4, row.data(), row.size()); }
    return putClip(h, RegisterClipboardFormatW(L"PNG"), png.data(), png.size(), true) && putClip(h, CF_DIB, b.data(), b.size(), false);
}
void Viewer::fileAct(Window* w, const std::wstring& what, const std::wstring& path) {
    HWND h = w->hwnd();
    if (what == L"earlier") { auto d = beforeDir(path); if (GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES) w->say(L"No earlier version yet. Peek keeps one each time you save."); else ShellExecuteW(w->hwnd(), L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
    else if (what == L"reveal") w->openPath(path, true);
    else if (what == L"openwith") { SHELLEXECUTEINFOW e{ sizeof e }; e.fMask = SEE_MASK_INVOKEIDLIST; e.hwnd = h; e.lpVerb = L"openas"; e.lpFile = path.c_str(); e.nShow = SW_SHOWNORMAL; ShellExecuteExW(&e); }
    else if (what == L"details") SHObjectProperties(h, SHOP_FILEPATH, path.c_str(), nullptr);
    else if (what == L"copyfile") {
        if (OpenClipboard(h)) { EmptyClipboard(); size_t z = sizeof(DROPFILES) + (path.size() + 2) * 2; if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, z)) { auto* p = (DROPFILES*)GlobalLock(g); p->pFiles = sizeof(DROPFILES); p->fWide = TRUE; memcpy((BYTE*)p + sizeof(DROPFILES), path.data(), path.size() * 2); GlobalUnlock(g); if (!SetClipboardData(CF_HDROP, g)) GlobalFree(g); } CloseClipboard(); w->say(L"Copied the file. Paste it in a folder."); } }
}
// Names, artists and covers for the list of songs. The page asks for the few lines it shows. Each song is told as soon as it is known, so a slow drive or one slow file holds nothing back.
// What was read is kept in <data>\Songs, one file for a folder, a line for each song (time of the file, name, what was found): the next time it is there at once, also when the phone it lies on is asleep. "keep" is empty in a private tab.
static void aboutSongs(const std::vector<std::wstring>& paths, const std::wstring& keep, const std::function<void(const std::string&, bool)>& tell) {
    static auto& lock = *new std::mutex; static auto& seen = *new std::map<std::wstring, std::pair<std::string, std::string>>; static auto& read = *new std::set<std::wstring>;   // never taken down: a thread may still be reading when Peek closes
    if (paths.empty()) return; auto dir = paths[0].substr(0, paths[0].find_last_of(L'\\') + 1); auto file = keep.empty() ? L"" : keep + L"\\" + toWide(hex(sha256(toUtf8(lower(dir)))).substr(0, 24)) + L".txt";
    { std::lock_guard g(lock); if (!file.empty() && read.insert(file).second) { std::string all; if (readFile(file, all)) { if (all.size() > 12u << 20) DeleteFileW(file.c_str()); else for (size_t i = 0; i < all.size();) { auto e = all.find('\n', i); if (e == std::string::npos) break; auto x = all.find('\t', i), y = x < e ? all.find('\t', x + 1) : e; if (y < e) seen[dir + toWide(all.substr(x + 1, y - x - 1))] = { all.substr(i, x - i), all.substr(y + 1, e - y - 1) }; i = e + 1; } } } }
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); std::string fresh; std::vector<const std::wstring*> todo;
    auto say = [&](const std::wstring& p, const std::string& one, bool last) { tell("{" + toUtf8(jsonQuote(nameOf(p))) + ":" + one + "}", last); };
    // first what is known already, even for a file that can't be reached now; then the rest is looked at
    for (auto& p : paths) { std::string one; { std::lock_guard g(lock); if (auto k = seen.find(p); k != seen.end()) one = k->second.second; } if (!one.empty()) say(p, one, false); todo.push_back(&p); }
    bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
    for (size_t n = 0; n < todo.size(); n++) {
        auto& p = *todo[n]; auto at = toUtf8(stamp(p)); { std::lock_guard g(lock); auto k = seen.find(p); if (at == "0" || (k != seen.end() && k->second.first == at)) continue; }
        SongLook s; if (com) s = lookAtSong(p); if (s.title.empty() && s.artist.empty() && !s.seconds && s.jpg.empty()) { say(p, "{\"t\":\"\",\"a\":\"\",\"s\":0,\"p\":\"\"}", false); continue; }   // nothing at all is no answer to keep: the drive may only have been busy
        auto one = "{\"t\":" + toUtf8(jsonQuote(toWide(s.title))) + ",\"a\":" + toUtf8(jsonQuote(toWide(s.artist))) + ",\"s\":" + std::to_string(s.seconds) + ",\"p\":\"" + base64(Bytes(s.jpg.begin(), s.jpg.end())) + "\"}"; say(p, one, false);
        std::lock_guard g(lock); if (seen.size() >= 3000) { seen.clear(); read.clear(); } seen[p] = { at, one }; fresh += at + "\t" + toUtf8(nameOf(p)) + "\t" + one + "\n"; }
    if (com) CoUninitialize(); tell("{}", true);
    if (!file.empty() && !fresh.empty()) { std::lock_guard g(lock); CreateDirectoryW(keep.c_str(), nullptr); HANDLE h = CreateFileW(file.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, fresh.data(), (DWORD)fresh.size(), &w, nullptr); CloseHandle(h); } }
}
void Viewer::asked(const TabRef& t, const Json& m) {
    auto& d = *t->doc; auto& what = m[L"act"].text;
    if (what == L"save" || what == L"save-as") save(t, m, what == L"save-as");
    else if (what == L"mend") { bool ok = d.kind == L"video" && relabel(d.path, (long long)m[L"at"].number); note("viewer", ok ? L"corrected the sound's label in a video" : L"couldn't correct the sound's label"); reply(t, L"{\"view\":\"mended\",\"ok\":" + std::wstring(ok ? L"true" : L"false") + L"}"); }
    else if (what == L"stamp") std::thread([this, path = d.path, doc = t->doc, weak = std::weak_ptr<Tab>(t), hub = s_.hub] { auto at = stamp(path); auto* go = new std::function<void()>([this, at, doc, weak] { if (auto k = weak.lock(); k && k->doc == doc) reply(k, L"{\"view\":\"stamp\",\"stamp\":\"" + at + L"\"}"); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach();
    else if (what == L"songs") { std::vector<std::wstring> p; for (auto& n : m[L"names"].items) if (p.size() < 12 && !n.text.empty() && n.text.find_first_of(L"\\/:") == std::wstring::npos) p.push_back(inFolder(d.dir, n.text));
        std::thread([this, p, dir = d.dir, weak = std::weak_ptr<Tab>(t), hub = s_.hub, keep = t->secret ? L"" : s_.data + L"\\Songs"] { aboutSongs(p, keep, [&](const std::string& one, bool last) { auto* go = new std::function<void()>([this, one = toWide(one), last, dir, weak] { if (auto k = weak.lock(); k && k->doc && k->doc->dir == dir) reply(k, L"{\"view\":\"songs\",\"last\":" + std::wstring(last ? L"true" : L"false") + L",\"songs\":" + one + L"}"); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }); }).detach(); }
    else if (what == L"copy" || what == L"copy-picture") { auto& x = m[L"text"].text; bool ok = what == L"copy" ? putClip(t->win->hwnd(), CF_UNICODETEXT, x.c_str(), (x.size() + 1) * 2, true) : copyPicture(t->win->hwnd(), bytes(m[L"data"].text)); reply(t, L"{\"view\":\"copied\",\"ok\":" + std::wstring(ok ? L"true" : L"false") + L"}"); }
    else if (what == L"paste") { std::wstring x; if (OpenClipboard(t->win->hwnd())) { if (HANDLE g = GetClipboardData(CF_UNICODETEXT)) if (auto* p = (const wchar_t*)GlobalLock(g)) { x = p; GlobalUnlock(g); } CloseClipboard(); } reply(t, L"{\"view\":\"pasted\",\"text\":" + jsonQuote(x) + L"}"); }
    else if (what == L"dirty") d.dirty = m[L"on"].flag;
    else if (what == L"draft") { CreateDirectoryW((s_.data + L"\\Drafts").c_str(), nullptr); if (m[L"text"].text.size() < 32u << 20) writeFile(draftFile(d.path), "{\"path\":" + toUtf8(jsonQuote(d.path)) + ",\"stamp\":" + toUtf8(jsonQuote(m[L"stamp"].text)) + ",\"at\":" + std::to_string(time(nullptr)) + ",\"text\":" + toUtf8(jsonQuote(m[L"text"].text)) + "}"); }
    else if (what == L"draft-drop") { if (!d.web) { DeleteFileW(draftFile(d.path).c_str()); if (d.kind == L"pdf") DeleteFileW(draftPdf(d.path).c_str()); } }
    else if (what == L"print") s_.printBox.open(t);
    else if (what == L"back-pic") { std::string b = bytes(m[L"data"].text); if (b.size() > 3 && b.size() < (8u << 20) && (unsigned char)b[0] == 0xFF && (unsigned char)b[1] == 0xD8) writeFile(s_.data + L"\\Player back.jpg", b); }
    else if (what == L"pref") { auto& k = m[L"k"].text; if (!t->secret || !(startsWith(k, L"at:") || startsWith(k, L"song:") || startsWith(k, L"marks:") || k == L"queue")) pref(k, m[L"v"].text); }   // a private tab leaves no file names behind
    else if (pdfAsked(t, what, m)) {}
    else if ((d.kind == L"sound" || d.kind == L"video") && s_.decoder.asked(t, what, m)) {}
    else if (d.kind == L"sound" && songAsked(t, what, m)) {}
    else if (d.kind == L"video" && subsAsked(t, what, m)) {}
    else if (what == L"go") { auto& u = m[L"url"].text; if (startsWith(u, L"file:")) { if (m[L"tab"].flag) s_.openUrl(u, false); else { from_ = nameOf(d.path); plays_ = d.kind == L"sound" || d.kind == L"video"; t->win->navigate(t, u); } } else if (startsWith(u, L"https://") || startsWith(u, L"http://") || startsWith(u, L"mailto:")) s_.openUrl(u, false); }
    else if (what == L"near") { auto& n = m[L"name"].text; if (n.find_first_of(L"\\/:") == std::wstring::npos) plays_ = true, t->win->navigate(t, urlOf(inFolder(d.dir, n))); }   // another file in this folder
    else if (isFileAct(what) && !d.web) fileAct(t->win, what, d.path);
    else if (what == L"wallpaper") { auto x = bytes(m[L"data"].text); auto f = s_.data + L"\\background.png"; if (!x.empty() && writeFile(f, x)) { SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, (void*)f.c_str(), SPIF_UPDATEINIFILE | SPIF_SENDCHANGE); t->win->say(L"This picture is your desktop background now."); } }
    else if (what == L"full") t->win->setFull(!t->win->fullScreen());
    else if (what == L"track") { std::string x; Json j; auto f = trackFile(m[L"track"].text); reply(t, L"{\"view\":\"track\",\"for\":" + jsonQuote(m[L"track"].text) + L",\"words\":" + (readFile(f, x) && Json::parse(x, j) && j.kind == Json::Object ? toWide(x) : L"null") + L"}"); }
    else if (what == L"lyrics") findLyrics(t, m[L"title"].text, m[L"artist"].text, m[L"album"].text, m[L"name"].text, m[L"by"].text, (int)m[L"length"].number, (int)m[L"n"].number);
    else if (what == L"tell") t->win->say(m[L"text"].text.substr(0, 200));
    else if (what == L"words") { auto f = wordsFile(d.path, d.size); auto& x = m[L"data"].text; if (x.empty()) DeleteFileW(f.c_str()); else if (x.size() < 6u << 20) { CreateDirectoryW((s_.data + L"\\Words").c_str(), nullptr); writeFile(f, toUtf8(x)); } if (auto& k = m[L"track"].text; !k.empty()) { if (x.empty()) DeleteFileW(trackFile(k).c_str()); else if (x.size() < 6u << 20) writeFile(trackFile(k), toUtf8(x)); } }   // also by the track, so the same song in another folder or under another name has them
    else if (what == L"at") { t->playPath = d.path; t->playAt = m[L"t"].number; }
    else if (what == L"play" && t->view && (d.plays || m[L"how"].text == L"always" || (m[L"how"].text == L"open" && t->hush.empty() && t->win && t->win->shows(t)))) Engine::cdp(t->view.Get(), L"", L"Runtime.evaluate", L"{\"expression\":\"window.peekStart&&peekStart()\",\"userGesture\":true}", {});   // going on inside the player always plays. For the rest the user chooses in the player's menu: a file the user opens, also a tab that comes back, or never by itself. A file opened behind another tab waits
    else if (what == L"tools") s_.tools.open(t);
    else if (what == L"phone") t->win->setPhone(!t->win->phone());
}
