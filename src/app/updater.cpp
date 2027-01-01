#include "app/press.h"
#include "app/updater.h"
#include <functional>
#include <algorithm>
#include <vector>
#include "app/shared.h"
#include "app/version.h"
#include "app/window.h"
#include "common/log.h"
#include "net/http.h"
#include "common/text.h"
#include "ui/flyout.h"
#include "ui/flyout_tags.h"
#include <bcrypt.h>
#include <shellapi.h>
#include <winhttp.h>
#include <ctime>
#include <filesystem>
#include <thread>

namespace {
struct Handle { HINTERNET h; ~Handle() { if (h) WinHttpCloseHandle(h); } operator HINTERNET() const { return h; } };
// One GET over https. `to` empty: the answer is returned. Otherwise it goes to that file, and its fingerprint is returned.
bool get(const std::wstring& url, const std::wstring& to, long long most, std::string& out, int* status = nullptr, const std::function<void(long long)>& came = {}) {
    URL_COMPONENTSW u{ sizeof u }; wchar_t host[256], path[4096]; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 4096; if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return false;
    wchar_t test[8]; bool tls = u.nScheme == INTERNET_SCHEME_HTTPS; if (!tls && !GetEnvironmentVariableW(L"PEEK_TEST_UPDATE_URL", test, 8) && !GetEnvironmentVariableW(L"PEEK_TEST_PARTS_URL", test, 8) && GetLastError() == ERROR_ENVVAR_NOT_FOUND) return false;
    if (pretendOffline) return false;
    Handle s{ WinHttpOpen(L"Peek/" PEEK_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0) }; if (!s) return false; WinHttpSetTimeouts(s, 8000, 8000, 15000, 30000);
    Handle c{ WinHttpConnect(s, host, u.nPort, 0) }; Handle r{ c ? WinHttpOpenRequest(c, L"GET", path, nullptr, nullptr, nullptr, tls ? WINHTTP_FLAG_SECURE : 0) : nullptr }; if (!r) return false;
    if (!WinHttpSendRequest(r, L"Accept: application/vnd.github+json, application/octet-stream", (DWORD)-1, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(r, nullptr)) return false;
    DWORD code = 0, n = sizeof code; WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr); if (status) *status = (int)code; if (code != 200) return false;
    HANDLE f = INVALID_HANDLE_VALUE; if (!to.empty() && (f = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr)) == INVALID_HANDLE_VALUE) return false;
    BCRYPT_HASH_HANDLE h = nullptr; BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &h, nullptr, 0, nullptr, 0, 0); std::string b(65536, 0); long long total = 0; bool ok = h != nullptr;
    while (ok) { if (!WinHttpReadData(r, b.data(), (DWORD)b.size(), &n)) { ok = false; break; } if (!n) break; total += n; if (total > most) { ok = false; break; } if (came) came(total); if (f == INVALID_HANDLE_VALUE) out.append(b, 0, n); else { DWORD w = 0; BCryptHashData(h, (PUCHAR)b.data(), n, 0); ok = WriteFile(f, b.data(), n, &w, nullptr) && w == n; } }
    if (f != INVALID_HANDLE_VALUE) { FlushFileBuffers(f); CloseHandle(f); UCHAR d[32]; if (h) BCryptFinishHash(h, d, 32, 0); static const char x[] = "0123456789abcdef"; out.clear(); for (UCHAR k : d) { out += x[k >> 4]; out += x[k & 15]; } if (!ok) DeleteFileW(to.c_str()); }
    if (h) BCryptDestroyHash(h); return ok;
}
// The version written inside an exe, which must be the one GitHub promised. Read from the file: for a program that is
// running, Windows answers from memory, even after another file has taken its name.
std::wstring versionOf(const std::wstring& file) {
    std::string b; if (!readFile(file, b)) return L""; const char mark[] = { '\xBD', '\x04', '\xEF', '\xFE', 0, 0, 1, 0 }; size_t at = b.rfind(std::string(mark, 8)); if (at == std::string::npos || at + sizeof(VS_FIXEDFILEINFO) > b.size()) return L"";
    VS_FIXEDFILEINFO v; memcpy(&v, b.data() + at, sizeof v); return std::to_wstring(HIWORD(v.dwFileVersionMS)) + L"." + std::to_wstring(LOWORD(v.dwFileVersionMS)) + L"." + std::to_wstring(HIWORD(v.dwFileVersionLS));
}
std::wstring self() { wchar_t e[MAX_PATH]; GetModuleFileNameW(nullptr, e, MAX_PATH); return e; }
constexpr int kLookEvery = 6 * 3600 * 1000, kLookAgain = 600 * 1000, kOnceAn = 3600;   // ms, ms after a check that failed, and seconds: restarts and the API
// Every release carries this small file (scripts/update-file.py). GitHub's API says the same, but allows 60 questions an hour
// for each internet address, which whole neighbourhoods can share. It is only asked when a release has no such file.
constexpr const wchar_t* kNews = L"https://github.com/uukjtisa/peek/releases/latest/download/update.json";
constexpr const wchar_t* kNewsApi = L"https://api.github.com/repos/uukjtisa/peek/releases/latest";
}

