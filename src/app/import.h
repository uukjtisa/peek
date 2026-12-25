// Bringing everything over from another browser: history, downloads, bookmarks, open tabs, extensions and passwords. Reads only, never writes there.
#pragma once
#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <windows.h>

struct Shared; struct Tab;
class Importer {
public:
    explicit Importer(Shared& s) : s_(s) {}
    void begin(); void asked(Tab* page, const std::wstring& what, const std::wstring& id); std::wstring json() const;
    void tick(); static bool any();                                 // tick: brings in what is new from the browsers the user follows. any: is there another browser on this PC
private:
    struct Who { std::wstring browser, dir, name, path, mail; int visits = -1, downloads = -1, marks = -1, tabs = -1, sites = -1, groups = -1; std::vector<std::pair<std::wstring, std::wstring>> extensions; };
    Shared& s_; std::vector<Who> found_; std::map<std::wstring, long long> follow_; std::wstring step_, result_; int percent_ = -1; bool looking_ = false, looked_ = false; std::shared_ptr<std::atomic<bool>> stop_; ULONGLONG next_ = 0; int bringGroups(const std::vector<struct OtherGroup>& all);
    void look(); void run(const std::wstring& json, bool quiet); void tell(); void save() const; void exportPasswords(const std::wstring& browser, const std::wstring& dir);
};
