#include "net/verdict.h"
#include <algorithm>
#include <cmath>

double middle(std::vector<double> v) { if (v.empty()) return 0; std::sort(v.begin(), v.end()); size_t n = v.size() / 2; return v.size() % 2 ? v[n] : (v[n - 1] + v[n]) / 2; }
PathVerdict judgePath(const PathReading& r) {
    auto lost = [](const Pings& p) { return p.sent ? 1.0 - (double)p.back / p.sent : 1.0; };
    auto state = [&](const Pings& p, double slow) -> std::wstring { return !p.known || !p.back ? L"quiet" : lost(p) >= .1 ? L"bad" : p.ms > slow ? L"warn" : L"good"; };
    PathVerdict v; v.router = state(r.router, 40); v.isp = state(r.isp, 150); v.internet = r.internet.back ? state(r.internet, 200) : L"bad";
    auto say = [&](const wchar_t* k, const wchar_t* t, const wchar_t* x) { v.kind = k; v.title = t; v.text = x; return v; };
    if (!r.adapter) { v.router = v.isp = L"quiet"; return say(L"bad", L"This PC isn't connected.", L"Check the cable or Wi-Fi."); }
    bool net = r.internet.back > 0 && lost(r.internet) < .1;
    if (net) {   // the far end answers, so a step that loses pings on the way is only ignoring them
        for (auto* s : { &v.router, &v.isp }) if (*s == L"bad") *s = L"quiet";
        if (r.dnsMs < 0) return say(L"bad", L"Site names can't be looked up.", L"The connection itself works. Try another DNS server.");
        if (v.router == L"warn") return say(L"warn", L"Your router is slow to answer.", L"On Wi-Fi, move closer or use a cable.");
        if (v.internet == L"warn") return say(L"warn", L"Everything is reached, but slowly.", L"Something may be using the connection.");
        return say(L"good", L"Everything looks fine.", L"Data gets through on the whole way.");
    }
    if (v.router == L"bad") return say(L"bad", L"The trouble starts at your router or Wi-Fi.", L"Data is lost before it leaves your home.");
    if (v.router == L"quiet" && !r.isp.back) return say(L"bad", L"Nothing past this PC answers.", L"Restart the router, then check again.");
    return say(L"bad", r.internet.back ? L"Data is being lost at your ISP or past it." : L"Your ISP isn't getting you to the internet.", v.router == L"good" ? L"Your router answers fine. Send your ISP the network report." : L"Send your ISP the network report.");
}
SpeedReading judgeSpeed(const std::vector<double>& bytes, double sliceMs) {
    SpeedReading r; if (bytes.empty() || sliceMs <= 0) return r;
    size_t skip = (std::min)((size_t)(1500 / sliceMs), bytes.size() / 4); std::vector<double> v(bytes.begin() + skip, bytes.end());
    std::sort(v.begin(), v.end()); size_t cut = v.size() / 10; v = std::vector<double>(v.begin() + cut, v.end() - cut);   // the odd stall or burst says nothing
    double sum = 0; for (double b : v) sum += b; double mean = sum / v.size(), var = 0; for (double b : v) var += (b - mean) * (b - mean);
    r.mbps = mean * 8 / (sliceMs / 1000) / 1e6; r.spread = mean > 0 ? std::sqrt(var / v.size()) / mean : 1; return r;
}
std::string dnsQuestion(unsigned short id, const std::string& host) {
    std::string p; p += (char)(id >> 8); p += (char)id; p += std::string("\x01\x00\x00\x01\x00\x00\x00\x00\x00\x00", 10);
    for (size_t i = 0; i <= host.size();) { size_t e = host.find('.', i); if (e == std::string::npos) e = host.size(); if (e == i || e - i > 63) return ""; p += (char)(e - i); p += host.substr(i, e - i); i = e + 1; }
    return p + std::string("\x00\x00\x01\x00\x01", 5);
}
