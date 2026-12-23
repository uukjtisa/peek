// Addresses of ad and tracker servers, read from the ad blocker's own lists. For private tabs, where the engine runs no extensions.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
class HostList {
public:
    size_t add(const std::string& rules);                 // one list in the engine's rule format; takes only the plain "this server" rules
    void done();                                          // after the last list
    bool has(const std::wstring& host) const;             // it, or a site it belongs to
    size_t size() const { return all_.size(); }
private:
    std::vector<uint64_t> all_;                           // a number for each name: 100,000 names in under a megabyte
};
