// String, file and JSON helpers with no window or browser dependency.
#pragma once
#include <map>
#include <string>
#include <vector>

std::string toUtf8(const std::wstring& s);
std::wstring toWide(const std::string& s);
std::wstring trim(const std::wstring& s);
std::wstring lower(std::wstring s);
bool startsWith(const std::wstring& s, const std::wstring& prefix);
std::vector<std::wstring> split(const std::wstring& s, wchar_t sep);

bool readFile(const std::wstring& path, std::string& out);
// Writes beside the target, then swaps it in, so a crash never leaves half a file.
bool writeFile(const std::wstring& path, const std::string& data);

struct Json {
    enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
    bool flag = false;
    double number = 0;
    std::wstring text;
    std::vector<Json> items;
    std::map<std::wstring, Json> fields;
    const Json& operator[](const std::wstring& key) const;
    // Returns false on malformed input. Accepts a UTF-8 byte order mark.
    static bool parse(const std::string& utf8, Json& out);
};
std::wstring jsonText(const Json& j);
std::wstring jsonQuote(const std::wstring& s);
