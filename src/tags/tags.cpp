#include "tags/tags.h"
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>
#pragma warning(disable: 4456 4457 4458)

using Str = std::string; using U8 = unsigned char;
static uint32_t be(const Str& s, size_t p, int n = 4) { uint32_t v = 0; for (int i = 0; i < n; i++) v = v << 8 | (p + i < s.size() ? (U8)s[p + i] : 0); return v; }
static uint64_t be8(const Str& s, size_t p) { return (uint64_t)be(s, p) << 32 | be(s, p + 4); }
static uint32_t le(const Str& s, size_t p) { uint32_t v = 0; for (int i = 3; i >= 0; i--) v = v << 8 | (p + i < s.size() ? (U8)s[p + i] : 0); return v; }
static Str put(uint32_t v, int n = 4) { Str o; for (int i = n - 1; i >= 0; i--) o += (char)(v >> i * 8); return o; }
static Str putLe(uint32_t v) { Str o; for (int i = 0; i < 4; i++) o += (char)(v >> i * 8); return o; }
static bool is(const Str& s, size_t p, const char* w) { size_t n = strlen(w); return p + n <= s.size() && !memcmp(s.data() + p, w, n); }
static bool png(const Str& b) { return is(b, 0, "\x89PNG"); }
static const char* mime(const Str& b) { return png(b) ? "image/png" : "image/jpeg"; }

// ---- letters ----
static void add(Str& o, uint32_t c) { if (c < 0x80) o += (char)c; else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); } else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); } else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); } }
static std::vector<uint32_t> points(const Str& s) { std::vector<uint32_t> o; for (size_t i = 0; i < s.size();) { U8 c = s[i]; int n = c < 0x80 ? 0 : c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0; uint32_t v = n == 0 ? c : c & (0x3F >> n); for (i++; n-- && i < s.size(); i++) v = v << 6 | ((U8)s[i] & 63); o.push_back(v); } return o; }
static Str utf16(const Str& s) { Str o = "\xFF\xFE"; auto w = [&](uint32_t v) { o += (char)v; o += (char)(v >> 8); }; for (auto c : points(s)) if (c > 0xFFFF) { c -= 0x10000; w(0xD800 + (c >> 10)); w(0xDC00 + (c & 0x3FF)); } else w(c); return o; }
static Str fromId3(const Str& b) {   // a text frame: which letters, then the text, up to the first end
    if (b.empty()) return ""; int e = b[0]; Str o; size_t p = 1; if (e == 0) { for (; p < b.size(); p++) if (b[p]) add(o, (U8)b[p]); else if (p + 1 < b.size() && b[p + 1]) o += ", "; else break; return o; } if (e == 3) { for (; p < b.size(); p++) if (b[p]) o += b[p]; else if (p + 1 < b.size() && b[p + 1]) o += ", "; else break; return o; }
    bool big = e == 2; if (e == 1 && p + 1 < b.size()) { big = (U8)b[p] == 0xFE; if ((U8)b[p] == 0xFE || (U8)b[p] == 0xFF) p += 2; }
    auto at = [&](size_t q) -> uint32_t { return big ? (U8)b[q] << 8 | (U8)b[q + 1] : (U8)b[q + 1] << 8 | (U8)b[q]; }; for (; p + 1 < b.size(); p += 2) { uint32_t c = at(p); if (!c) { if (p + 3 < b.size() && at(p + 2)) { o += ", "; continue; } break; } if (c == 0xFEFF) continue; if (c >= 0xD800 && c < 0xDC00 && p + 3 < b.size()) { p += 2; c = 0x10000 + ((c - 0xD800) << 10) + (at(p) - 0xDC00); } add(o, c); } return o;
}
static const char* const kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static Str b64(const Str& s) { Str o; for (size_t i = 0; i < s.size(); i += 3) { uint32_t v = be(s, i, 3); int n = (int)(s.size() - i < 3 ? s.size() - i : 3); for (int k = 0; k < 4; k++) o += k <= n ? kB64[v >> (18 - 6 * k) & 63] : '='; } return o; }
static Str unb64(const Str& s) { Str o; uint32_t v = 0; int n = 0; for (char c : s) { auto* p = c ? strchr(kB64, c) : nullptr; if (!p) continue; v = v << 6 | (uint32_t)(p - kB64); if (++n == 4) { o += put(v, 3); v = 0; n = 0; } } if (n == 3) o += put(v >> 2, 2); else if (n == 2) o += put(v >> 4, 1); return o; }

