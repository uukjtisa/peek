#include "net/http.h"
#include "app/version.h"
#include <windows.h>
#include <winhttp.h>

namespace { struct Handle { HINTERNET h; ~Handle() { if (h) WinHttpCloseHandle(h); } operator HINTERNET() const { return h; } }; }
WebAnswer webCall(const std::string& method, const std::wstring& url, const std::vector<std::pair<std::wstring, std::wstring>>& headers, const std::string& body, size_t most) {
    WebAnswer a; URL_COMPONENTSW u{ sizeof u }; wchar_t host[256], path[4096]; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 4096; if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return a;
    bool tls = u.nScheme == INTERNET_SCHEME_HTTPS; if ((!tls || pretendOffline) && wcscmp(host, L"127.0.0.1")) return a;   // unencrypted only to this PC, for the tests
    Handle s{ WinHttpOpen(L"Peek/" PEEK_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0) }; if (!s) return a; WinHttpSetTimeouts(s, 8000, 8000, 15000, 30000);
    Handle c{ WinHttpConnect(s, host, u.nPort, 0) }; Handle r{ c ? WinHttpOpenRequest(c, std::wstring(method.begin(), method.end()).c_str(), path, nullptr, nullptr, nullptr, tls ? WINHTTP_FLAG_SECURE : 0) : nullptr }; if (!r) return a;
    DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES; WinHttpSetOption(r, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);   // a request with a password in it goes where it was sent, and nowhere else
    std::wstring h; for (auto& [k, v] : headers) h += k + L": " + v + L"\r\n"; if (!h.empty()) WinHttpAddRequestHeaders(r, h.c_str(), (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    if (!WinHttpSendRequest(r, nullptr, 0, body.empty() ? nullptr : (void*)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) || !WinHttpReceiveResponse(r, nullptr)) return a;
    DWORD code = 0, n = sizeof code; WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr); std::string b(65536, 0);
    while (WinHttpReadData(r, b.data(), (DWORD)b.size(), &n)) { if (!n) { a.status = (int)code; return a; } a.body.append(b, 0, n); if (a.body.size() > most) break; } a.body.clear(); return a;
}
