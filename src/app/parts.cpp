#include "app/parts.h"
#include "app/shared.h"
#include "app/version.h"
#include "app/window.h"
#include "common/log.h"
#include "common/text.h"
#include "net/release.h"
#include "parts_list.h"
#include <algorithm>
#include <filesystem>
#include <set>
#include <thread>
#pragma warning(disable: 4456)

bool downloadTo(const std::wstring& url, const std::wstring& to, long long most, std::string& print, const std::function<void(long long)>& came = {});   // updater.cpp
static std::wstring packName(const std::wstring& name, const std::string& sha) { return name + L"-" + toWide(sha.substr(0, 8)) + L".pack"; }
static std::wstring besideExe() { wchar_t e[MAX_PATH]; GetModuleFileNameW(nullptr, e, MAX_PATH); return std::wstring(e).substr(0, std::wstring(e).find_last_of(L'\\')) + L"\\Parts"; }
static const std::map<std::wstring, std::pair<const wchar_t*, const wchar_t*>> kSay = { { L"media", { L"More video and music formats", L"Plays HEVC videos from phones, AVI, WMV, AC-3 sound, APE and many more" } }, { L"documents", { L"Document tools", L"The text and code editor, Markdown, books, maths and diagrams" } }, { L"reddot", { L"RedDot", L"Downloads videos and music from the pages you open" } }, { L"games", { L"Games", L"Chess, a fast arena, Peek-a-boo, a ragdoll lab and the dinosaur" } } };

