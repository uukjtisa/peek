// What the music player asks Peek for: the next song on the same page, its details written into the file, lyrics and playlists beside the songs.
#include "app/shared.h"
#include "app/file_bits.h"
#include "app/viewer.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "tags/tags.h"
#include "vault/crypto.h"
#include <algorithm>
#include <commdlg.h>
#include <filesystem>
#include <thread>
using namespace files;

static const wchar_t* yes(bool b) { return b ? L"true" : L"false"; }
static bool isSong(const std::wstring& p) { return !p.empty() && viewKind(addressOf(p)) == L"sound"; }
static std::wstring hashed(const std::string& s) { return toWide(hex(sha256(s)).substr(0, 24)); }
std::wstring Viewer::factsFile(const std::wstring& path, unsigned long long size) const { return s_.data + L"\\Songs\\" + hashed(toUtf8(lower(nameOf(path)) + L"|" + std::to_wstring(size))) + L".json"; }
std::wstring Viewer::oldDetails(const std::wstring& path) const { return s_.data + L"\\Old details\\" + hashed(toUtf8(lower(path))) + L".json"; }
static std::wstring kept(const std::wstring& file) { std::string s; Json j; return readFile(file, s) && Json::parse(s, j) && j.kind == Json::Object ? toWide(s) : L"null"; }
std::wstring Viewer::songExtras(const std::wstring& path, unsigned long long size, const Look& k) const {   // what every song on the page comes with
    std::wstring o = L",\"facts\":" + kept(factsFile(path, size)) + L",\"edited\":" + yes(there(oldDetails(path))) + L",\"lists\":["; for (size_t i = 0; i < k.lists.size(); i++) o += (i ? L",{\"name\":" : L"{\"name\":") + jsonQuote(k.lists[i].first) + L",\"n\":" + std::to_wstring(k.lists[i].second) + L"}"; return o + L"]";
}
// A song of the page's own folder goes by its name, any other by its whole path.
static std::wstring songPath(const ViewDoc& d, const std::wstring& n) { if (n.find_first_of(L"\\/:") == std::wstring::npos) return n.empty() ? L"" : inFolder(d.dir, n); return n.size() > 3 && (n[1] == L':' || startsWith(n, L"\\\\")) && n.find(L"..") == std::wstring::npos ? n : L""; }
template <class F> void Viewer::aside(const TabRef& t, F work) {   // `work` runs beside the window and gives back the answer, or what to do with the tab once it is there
    std::thread([this, work, doc = t->doc, weak = std::weak_ptr<Tab>(t), hub = s_.hub] { auto o = std::make_shared<decltype(work())>(work()); auto* go = new std::function<void()>([this, o, doc, weak] { if (auto k = weak.lock(); k && k->doc == doc) { if constexpr (std::is_same_v<std::decay_t<decltype(*o)>, std::wstring>) reply(k, *o); else (*o)(k); } }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach();
}

// ---- the next song, before this one ends ----
void Viewer::ahead(const TabRef& t, const Json& m) {
    auto& d = *t->doc; auto n = std::to_wstring((int)m[L"n"].number), path = songPath(d, m[L"name"].text); auto no = L"{\"view\":\"ahead\",\"ok\":false,\"n\":" + n + L"}"; if (!isSong(path)) { reply(t, no); return; } bool own = lower(folderOf(path)) == lower(d.dir);
    aside(t, [this, path, n, no, own] { auto k = std::make_shared<Look>(lookAround(path, L"sound")); return std::function<void(const TabRef&)>([this, path, n, no, own, k](const TabRef& t) {
        if (!k->ok) { reply(t, no); return; } std::wstring host; if (!own) host = L"https://lib.peekfile/song/" + t->doc->key + L"/" + std::to_wstring(t->doc->folders.size()) + L"/"; if (!own) t->doc->folders.push_back(folderOf(path));   // the engine opens no new folder for a page that already runs, so Peek hands these songs over itself
        auto array = [](const std::vector<std::wstring>& v) { std::wstring o = L"["; for (auto& x : v) o += (o.size() > 1 ? L"," : L"") + jsonQuote(x); return o + L"]"; };
        reply(t, L"{\"view\":\"ahead\",\"ok\":true,\"n\":" + n + L",\"size\":" + std::to_wstring(k->size) + L",\"stamp\":\"" + k->at + L"\",\"time\":" + std::to_wstring((long long)((_wcstoui64(k->at.c_str(), nullptr, 10) - 116444736000000000ull) / 10000000)) + (own ? L",\"near\":" + array(k->near_) : L"") + (host.empty() ? L"" : L",\"host\":" + jsonQuote(host)) + L",\"beside\":" + (own ? array(k->beside) : L"[]") + L",\"words\":" + words(path, k->size) + songExtras(path, k->size, *k) + L"}"); }); });
}
void Viewer::moved(const TabRef& t, const Json& m) {   // the page plays this one now. For Peek the tab is at that file, whatever address the engine has
    auto& d = *t->doc; auto path = songPath(d, m[L"name"].text); if (!isSong(path)) return; d.path = path; d.size = (unsigned long long)m[L"size"].number; d.real = addressOf(path); d.dirty = false; t->songFrom = d.url; t->songNow = path; t->playPath = path; t->playAt = 0; t->url = d.real; t->title = m[L"title"].text.substr(0, 300);
    note("viewer", L"the next song on the same page, tab " + std::to_wstring(t->id)); if (!t->secret) { s_.store.visited({ t->url, t->title }); s_.memory.visited(t); } if (t->win) { t->win->refresh(); t->win->later(); }
}
std::wstring Viewer::real(const TabRef& t, const std::wstring& url) const { for (auto& d : { t->next, t->doc }) if (d && !d->real.empty() && d->url.substr(0, d->url.find(L'#')) == url.substr(0, url.find(L'#'))) return d->real; return url; }
void Viewer::facts(const TabRef& t, const Json& m) {
    auto path = songPath(*t->doc, m[L"name"].text); auto& x = m[L"data"].text; Json j; if (t->secret || !isSong(path) || x.size() > 200000 || !Json::parse(toUtf8(x), j) || j.kind != Json::Object) return; auto dir = s_.data + L"\\Songs"; CreateDirectoryW(dir.c_str(), nullptr); writeFile(factsFile(path, (unsigned long long)m[L"size"].number), toUtf8(x));
    static bool swept = false; if (swept) return; swept = true; std::thread([dir] { std::error_code e; std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> all; for (auto& f : std::filesystem::directory_iterator(dir, e)) all.push_back({ f.last_write_time(e), f.path() }); if (all.size() < 4000) return; std::sort(all.begin(), all.end()); for (size_t i = 0; i + 3000 < all.size(); i++) DeleteFileW(all[i].second.c_str()); }).detach();   // about 4 KB each
}

// ---- title, artist, album and cover ----
void Viewer::tags(const TabRef& t, const Json& m, bool back) {
    SongTags want; want.title = toUtf8(m[L"title"].text.substr(0, 400)); want.artist = toUtf8(m[L"artist"].text.substr(0, 400)); want.album = toUtf8(m[L"album"].text.substr(0, 400)); if (auto& c = m[L"cover"].text; !c.empty()) { Bytes b; if (unbase64(toUtf8(c), b)) want.cover.assign(b.begin(), b.end()); }
    CreateDirectoryW((s_.data + L"\\Old details").c_str(), nullptr); auto path = t->doc->path;
    aside(t, [this, path, back, given = want]() -> std::wstring {
        auto want = given;
        auto no = [](const std::string& why) { note("viewer", L"a song's details stay as they were"); return L"{\"view\":\"tagged\",\"ok\":false,\"why\":" + jsonQuote(toWide(why)) + L"}"; }; auto old = oldDetails(path); unsigned long long before = 0; auto at = stamp(path, &before); if (before > 400ull << 20) return no("This file is too big for that."); if (GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_READONLY) return no("Windows has this file marked as read-only.");
        std::string f, why; SongTags had; if (!readFile(path, f) || f.empty()) return no("The file can\xE2\x80\x99t be read right now."); if (!readTags(f, had)) return no("This kind of file has no place for a title or a cover."); bool first = false;
        if (back) { std::string s; Json j; if (!readFile(old, s) || !Json::parse(s, j)) return no("There are no older details."); want.title = toUtf8(j[L"title"].text); want.artist = toUtf8(j[L"artist"].text); want.album = toUtf8(j[L"album"].text); want.cover.clear(); Bytes b; if (unbase64(toUtf8(j[L"cover"].text), b)) want.cover.assign(b.begin(), b.end()); want.noCover = want.cover.empty(); }
        else if (!there(old)) { first = true; if (!writeFile(old, "{\"path\":" + toUtf8(jsonQuote(path)) + ",\"title\":" + toUtf8(jsonQuote(toWide(had.title))) + ",\"artist\":" + toUtf8(jsonQuote(toWide(had.artist))) + ",\"album\":" + toUtf8(jsonQuote(toWide(had.album))) + ",\"cover\":\"" + base64(Bytes(had.cover.begin(), had.cover.end())) + "\"}")) return no("There is no room to keep the old details."); }
        bool ok = writeTags(f, want, why); if (ok && stamp(path) != at) { ok = false; why = "Another program changed this file just now."; } if (ok) { ok = false; for (int i = 0; i < 6 && !ok; i++) ok = writeFile(path, f); if (!ok) { DeleteFileW((path + L".tmp").c_str()); why = "Another program is using this file."; } }
        if (!ok) { if (first) DeleteFileW(old.c_str()); return no(why); } if (back) DeleteFileW(old.c_str());
        unsigned long long now = 0; at = stamp(path, &now); for (auto& [a, b] : { std::pair{ wordsFile(path, before), wordsFile(path, now) }, std::pair{ factsFile(path, before), factsFile(path, now) } }) if (a != b && there(a)) MoveFileExW(a.c_str(), b.c_str(), MOVEFILE_REPLACE_EXISTING);   // both go by the file's size
        note("viewer", back ? L"put a song's old details back" : L"wrote a song's details"); return L"{\"view\":\"tagged\",\"ok\":true,\"size\":" + std::to_wstring(now) + L",\"stamp\":\"" + at + L"\",\"edited\":" + yes(!back) + L"}"; });
}

// ---- lyrics and playlists beside the songs ----
void Viewer::lrc(const TabRef& t, const std::wstring& text) {
    auto path = inFolder(folderOf(t->doc->path), stem(nameOf(t->doc->path)) + L".lrc"); if (text.empty() || text.size() > 2u << 20) return;
    aside(t, [this, path, text]() -> std::wstring { bool old = there(path); if (old) keepBefore(path); bool ok = writeFile(path, toUtf8(text)); if (ok) note("viewer", L"saved lyrics beside a song"); return L"{\"view\":\"lrc\",\"ok\":" + std::wstring(yes(ok)) + L",\"old\":" + yes(old) + L",\"name\":" + jsonQuote(nameOf(path)) + L"}"; });
}
static std::wstring listLines(const std::wstring& file) {   // .m3u8 is UTF-8, an old .m3u may be in Windows' own letters
    std::string s; if (!readFile(file, s) || s.size() > 4u << 20) return L""; if (startsWith(toWide(s.substr(0, 3)), L"\xFEFF")) s = s.substr(3); int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), nullptr, 0); UINT how = n || s.empty() ? CP_UTF8 : CP_ACP; if (!n) n = MultiByteToWideChar(how, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring o(n, 0); MultiByteToWideChar(how, 0, s.data(), (int)s.size(), o.data(), n); return o;
}
static std::vector<std::wstring> listed(const std::wstring& file) { std::vector<std::wstring> o; for (auto& l : split(listLines(file), L'\n')) { auto x = trim(l); if (!x.empty() && x[0] != L'#') o.push_back(x); } return o; }
void Viewer::findLists(Look& k, const std::wstring& dir, const std::vector<std::wstring>& names) { for (auto& n : names) if (k.lists.size() < 40) k.lists.push_back({ n, (int)listed(inFolder(dir, n)).size() }); }
void Viewer::listSave(const TabRef& t, const Json& m) {
    auto name = trim(m[L"name"].text.substr(0, 100)); for (auto& c : name) if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) c = L' '; while (!name.empty() && (name.back() == L'.' || name.back() == L' ')) name.pop_back(); if (name.empty()) return; std::wstring body = L"#EXTM3U\r\n"; int n = 0; for (auto& s : m[L"songs"].items) if (auto p = songPath(*t->doc, s.text); isSong(p) && ++n <= 5000) body += s.text + L"\r\n";
    aside(t, [this, dir = t->doc->dir, name, body, how = m[L"how"].text]() -> std::wstring {
        auto file = inFolder(dir, name + L".m3u8"); if (there(file)) { if (how.empty()) return L"{\"view\":\"lists\",\"taken\":" + jsonQuote(name) + L"}"; if (how == L"replace") keepBefore(file); else for (int i = 2; there(file); i++) file = inFolder(dir, name + L" " + std::to_wstring(i) + L".m3u8"); }
        bool ok = writeFile(file, toUtf8(body)); if (ok) note("viewer", L"saved a playlist"); auto k = lookAround(inFolder(dir, L"-"), L"lists"); auto x = songExtras(L"-", 0, k); return L"{\"view\":\"lists\",\"say\":" + jsonQuote(ok ? L"Saved " + nameOf(file) + L" beside your songs." : L"The playlist couldn\u2019t be saved here.") + x.substr(x.find(L",\"lists\"")) + L"}"; });
}
void Viewer::listOpen(const TabRef& t, const std::wstring& name) {
    std::wstring file; auto dir = t->doc->dir; if (!name.empty()) { if (name.find_first_of(L"\\/:") != std::wstring::npos) return; file = inFolder(dir, name); }
    else { wchar_t f[1024]{}; OPENFILENAMEW o{ sizeof o }; o.hwndOwner = t->win->hwnd(); o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrFilter = L"Playlists (*.m3u8, *.m3u)\0*.m3u8;*.m3u\0"; o.lpstrInitialDir = dir.c_str(); o.lpstrTitle = L"Open a playlist"; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY; if (!GetOpenFileNameW(&o)) return; file = f; if (!t->doc) return; }
    aside(t, [file, dir]() -> std::wstring {
        std::wstring o; int gone = 0, n = 0; auto base = folderOf(file); for (auto& l : listed(file)) { if (n >= 3000) break; auto p = l; if (startsWith(lower(p), L"http")) { gone++; continue; } if (startsWith(lower(p), L"file:")) p = pathOf(p); else { std::replace(p.begin(), p.end(), L'/', L'\\'); if (p.size() < 2 || (p[1] != L':' && !startsWith(p, L"\\\\"))) p = p[0] == L'\\' ? base.substr(0, 2) + p : inFolder(base, p); }
            wchar_t full[2048]; if (DWORD z = GetFullPathNameW(p.c_str(), 2048, full, nullptr); !z || z >= 2048 || !isSong(full) || !there(full)) { gone++; continue; } p = full; n++; o += (o.empty() ? L"" : L",") + jsonQuote(lower(folderOf(p)) == lower(dir) ? nameOf(p) : p); }
        return L"{\"view\":\"lists\",\"name\":" + jsonQuote(stem(nameOf(file))) + L",\"gone\":" + std::to_wstring(gone) + L",\"songs\":[" + o + L"]}"; });
}
bool Viewer::songAsked(const TabRef& t, const std::wstring& what, const Json& m) {
    if (what == L"ahead") ahead(t, m); else if (what == L"moved") moved(t, m); else if (what == L"facts") facts(t, m); else if (what == L"tags" || what == L"tags-back") tags(t, m, what == L"tags-back"); else if (what == L"lrc") lrc(t, m[L"text"].text); else if (what == L"list-save") listSave(t, m); else if (what == L"list-open") listOpen(t, m[L"name"].text); else return false; return true;
}
