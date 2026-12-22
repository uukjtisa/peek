#include "browser/crx.h"
#include "common/text.h"
#include <windows.h>
#include <bcrypt.h>
#include <cstring>
#include <vector>

namespace {
struct Proto {
    const std::string& b; size_t i, end;
    bool varint(unsigned long long& v) {
        v = 0;
        for (int s = 0; s < 64 && i < end; s += 7) { unsigned char c = b[i++]; v |= (unsigned long long)(c & 127) << s; if (c < 128) return true; }
        return false;
    }
    // Next length-delimited field; other kinds are skipped.
    bool next(unsigned& field, size_t& at, size_t& len) {
        while (i < end) {
            unsigned long long t, v;
            if (!varint(t)) return false;
            switch (t & 7) {
            case 0: if (!varint(v)) return false; break;
            case 1: i += 8; break;
            case 5: i += 4; break;
            case 2: if (!varint(v) || v > end - i) return false; field = (unsigned)(t >> 3); at = i; len = (size_t)v; i += len; return true;
            default: return false;
            }
        }
        return false;
    }
};
std::wstring idFrom(const unsigned char* p) {
    std::wstring s;
    for (int i = 0; i < 16; i++) { s += (wchar_t)(L'a' + (p[i] >> 4)); s += (wchar_t)(L'a' + (p[i] & 15)); }
    return s;
}
}
bool readCrx(const std::string& b, Crx& out) {
    if (b.size() < 12 || memcmp(b.data(), "Cr24", 4)) return false;
    unsigned version, head; memcpy(&version, &b[4], 4); memcpy(&head, &b[8], 4);
    if (version != 3 || head > b.size() - 12) return false;
    std::vector<std::string> keys; std::string signedId;
    Proto p{ b, 12, 12 + (size_t)head }; unsigned f; size_t at, len;
    while (p.next(f, at, len)) {
        Proto q{ b, at, at + len }; unsigned g; size_t a, n;
        if (f == 2 || f == 3) { while (q.next(g, a, n)) if (g == 1) keys.push_back(b.substr(a, n)); }
        else if (f == 10000) { while (q.next(g, a, n)) if (g == 1) signedId = b.substr(a, n); }
    }
    if (signedId.size() != 16) return false;
    for (auto& k : keys) {
        unsigned char h[32];
        if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)k.data(), (ULONG)k.size(), h, 32) == 0 && !memcmp(h, signedId.data(), 16)) {
            out.zipAt = 12 + (size_t)head; out.publicKey = k; out.id = idFrom(h);
            return true;
        }
    }
    return false;
}
std::string base64(const std::string& in) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    for (size_t i = 0; i < in.size(); i += 3) {
        unsigned v = (unsigned char)in[i] << 16; int n = 1;
        if (i + 1 < in.size()) { v |= (unsigned char)in[i + 1] << 8; n++; }
        if (i + 2 < in.size()) { v |= (unsigned char)in[i + 2]; n++; }
        o += t[v >> 18]; o += t[v >> 12 & 63]; o += n > 1 ? t[v >> 6 & 63] : '='; o += n > 2 ? t[v & 63] : '=';
    }
    return o;
}
std::string withKey(const std::string& m, const std::string& key) {
    Json j;
    if (!Json::parse(m, j) || j[L"key"].kind == Json::String) return m;
    size_t brace = m.find('{');
    return m.substr(0, brace + 1) + "\"key\":\"" + base64(key) + "\"" + (j.fields.empty() ? "" : ",") + m.substr(brace + 1);
}
