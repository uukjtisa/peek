#include "browser/zoom.h"
#include "common/text.h"
#include <cmath>

static const double kSteps[] = { .25, .33, .5, .67, .75, .8, .9, 1, 1.1, 1.25, 1.5, 1.75, 2, 2.5, 3, 4, 5 };
static bool same(double a, double b) { return std::fabs(a - b) < .005; }
std::wstring zoomKey(const std::wstring& url) {
    auto u = lower(url.substr(0, url.find_first_of(L"?#"))); if (startsWith(u, L"file:")) return u; auto at = u.find(L"://"); if (at == std::wstring::npos) return L""; auto kind = u.substr(0, at), host = u.substr(at + 3); host = host.substr(0, host.find(L'/')); if (auto who = host.rfind(L'@'); who != std::wstring::npos) host = host.substr(who + 1);
    if (host.empty() || (kind == L"peek" && host == L"home")) return L""; if (kind == L"http" || kind == L"https") return startsWith(host, L"www.") ? host.substr(4) : host; return kind == L"peek" ? L"peek://" + host : L"";
}
double zoomStep(double now, int way) { if (way > 0) { for (double s : kSteps) if (s > now + .005) return s; return 5; } for (int i = (int)std::size(kSteps) - 1; i >= 0; i--) if (kSteps[i] < now - .005) return kSteps[i]; return .25; }
std::wstring zoomText(double z) { return std::to_wstring((int)std::lround(z * 100)) + L"%"; }
double Zooms::of(const std::wstring& url) const { auto i = sites.find(zoomKey(url)); return i == sites.end() ? 1 : i->second; }
bool Zooms::set(const std::wstring& url, double z) { auto k = zoomKey(url); if (k.empty() || !(z >= .2 && z <= 5.1) || same(of(url), z)) return false; if (same(z, 1)) sites.erase(k); else { if (sites.size() >= 2000 && !sites.count(k)) sites.erase(sites.begin()); sites[k] = z; } return true; }
void Zooms::read(const std::wstring& text) { sites.clear(); for (auto& l : split(text, L'\n')) { auto f = split(l, L'\t'); if (f.size() != 2 || f[1].empty()) continue; int n = _wtoi(f[0].c_str()); if (n >= 20 && n <= 510 && n != 100) sites[f[1]] = n / 100.0; } }
std::wstring Zooms::text() const { std::wstring o; for (auto& [k, z] : sites) o += std::to_wstring((int)std::lround(z * 100)) + L"\t" + k + L"\n"; return o; }
