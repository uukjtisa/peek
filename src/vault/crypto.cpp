#include "vault/crypto.h"
#include <windows.h>
#include <bcrypt.h>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

static Bytes hashWith(BCRYPT_ALG_HANDLE a, const Bytes& key, const Bytes& data, ULONG size) {
    Bytes o(size, 0); if (BCryptHash(a, key.empty() ? nullptr : (PUCHAR)key.data(), (ULONG)key.size(), (PUCHAR)data.data(), (ULONG)data.size(), (PUCHAR)o.data(), size) < 0) o.clear(); return o;
}
Bytes sha1(const Bytes& d) { return hashWith(BCRYPT_SHA1_ALG_HANDLE, "", d, 20); }
Bytes sha256(const Bytes& d) { return hashWith(BCRYPT_SHA256_ALG_HANDLE, "", d, 32); }
Bytes hmacSha256(const Bytes& k, const Bytes& d) { return hashWith(BCRYPT_HMAC_SHA256_ALG_HANDLE, k.empty() ? Bytes(1, 0) : k, d, 32); }   // an empty key equals a key of zeros
Bytes pbkdf2(const Bytes& p, const Bytes& s, unsigned rounds, size_t size) { Bytes o(size, 0); if (!rounds || BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA256_ALG_HANDLE, (PUCHAR)p.data(), (ULONG)p.size(), (PUCHAR)s.data(), (ULONG)s.size(), rounds, (PUCHAR)o.data(), (ULONG)size, 0) < 0) o.clear(); return o; }
Bytes hkdfExpand(const Bytes& key, const std::string& info, size_t size) { Bytes o, t; for (char n = 1; o.size() < size; n++) { t = hmacSha256(key, t + info + n); if (t.empty()) return ""; o += t; } o.resize(size); return o; }
static bool aes(bool lock, const Bytes& key, Bytes iv, const Bytes& in, Bytes& out) {
    BCRYPT_KEY_HANDLE k = nullptr; if (key.size() != 32 || iv.size() != 16 || BCryptGenerateSymmetricKey(BCRYPT_AES_CBC_ALG_HANDLE, &k, nullptr, 0, (PUCHAR)key.data(), 32, 0) < 0) return false;
    out.assign(in.size() + 16, 0); ULONG n = 0; auto r = (lock ? BCryptEncrypt : BCryptDecrypt)(k, (PUCHAR)in.data(), (ULONG)in.size(), nullptr, (PUCHAR)iv.data(), 16, (PUCHAR)out.data(), (ULONG)out.size(), &n, BCRYPT_BLOCK_PADDING); BCryptDestroyKey(k); out.resize(r < 0 ? 0 : n); return r >= 0;
}
Bytes aesEncrypt(const Bytes& k, const Bytes& iv, const Bytes& p) { Bytes o; return aes(true, k, iv, p, o) ? o : ""; }
bool aesDecrypt(const Bytes& k, const Bytes& iv, const Bytes& s, Bytes& p) { return !s.empty() && s.size() % 16 == 0 && aes(false, k, iv, s, p); }
Bytes randomBytes(size_t n) { Bytes o(n, 0); if (BCryptGenRandom(nullptr, (PUCHAR)o.data(), (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) std::abort(); return o; }   // never go on with a key that isn't random
bool sameBytes(const Bytes& a, const Bytes& b) { if (a.size() != b.size()) return false; unsigned char d = 0; for (size_t i = 0; i < a.size(); i++) d |= a[i] ^ b[i]; return !d; }
std::string base64(const Bytes& d, bool url) {
    const char* t = url ? "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_" : "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string o;
    for (size_t i = 0; i < d.size(); i += 3) { unsigned v = 0; size_t n = d.size() - i < 3 ? d.size() - i : 3; for (size_t k = 0; k < 3; k++) v = v << 8 | (k < n ? (unsigned char)d[i + k] : 0); for (size_t k = 0; k < 4; k++) if (k <= n) o += t[v >> (18 - 6 * k) & 63]; else if (!url) o += '='; }
    return o;
}
bool unbase64(const std::string& s, Bytes& o) {
    o.clear(); unsigned v = 0; int bits = 0; for (char c : s) { if (c == '=') break; int d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' || c == '-' ? 62 : c == '/' || c == '_' ? 63 : -1; if (d < 0) return false; v = v << 6 | d; bits += 6; if (bits >= 8) { bits -= 8; o += (char)(v >> bits & 255); } }
    return true;
}
std::string hex(const Bytes& d) { static const char x[] = "0123456789ABCDEF"; std::string o; for (unsigned char c : d) { o += x[c >> 4]; o += x[c & 15]; } return o; }
void wipe(std::string& s) { if (!s.empty()) SecureZeroMemory(s.data(), s.size()); s.clear(); }
void wipe(std::wstring& s) { if (!s.empty()) SecureZeroMemory(s.data(), s.size() * 2); s.clear(); }

// ---- BLAKE2b (RFC 7693) and Argon2id (RFC 9106) ----
namespace {
using u64 = uint64_t; using u32 = uint32_t;
u64 turn(u64 x, int n) { return x >> n | x << (64 - n); }
Bytes blake2b(const Bytes& in, size_t size) {
    static const u64 iv[8] = { 0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b, 0xa54ff53a5f1d36f1, 0x510e527fade682d1, 0x9b05688c2b3e6c1f, 0x1f83d9abfb41bd6b, 0x5be0cd19137e2179 };
    static const unsigned char s[10][16] = { {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15},{14,10,4,8,9,15,13,6,1,12,0,2,11,7,5,3},{11,8,12,0,5,2,15,13,10,14,3,6,7,1,9,4},{7,9,3,1,13,12,11,14,2,6,5,10,4,0,15,8},{9,0,5,7,2,4,10,15,14,1,11,12,6,8,3,13},{2,12,6,10,0,11,8,3,4,13,7,5,15,14,1,9},{12,5,1,15,14,13,4,10,0,7,6,3,9,2,8,11},{13,11,7,14,12,1,3,9,5,0,15,4,8,6,2,10},{6,15,14,9,11,3,0,8,12,2,13,7,1,4,10,5},{10,2,8,4,7,6,1,5,15,11,9,14,3,12,13,0} };
    u64 h[8]; memcpy(h, iv, 64); h[0] ^= 0x01010000 ^ size; size_t at = 0; u64 count = 0;
    do {
        u64 m[16]{}, v[16]; size_t n = in.size() - at < 128 ? in.size() - at : 128; memcpy(m, in.data() + at, n); at += n; count += n; bool last = at == in.size();
        memcpy(v, h, 64); memcpy(v + 8, iv, 64); v[12] ^= count; if (last) v[14] = ~v[14];
        auto g = [&](int a, int b, int c, int d, u64 x, u64 y) { v[a] += v[b] + x; v[d] = turn(v[d] ^ v[a], 32); v[c] += v[d]; v[b] = turn(v[b] ^ v[c], 24); v[a] += v[b] + y; v[d] = turn(v[d] ^ v[a], 16); v[c] += v[d]; v[b] = turn(v[b] ^ v[c], 63); };
        for (int r = 0; r < 12; r++) { auto* q = s[r % 10]; g(0,4,8,12,m[q[0]],m[q[1]]); g(1,5,9,13,m[q[2]],m[q[3]]); g(2,6,10,14,m[q[4]],m[q[5]]); g(3,7,11,15,m[q[6]],m[q[7]]); g(0,5,10,15,m[q[8]],m[q[9]]); g(1,6,11,12,m[q[10]],m[q[11]]); g(2,7,8,13,m[q[12]],m[q[13]]); g(3,4,9,14,m[q[14]],m[q[15]]); }
        for (int i = 0; i < 8; i++) h[i] ^= v[i] ^ v[i + 8];
    } while (at < in.size());
    return Bytes((char*)h, size);
}
Bytes le(u32 v) { return Bytes((char*)&v, 4); }
Bytes blakeLong(const Bytes& in, u32 size) {
    if (size <= 64) return blake2b(le(size) + in, size); Bytes v = blake2b(le(size) + in, 64), o; u32 left = size;
    while (left > 64) { o += v.substr(0, 32); left -= 32; v = blake2b(v, left > 64 ? 64 : left); } return o + v;
}
struct Block { u64 v[128]; };
void mix(u64* a, u64* b, u64* c, u64* d) {
    auto f = [](u64 x, u64 y) { return x + y + 2 * (u64)(u32)x * (u32)y; };
    *a = f(*a, *b); *d = turn(*d ^ *a, 32); *c = f(*c, *d); *b = turn(*b ^ *c, 24); *a = f(*a, *b); *d = turn(*d ^ *a, 16); *c = f(*c, *d); *b = turn(*b ^ *c, 63);
}
void round16(u64* v, const int* i) { auto g = [&](int a, int b, int c, int d) { mix(v + i[a], v + i[b], v + i[c], v + i[d]); }; g(0,4,8,12); g(1,5,9,13); g(2,6,10,14); g(3,7,11,15); g(0,5,10,15); g(1,6,11,12); g(2,7,8,13); g(3,4,9,14); }
void fill(const Block& x, const Block& y, Block& out, bool add) {
    Block r, z; for (int i = 0; i < 128; i++) r.v[i] = x.v[i] ^ y.v[i]; z = r; int k[16];
    for (int i = 0; i < 8; i++) { for (int j = 0; j < 16; j++) k[j] = 16 * i + j; round16(z.v, k); }
    for (int i = 0; i < 8; i++) { for (int j = 0; j < 8; j++) { k[2 * j] = 16 * j + 2 * i; k[2 * j + 1] = 16 * j + 2 * i + 1; } round16(z.v, k); }
    for (int i = 0; i < 128; i++) { u64 n = r.v[i] ^ z.v[i]; out.v[i] = add ? out.v[i] ^ n : n; }
}
}
Bytes argon2id(const Bytes& password, const Bytes& salt, unsigned rounds, unsigned kb, unsigned lanes, size_t size) {
    if (!rounds || rounds > 100 || !lanes || lanes > 64 || kb < 8 * lanes || kb > 2u << 20 || salt.size() < 8) return "";
    const u32 seg = kb / (4 * lanes), len = seg * 4, total = len * lanes; std::unique_ptr<Block[]> m(new (std::nothrow) Block[total]); if (!m) return "";
    Bytes h0 = blake2b(le(lanes) + le((u32)size) + le(kb) + le(rounds) + le(0x13) + le(2) + le((u32)password.size()) + password + le((u32)salt.size()) + salt + le(0) + le(0), 64);
    for (u32 l = 0; l < lanes; l++) for (u32 i = 0; i < 2; i++) { Bytes b = blakeLong(h0 + le(i) + le(l), 1024); memcpy(m[l * len + i].v, b.data(), 1024); }
    static const Block zero{};
    for (u32 pass = 0; pass < rounds; pass++) for (u32 slice = 0; slice < 4; slice++) for (u32 lane = 0; lane < lanes; lane++) {
        bool fixed = !pass && slice < 2; Block in{}, address{}; auto next = [&] { in.v[6]++; Block t; fill(zero, in, t, false); fill(zero, t, address, false); };   // the first half of the first pass doesn't depend on the password
        if (fixed) { in.v[0] = pass; in.v[1] = lane; in.v[2] = slice; in.v[3] = total; in.v[4] = rounds; in.v[5] = 2; }
        u32 from = !pass && !slice ? 2 : 0; if (fixed && from) next();
        for (u32 i = from; i < seg; i++) {
            u32 col = slice * seg + i, prev = lane * len + (col ? col - 1 : len - 1); if (fixed && i % 128 == 0) next(); u64 r = fixed ? address.v[i % 128] : m[prev].v[0];
            u32 other = !pass && !slice ? lane : (u32)(r >> 32) % lanes; bool same = other == lane;
            u32 area = !pass ? (same ? col - 1 : slice * seg - (i == 0)) : same ? len - seg + i - 1 : len - seg - (i == 0);
            u64 x = (u32)r; x = x * x >> 32; x = area - 1 - (area * x >> 32); u32 start = pass && slice != 3 ? (slice + 1) * seg : 0;
            fill(m[prev], m[other * len + (start + (u32)x) % len], m[lane * len + col], pass > 0);
        } }
    Block last = m[len - 1]; for (u32 l = 1; l < lanes; l++) for (int i = 0; i < 128; i++) last.v[i] ^= m[l * len + len - 1].v[i];
    Bytes o = blakeLong(Bytes((char*)last.v, 1024), (u32)size); SecureZeroMemory(m.get(), sizeof(Block) * total); return o;
}