static bool changes(const SongTags& t) { return t.noCover || !t.cover.empty(); }
static SongTags read(const Str& f) { SongTags o; readTags(f, o); return o; }   // a line the user left alone keeps its own form, also when it holds several artists

// ---- MP3 ----
struct Frame { Str id, body; U8 a = 0, b = 0; };
struct Id3 { bool there = false, plain = true; int ver = 3; size_t end = 0; std::vector<Frame> all; };
static uint32_t safe(const Str& s, size_t p) { return (uint32_t)((U8)s[p] & 127) << 21 | ((U8)s[p + 1] & 127) << 14 | ((U8)s[p + 2] & 127) << 7 | ((U8)s[p + 3] & 127); }
static Str putSafe(uint32_t v) { Str o; for (int i = 3; i >= 0; i--) o += (char)(v >> i * 7 & 127); return o; }
static Id3 id3(const Str& f) {
    Id3 t; if (!is(f, 0, "ID3") || f.size() < 20) return t; t.there = true; t.ver = (U8)f[3]; U8 fl = f[5]; t.end = 10 + (size_t)safe(f, 6) + (fl & 0x10 ? 10 : 0); if (t.end > f.size()) { t.end = 0; t.plain = false; return t; } if ((t.ver != 3 && t.ver != 4) || fl & 0xC0) { t.plain = false; if (t.ver != 3 && t.ver != 4) return t; if (fl & 0x80) return t; }
    size_t p = 10, stop = 10 + (size_t)safe(f, 6); if (fl & 0x40) p += t.ver == 4 ? safe(f, 10) : 4 + be(f, 10);
    while (p + 10 <= stop && f[p]) { Frame k; k.id = f.substr(p, 4); size_t n = t.ver == 4 ? safe(f, p + 4) : be(f, p + 4); for (char c : k.id) if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return t; if (p + 10 + n > stop) { t.plain = false; return t; } k.a = f[p + 8]; k.b = f[p + 9]; k.body = f.substr(p + 10, n); t.all.push_back(k); p += 10 + n; } return t;
}
static Str picOf(const Str& b) { size_t p = 1; while (p < b.size() && b[p]) p++; p += 2; if (b.empty() || p >= b.size()) return ""; if (b[0] == 1 || b[0] == 2) { while (p + 1 < b.size() && (b[p] || b[p + 1])) p += 2; p += 2; } else { while (p < b.size() && b[p]) p++; p++; } return p < b.size() ? b.substr(p) : ""; }
static bool mp3Like(const Str& f) { return is(f, 0, "ID3") || (f.size() > 4 && (U8)f[0] == 0xFF && ((U8)f[1] & 0xE6) > 0xE0 && ((U8)f[1] & 6) == 2); }
static bool writeMp3(Str& f, const SongTags& t, Str& why) {
    auto k = id3(f); if (k.there && !k.plain) { why = "This song keeps its details in an old way that Peek can\xE2\x80\x99t change safely."; return false; } int ver = k.there ? k.ver : 3; std::vector<Frame> out; const auto was = read(f); const bool s1 = was.title == t.title, s2 = was.artist == t.artist, s3 = was.album == t.album;
    auto text = [&](const char* id, const Str& v, bool same) { if (v.empty() || same) return; Frame r; r.id = id; r.body = ver == 4 ? "\x03" + v : "\x01" + utf16(v); out.push_back(r); }; text("TIT2", t.title, s1); text("TPE1", t.artist, s2); text("TALB", t.album, s3);
    if (!t.cover.empty()) { Frame r; r.id = "APIC"; r.body = Str(1, '\0') + mime(t.cover) + Str("\0\x03\0", 3) + t.cover; out.push_back(r); }
    for (auto& r : k.all) if (!(r.id == "TIT2" && !s1) && !(r.id == "TPE1" && !s2) && !(r.id == "TALB" && !s3) && !(r.id == "APIC" && changes(t))) out.push_back(r);
    Str b; for (auto& r : out) b += r.id + (ver == 4 ? putSafe((uint32_t)r.body.size()) : put((uint32_t)r.body.size())) + (char)r.a + (char)r.b + r.body; b += Str(1024, '\0'); if (b.size() >= 1u << 28) { why = "That cover is too big for this file."; return false; }
    Str tail = f.substr(k.end); if (tail.size() > 128 && is(tail, tail.size() - 128, "TAG")) { size_t p = tail.size() - 125; auto old = [&](const Str& v, size_t at) { Str o; for (auto c : points(v)) o += c < 256 ? (char)c : '?'; o.resize(30, '\0'); tail.replace(at, 30, o); }; old(t.title, p); old(t.artist, p + 30); old(t.album, p + 60); }
    f = Str("ID3") + (char)ver + '\0' + '\0' + putSafe((uint32_t)b.size()) + b + tail; return true;
}

