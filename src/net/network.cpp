#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <windns.h>
#include <winhttp.h>
#include <wlanapi.h>
#include "net/network.h"
#include "net/verdict.h"
#include "common/text.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>

namespace {
using Clock = std::chrono::steady_clock;
double since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
void rest(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
constexpr const wchar_t* kSpeed = L"speed.cloudflare.com";
constexpr const wchar_t* kFar = L"1.1.1.1";
struct Sockets { Sockets() { WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); } ~Sockets() { WSACleanup(); } };

std::wstring num(double v, int digits = 1) { if (!std::isfinite(v)) v = 0; wchar_t b[40]; swprintf_s(b, L"%.*f", digits, v); return b; }
std::wstring yes(bool b) { return b ? L"true" : L"false"; }
IPAddr v4(const std::wstring& s) { in_addr a{}; return InetPtonW(AF_INET, s.c_str(), &a) == 1 ? a.s_addr : 0; }
std::wstring v4(IPAddr a) { in_addr i{}; i.s_addr = a; wchar_t b[32]{}; InetNtopW(AF_INET, &i, b, 32); return b; }
bool homeAddress(IPAddr a) { unsigned h = ntohl(a); return h >> 24 == 10 || h >> 20 == 0xAC1 || h >> 16 == 0xC0A8 || h >> 16 == 0xA9FE || !h; }

// ---- pings ----
struct Pinger {
    HANDLE h = IcmpCreateFile(); ~Pinger() { if (h != INVALID_HANDLE_VALUE) IcmpCloseHandle(h); }
    // The answer's time in ms, or -1. With a small `ttl` a router on the way answers instead, and `who` says which.
    double once(IPAddr to, int ttl = 0, IPAddr* who = nullptr, DWORD wait = 1000) {
        if (h == INVALID_HANDLE_VALUE || !to) return -1; char data[32]{}; BYTE back[sizeof(ICMP_ECHO_REPLY) + 32 + 64]{}; IP_OPTION_INFORMATION o{}; o.Ttl = (UCHAR)ttl;
        auto t = Clock::now(); if (!IcmpSendEcho(h, to, data, sizeof data, ttl ? &o : nullptr, back, sizeof back, wait)) return -1;
        auto& r = *(ICMP_ECHO_REPLY*)back; double ms = since(t); if (r.Status != IP_SUCCESS && !(ttl && r.Status == IP_TTL_EXPIRED_TRANSIT)) return -1;
        if (who) *who = r.Address; return ms;
    }
};
Pings pingAll(IPAddr to, int n, int ttl = 0) {
    Pings p; p.known = to != 0; Pinger k; std::vector<double> v; if (!to) return p;
    for (int i = 0; i < n; i++) { auto t = Clock::now(); double ms = k.once(to, ttl); p.sent++; if (ms >= 0) { p.back++; v.push_back(ms); } rest((std::max)(0, 100 - (int)since(t))); }
    p.ms = middle(v); return p;
}

// ---- https ----
struct Handle { HINTERNET h = nullptr; Handle(HINTERNET x = nullptr) : h(x) {} Handle(const Handle&) = delete; ~Handle() { if (h) WinHttpCloseHandle(h); } operator HINTERNET() const { return h; } };
struct Web {
    Handle session, link; bool secure;
    Web(const std::wstring& host, INTERNET_PORT port, bool tls, int wait = 6000) : session(WinHttpOpen(L"Peek", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)), secure(tls) {
        if (session) { WinHttpSetTimeouts(session, wait, wait, wait, wait); link.h = WinHttpConnect(session, host.c_str(), port, 0); } }
    HINTERNET ask(const wchar_t* verb, const std::wstring& path) { return link ? WinHttpOpenRequest(link, verb, path.c_str(), nullptr, nullptr, nullptr, secure ? WINHTTP_FLAG_SECURE : 0) : nullptr; }
    static int status(HINTERNET r) { DWORD s = 0, n = sizeof s; WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &s, &n, nullptr); return (int)s; }
};
std::string fetch(const std::wstring& host, const std::wstring& path) {
    Web w(host, 443, true); Handle r(w.ask(L"GET", path)); std::string o; char b[2048]; DWORD n = 0;
    if (!r || !WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(r, nullptr) || Web::status(r) != 200) return "";
    while (o.size() < 16384 && WinHttpReadData(r, b, sizeof b, &n) && n) o.append(b, n); return o;
}

