#pragma once
#include <string>
#include <vector>

struct CommandLine {
    std::vector<std::wstring> open;   // URLs, already resolved against the caller's folder
    std::wstring addExtension;        // absolute folder
    bool missing = false;             // `error` is about a file that isn't there
    bool reload = false, phone = false, host = false, help = false, version = false;
    std::wstring profile; bool behind = false, start = false, seed = false, forgetGuest = false; std::wstring move, forgetRoom;   // the profile to use, and what a helper process is for
    unsigned long after = 0;          // a restart: wait for this process to end first
    std::wstring data;                // profile folder override, used by the tests
    std::wstring error;
};
CommandLine parseCommandLine(const std::vector<std::wstring>& args, const std::wstring& cwd);
extern const wchar_t* const kUsage;
