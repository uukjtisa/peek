// The few pieces of cryptography the account list needs. Windows' own library does the work; only Argon2id,
// which Windows doesn't have, is written out here, from RFC 9106 and RFC 7693. Every piece is held by published test vectors.
#pragma once
#include <string>

using Bytes = std::string;      // raw bytes
Bytes sha1(const Bytes& data); Bytes sha256(const Bytes& data); Bytes hmacSha256(const Bytes& key, const Bytes& data);
Bytes pbkdf2(const Bytes& password, const Bytes& salt, unsigned rounds, size_t size = 32);
Bytes hkdfExpand(const Bytes& key, const std::string& info, size_t size = 32);
Bytes argon2id(const Bytes& password, const Bytes& salt, unsigned rounds, unsigned kilobytes, unsigned lanes, size_t size = 32);   // empty if refused
Bytes aesEncrypt(const Bytes& key, const Bytes& iv, const Bytes& plain); bool aesDecrypt(const Bytes& key, const Bytes& iv, const Bytes& secret, Bytes& plain);   // CBC, 256-bit, PKCS#7
Bytes randomBytes(size_t n); bool sameBytes(const Bytes& a, const Bytes& b);     // in constant time
std::string base64(const Bytes& data, bool forUrl = false); bool unbase64(const std::string& text, Bytes& out); std::string hex(const Bytes& data);
void wipe(std::string& s); void wipe(std::wstring& s);
