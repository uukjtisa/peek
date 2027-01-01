// String, file and JSON helpers with no window or browser dependency.
#pragma once
#include <map>
#include <functional>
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
// Saving while somebody uses Peek goes through these. A helper thread writes, so a busy disk never holds the window: on a spinning one a save can take seconds.
// The newest text for a file wins, and readFile sees it at once. savesDone waits for all of it, before Peek ends; ms: no longer than that.
void saveLater(const std::wstring& path, const std::string& data); void addLater(const std::wstring& path, const std::string& data);   // addLater: at the end of the file
void runLater(std::function<void()> f); bool savesDone(int ms = -1);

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