const PartFile* Parts::find(const std::wstring& n) { for (auto& p : kParts) if (n == p.name) return &p; return nullptr; }
std::wstring Parts::folder() const { return s_.root + L"\\Parts"; }
std::wstring Parts::fileOf(const PartFile& p) const { return folder() + L"\\" + packName(p.name, p.sha256); }
// Unless the user said otherwise: the document tools always, RedDot until it is refused in this profile, the games when asked for.
bool Parts::wanted(const std::wstring& n) const { auto k = choice_.find(n); if (k != choice_.end()) return k->second == 1; if (n == L"reddot") { auto r = s_.store.number.find(L"reddot"); return r == s_.store.number.end() || r->second != 2; } if (n == L"chess_engine") { auto* g = find(L"games"); return wanted(L"games") || (g && GetFileAttributesW(fileOf(*g).c_str()) != INVALID_FILE_ATTRIBUTES); } return n == L"documents" || n == L"media"; }
std::vector<std::wstring> Parts::wantedNow() const { std::vector<std::wstring> o; for (auto& p : kParts) if (wanted(p.name) || GetFileAttributesW(fileOf(p).c_str()) != INVALID_FILE_ATTRIBUTES) o.push_back(p.name); return o; }
void Parts::begin() {
    std::string s; readFile(s_.root + L"\\parts.txt", s); for (auto& l : split(toWide(s), L'\n')) if (auto f = split(l, L'\t'); f.size() == 2 && find(f[0])) choice_[f[0]] = _wtoi(f[1].c_str());
}
void Parts::settle() {
    if (!s_.last) return; s_.last->after(6000, [this] { if (s_.guest()) return; for (auto& p : kParts) if (wanted(p.name) && !(std::wstring(p.name) == L"media" ? here(p.name) : have(p.name))) get(p.name); }); s_.last->after(90000, [this] { clean(); });
}
// The whole pack is checked once, when it is first opened. A damaged one is thrown away and comes again.
bool Parts::have(const std::wstring& n) {
    if (open_.count(n)) return true; auto* p = find(n); if (!p) return false;
    for (int i = 0; i < 3; i++) {
        auto file = i == 0 ? fileOf(*p) : besideExe() + L"\\" + (i == 1 ? packName(n, p->sha256) : n + L".pack"); std::string b; if (!readFile(file, b)) continue;
        if ((long long)b.size() != p->size || printOf(b) != p->sha256) { if (!i) { note("parts", n + L" was damaged, so it is fetched again"); DeleteFileW(file.c_str()); } continue; }
        if (i) { CreateDirectoryW(folder().c_str(), nullptr); writeFile(fileOf(*p), b); } Pack k; if (!k.open(std::move(b))) return false; open_[n] = std::move(k); return true; }
    return false;
}
bool Parts::here(const std::wstring& n) const {
    if (open_.count(n)) return true; auto* p = find(n); if (!p) return false; for (auto& f : { fileOf(*p), besideExe() + L"\\" + packName(n, p->sha256), besideExe() + L"\\" + n + L".pack" }) { WIN32_FILE_ATTRIBUTE_DATA d; if (GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &d) && ((long long)d.nFileSizeHigh << 32 | d.nFileSizeLow) == p->size) return true; } return false;
}
void Parts::rest() { for (auto i = open_.begin(); i != open_.end();) { auto* p = find(i->first); if (i->first == L"games" || i->first == L"documents" || (p && *p->game)) i = open_.erase(i); else ++i; } }
std::string Parts::read(const std::wstring& n, const std::string& file) { return have(n) ? open_[n].read(file) : ""; }
int Parts::done(const std::wstring& n) const { auto k = coming_.find(n); return k == coming_.end() ? -1 : k->second.percent; }
void Parts::tell() { s_.tellParts(); }
void Parts::get(const std::wstring& n, std::function<void(bool)> then) {
    auto* p = find(n); if (!p) { if (then) then(false); return; } if (have(n)) { if (then) then(true); return; }
    auto& c = coming_[n]; if (then) c.then.push_back(std::move(then)); if (c.percent > 0) return; c.percent = 1; why_.erase(n); tell(); note("parts", L"getting " + n);
    wchar_t at[512]; std::wstring from = L"https://github.com/uukjtisa/peek/releases/download/v" PEEK_VERSION L"/"; if (GetEnvironmentVariableW(L"PEEK_TEST_PARTS_URL", at, 512)) from = at; CreateDirectoryW(folder().c_str(), nullptr);
    std::thread([this, n, p, url = from + n + L".pack", file = fileOf(*p), hub = s_.hub] {
        std::string print; auto part = file + L"." + std::to_wstring(GetCurrentProcessId()) + L".part"; int last = 1; auto later = [hub](std::function<void()> f) { auto* go = new std::function<void()>(std::move(f)); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; };
        bool ok = downloadTo(url, part, p->size + 1024, print, [&](long long came) { int k = (std::max)(1, (int)(came * 100 / p->size)); if (k >= last + 4) { last = k; later([this, n, k] { if (auto c = coming_.find(n); c != coming_.end()) { c->second.percent = k; tell(); } }); } });
        bool same = ok && print == p->sha256; if (same) same = MoveFileExW(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) || GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES; DeleteFileW(part.c_str());
        later([this, n, ok, same] { auto c = std::move(coming_[n]); coming_.erase(n); bool here = same && have(n); if (!here) why_[n] = ok ? L"What came doesn't match this version, so it was thrown away." : L"It couldn't be fetched. Check your connection."; logLine(here ? Level::Info : Level::Warn, "parts", n + (here ? L" is here" : L": " + why_[n])); for (auto& f : c.then) f(here); tell(); }); }).detach();
}
void Parts::want(const std::wstring& n, bool on) {
    auto* p = find(n); if (!p) return; choice_[n] = on ? 1 : 0; std::wstring o; for (auto& [k, v] : choice_) o += k + L"\t" + std::to_wstring(v) + L"\n"; writeFile(s_.root + L"\\parts.txt", toUtf8(o));
    if (on) { if (n == L"reddot") { s_.store.number[L"reddot"] = 0; s_.store.saveNumbers(); } get(n, [this, n](bool ok) { if (ok && n == L"reddot") s_.redDot(); }); } else { open_.erase(n); DeleteFileW(fileOf(*p).c_str()); if (n == L"media") DeleteFileW((folder() + L"\\media-" + toWide(std::string(p->sha256).substr(0, 8)) + L".exe").c_str()); note("parts", n + L" removed"); tell(); }
}
// Packs of versions that are gone. Not while an update waits, since those may be its own.
void Parts::clean() {
    if (s_.updater.ready()) return; std::set<std::wstring> keep; for (auto& p : kParts) keep.insert(lower(packName(p.name, p.sha256))), keep.insert(L"media-" + toWide(std::string(p.sha256).substr(0, 8)) + L".exe"); std::error_code e;
    for (auto& f : std::filesystem::directory_iterator(folder(), e)) if (auto n = lower(f.path().filename().wstring()); !keep.count(n) && n.size() > 5 && (n.ends_with(L".pack") || n.ends_with(L".part") || (startsWith(n, L"media-") && n.ends_with(L".exe")))) DeleteFileW(f.path().c_str());
}
long long Parts::size() const { long long n = 0; std::error_code e; for (auto& f : std::filesystem::directory_iterator(folder(), e)) { std::error_code x; n += (long long)f.file_size(x); } return n; }
std::wstring Parts::json() {
    std::wstring o = L"["; for (auto& p : kParts) { auto said = kSay.find(p.name); std::wstring title = said == kSay.end() ? p.title : said->second.first, about = said == kSay.end() ? p.about : said->second.second; if (title.empty()) title = p.name; auto w = why_.find(p.name); o += (o.size() > 1 ? L",{" : L"{") + std::wstring(L"\"id\":") + jsonQuote(p.name) + L",\"name\":" + jsonQuote(title) + L",\"about\":" + jsonQuote(about) + L",\"game\":" + jsonQuote(p.game) + L",\"size\":" + std::to_wstring(p.size) + L",\"here\":" + (here(p.name) ? L"true" : L"false") + L",\"want\":" + (wanted(p.name) ? L"true" : L"false") + L",\"done\":" + std::to_wstring(done(p.name)) + L",\"why\":" + jsonQuote(w == why_.end() ? L"" : w->second) + L"}"; } return o + L"]";
}
bool Parts::fetchFor(const Release& r, const std::wstring& dir, const std::vector<std::wstring>& wanted) {
    bool all = true; CreateDirectoryW(dir.c_str(), nullptr);
    for (auto& p : r.parts) { if (std::find(wanted.begin(), wanted.end(), p.name) == wanted.end()) continue; auto file = dir + L"\\" + packName(p.name, toUtf8(p.sha256)); if (GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES) continue; std::string print; auto part = file + L".part"; wchar_t at[512]; auto url = GetEnvironmentVariableW(L"PEEK_TEST_PARTS_URL", at, 512) ? at + p.name + L".pack" : p.url;
        if (downloadTo(url, part, p.size + 1024, print) && toWide(print) == p.sha256 && MoveFileExW(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) continue; DeleteFileW(part.c_str()); all = false; } return all;
}