// ---- names ----
std::wstring txtRecord(const std::wstring& name) {
    PDNS_RECORDW r = nullptr; std::wstring o; if (DnsQuery_W(name.c_str(), DNS_TYPE_TEXT, DNS_QUERY_STANDARD, nullptr, &r, nullptr) == 0) for (auto* p = r; p && o.empty(); p = p->pNext) if (p->wType == DNS_TYPE_TEXT && p->Data.TXT.dwStringCount) o = p->Data.TXT.pStringArray[0];
    if (r) DnsRecordListFree(r, DnsFreeRecordList); return o;
}
double nameTime(const wchar_t* host) {
    PDNS_RECORDW r = nullptr; auto t = Clock::now(); auto e = DnsQuery_W(host, DNS_TYPE_A, DNS_QUERY_BYPASS_CACHE, nullptr, &r, nullptr); double ms = since(t); if (r) DnsRecordListFree(r, DnsFreeRecordList); return e == 0 ? ms : -1;
}
double askServer(IPAddr server, const std::string& host, unsigned short id) {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); if (s == INVALID_SOCKET) return -1; DWORD wait = 1000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&wait, sizeof wait);
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(53); a.sin_addr.s_addr = server; double ms = -1; auto q = dnsQuestion(id, host); char b[1500]; auto t = Clock::now();
    if (connect(s, (sockaddr*)&a, sizeof a) == 0 && send(s, q.data(), (int)q.size(), 0) > 0) { int n = recv(s, b, sizeof b, 0); if (n >= 12 && b[0] == q[0] && b[1] == q[1] && (b[3] & 15) == 0) ms = since(t); }
    closesocket(s); return ms;
}

// ---- the adapter that carries the traffic ----
struct Adapter { bool found = false; ULONG type = 0; ULONG64 speed = 0; std::wstring about, address, router; std::vector<std::wstring> dns; bool six = false; GUID id{}; };
Adapter adapter() {
    Adapter o; DWORD best = 0; if (GetBestInterface(v4(kFar), &best) != NO_ERROR) return o;
    ULONG n = 32768; std::vector<BYTE> b; ULONG e; do { b.resize(n); e = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, nullptr, (IP_ADAPTER_ADDRESSES*)b.data(), &n); } while (e == ERROR_BUFFER_OVERFLOW);
    if (e != NO_ERROR) return o;
    auto text = [](const SOCKET_ADDRESS& a) { wchar_t t[80]{}; DWORD k = 80; WSAAddressToStringW(a.lpSockaddr, a.iSockaddrLength, nullptr, t, &k); std::wstring s = t; return s.substr(0, s.find(L'%')); };
    for (auto* a = (IP_ADAPTER_ADDRESSES*)b.data(); a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) if (u->Address.lpSockaddr->sa_family == AF_INET6 && (((sockaddr_in6*)u->Address.lpSockaddr)->sin6_addr.u.Byte[0] & 0xE0) == 0x20 && a->FirstGatewayAddress) o.six = true;
        if (a->IfIndex != best) continue;
        o.found = true; o.type = a->IfType; o.speed = a->TransmitLinkSpeed; o.about = a->Description; ConvertInterfaceLuidToGuid(&a->Luid, &o.id);
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) if (u->Address.lpSockaddr->sa_family == AF_INET && o.address.empty()) o.address = text(u->Address);
        for (auto* g = a->FirstGatewayAddress; g; g = g->Next) if (g->Address.lpSockaddr->sa_family == AF_INET && o.router.empty()) o.router = text(g->Address);
        for (auto* d = a->FirstDnsServerAddress; d; d = d->Next) o.dns.push_back(text(d->Address));
    }
    return o;
}
// Only the signal strength. Asking for the network's name would make Windows ask for the PC's location.
int wifiSignal(const GUID& id) {
    HMODULE m = LoadLibraryExW(L"wlanapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return -1;
    auto open = (decltype(&WlanOpenHandle))GetProcAddress(m, "WlanOpenHandle"); auto ask = (decltype(&WlanQueryInterface))GetProcAddress(m, "WlanQueryInterface"); auto shut = (decltype(&WlanCloseHandle))GetProcAddress(m, "WlanCloseHandle"); auto drop = (decltype(&WlanFreeMemory))GetProcAddress(m, "WlanFreeMemory");
    HANDLE h = nullptr; DWORD v = 0, n = 0; int o = -1; void* d = nullptr;
    if (open && ask && shut && drop && open(2, nullptr, &v, &h) == ERROR_SUCCESS) { if (ask(h, &id, wlan_intf_opcode_rssi, nullptr, &n, &d, nullptr) == ERROR_SUCCESS && d) { if (n >= sizeof(LONG)) o = std::clamp(2 * ((int)*(LONG*)d + 100), 0, 100); drop(d); } shut(h, nullptr); }
    FreeLibrary(m); return o;
}
bool hasWord(const std::wstring& s, std::initializer_list<const wchar_t*> words) { auto l = lower(s); for (auto w : words) if (l.find(w) != std::wstring::npos) return true; return false; }
}

