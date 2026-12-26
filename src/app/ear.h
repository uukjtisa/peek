// How extensions tell Peek something: a door on this PC only (127.0.0.1), at a secret address that stands in the bridge.
// The engine passes on what a website asks for, but not reliably what an extension's background worker does; an ordinary request always arrives.
// Only the engine's own processes are heard, and they learn nothing: every answer is empty.
#pragma once
#include <atomic>
#include <memory>
#include <string>

struct Shared;
class Ear {
public:
    explicit Ear(Shared& s) : s_(s) {}
    ~Ear();
    int begin(const std::wstring& data);          // the number of the door, 0 when there is none. The same one every time, since extensions are prepared with it
    std::atomic<unsigned long> room = 0;          // the engine of the private tabs, whose news is kept apart
private:
    void hear(unsigned long long k, unsigned short from);
    Shared& s_; unsigned long long door_ = ~0ull; std::shared_ptr<std::atomic<bool>> live_; std::atomic<int> busy_ = 0; int port_ = 0;
};
