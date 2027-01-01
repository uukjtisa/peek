// Windows' own limits on a page's process: how much memory it may hold, and how much of the processor it may use. Shares come from optimize/limit.
#pragma once
#include <windows.h>
#include <map>

class Ceiling {
public:
    ~Ceiling() { lift(); }
    void hold(DWORD pid, HANDLE process, double mb, double cpu);   // 0: not that one. Nothing happens when it is so already
    void lift(DWORD pid); void lift(); bool on(DWORD pid) const { return held_.count(pid) != 0; } void gone(const std::map<DWORD, bool>& alive);
private:
    struct Held { HANDLE process = nullptr, job = nullptr; double mb = 0, cpu = 0; }; std::map<DWORD, Held> held_;
    static void memory(Held& h, double mb); static void processor(Held& h, double cpu); static void end(Held& h);
};