// ---- M4A and MP4 ----
struct Box { size_t at = 0, head = 8, size = 0; Str type; };
static std::vector<Box> boxes(const Str& s, size_t p, size_t end, bool* ok = nullptr) { std::vector<Box> o; while (p + 8 <= end) { Box b; b.at = p; uint64_t n = be(s, p); b.type = s.substr(p + 4, 4); if (n == 1) { n = be8(s, p + 8); b.head = 16; } else if (!n) n = end - p; if (n < b.head || p + n > end) { if (ok) *ok = false; return o; } b.size = (size_t)n; o.push_back(b); p += b.size; } if (ok) *ok = p == end; return o; }
static const Box* named(const std::vector<Box>& all, const char* t) { for (auto& b : all) if (b.type == t) return &b; return nullptr; }
static Str boxed(const Str& type, const Str& body) { return put((uint32_t)body.size() + 8) + type + body; }
static bool mp4Like(const Str& f) { return is(f, 4, "ftyp"); }
static size_t metaBody(const Str& s, const Box& m) { return m.at + m.head + (is(s, m.at + m.head + 4, "hdlr") ? 0 : 4); }   // QuickTime leaves the version out
static Str ilstOf(const Str& f) { auto top = boxes(f, 0, f.size()); auto* moov = named(top, "moov"); if (!moov) return ""; auto in = boxes(f, moov->at + moov->head, moov->at + moov->size); auto* u = named(in, "udta"); if (!u) return ""; auto a = boxes(f, u->at + u->head, u->at + u->size); auto* m = named(a, "meta"); if (!m) return ""; auto c = boxes(f, metaBody(f, *m), m->at + m->size); auto* l = named(c, "ilst"); return l ? f.substr(l->at + l->head, l->size - l->head) : ""; }
static Str item(const Str& ilst, const char* type) { for (auto& b : boxes(ilst, 0, ilst.size())) if (b.type == type) for (auto& d : boxes(ilst, b.at + b.head, b.at + b.size)) if (d.type == "data" && d.size > d.head + 8) return ilst.substr(d.at + d.head + 8, d.size - d.head - 8); return ""; }
static bool shift(Str& moov, size_t p, size_t end, size_t from, int64_t by) {   // where each piece of sound lies in the file, moved along with it
    for (auto& b : boxes(moov, p, end)) {
        if (b.type == "trak" || b.type == "mdia" || b.type == "minf" || b.type == "stbl") { if (!shift(moov, b.at + b.head, b.at + b.size, from, by)) return false; }
        else if (b.type == "stco" || b.type == "co64") { bool wide = b.type == "co64"; size_t n = be(moov, b.at + b.head + 4), q = b.at + b.head + 8, w = wide ? 8 : 4; if (n * w > b.size - b.head - 8) return false; for (size_t i = 0; i < n; i++, q += w) { uint64_t v = wide ? be8(moov, q) : be(moov, q); if (v < from) continue; v += by; if (!wide && v > 0xFFFFFFFFull) return false; if (wide) { moov.replace(q, 4, put((uint32_t)(v >> 32))); moov.replace(q + 4, 4, put((uint32_t)v)); } else moov.replace(q, 4, put((uint32_t)v)); } } }
    return true;
}
static bool writeMp4(Str& f, const SongTags& t, Str& why) {
    bool whole = true; auto top = boxes(f, 0, f.size(), &whole); auto* moov = named(top, "moov"); if (!moov || !whole) { why = "This file is not whole, so Peek leaves it as it is."; return false; }
    for (auto& b : top) if (b.type == "moof") for (auto& r : boxes(f, b.at + b.head, b.at + b.size)) if (r.type == "traf") for (auto& h : boxes(f, r.at + r.head, r.at + r.size)) if (h.type == "tfhd" && be(f, h.at + h.head) & 1) { why = "This file is cut in pieces in a way that Peek can\xE2\x80\x99t change safely."; return false; }
    if (named(top, "mfra")) { why = "This file is cut in pieces in a way that Peek can\xE2\x80\x99t change safely."; return false; }
    Str old = ilstOf(f), l; const auto was = read(f); const bool s1 = was.title == t.title, s2 = was.artist == t.artist, s3 = was.album == t.album; auto text = [&](const char* type, const Str& v, bool same) { if (!v.empty() && !same) l += boxed(type, boxed("data", put(1) + put(0) + v)); }; text("\xA9nam", t.title, s1); text("\xA9" "ART", t.artist, s2); text("\xA9" "alb", t.album, s3); if (!t.cover.empty()) l += boxed("covr", boxed("data", put(png(t.cover) ? 14 : 13) + put(0) + t.cover));
    for (auto& b : boxes(old, 0, old.size())) if (!(b.type == "\xA9nam" && !s1) && !(b.type == "\xA9" "ART" && !s2) && !(b.type == "\xA9" "alb" && !s3) && !(b.type == "covr" && changes(t))) l += old.substr(b.at, b.size);
    auto rebuilt = [&](const Str& s, size_t p, size_t end, const char* swap, const Str& with) { Str o; bool done = false; for (auto& b : boxes(s, p, end)) if (b.type == swap && !done) { o += with; done = true; } else if (!(b.type == "free" && !strcmp(swap, "ilst"))) o += s.substr(b.at, b.size); return done ? o : o + with; };
    size_t a = moov->at + moov->head, z = moov->at + moov->size; auto in = boxes(f, a, z); auto* u = named(in, "udta"); Str udta; { Str meta; const Box* m = nullptr; std::vector<Box> ub; if (u) { ub = boxes(f, u->at + u->head, u->at + u->size); m = named(ub, "meta"); }
        if (m) meta = boxed("meta", f.substr(m->at + m->head, metaBody(f, *m) - m->at - m->head) + rebuilt(f, metaBody(f, *m), m->at + m->size, "ilst", boxed("ilst", l))); else meta = boxed("meta", put(0) + boxed("hdlr", put(0) + put(0) + "mdirappl" + Str(9, '\0')) + boxed("ilst", l)); udta = boxed("udta", u ? rebuilt(f, u->at + u->head, u->at + u->size, "meta", meta) : meta); }
    Str m2 = boxed("moov", rebuilt(f, a, z, "udta", udta)); int64_t by = (int64_t)m2.size() - (int64_t)moov->size; if (!shift(m2, 8, m2.size(), moov->at + moov->size, by)) { why = "This file is too big for Peek to change safely."; return false; }
    f = f.substr(0, moov->at) + m2 + f.substr(moov->at + moov->size); return true;
}

