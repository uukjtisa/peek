// Where private tabs live: an engine of their own, with a folder that is thrown away when the last private tab closes. The engine's memory-only
// mode runs no extensions, and two engines also keep a normal and a private RedDot from ever being mixed up.
#pragma once
#include "browser/engine.h"
#include "browser/extensions.h"
#include <functional>
#include <string>
#include <vector>

struct Shared;
class PrivateRoom {
public:
    explicit PrivateRoom(Shared& s) : s_(s) {}
    Engine engine; Extensions ext;
    void begin();                                          // throws away what a crash or a power cut left behind
    bool wanted() const;                                   // false: this tab goes the memory-only way, without extensions (the user's switch, or no empty engine folder is ready yet)
    void open(std::function<void(bool)> then);             // the engine is up, or it couldn't start
    bool on() const { return state_ == Up; }
    void attach(ICoreWebView2* view);                      // the first view exists: the extensions go in
    void armed(std::function<void()> then);                // the shield has its orders here. Never waits longer than 3 seconds
    bool guarded() const { return guarded_; }              // the shield's lists are loaded. Until then Peek's own list of ad servers stands in
    void allowed(const std::wstring& id, bool on);         // the switch "In private tabs" of an extension changed
    void close();                                          // the last private tab is gone, or Peek ends
    void died();                                           // its engine crashed
    std::wstring folder() const { return folder_; }
private:
    enum { Down, Starting, Up } state_ = Down; Shared& s_; std::wstring folder_; int run_ = 0; bool shieldOn_ = false, guarded_ = false; UINT32 pid_ = 0; ULONGLONG began_ = 0;
    std::vector<std::function<void(bool)>> waiting_; std::vector<std::function<void()>> held_;
    void start(); void ready(); void bringSettings(); void erase(const std::wstring& folder, DWORD pid);
};