void netInfo(const Tell& tell) {
    Sockets on; auto a = adapter(); std::wstring by = !a.found ? L"Not connected" : a.type == IF_TYPE_IEEE80211 ? L"Wi-Fi" : a.type == IF_TYPE_ETHERNET_CSMACD ? L"Cable (Ethernet)" : a.type == 243 || a.type == 244 ? L"Mobile data" : L"Other";
    std::wstring vpn; if (a.type == IF_TYPE_PPP || a.type == IF_TYPE_TUNNEL || hasWord(a.about, { L"vpn", L"wireguard", L"wintun", L"tap-", L"openvpn", L"warp", L"tailscale", L"nordlynx" })) vpn = L"VPN: " + a.about;
    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG p{}; if (WinHttpGetIEProxyConfigForCurrentUser(&p)) { if (p.lpszProxy || p.lpszAutoConfigUrl) vpn += (vpn.empty() ? L"" : L", ") + std::wstring(L"proxy is on"); for (auto* s : { p.lpszProxy, p.lpszProxyBypass, p.lpszAutoConfigUrl }) if (s) GlobalFree(s); }
    std::wstring dns; for (auto& d : a.dns) dns += (dns.empty() ? L"" : L", ") + d; double t = nameTime(L"example.com");
    std::wstring head = L"{\"net\":\"info\",\"by\":" + jsonQuote(by) + L",\"signal\":" + std::to_wstring(a.type == IF_TYPE_IEEE80211 ? wifiSignal(a.id) : -1) + L",\"link\":" + std::to_wstring(a.found && a.speed != ~0ull ? a.speed / 1000000 : 0) + L",\"address\":" + jsonQuote(a.address) + L",\"router\":" + jsonQuote(a.router) +
        L",\"dns\":" + jsonQuote(dns) + L",\"dnsMs\":" + num(t, 0) + L",\"vpn\":" + jsonQuote(vpn) + L",\"six\":" + yes(a.six);
    tell(head + L",\"asking\":true}");
    std::wstring ip, place, isp, land; bool warp = false; for (auto& l : split(toWide(fetch(L"www.cloudflare.com", L"/cdn-cgi/trace")), L'\n')) { if (startsWith(l, L"ip=")) ip = trim(l.substr(3)); if (startsWith(l, L"colo=")) place = trim(l.substr(5)); if (startsWith(l, L"loc=")) land = trim(l.substr(4)); if (trim(l) == L"warp=on") warp = true; }
    if (IPAddr v = v4(ip)) { unsigned h = ntohl(v); std::wstring n = std::to_wstring(h & 255) + L"." + std::to_wstring(h >> 8 & 255) + L"." + std::to_wstring(h >> 16 & 255) + L"." + std::to_wstring(h >> 24);
        auto as = trim(split(txtRecord(n + L".origin.asn.cymru.com"), L'|')[0]); as = as.substr(0, as.find(L' ')); if (!as.empty()) { auto f = split(txtRecord(L"AS" + as + L".asn.cymru.com"), L'|'); isp = (f.size() > 4 ? trim(f[4]) + L" " : L"") + L"(AS" + as + L")"; } }
    tell(head + L",\"asking\":false,\"public\":" + jsonQuote(ip) + L",\"isp\":" + jsonQuote(isp) + L",\"place\":" + jsonQuote(place) + L",\"land\":" + jsonQuote(land) + L",\"warp\":" + yes(warp) + L"}");
}

