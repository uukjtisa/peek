#include "extras/ask.h"
#include <algorithm>
#include <cctype>
#include <vector>

static std::string low(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
static std::string cut(const std::string& s) { size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t"); return a == std::string::npos ? "" : s.substr(a, b - a + 1); }
std::string webDecode(const std::string& s) { std::string o; auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }; for (size_t i = 0; i < s.size(); i++) if (s[i] == '%' && i + 2 < s.size() && hex(s[i + 1]) >= 0 && hex(s[i + 2]) >= 0) { o += (char)(hex(s[i + 1]) * 16 + hex(s[i + 2])); i += 2; } else o += s[i] == '+' ? ' ' : s[i]; return o; }
int readAsk(const std::string& b, WebAsk& o) {
    auto end = b.find("\r\n\r\n"); if (end == std::string::npos) return b.size() > 16384 ? -1 : 0; if (end > 16384) return -1; o = {}; size_t p = b.find("\r\n"); auto first = b.substr(0, p); auto a = first.find(' '), z = first.rfind(' ');
    if (a == std::string::npos || z <= a + 1 || first.compare(z + 1, 7, "HTTP/1.") != 0) return -1; o.method = first.substr(0, a); if (o.method != "GET" && o.method != "POST" && o.method != "HEAD") return -1; auto to = first.substr(a + 1, z - a - 1); if (to[0] != '/' || to.size() > 6000) return -1; for (char c : to) if ((unsigned char)c < 33) return -1;
    auto q = to.find('?'); o.path = to.substr(0, q); if (o.path.find("..") != std::string::npos || o.path.find('\\') != std::string::npos || o.path.find('%') != std::string::npos) return -1;
    if (q != std::string::npos) { auto s = to.substr(q + 1); for (size_t i = 0; i <= s.size();) { auto e = s.find('&', i); if (e == std::string::npos) e = s.size(); auto k = s.substr(i, e - i); auto d = k.find('='); if (!k.empty()) o.query[webDecode(k.substr(0, d))] = d == std::string::npos ? "" : webDecode(k.substr(d + 1)); i = e + 1; } }
    for (size_t i = p + 2; i < end;) { auto e = b.find("\r\n", i); if (e == std::string::npos || e > end) e = end; auto l = b.substr(i, e - i); auto d = l.find(':'); if (d == std::string::npos || !d || l[0] == ' ' || l[0] == '\t') return -1; auto name = low(l.substr(0, d)); if (name.find(' ') != std::string::npos || (o.head.count(name) && (name == "host" || name == "content-length"))) return -1; o.head[name] = cut(l.substr(d + 1)); i = e + 2; }
    if (o.head.count("transfer-encoding")) return -1;   // a length must be told up front
    if (auto n = o.head.find("content-length"); n != o.head.end()) { if (n->second.empty() || n->second.size() > 12 || n->second.find_first_not_of("0123456789") != std::string::npos) return -1; o.length = std::stoll(n->second); } return (int)end + 4;
}
bool goodHost(const std::string& h, int port) { auto d = h.rfind(':'); if (d == std::string::npos || h.substr(d + 1) != std::to_string(port)) return false; auto n = low(h.substr(0, d)); if (n == "localhost") return true; int dots = 0; for (char c : n) if (c == '.') dots++; else if (c < '0' || c > '9') return false; return dots == 3 && n.size() <= 15 && n.front() != '.' && n.back() != '.'; }
bool homeNetwork(unsigned long ip) { auto a = ip >> 24, b = ip >> 16 & 255; return a == 127 || a == 10 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) || (a == 169 && b == 254); }
std::string cookieOf(const WebAsk& a, const std::string& name) { auto h = a.head.find("cookie"); if (h == a.head.end()) return ""; auto& s = h->second; for (size_t i = 0; i < s.size();) { auto e = s.find(';', i); if (e == std::string::npos) e = s.size(); auto k = cut(s.substr(i, e - i)); if (k.compare(0, name.size() + 1, name + "=") == 0) return k.substr(name.size() + 1); i = e + 1; } return ""; }
std::string safeName(const std::string& s) {
    std::string o; for (char c : s) o += (unsigned char)c < 32 || c == 127 || std::string("<>:\"/\\|?*").find(c) != std::string::npos ? '_' : c; if (o.size() > 150) { auto d = o.rfind('.'); auto ext = d == std::string::npos || o.size() - d > 12 ? "" : o.substr(d); size_t n = 150 - ext.size(); while (n && ((unsigned char)o[n] & 0xC0) == 0x80) n--; o = o.substr(0, n) + ext; }
    while (!o.empty() && (o.back() == '.' || o.back() == ' ')) o.pop_back(); while (!o.empty() && (o[0] == ' ' || o[0] == '.')) o.erase(0, 1); auto stem = low(o.substr(0, o.find('.'))); static const std::vector<std::string> no = { "con", "prn", "aux", "nul" }; bool device = std::find(no.begin(), no.end(), stem) != no.end() || (stem.size() == 4 && (stem.substr(0, 3) == "com" || stem.substr(0, 3) == "lpt")); return o.empty() ? "file" : device ? "_" + o : o;
}
bool Pairing::guess(const std::string& c, unsigned long long now) { if (!open(now)) return false; left--; std::string d; for (char k : c) if (k >= '0' && k <= '9') d += k; bool same = d.size() == code.size(); unsigned char x = 0; for (size_t i = 0; same && i < d.size(); i++) x |= d[i] ^ code[i]; if (!same || x) return false; code.clear(); return true; }
