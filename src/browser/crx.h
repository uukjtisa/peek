// Reads a Chrome Web Store package (CRX3): where its zip starts and which key signed its ID.
#pragma once
#include <string>
struct Crx { size_t zipAt = 0; std::string publicKey; std::wstring id; };
bool readCrx(const std::string& bytes, Crx& out);
std::string base64(const std::string& bytes);
// Adds "key" to a manifest so an unpacked copy keeps its store ID.
std::string withKey(const std::string& manifest, const std::string& publicKey);
