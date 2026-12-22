// The Network part of Peek's monitoring page. Everything here blocks, so it runs on its own thread and
// reports through `tell` with a line of JSON. Nothing runs unless the page asks.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <string>

struct NetJob { std::atomic<bool> stop{ false }; };
using Tell = std::function<void(const std::wstring& json)>;
void netInfo(const Tell& tell);                                // adapter, router, DNS, ISP, public address
void netPath(const Tell& tell);                                // where the connection breaks
void netSpeed(const std::shared_ptr<NetJob>& job, const Tell& tell);
void netSite(const std::wstring& site, const Tell& tell);
void netCompareDns(const Tell& tell);
void netFlushDns(const Tell& tell);
void netLoss(const std::shared_ptr<NetJob>& job, const Tell& tell);