std::wstring versionInFile(const std::wstring& file) { return versionOf(file); }
bool downloadTo(const std::wstring& url, const std::wstring& to, long long most, std::string& print, const std::function<void(long long)>& came) { return get(url, to, most, print, nullptr, came); }
std::wstring Updater::folder() const { return s_.data + L"\\Update"; }
bool Updater::automatic() const { return s_.store.number[L"noupdate"] != 1; }
void Updater::save() const { writeFile(s_.data + L"\\update.txt", toUtf8(L"skip\t" + skipped_ + L"\nrest\t" + std::to_wstring(restUntil_) + L"\nasked\t" + std::to_wstring(asked_) + L"\napi\t" + std::to_wstring(apiAfter_) + L"\nready\t" + (file_.empty() ? L"" : next_.version + L"\t" + next_.page + L"\t" + next_.sha256) + L"\n")); }

void Updater::begin() {
    std::string s; readFile(s_.data + L"\\update.txt", s);
    for (auto& l : split(toWide(s), L'\n')) { auto f = split(l, L'\t'); if (f.size() < 2) continue; if (f[0] == L"skip") skipped_ = f[1]; if (f[0] == L"rest") restUntil_ = _wtoll(f[1].c_str()); if (f[0] == L"asked") asked_ = _wtoll(f[1].c_str()); if (f[0] == L"api") apiAfter_ = _wtoll(f[1].c_str()); if (f[0] == L"ready" && f.size() > 3) { next_.version = f[1]; next_.page = f[2]; next_.sha256 = f[3]; } }
    auto exe = folder() + L"\\peek.exe"; if (!next_.version.empty() && compareVersions(next_.version, PEEK_VERSION) > 0 && next_.version != skipped_ && versionOf(exe) == next_.version) { file_ = exe; state_ = L"ready"; } else if (!next_.version.empty()) { DeleteFileW(exe.c_str()); next_ = {}; save(); }
    // The first start of another version: the small files, as the last version left them, are put aside. The newest three stay.
    std::string was; readFile(s_.data + L"\\version.txt", was); if (was == toUtf8(PEEK_VERSION)) return;
    std::thread([folder = s_.data, was] {   // beside the start, not in front of it: 1.5 s on a cold disk. The version is written last, so one that was cut short begins again
    namespace fs = std::filesystem; std::error_code e; fs::path data = folder, back = data / L"Backup" / toWide(was.empty() ? "older" : was); fs::create_directories(back, e);
    for (fs::directory_iterator i(data, e), end; !e && i != end; i.increment(e)) { std::error_code x; auto k = i->path().extension(); if (i->is_regular_file(x) && (k == L".txt" || k == L".json" || k == L".dat")) fs::copy_file(i->path(), back / i->path().filename(), fs::copy_options::overwrite_existing, x); }
    std::vector<std::pair<fs::file_time_type, fs::path>> all; std::error_code q; fs::last_write_time(back, fs::file_time_type::clock::now(), q); for (fs::directory_iterator i(data / L"Backup", q), end; !q && i != end; i.increment(q)) { std::error_code x; all.push_back({ fs::last_write_time(i->path(), x), i->path() }); }
    std::sort(all.begin(), all.end()); for (size_t i = 0; i + 3 < all.size(); i++) { std::error_code x; fs::remove_all(all[i].second, x); }
    writeFile(folder + L"\\version.txt", toUtf8(PEEK_VERSION)); note("update", L"now " PEEK_VERSION L", was " + (was.empty() ? L"unknown" : toWide(was))); }).detach();
}