void netPath(const Tell& tell) {
    Sockets on; auto a = adapter(); PathReading r; r.adapter = a.found; IPAddr remote = v4(kFar), gate = v4(a.router); int ttl = 0;
    if (a.found) {
        Pinger k; for (int i = 1; i <= 6 && !ttl; i++) for (int go = 0; go < 2 && !ttl; go++) { IPAddr who = 0; if (k.once(remote, i, &who, 700) >= 0 && who != remote && who != gate && !homeAddress(who)) ttl = i; }
        std::thread x([&] { r.router = pingAll(gate, 12); }), y([&] { if (ttl) r.isp = pingAll(remote, 12, ttl); }), z([&] { r.internet = pingAll(remote, 12); }); r.dnsMs = nameTime(L"example.com"); x.join(); y.join(); z.join();
    }
    auto v = judgePath(r); auto one = [](const wchar_t* n, const Pings& p, const std::wstring& s) { return std::wstring(L",\"") + n + L"\":{\"state\":" + jsonQuote(s) + L",\"ms\":" + num(p.ms) + L",\"sent\":" + std::to_wstring(p.sent) + L",\"back\":" + std::to_wstring(p.back) + L"}"; };
    tell(L"{\"net\":\"path\"" + one(L"router", r.router, v.router) + one(L"isp", r.isp, v.isp) + one(L"internet", r.internet, v.internet) + L",\"pc\":" + yes(r.adapter) + L",\"kind\":" + jsonQuote(v.kind) + L",\"title\":" + jsonQuote(v.title) + L",\"text\":" + jsonQuote(v.text) + L"}");
}

