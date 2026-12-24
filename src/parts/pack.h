// A part of Peek that comes in a file of its own: the games, the document tools, RedDot. One .pack holds its files, known by
// the fingerprint of the whole. No Windows UI here, so it can be tested.
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

struct PartFile { const wchar_t* name; long long size; const char* sha256; const wchar_t* title = L"", *about = L"", *game = L""; };   // the list in the exe is made while building
std::string printOf(const std::string& bytes);                                  // sha-256, as letters
std::string writePack(const std::vector<std::pair<std::string, std::string>>& files);
class Pack {
public:
    bool open(std::string bytes);                                               // false: not one, or cut off
    const std::string* data() const { return &all_; } bool has(const std::string& name) const { return at_.count(name) > 0; }
    std::string read(const std::string& name) const; std::vector<std::string> names() const;
private:
    std::string all_; std::map<std::string, std::pair<size_t, size_t>> at_;
};