void Updater::look(bool manual) {
    if (busy_) return; if (!manual && !automatic()) return; busy_ = true; looked_ = GetTickCount64(); why_.clear(); state_ = L"looking"; s_.tellUpdate();
    wchar_t at[512]; std::wstring url = kNews, api = kNewsApi; if (GetEnvironmentVariableW(L"PEEK_TEST_UPDATE_URL", at, 512)) { url = at; api = url + L"-api"; }
    std::thread([hub = s_.hub, url, api, apiFree = time(nullptr) >= apiAfter_ || apiAfter_ - time(nullptr) > kOnceAn, manual, dir = folder(), skipped = skipped_, have = file_.empty() ? std::wstring(PEEK_VERSION) : next_.version, packs = s_.parts.folder(), wanted = s_.parts.wantedNow()] {
        auto* n = new UpdateNews; n->manual = manual; std::string answer;
        int code = 0; bool got = get(url, L"", 4 << 20, answer, &code); if (!got && code == 404) { answer.clear(); code = 429; got = apiFree && get(api, L"", 4 << 20, answer, &(code = 0)); if (apiFree && (code == 403 || code == 429)) n->limited = true; }
        if (!got) { n->failed = true; n->why = code == 403 || code == 429 ? L"GitHub is busy right now. Peek will look again within an hour." : code ? L"GitHub answered with error " + std::to_wstring(code) + L"." : L"GitHub didn't answer. Check your connection."; }
        else {
            if (!readRelease(answer, n->found)) { n->failed = true; n->why = L"The newest release can't be read."; }
            else if (compareVersions(n->found.version, have) > 0 && (manual || n->found.version != skipped)) {
                CreateDirectoryW(dir.c_str(), nullptr); std::wstring part = dir + L"\\peek.part", exe = dir + L"\\peek.exe", from = n->found.url; std::string print;
                if (wchar_t t[512]; GetEnvironmentVariableW(L"PEEK_TEST_UPDATE_FILE", t, 512)) from = t;
                if (!get(from, part, n->found.size, print)) { n->failed = true; n->why = L"The download didn't finish."; }
                else if (toWide(print) != n->found.sha256 || versionOf(part) != n->found.version) { DeleteFileW(part.c_str()); n->failed = true; n->why = L"The download doesn't match what was published, so it was thrown away."; }
                else if (MoveFileExW(part.c_str(), exe.c_str(), MOVEFILE_REPLACE_EXISTING)) { n->file = exe; if (!Parts::fetchFor(n->found, packs, wanted)) note("update", L"a part didn't come yet; the new version gets it itself"); } else { n->failed = true; n->why = L"The download couldn't be saved."; }
            } }
        if (!PostMessageW(hub, kUpdateNews, 0, (LPARAM)n)) delete n; }).detach();
}
void Updater::news(UpdateNews n) {
    busy_ = false; if (n.limited) { apiAfter_ = time(nullptr) + kOnceAn; save(); } if (!n.failed) { asked_ = time(nullptr); save(); }   // a failed check never uses up the wait
    if (n.failed) { state_ = file_.empty() ? L"failed" : L"ready"; why_ = n.why; logLine(Level::Warn, "update", n.why); looked_ = GetTickCount64() - kLookEvery + kLookAgain; }
    else if (!n.file.empty()) { next_ = n.found; file_ = n.file; state_ = L"ready"; if (n.manual) { skipped_.clear(); } restUntil_ = 0; shown_ = false; save(); note("update", next_.version + L" is downloaded and checked"); }
    else state_ = file_.empty() ? L"current" : L"ready";
    s_.tellUpdate(); if (!n.manual) offer();
}
void Updater::tick() {
    s_.importer.tick();
    // Opening Peek again and again asks GitHub once an hour at most.
    if (!looked_) if (long long ago = time(nullptr) - asked_; ago >= 0 && ago < kOnceAn) looked_ = GetTickCount64() - kLookEvery + (kOnceAn - ago) * 1000;   // a clock set back counts as due
    if (!looked_ || GetTickCount64() - looked_ > kLookEvery) look(false); offer(); }

