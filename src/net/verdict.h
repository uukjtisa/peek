// What a set of pings says about where a connection breaks. No Windows calls, so it can be tested.
#pragma once
#include <string>
#include <vector>

struct Pings { int sent = 0, back = 0; double ms = 0; bool known = false; };   // ms: the middle answer
struct PathReading { bool adapter = false; Pings router, isp, internet; double dnsMs = -1; };   // dnsMs < 0: no answer
struct PathVerdict { std::wstring router, isp, internet; std::wstring kind, title, text; };     // states: good, warn, bad, quiet
PathVerdict judgePath(const PathReading& r);

double middle(std::vector<double> v);                      // median, 0 when empty
struct SpeedReading { double mbps = 0, spread = 0; };      // spread: how much it moved around, 0.10 = 10%
// `bytes` holds the bytes of each slice of `sliceMs`. The start, where a connection is still speeding up, is left out.
SpeedReading judgeSpeed(const std::vector<double>& bytes, double sliceMs);
std::string dnsQuestion(unsigned short id, const std::string& host);   // a packet asking for a host's IPv4 address
