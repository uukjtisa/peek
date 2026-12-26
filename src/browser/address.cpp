#include "browser/address.h"
#include "common/text.h"
#include <windows.h>
#include <shlwapi.h>
#include <cwctype>

namespace {
bool isDrive(const std::wstring& s) { return s.size() > 2 && iswalpha(s[0]) && s[1] == L':' && (s[2] == L'\\' || s[2] == L'/'); }
bool exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
std::wstring fileUrl(std::wstring path) {
    std::wstring tail;                       // keep ?query or #part when the bare path is the real file
    if (!exists(path)) {
        size_t cut = path.find_first_of(L"?#");
        if (cut != std::wstring::npos && exists(path.substr(0, cut))) { tail = path.substr(cut); path.resize(cut); }
    }
    wchar_t full[4096];
    DWORD n = GetFullPathNameW(path.c_str(), 4096, full, nullptr);
    if (n && n < 4096) path = full;
    auto url = addressOf(path); return url.empty() ? L"" : url + tail;
}
// Everything before the first / ? or #.
std::wstring authority(const std::wstring& s) { return s.substr(0, s.find_first_of(L"/?#")); }
std::wstring bareHost(std::wstring a) {
    size_t at = a.rfind(L'@'); if (at != std::wstring::npos) a = a.substr(at + 1);
    if (!a.empty() && a[0] == L'[') return a.substr(0, a.find(L']') + 1);
    return a.substr(0, a.rfind(L':'));
}
bool isIp(const std::wstring& h) {
    if (!h.empty() && h[0] == L'[' && h.back() == L']') return true;
    auto p = split(h, L'.'); if (p.size() != 4) return false;
    for (auto& x : p) { if (x.empty() || x.size() > 3) return false; for (auto c : x) if (!iswdigit(c)) return false; if (_wtoi(x.c_str()) > 255) return false; }
    return true;
}
bool isLoopback(const std::wstring& h) {
    return h == L"localhost" || h == L"[::1]" || (isIp(h) && startsWith(h, L"127.")) || (h.size() > 10 && h.substr(h.size() - 10) == L".localhost");
}
bool looksLikeHost(const std::wstring& a) {
    std::wstring h = lower(bareHost(a));
    size_t colon = h[0] == L'[' ? a.find(L"]:") : a.rfind(L':');
    if (colon != std::wstring::npos) {
        std::wstring port = a.substr(a.find_last_of(L':') + 1);
        if (port.empty() || port.size() > 5) return false;
        for (auto c : port) if (!iswdigit(c)) return false;
        if (h.empty()) return false;
    }
    if (isLoopback(h) || isIp(h)) return true;
    for (auto c : h) if (!iswalnum(c) && c != L'-' && c != L'.' && c < 128) return false;
    size_t dot = h.rfind(L'.');
    if (dot == std::wstring::npos) return colon != std::wstring::npos;   // mypc:3000
    if (dot == 0 || h.size() - dot < 3 || h.find(L"..") != std::wstring::npos) return false;
    for (size_t i = dot + 1; i < h.size(); i++) if (iswdigit(h[i]) && !startsWith(h.substr(dot), L".xn--")) return false;
    return true;
}
int engine = 0;
std::wstring search(const std::wstring& q) {
    static const wchar_t* const sites[] = { L"https://www.google.com/search?q=", L"https://duckduckgo.com/?q=", L"https://www.bing.com/search?q=", L"https://search.brave.com/search?q=" };
    std::wstring o = sites[engine];
    for (unsigned char c : toUtf8(q)) {
        if (isalnum(c) || strchr("-_.~", c)) o += (wchar_t)c;
        else if (c == ' ') o += L'+';
        else { wchar_t b[4]; swprintf_s(b, L"%%%02X", c); o += b; }
    }
    return o;
}
}