// ---- the notes FLAC, Ogg and Opus share ----
struct Notes { Str vendor; std::vector<Str> all; };
static bool named(const Str& line, const char* k) { size_t n = strlen(k); if (line.size() <= n || line[n] != '=') return false; for (size_t i = 0; i < n; i++) if ((line[i] & ~32) != (k[i] & ~32) && line[i] != k[i]) return false; return true; }
static bool readNotes(const Str& b, size_t p, Notes& n) { if (p + 8 > b.size()) return false; uint32_t v = le(b, p); if (p + 8 + v > b.size()) return false; n.vendor = b.substr(p + 4, v); p += 4 + v; uint32_t c = le(b, p); p += 4; while (c--) { if (p + 4 > b.size()) return false; uint32_t l = le(b, p); p += 4; if (p + l > b.size()) return false; n.all.push_back(b.substr(p, l)); p += l; } return true; }
static Str writeNotes(const Notes& n) { Str o = putLe((uint32_t)n.vendor.size()) + n.vendor + putLe((uint32_t)n.all.size()); for (auto& l : n.all) o += putLe((uint32_t)l.size()) + l; return o; }
static Str noted(const Notes& n, const char* k) { for (auto& l : n.all) if (named(l, k)) return l.substr(strlen(k) + 1); return ""; }
static Str picture(const Str& c) { Str m = mime(c); return put(3) + put((uint32_t)m.size()) + m + put(0) + put(0) + put(0) + put(24) + put(0) + put((uint32_t)c.size()) + c; }   // the size in dots may be 0: whoever shows it looks at the picture itself
static Str unpicture(const Str& b) { size_t p = 4; p += 4 + be(b, p); p += 4 + be(b, p); p += 16; uint32_t n = be(b, p); return p + 4 + n <= b.size() ? b.substr(p + 4, n) : ""; }
static void change(Notes& n, const SongTags& t, bool pic) {
    std::vector<Str> o; const bool s1 = noted(n, "TITLE") == t.title, s2 = noted(n, "ARTIST") == t.artist, s3 = noted(n, "ALBUM") == t.album; auto a = [&](const char* k, const Str& v, bool same) { if (!v.empty() && !same) o.push_back(Str(k) + "=" + v); }; a("TITLE", t.title, s1); a("ARTIST", t.artist, s2); a("ALBUM", t.album, s3); if (pic && !t.cover.empty()) o.push_back("METADATA_BLOCK_PICTURE=" + b64(picture(t.cover)));
    for (auto& l : n.all) if (!(!s1 && named(l, "TITLE")) && !(!s2 && named(l, "ARTIST")) && !(!s3 && named(l, "ALBUM")) && !(pic && changes(t) && named(l, "METADATA_BLOCK_PICTURE"))) o.push_back(l); n.all = o;
}

