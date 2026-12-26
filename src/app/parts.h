// The parts beside the browser: what is here, what the user wants, getting and removing them. Shared by all profiles.
#pragma once
#include "parts/pack.h"
#include <functional>
#include <map>
#include <memory>
#include <windows.h>

struct Shared; struct Release;
class Parts {
public:
    explicit Parts(Shared& s) : s_(s) {}
    void begin(); void settle();                                   // begin: reads the choices. settle: a while after the start, gets what is wanted and missing, and clears what no version needs
    bool here(const std::wstring& name) const;                     // its file is there, without reading it
    void rest(); void forget(const std::wstring& name) { open_.erase(name); }                                                   // the last game is closed: what was opened for the games leaves memory
    bool have(const std::wstring& name); std::string read(const std::wstring& name, const std::string& file);   // empty when the part isn't here
    bool wanted(const std::wstring& name) const; void want(const std::wstring& name, bool on);   // off: it is removed too
    void get(const std::wstring& name, std::function<void(bool ok)> then = {});   // from beside the exe, or from the release of this very version. `then` runs on the main thread
    int done(const std::wstring& name) const;                       // how much of it has arrived, in percent, or -1
    std::wstring json(); std::wstring folder() const; long long size() const;
    static bool fetchFor(const Release& r, const std::wstring& folder, const std::vector<std::wstring>& wanted);   // the updater, on its thread: the next version's parts, before it is called ready
    std::vector<std::wstring> wantedNow() const;
private:
    Shared& s_; std::map<std::wstring, int> choice_; std::map<std::wstring, Pack> open_; struct Coming { int percent = 0; std::vector<std::function<void(bool)>> then; }; std::map<std::wstring, Coming> coming_; std::map<std::wstring, std::wstring> why_;
    static const PartFile* find(const std::wstring& name); std::wstring fileOf(const PartFile& p) const; void tell(); void clean();
};