// Several connections at once, for up to six seconds each way. The slow start is left out (judgeSpeed), and a
// data limit keeps a fast line from eating a data plan.
void netSpeed(const std::shared_ptr<NetJob>& job, const Tell& tell) {
    Sockets on; std::vector<double> idle, busy; std::mutex lock; Pinger k; IPAddr remote = v4(kFar); std::wstring trouble;
    auto stopped = [&] { return job->stop.load(); }; auto say = [&](int phase, double mbps) { tell(L"{\"net\":\"speed\",\"phase\":" + std::to_wstring(phase) + L",\"mbps\":" + num(mbps) + L",\"ping\":" + num(middle(idle)) + L"}"); };
    say(1, 0); for (int i = 0; i < 15 && !stopped(); i++) { double ms = k.once(remote); if (ms >= 0) idle.push_back(ms); rest(60); } say(1, 0);
    bool capped = false; double used = 0;
    auto run = [&](bool up, int threads, double limit) {
        std::atomic<long long> bytes{ 0 }; std::atomic<bool> end{ false }; std::atomic<int> refused{ 0 }; std::vector<std::thread> all; std::vector<double> slices;
        for (int i = 0; i < threads; i++) all.emplace_back([&] {
            Web w(kSpeed, 443, true, 4000); std::vector<char> b(65536); if (up) for (size_t j = 0; j < b.size(); j++) b[j] = (char)(j * 31 ^ j >> 7);
            for (int bad = 0; !end && bad < 3;) {
                Handle r(w.ask(up ? L"POST" : L"GET", up ? L"/__up" : L"/__down?bytes=25000000")); DWORD n = 0, size = up ? 10 * 1024 * 1024 : 0;
                if (!r || !WinHttpSendRequest(r, nullptr, 0, nullptr, 0, size, 0)) { bad++; continue; }
                if (up) { for (DWORD sent = 0; sent < size && !end; sent += n) { if (!WinHttpWriteData(r, b.data(), (std::min)((DWORD)b.size(), size - sent), &n) || !n) { bad++; break; } bytes += n; } if (end) break; if (WinHttpReceiveResponse(r, nullptr) && Web::status(r) != 200) { refused = Web::status(r); bad++; } }
                else { if (!WinHttpReceiveResponse(r, nullptr)) { bad++; continue; } if (Web::status(r) != 200) { refused = Web::status(r); bad++; rest(200); continue; } while (!end && WinHttpReadData(r, b.data(), (DWORD)b.size(), &n) && n) bytes += n; }
            } });
        std::thread p([&] { Pinger q; while (!end) { double ms = q.once(remote); { std::lock_guard g(lock); if (ms >= 0) busy.push_back(ms); } rest(150); } });
        auto start = Clock::now(), mark = start; long long was = 0; double shown = 0;
        while (since(start) < 6000 && !stopped()) {
            rest(100); double ms = since(mark); long long now = bytes; mark = Clock::now(); slices.push_back((now - was) * 100.0 / ms); was = now;
            if (slices.size() % 2 == 0) { size_t n = (std::min)((size_t)5, slices.size()); double s = 0; for (size_t i = slices.size() - n; i < slices.size(); i++) s += slices[i]; shown = s / n * 8 / .1 / 1e6; say(up ? 3 : 2, shown); }
            if (now >= limit) { capped = true; break; }
        }
        end = true; for (auto& t : all) t.join(); p.join(); used += (double)bytes; if (!bytes) trouble = refused == 429 ? L"The test server asked for a break. Try again in a few minutes." : L"The test server didn't answer.";
        return judgeSpeed(slices, 100);
    };
    SpeedReading d, u; if (!stopped()) d = run(false, 6, 140e6); if (!stopped() && trouble.empty()) u = run(true, 4, 60e6);
    if (stopped()) { tell(L"{\"net\":\"speed\",\"phase\":0,\"stopped\":true}"); return; }
    SYSTEMTIME t; GetLocalTime(&t); wchar_t when[40]; swprintf_s(when, L"%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    tell(L"{\"net\":\"speed\",\"phase\":0,\"done\":" + yes(trouble.empty()) + L",\"error\":" + jsonQuote(trouble) + L",\"down\":" + num(d.mbps) + L",\"up\":" + num(u.mbps) + L",\"ping\":" + num(middle(idle)) + L",\"busy\":" + num(middle(busy)) + L",\"spread\":" + num((std::max)(d.spread, u.spread), 2) + L",\"capped\":" + yes(capped) + L",\"mb\":" + num(used / 1e6, 0) + L",\"when\":" + jsonQuote(when) + L"}");
}

void netSite(const std::wstring& typed, const Tell& tell) {
    Sockets on; std::wstring s = trim(typed); bool tls = !startsWith(lower(s), L"http://"); if (size_t i = s.find(L"://"); i != std::wstring::npos) s = s.substr(i + 3); s = s.substr(0, s.find_first_of(L"/?#"));
    int port = tls ? 443 : 80; if (size_t i = s.rfind(L':'); i != std::wstring::npos) { port = _wtoi(s.c_str() + i + 1); s = s.substr(0, i); }
    auto out = [&](const std::wstring& t) { tell(L"{\"net\":\"site\",\"text\":" + jsonQuote(t) + L"}"); };
    if (s.empty() || port < 1 || port > 65535 || s.find_first_of(L" \t@\\") != std::wstring::npos) return out(L"That isn't a site address.");
    ADDRINFOW h{}, * r = nullptr; h.ai_socktype = SOCK_STREAM; auto t = Clock::now(); if (GetAddrInfoW(s.c_str(), std::to_wstring(port).c_str(), &h, &r) || !r) return out(L"Its name can't be found. The address may be wrong, or DNS is failing.");
    double name = since(t), link = -1; for (auto* a = r; a && link < 0; a = a->ai_next) {
        SOCKET k = socket(a->ai_family, SOCK_STREAM, IPPROTO_TCP); if (k == INVALID_SOCKET) continue; u_long nb = 1; ioctlsocket(k, FIONBIO, &nb); t = Clock::now(); connect(k, a->ai_addr, (int)a->ai_addrlen); fd_set w, x; FD_ZERO(&w); FD_SET(k, &w); FD_ZERO(&x); FD_SET(k, &x); timeval tv{ 4, 0 };
        if (select(0, nullptr, &w, &x, &tv) > 0 && FD_ISSET(k, &w)) link = since(t); closesocket(k); }
    FreeAddrInfoW(r); if (link < 0) return out(L"Its name was found, but the site doesn't answer. It may be down or blocked.");
    Web w(s, (INTERNET_PORT)port, tls); Handle q(w.ask(L"GET", L"/")); t = Clock::now(); bool ok = q && WinHttpSendRequest(q, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(q, nullptr);
    out(ok ? L"Name found in " + num(name, 0) + L" ms, connected in " + num(link, 0) + L" ms, answered in " + num(since(t), 0) + L" ms (" + std::to_wstring(Web::status(q)) + L")" : L"It connects, but gives no proper answer" + std::wstring(tls ? L". Its certificate may be wrong." : L"."));
}
void netCompareDns(const Tell& tell) {
    Sockets on; struct S { std::wstring name; IPAddr at; double ms = -1; }; std::vector<S> all; for (auto& d : adapter().dns) if (IPAddr a = v4(d)) { all.push_back({ L"yours (" + d + L")", a }); break; }
    all.push_back({ L"Cloudflare", v4(L"1.1.1.1") }); all.push_back({ L"Google", v4(L"8.8.8.8") }); all.push_back({ L"Quad9", v4(L"9.9.9.9") });
    const char* hosts[] = { "google.com", "youtube.com", "wikipedia.org", "github.com", "microsoft.com", "example.com" }; std::vector<std::thread> t;
    for (auto& s : all) t.emplace_back([&s, &hosts] { std::vector<double> v; unsigned short id = 7; for (auto h : hosts) { double ms = askServer(s.at, h, id++); if (ms >= 0) v.push_back(ms); } if (v.size() >= 3) s.ms = middle(v); });
    for (auto& x : t) x.join(); std::stable_sort(all.begin(), all.end(), [](auto& a, auto& b) { return (a.ms < 0 ? 1e9 : a.ms) < (b.ms < 0 ? 1e9 : b.ms); });
    std::wstring o; for (auto& s : all) o += (o.empty() ? L"" : L", ") + s.name + (s.ms < 0 ? L" no answer" : L" " + num(s.ms, 0) + L" ms"); tell(L"{\"net\":\"dns\",\"text\":" + jsonQuote(o) + L"}");
}
void netFlushDns(const Tell& tell) {
    BOOL ok = FALSE; if (HMODULE m = LoadLibraryExW(L"dnsapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) { if (auto f = (BOOL(WINAPI*)())(void*)GetProcAddress(m, "DnsFlushResolverCache")) ok = f(); FreeLibrary(m); }
    tell(std::wstring(L"{\"net\":\"flush\",\"text\":\"") + (ok ? L"Cleared" : L"Windows didn't allow it") + L"\"}");
}
void netLoss(const std::shared_ptr<NetJob>& job, const Tell& tell) {
    Pinger k; IPAddr remote = v4(kFar); int back = 0, sent = 0; std::vector<double> v; auto out = [&](const std::wstring& t, bool done) { tell(L"{\"net\":\"loss\",\"done\":" + yes(done) + L",\"text\":" + jsonQuote(t) + L"}"); };
    for (; sent < 100 && !job->stop; ) { auto t = Clock::now(); double ms = k.once(remote); sent++; if (ms >= 0) { back++; v.push_back(ms); } if (sent % 10 == 0 && sent < 100) out(std::to_wstring(sent) + L" of 100 sent, " + std::to_wstring(sent - back) + L" lost", false); rest((std::max)(0, 180 - (int)since(t))); }
    out(!back ? L"No answers at all. Pings may be blocked on this network." : std::to_wstring(sent) + L" sent, " + std::to_wstring(back) + L" came back" + (back < sent ? L", " + num(100.0 * (sent - back) / sent, 0) + L"% lost" : L"") + L". Slowest " + num(*std::max_element(v.begin(), v.end()), 0) + L" ms", true);
}