// ---- FLAC ----
struct Block { int type = 0; Str body; };
static bool flac(const Str& f, std::vector<Block>& all, size_t& sound) { if (!is(f, 0, "fLaC")) return false; size_t p = 4; for (;;) { if (p + 4 > f.size()) return false; Block b; b.type = (U8)f[p] & 127; bool last = ((U8)f[p] & 128) != 0; uint32_t n = be(f, p + 1, 3); if (p + 4 + n > f.size()) return false; b.body = f.substr(p + 4, n); all.push_back(b); p += 4 + n; if (last) break; } sound = p; return true; }
static bool writeFlac(Str& f, const SongTags& t, Str& why) {
    std::vector<Block> all, out; size_t sound = 0; if (!flac(f, all, sound) || all.empty()) { why = "This file is not whole, so Peek leaves it as it is."; return false; } Notes n; n.vendor = "Peek"; for (auto& b : all) if (b.type == 4) { Notes k; if (readNotes(b.body, 0, k)) n = k; } change(n, t, false); if (t.cover.size() > 15u << 20) { why = "That cover is too big for this file."; return false; }
    out.push_back(all[0]); out.push_back({ 4, writeNotes(n) }); if (!t.cover.empty()) out.push_back({ 6, picture(t.cover) }); for (size_t i = 1; i < all.size(); i++) if (all[i].type != 4 && all[i].type != 1 && !(all[i].type == 6 && changes(t) && (t.noCover || be(all[i].body, 0) == 3))) out.push_back(all[i]); out.push_back({ 1, Str(1024, '\0') });
    Str o = "fLaC"; for (size_t i = 0; i < out.size(); i++) o += (char)(out[i].type | (i + 1 == out.size() ? 128 : 0)) + put((uint32_t)out[i].body.size(), 3) + out[i].body; f = o + f.substr(sound); return true;
}

