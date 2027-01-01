#include "common/text.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <thread>
#include <mutex>
#include <optional>
#include <windows.h>
#include <cwctype>

std::string toUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string r(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), n, nullptr, nullptr);
    return r;
}
std::wstring toWide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring r(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), n);
    return r;
}
std::wstring trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && iswspace(s[a])) a++;
    while (b > a && iswspace(s[b - 1])) b--;
    return s.substr(a, b - a);
}
std::wstring lower(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}
bool startsWith(const std::wstring& s, const std::wstring& p) { return s.compare(0, p.size(), p) == 0; }
std::vector<std::wstring> split(const std::wstring& s, wchar_t sep) {
    std::vector<std::wstring> r(1);
    for (wchar_t c : s) if (c == sep) r.emplace_back(); else r.back() += c;
    return r;
}
namespace {
struct Save { std::wstring key, path; std::string data; bool whole = true; std::function<void()> run; };
struct Saves { std::mutex m; std::condition_variable work, idle; std::deque<Save> queue; std::optional<Save> now; bool running = false; };
Saves& saves() { static auto* s = new Saves; return *s; }   // never taken apart: the helper may still write while Peek ends
bool writeNow(const std::wstring& path, const std::string& data); bool addNow(const std::wstring& path, const std::string& data) {
    HANDLE f = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0; bool ok = WriteFile(f, data.data(), (DWORD)data.size(), &n, nullptr) && n == data.size(); CloseHandle(f); return ok;
}
void helper() {
    auto& s = saves(); std::unique_lock l(s.m);
    for (;;) {
        s.work.wait(l, [&] { return !s.queue.empty(); }); s.now = std::move(s.queue.front()); s.queue.pop_front(); l.unlock();
        if (s.now->run) s.now->run(); else for (int i = 0; i < 40 && !(s.now->whole ? writeNow(s.now->path, s.now->data) : addNow(s.now->path, s.now->data)); i++) Sleep(i < 20 ? 25 : 250);   // somebody may be reading it
        l.lock(); s.now.reset(); s.idle.notify_all(); }
}
void hand(Save w) {
    auto& s = saves(); { std::lock_guard l(s.m); if (!s.running) { s.running = true; std::thread(helper).detach(); }
        if (!w.run) for (auto& q : s.queue) if (q.key == w.key) { if (w.whole) { q.data = std::move(w.data); q.whole = true; } else q.data += w.data; return; }
        s.queue.push_back(std::move(w)); } s.work.notify_one();
}
// Waits until nothing of that file is on its way. `text`: what will be in it, when that is known already.
bool pending(const std::wstring& path, std::string* text, bool drop) {
    auto& s = saves(); std::unique_lock l(s.m); if (!s.running) return false; const auto key = lower(path);
    if (drop) std::erase_if(s.queue, [&](auto& q) { return !q.run && q.key == key; });
    for (auto q = s.queue.rbegin(); q != s.queue.rend(); ++q) if (!q->run && q->key == key) { if (text && q->whole) { *text = q->data; return true; } break; }
    if (text && s.now && !s.now->run && s.now->key == key && s.now->whole && std::none_of(s.queue.begin(), s.queue.end(), [&](auto& q) { return !q.run && q.key == key; })) { *text = s.now->data; return true; }
    s.idle.wait(l, [&] { return !(s.now && !s.now->run && s.now->key == key) && std::none_of(s.queue.begin(), s.queue.end(), [&](auto& q) { return !q.run && q.key == key; }); }); return false;
}
}
void saveLater(const std::wstring& path, const std::string& data) { hand({ lower(path), path, data, true, {} }); }
void addLater(const std::wstring& path, const std::string& data) { hand({ lower(path), path, data, false, {} }); }
void runLater(std::function<void()> f) { hand({ {}, {}, {}, true, std::move(f) }); }
bool savesDone(int ms) {
    auto& s = saves(); const ULONGLONG end = GetTickCount64() + (ms < 0 ? 0 : ms); std::unique_lock l(s.m, std::defer_lock); while (!l.try_lock()) { if (ms >= 0 && GetTickCount64() > end) return false; Sleep(1); }
    auto all = [&] { return s.queue.empty() && !s.now; }; if (ms < 0) { s.idle.wait(l, all); return true; } return s.idle.wait_for(l, std::chrono::milliseconds(ms), all);
}
bool readFile(const std::wstring& path, std::string& out) {
    if (pending(path, &out, false)) return true;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(h, &size) && size.QuadPart < 512ll * 1024 * 1024;
    if (ok) {
        out.resize((size_t)size.QuadPart);
        DWORD got = 0;
        ok = ReadFile(h, out.data(), (DWORD)out.size(), &got, nullptr) && got == out.size();
    }
    CloseHandle(h);
    return ok;
}
bool writeFile(const std::wstring& path, const std::string& data) { pending(path, nullptr, true); return writeNow(path, data); }   // an older save of it must not come after this one
namespace { bool writeNow(const std::wstring& path, const std::string& data) {
    if (static const int slow = [] { wchar_t t[16]; return GetEnvironmentVariableW(L"PEEK_TEST_SLOW_DISK", t, 16) ? _wtoi(t) : 0; }(); slow) Sleep(slow);   // the tests pretend a disk that takes this long
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    bool ok = WriteFile(h, data.data(), (DWORD)data.size(), &put, nullptr) && put == data.size();
    CloseHandle(h);
    if (!ok) return false;
    // An antivirus or indexer may hold the old file for a moment; giving up at once would lose the save.
    for (int i = 0; i < 40; i++) {
        if (MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
        if (GetLastError() != ERROR_ACCESS_DENIED && GetLastError() != ERROR_SHARING_VIOLATION) return false;
        Sleep(10);
    }
    return false;
} }

const Json& Json::operator[](const std::wstring& key) const {
    static const Json none;
    auto it = fields.find(key);
    return it == fields.end() ? none : it->second;
}
namespace {
struct Reader {
    std::wstring s;
    size_t i = 0;
    int depth = 0;
    void space() { while (i < s.size() && (s[i] == L' ' || s[i] == L'\t' || s[i] == L'\r' || s[i] == L'\n')) i++; }
    bool word(const wchar_t* w) { std::wstring k = w; if (s.compare(i, k.size(), k)) return false; i += k.size(); return true; }
    bool str(std::wstring& o) {
        if (i >= s.size() || s[i] != L'"') return false;
        for (i++; i < s.size(); i++) {
            wchar_t c = s[i];
            if (c == L'"') { i++; return true; }
            if (c != L'\\') { o += c; continue; }
            if (++i >= s.size()) return false;
            switch (s[i]) {
            case L'n': o += L'\n'; break; case L't': o += L'\t'; break; case L'r': o += L'\r'; break;
            case L'b': o += L'\b'; break; case L'f': o += L'\f'; break;
            case L'u': {
                if (i + 4 >= s.size()) return false;
                unsigned v = 0;
                for (int k = 1; k <= 4; k++) {
                    wchar_t h = s[i + k];
                    if (!iswxdigit(h)) return false;
                    v = v * 16 + (h <= L'9' ? h - L'0' : (h | 32) - L'a' + 10);
                }
                o += (wchar_t)v; i += 4; break;
            }
            default: o += s[i];
            }
        }
        return false;
    }
    bool value(Json& o) {
        space();
        if (i >= s.size() || depth > 100) return false;
        wchar_t c = s[i];
        if (c == L'"') { o.kind = Json::String; return str(o.text); }
        if (c == L'{' || c == L'[') {
            bool obj = c == L'{'; wchar_t end = obj ? L'}' : L']';
            o.kind = obj ? Json::Object : Json::Array; i++; depth++; space();
            if (i < s.size() && s[i] == end) { i++; depth--; return true; }
            for (;;) {
                std::wstring key; Json v; space();
                if (obj) { if (!str(key)) return false; space(); if (i >= s.size() || s[i++] != L':') return false; }
                if (!value(v)) return false;
                if (obj) o.fields[key] = std::move(v); else o.items.push_back(std::move(v));
                space();
                if (i >= s.size()) return false;
                if (s[i] == end) { i++; depth--; return true; }
                if (s[i++] != L',') return false;
            }
        }
        if (word(L"true")) { o.kind = Json::Bool; o.flag = true; return true; }
        if (word(L"false")) { o.kind = Json::Bool; return true; }
        if (word(L"null")) return true;
        const wchar_t* a = s.c_str() + i; wchar_t* e = nullptr;
        if (c != L'-' && !iswdigit(c)) return false;
        o.kind = Json::Number; o.number = wcstod(a, &e); i += e - a;
        return e != a;
    }
};
}
bool Json::parse(const std::string& in, Json& out) {
    Reader r; r.s = toWide(in);
    if (!r.s.empty() && r.s[0] == 0xFEFF) r.i = 1;
    out = Json();
    if (!r.value(out)) return false;
    r.space();
    return r.i == r.s.size();
}
std::wstring jsonText(const Json& j) {
    switch (j.kind) {
    case Json::Bool: return j.flag ? L"true" : L"false";
    case Json::Number: { wchar_t b[40]; if (j.number == (double)(long long)j.number) swprintf_s(b, L"%lld", (long long)j.number); else swprintf_s(b, L"%.17g", j.number); return b; }
    case Json::String: return jsonQuote(j.text);
    case Json::Array: { std::wstring s = L"["; for (auto& v : j.items) s += (s.size() > 1 ? L"," : L"") + jsonText(v); return s + L"]"; }
    case Json::Object: { std::wstring s = L"{"; for (auto& [k, v] : j.fields) s += (s.size() > 1 ? L"," : L"") + jsonQuote(k) + L":" + jsonText(v); return s + L"}"; }
    default: return L"null";
    }
}
std::wstring jsonQuote(const std::wstring& s) {
    std::wstring o = L"\"";
    for (wchar_t c : s) {
        if (c == L'"' || c == L'\\') { o += L'\\'; o += c; }
        else if (c < 32 || c == 0x2028 || c == 0x2029) { wchar_t b[8]; swprintf_s(b, L"\\u%04x", c); o += b; }
        else o += c;
    }
    return o + L"\"";
}
