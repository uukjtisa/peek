#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <tlhelp32.h>
#include "app/ear.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include <random>
#include <thread>

static constexpr size_t kMost = 2 << 20;
Ear::~Ear() { if (live_) *live_ = false; if (door_ != ~0ull) closesocket((SOCKET)door_); }
int Ear::begin(const std::wstring& data) {
    if (port_) return port_; WSADATA d; if (WSAStartup(MAKEWORD(2, 2), &d)) return 0;
    std::string was; const std::wstring file = data + L"\\ear.txt"; int port = readFile(file, was) ? atoi(was.c_str()) : 0; std::random_device any; SOCKET k = INVALID_SOCKET;
    for (int i = 0; i < 30 && k == INVALID_SOCKET; i++) {   // the last Peek may hold it for another moment; after that some other program has it
        if (port < 1024 || port > 65535 || i > 5) port = 20000 + (int)(any() % 12000); SOCKET t = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); if (t == INVALID_SOCKET) return 0; BOOL own = TRUE; setsockopt(t, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char*)&own, sizeof own);
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((u_short)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); if (bind(t, (sockaddr*)&a, sizeof a) == 0 && ::listen(t, 32) == 0) k = t; else { closesocket(t); if (i < 5) Sleep(60); } }
    if (k == INVALID_SOCKET) return 0; SetHandleInformation((HANDLE)k, HANDLE_FLAG_INHERIT, 0); door_ = k; port_ = port; if (auto now = std::to_string(port); now != was) writeFile(file, now); live_ = std::make_shared<std::atomic<bool>>(true);
    std::thread([this, k, live = live_] { while (*live) { sockaddr_in from{}; int n = sizeof from; SOCKET c = accept(k, (sockaddr*)&from, &n); if (c == INVALID_SOCKET) { if (!*live) break; Sleep(50); continue; }
        if (busy_ > 12) { closesocket(c); continue; } busy_++; std::thread([this, c, at = ntohs(from.sin_port), live] { if (*live) hear(c, at); shutdown(c, SD_SEND); closesocket(c); if (*live) busy_--; }).detach(); } }).detach();
    return port_;
}
// Which process is on the other end, and which one started it. The engine asks through a helper of its own, whose parent is the browser process.
static DWORD ownerOf(unsigned short port, int door) {
    DWORD size = 0; GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0); std::string b(size + 4096, 0); size = (DWORD)b.size(); auto* t = (MIB_TCPTABLE_OWNER_PID*)b.data(); if (GetExtendedTcpTable(t, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0) != NO_ERROR) return 0;
    for (DWORD i = 0; i < t->dwNumEntries; i++) if (auto& r = t->table[i]; ntohs((u_short)r.dwLocalPort) == port && ntohs((u_short)r.dwRemotePort) == door) return r.dwOwningPid; return 0;
}
static bool engines(DWORD pid, DWORD& parent) {
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (h == INVALID_HANDLE_VALUE) return false; PROCESSENTRY32W e{ sizeof e }; bool found = false;
    for (BOOL ok = Process32FirstW(h, &e); ok; ok = Process32NextW(h, &e)) if (e.th32ProcessID == pid) { parent = e.th32ParentProcessID; found = lower(e.szExeFile) == L"msedgewebview2.exe"; break; } CloseHandle(h); return found;
}
void Ear::hear(unsigned long long k, unsigned short from) {
    DWORD wait = 3000; setsockopt((SOCKET)k, SOL_SOCKET, SO_RCVTIMEO, (char*)&wait, sizeof wait); setsockopt((SOCKET)k, SOL_SOCKET, SO_SNDTIMEO, (char*)&wait, sizeof wait);
    DWORD parent = 0, who = ownerOf(from, port_); if (!who || !engines(who, parent)) return; const bool secret = room && (who == room || parent == room);
    std::string b; char t[16384]; size_t head = 0, length = 0; auto end = GetTickCount64() + 8000;
    for (;;) { if (!head) if (auto i = b.find("\r\n\r\n"); i != std::string::npos) { head = i + 4; std::string heads = b.substr(0, head); for (auto& c : heads) c = (char)tolower((unsigned char)c); if (auto n = heads.find("\r\ncontent-length:"); n != std::string::npos) length = strtoul(heads.c_str() + n + 17, nullptr, 10); if (length > kMost) return; }
        if ((head && b.size() >= head + length) || b.size() > kMost + 65536) break; if (!head && b.size() > 32768) return; int n = recv((SOCKET)k, t, sizeof t, 0); if (n <= 0 || GetTickCount64() > end) return; b.append(t, n); }
    auto line = b.substr(0, b.find("\r\n")); auto one = line.find(' '), two = line.find(' ', one + 1); if (one == std::string::npos || two == std::string::npos) return; auto how = line.substr(0, one), at = line.substr(one + 1, two - one - 1);
    static const char no[] = "HTTP/1.1 204 No Content\r\nAccess-Control-Allow-Origin: *\r\nAccess-Control-Allow-Methods: GET, POST\r\nAccess-Control-Allow-Headers: *\r\nAccess-Control-Allow-Private-Network: true\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n"; send((SOCKET)k, no, sizeof no - 1, 0); if (how != "GET" && how != "POST") return;
    HWND hub = s_.hub; for (int i = 0; i < 100 && !hub; i++) { Sleep(50); hub = s_.hub; }   // an extension can wake before Peek's first window is there
    auto* go = new std::function<void()>([s = &s_, url = toWide(at), body = b.substr(head, length), secret] { if (auto mark = s->ext.bridgeMark(); !mark.empty() && startsWith(url, mark)) s->extensionTells(url.substr(mark.size()), secret, body); });
    if (!hub || !PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go;
}