// ---- Ogg: Vorbis and Opus ----
struct Page { size_t at = 0, size = 0; uint32_t serial = 0; std::vector<U8> lace; size_t body = 0; };
static bool page(const Str& f, size_t p, Page& g) { if (!is(f, p, "OggS") || p + 27 > f.size()) return false; int n = (U8)f[p + 26]; if (p + 27 + n > f.size()) return false; g.at = p; g.serial = le(f, p + 14); g.lace.clear(); size_t s = 0; for (int i = 0; i < n; i++) { g.lace.push_back((U8)f[p + 27 + i]); s += (U8)f[p + 27 + i]; } g.body = p + 27 + n; g.size = 27 + n + s; return p + g.size <= f.size(); }
static void sign(Str& p) { static uint32_t t[256]; static bool made = [] { for (uint32_t i = 0; i < 256; i++) { uint32_t r = i << 24; for (int k = 0; k < 8; k++) r = r & 0x80000000u ? r << 1 ^ 0x04c11db7 : r << 1; t[i] = r; } return true; }(); (void)made; p.replace(22, 4, Str(4, '\0')); uint32_t c = 0; for (char b : p) c = c << 8 ^ t[(c >> 24 & 255) ^ (U8)b]; p.replace(22, 4, putLe(c)); }
static bool heads(const Str& f, std::vector<Str>& packs, size_t& after, uint32_t& serial, int& pages, bool& opus) {   // the packets before the sound: two in Opus, three in Vorbis. They end with their page
    Page g; if (!page(f, 0, g)) return false; serial = g.serial; opus = is(f, g.body, "OpusHead"); if (!opus && !is(f, g.body, "\x01vorbis")) return false; size_t want = opus ? 2 : 3, p = 0; Str now; pages = 0;
    while (packs.size() < want) { if (!page(f, p, g) || g.serial != serial) return false; pages++; size_t q = g.body; for (size_t i = 0; i < g.lace.size(); i++) { now += f.substr(q, g.lace[i]); q += g.lace[i]; if (g.lace[i] < 255) { packs.push_back(now); now.clear(); if (packs.size() == want && i + 1 != g.lace.size()) return false; } } p += g.size; } after = p; return true;
}
static bool writeOgg(Str& f, const SongTags& t, Str& why) {
    std::vector<Str> packs; size_t after = 0; uint32_t serial = 0; int pages = 0; bool opus = false; why = "Peek can\xE2\x80\x99t change the details of this kind of Ogg file."; if (!heads(f, packs, after, serial, pages, opus)) return false; const size_t lead = opus ? 8 : 7; if (!is(packs[1], 0, opus ? "OpusTags" : "\x03vorbis")) return false;
    Notes n; if (!readNotes(packs[1], lead, n)) return false; change(n, t, true); packs[1] = packs[1].substr(0, lead) + writeNotes(n) + (opus ? "" : "\x01"); Str o; uint32_t seq = 0;
    { Page g; page(f, 0, g); o = f.substr(0, g.size); seq = 1; }
    Str lace, body; bool cont = false; auto flush = [&](bool ends) { Str p = "OggS"; p += '\0'; p += (char)(cont ? 1 : 0); p += ends ? Str(8, '\0') : Str(8, '\xFF'); p += putLe(serial) + putLe(seq++) + Str(4, '\0') + (char)lace.size() + lace + body; sign(p); o += p; lace.clear(); body.clear(); };
    for (size_t k = 1; k < packs.size(); k++) { size_t p = 0; for (;;) { size_t c = packs[k].size() - p; if (c > 255) c = 255; if (lace.size() == 255) { bool any = false; for (char x : lace) any |= (U8)x < 255; flush(any); cont = p > 0; } lace += (char)c; body += packs[k].substr(p, c); p += c; if (c < 255) break; } if (k + 1 == packs.size()) flush(true); }
    for (size_t p = after; p < f.size();) { Page g; if (!page(f, p, g)) { o += f.substr(p); break; } Str b = f.substr(p, g.size); if (g.serial == serial) { b.replace(18, 4, putLe(seq++)); sign(b); } o += b; p += g.size; } f = o; why.clear(); return true;
}