std::wstring toUrl(const std::wstring& typed, const std::wstring& cwd) {
    std::wstring s = trim(typed);
    if (s.size() > 1 && s.front() == L'"' && s.back() == L'"') s = s.substr(1, s.size() - 2);
    if (s.empty()) return L"";
    if (isDrive(s) || startsWith(s, L"\\\\")) return fileUrl(s);
    if (!cwd.empty()) {
        std::wstring p = cwd + L"\\" + s, base = p.substr(0, p.find_first_of(L"?#"));
        if (exists(p) || exists(base)) return fileUrl(p);
    }
    std::wstring low = lower(s);
    if (startsWith(low, L"view-source:")) return s;
    if (startsWith(low, L"peek-extension://")) return L"chrome" + s.substr(4);
    for (auto page : { L"extensions", L"downloads", L"log", L"monitoring", L"home", L"about", L"accounts", L"shield", L"settings", L"shortcuts" }) for (auto scheme : { L"peek://", L"chrome://", L"edge://", L"brave://" }) if (low == std::wstring(scheme) + page || low == std::wstring(scheme) + page + L"/") return std::wstring(L"peek://") + page + L"/";
    size_t sch = s.find(L"://");
    if (sch != std::wstring::npos && sch > 0) {
        bool ok = iswalpha(s[0]) != 0;
        for (size_t i = 0; i < sch; i++) if (!iswalnum(s[i]) && !wcschr(L"+.-", s[i])) ok = false;
        if (ok) return s;
    }
    for (auto p : { L"about:", L"data:", L"mailto:", L"blob:" }) if (startsWith(low, p)) return s;
    std::wstring a = authority(s);
    if (!a.empty() && s.find_first_of(L" \t") == std::wstring::npos && looksLikeHost(a)) {
        std::wstring h = lower(bareHost(a));
        bool plain = isLoopback(h) || isIp(h) || h.find(L'.') == std::wstring::npos;
        return (plain ? L"http://" : L"https://") + s;
    }
    return search(s);
}
std::wstring hostOf(const std::wstring& url) {
    size_t p = url.find(L"://");
    return p == std::wstring::npos ? L"" : lower(bareHost(authority(url.substr(p + 3))));
}
void searchWith(int e) { engine = e >= 0 && e < 4 ? e : 0; }
std::wstring peekName(const std::wstring& url) { return startsWith(lower(url), L"chrome-extension://") ? L"peek" + url.substr(6) : url; }
std::wstring searchUrl(const std::wstring& words) { return search(words); }
std::wstring viewKind(const std::wstring& url) {
    static const wchar_t* const kinds[][2] = { { L"markdown", L" md markdown mdown mkd " }, { L"web", L" html htm xhtml " }, { L"picture", L" png jpg jpeg jfif gif webp avif bmp ico svg " }, { L"video", L" mp4 m4v webm ogv mov mkv avi divx flv f4v wmv asf mpg mpeg vob m2ts 3gp 3g2 rm rmvb dv mxf ogm " }, { L"sound", L" mp3 m4a aac wav ogg oga opus flac m4b mp4a weba mka wma ape wv tta tak mpc amr awb ac3 eac3 dts aiff aif aifc caf au mp2 dsf dff ra mid midi kar rmi rtttl rtx " }, { L"book", L" epub " }, { L"pdf", L" pdf " }, { L"comic", L" cbz " },
        { L"text", L" txt log text nfo srt vtt lrc csv tsv json jsonc map webmanifest xml xaml plist rss yml yaml toml ini cfg conf properties env gitignore gitattributes editorconfig css scss less js mjs cjs jsx ts tsx mts py pyw lua sh bash zsh ps1 psm1 psd1 bat cmd c h cpp hpp cc cxx hh ino java kt kts gradle rs go php sql cs dart rb swift cmake diff patch dockerfile rc tex " } };
    auto p = lower(url.substr(0, url.find_first_of(L"?#"))); auto n = p.substr(p.find_last_of(L"/\\") + 1); size_t dot = n.find_last_of(L'.'); auto e = dot == std::wstring::npos ? n : n.substr(dot + 1); if (e.empty() || e.find(L' ') != std::wstring::npos) return L"";
    if (dot == std::wstring::npos && e != L"dockerfile" && e != L"license" && e != L"readme" && e != L"makefile") return L""; if (dot == std::wstring::npos) return L"text";
    for (auto& k : kinds) if (std::wstring(k[1]).find(L" " + e + L" ") != std::wstring::npos) return k[0]; return L"";
}
bool canShow(const std::wstring& path) {
    if (!viewKind(path).empty()) return true;
    size_t dot = path.find_last_of(L".\\/"); if (dot == std::wstring::npos || path[dot] != L'.') return false;
    static const wchar_t* const kinds = L" .html .htm .xhtml .mhtml .pdf .png .jpg .jpeg .jfif .gif .webp .avif .bmp .ico .svg .mp4 .m4v .webm .ogv .mp3 .m4a .aac .wav .ogg .oga .opus .flac .txt .log .md .json .xml .css .js .mjs ";
    return std::wstring(kinds).find(L" " + lower(path.substr(dot)) + L" ") != std::wstring::npos;
}
std::wstring addressOf(const std::wstring& path) {
    auto p = path; if (startsWith(p, L"\\\\?\\")) p = p.substr(4); bool share = startsWith(p, L"\\\\"); if (share) p = p.substr(2); else if (p.size() < 2 || p[1] != L':') return L"";
    std::wstring o = share ? L"file://" : L"file:///"; for (unsigned char c : toUtf8(p)) if (c == '\\') o += L'/'; else if (c < 128 && (isalnum(c) || strchr("-_.~!$&'()*+,;=:@/", c))) o += (wchar_t)c; else { wchar_t b[4]; swprintf_s(b, L"%%%02X", c); o += b; } return o;
}
std::wstring pathOf(const std::wstring& url) {
    if (!startsWith(lower(url.substr(0, 5)), L"file:")) return L"";
    std::string in = toUtf8(url.substr(5, url.find_first_of(L"?#") == std::wstring::npos ? std::wstring::npos : url.find_first_of(L"?#") - 5)), o;
    auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; };
    for (size_t i = 0; i < in.size(); i++) if (in[i] == '%' && i + 2 < in.size() && hex(in[i + 1]) >= 0 && hex(in[i + 2]) >= 0) { o += (char)(hex(in[i + 1]) * 16 + hex(in[i + 2])); i += 2; } else o += in[i];
    if (o.empty() || o.find('\0') != std::string::npos) return L"";
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, o.data(), (int)o.size(), nullptr, 0); UINT page = n ? CP_UTF8 : CP_ACP; if (!n) n = MultiByteToWideChar(page, 0, o.data(), (int)o.size(), nullptr, 0);   // old addresses may hold the PC's own letters
    std::wstring p(n, 0); MultiByteToWideChar(page, 0, o.data(), (int)o.size(), p.data(), n); for (auto& c : p) if (c == L'/') c = L'\\';
    size_t s = 0; while (s < p.size() && p[s] == L'\\') s++; auto bare = p.substr(s); if (startsWith(lower(bare), L"localhost\\") && s == 2) bare = bare.substr(10);
    if (bare.size() > 1 && iswalpha(bare[0]) && bare[1] == L':') return bare.size() == 2 ? bare + L"\\" : bare;
    return bare.empty() || s < 2 || s == 3 ? L"" : L"\\\\" + bare;   // file://server/share/x
}
std::wstring originOf(const std::wstring& url) {
    std::wstring low = lower(url);
    if (!startsWith(low, L"http://") && !startsWith(low, L"https://")) return L"";
    size_t at = low.find(L"://") + 3; std::wstring a = authority(low.substr(at)); size_t user = a.rfind(L'@');
    if (user != std::wstring::npos) a = a.substr(user + 1);
    return a.empty() ? L"" : low.substr(0, at) + a;
}
std::wstring shortAddress(const std::wstring& url) {
    std::wstring low = lower(url);
    if (startsWith(low, L"file:")) {
        if (std::wstring p = pathOf(url); !p.empty()) {
            size_t cut = p.find_last_of(L"\\/");
            if (cut != std::wstring::npos && cut + 1 < p.size()) return p.substr(cut + 1);
            return p;
        }
        return url;
    }
    std::wstring s = url;
    if (startsWith(low, L"https://")) s = s.substr(8); else if (startsWith(low, L"http://")) s = s.substr(7);
    else if (startsWith(low, L"peek://") && s.back() == L'/') return s.substr(0, s.size() - 1);
    else return peekName(s);
    if (startsWith(lower(s), L"www.")) s = s.substr(4);
    if (!s.empty() && s.back() == L'/' && s.find(L'/') == s.size() - 1) s.pop_back();
    return s;
}
bool samePage(const std::wstring& a, const std::wstring& b) {
    auto key = [](std::wstring u) {
        std::wstring low = lower(u);
        if (startsWith(low, L"file:")) {
            size_t cut = u.find_first_of(L"?#");
            std::wstring tail = cut == std::wstring::npos ? L"" : u.substr(cut);
            if (std::wstring p = pathOf(u); !p.empty()) return L"file:" + lower(p) + tail;
            return low;
        }
        size_t s = u.find(L"://");
        if (s == std::wstring::npos) return u;
        size_t path = u.find_first_of(L"/?#", s + 3);
        std::wstring head = lower(u.substr(0, path)), rest = path == std::wstring::npos ? L"" : u.substr(path);
        return head + (rest == L"/" ? L"" : rest);
    };
    return key(a) == key(b);
}
bool isLocalSite(const std::wstring& url) { return isLoopback(hostOf(url)); }
bool notSecure(const std::wstring& url) { return startsWith(lower(url), L"http://") && !isLoopback(hostOf(url)); }
std::wstring storeId(const std::wstring& url) {
    std::wstring h = hostOf(url);
    if (h != L"chromewebstore.google.com") return L"";
    for (auto& part : split(url.substr(0, url.find_first_of(L"?#")), L'/')) {
        if (part.size() != 32) continue;
        bool ok = true; for (auto c : part) ok &= c >= L'a' && c <= L'p';
        if (ok) return part;
    }
    return L"";
}
// Only the text that must change is touched, and only if the result still reads as JSON.
bool quietDevTools(std::string& s) {
    Json j; if (!Json::parse(s, j) || j.kind != Json::Object) return false; std::string o = s;
    if (size_t d = o.find("\"devtools\":{"); d == std::string::npos) {
        size_t b = o.find('{'); o.insert(b + 1, R"("devtools":{"preferences":{"closeable-tabs":"{\"security\":true,\"welcome\":false}","panel-selected-tab":"\"elements\"","help.show-release-note":"false"}})" + std::string(j.fields.empty() ? "" : ","));
    } else {
        auto swap = [&](const char* key, const std::string& from, const std::string& to) { size_t k = o.find(key, d); if (k == std::string::npos) return; size_t end = k + strlen(key); while (end < o.size() && !(o[end] == '"' && o[end - 1] != '\\')) end++; size_t at = o.find(from, k); if (at != std::string::npos && at < end) o.replace(at, from.size(), to); };
        swap("\"closeable-tabs\":\"", "\\\"welcome\\\":true", "\\\"welcome\\\":false"); swap("\"panel-selected-tab\":\"", "\\\"welcome\\\"", "\\\"elements\\\"");
    }
    if (o == s || !Json::parse(o, j)) return false; s = std::move(o); return true;
}