void Updater::offer() {
    if (file_.empty() || shown_ || time(nullptr) < restUntil_ || !s_.last || s_.last->homeShows()) return;   // the home screen has its own card
    shown_ = true; HWND h = s_.last->hwnd();
    card(h, L"Peek " + next_.version + L" is ready", L"It goes in by itself when you close Peek. Your tabs, logins and settings stay.", { L"Restart now", L"Later", L"What's new" }, [this, h](int i) {
        if (i == 0) restart(); else if (i == 2) s_.openUrl(next_.page, false);
        else if (i == 1) { POINT at = cardCorner(); at.y -= (LONG)(147 * scaleOf(h)); closeCard(); showMenu(h, kUpdateMenu, at, true, 220, { { 1, 0xE823, L"In 4 hours", L"" }, { 2, 0xE823, L"Tomorrow", L"" }, { 3, 0xE823, L"In a week", L"" }, {}, { 4, 0xE711, L"Skip this version", L"" } }, [this](int k) { if (k == 4) skip(); else rest(k == 1 ? 4 : k == 2 ? 24 : 168); }); } }, true);
}
void Updater::rest(int hours) { restUntil_ = time(nullptr) + hours * 3600ll; shown_ = false; closeCard(); save(); s_.tellUpdate(); }
void Updater::skip() { skipped_ = next_.version; DeleteFileW(file_.c_str()); file_.clear(); next_ = {}; state_ = L"current"; closeCard(); save(); s_.tellUpdate(); }
void Updater::restart() { if (file_.empty()) return; if (s_.downloads > 0) { if (s_.last) s_.last->say(L"A download is still running. Restart when it's done."); return; } restart_ = true; closeCard(); note("update", L"restarting for " + next_.version); s_.quit(); }
void Updater::turn(bool on) { s_.store.number[L"noupdate"] = on ? 2 : 1; s_.store.saveNumbers(); s_.tellUpdate(); if (on) look(false); }
std::wstring Updater::json() const {
    bool rests = time(nullptr) < restUntil_; return L"{\"state\":\"" + state_ + L"\",\"version\":" + jsonQuote(next_.version) + L",\"page\":" + jsonQuote(next_.page) + L",\"card\":" + (!file_.empty() && !rests ? L"true" : L"false") + L",\"why\":" + jsonQuote(why_) + L",\"auto\":" + (automatic() ? L"true" : L"false") + L",\"now\":\"" PEEK_VERSION L"\"}";
}
bool Updater::swapIn(bool& again) const {
    again = restart_; if (file_.empty()) return false;
    // A running program can't be overwritten, but it can be renamed. If anything fails, the old one goes back.
    auto exe = self(), old = exe.substr(0, exe.find_last_of(L'.')) + L".previous.exe"; if (!DeleteFileW(old.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) old = exe.substr(0, exe.find_last_of(L'.')) + L".previous-" + std::to_wstring(GetCurrentProcessId()) + L".exe";
    // Something newer may have been put here while this Peek was open. An update never goes backwards.
    if (compareVersions(versionOf(exe), next_.version) >= 0) { DeleteFileW(file_.c_str()); note("update", L"the program is already " + versionOf(exe) + L", so " + next_.version + L" was dropped"); return false; }
    if (!MoveFileW(exe.c_str(), old.c_str())) { logLine(Level::Warn, "update", L"the program's folder can't be written"); return false; }
    if (!CopyFileW(file_.c_str(), exe.c_str(), TRUE)) { MoveFileW(old.c_str(), exe.c_str()); logLine(Level::Warn, "update", L"the new version couldn't be put in place"); return false; }
    pressFile(exe, false);
    DeleteFileW(file_.c_str()); return true;
}