bool readTags(const Str& f, SongTags& o) {
    if (mp4Like(f)) { auto l = ilstOf(f); o.title = item(l, "\xA9nam"); o.artist = item(l, "\xA9" "ART"); o.album = item(l, "\xA9" "alb"); o.cover = item(l, "covr"); return true; }
    if (is(f, 0, "fLaC")) { std::vector<Block> all; size_t s = 0; if (!flac(f, all, s)) return false; for (auto& b : all) { Notes n; if (b.type == 4 && readNotes(b.body, 0, n)) { o.title = noted(n, "TITLE"); o.artist = noted(n, "ARTIST"); o.album = noted(n, "ALBUM"); } if (b.type == 6 && (o.cover.empty() || be(b.body, 0) == 3)) o.cover = unpicture(b.body); } return true; }
    if (is(f, 0, "OggS")) { std::vector<Str> p; size_t a = 0; uint32_t s = 0; int n = 0; bool opus = false; Notes k; if (!heads(f, p, a, s, n, opus) || !readNotes(p[1], opus ? 8 : 7, k)) return false; o.title = noted(k, "TITLE"); o.artist = noted(k, "ARTIST"); o.album = noted(k, "ALBUM"); auto c = noted(k, "METADATA_BLOCK_PICTURE"); if (!c.empty()) o.cover = unpicture(unb64(c)); return true; }
    if (mp3Like(f)) { for (auto& r : id3(f).all) { if (r.id == "TIT2") o.title = fromId3(r.body); if (r.id == "TPE1") o.artist = fromId3(r.body); if (r.id == "TALB") o.album = fromId3(r.body); if (r.id == "APIC" && o.cover.empty()) o.cover = picOf(r.body); } return true; } return false;
}
Str soundOf(const Str& f) {
    if (mp4Like(f)) { Str o; for (auto& b : boxes(f, 0, f.size())) if (b.type == "mdat") o += f.substr(b.at + b.head, b.size - b.head); return o; }
    if (is(f, 0, "fLaC")) { std::vector<Block> all; size_t s = 0; return flac(f, all, s) ? f.substr(s) : ""; }
    if (is(f, 0, "OggS")) { std::vector<Str> k; size_t a = 0; uint32_t s = 0; int n = 0; bool opus = false; if (!heads(f, k, a, s, n, opus)) return ""; Str o; for (size_t p = a; p < f.size();) { Page g; if (!page(f, p, g)) break; o += f.substr(g.body - g.lace.size(), g.size - 27); p += g.size; } return o; }
    if (mp3Like(f)) { auto k = id3(f); size_t e = f.size(); if (e > k.end + 128 && is(f, e - 128, "TAG")) e -= 128; return f.substr(k.end, e - k.end); } return "";
}
bool writeTags(Str& f, const SongTags& t, Str& why) {
    Str n = f; bool ok = false; if (mp4Like(n)) ok = writeMp4(n, t, why); else if (is(n, 0, "fLaC")) ok = writeFlac(n, t, why); else if (is(n, 0, "OggS")) ok = writeOgg(n, t, why); else if (mp3Like(n)) ok = writeMp3(n, t, why); else why = "This kind of file has no place for a title or a cover."; if (!ok) return false;
    auto a = soundOf(f), b = soundOf(n); SongTags got; if (a.empty() || a != b || !readTags(n, got) || got.title != t.title || got.artist != t.artist || got.album != t.album || (!t.cover.empty() && got.cover != t.cover) || (t.noCover && !got.cover.empty())) { why = "Something didn\xE2\x80\x99t come out right, so the file stays as it was."; return false; } f = std::move(n); return true;
}
