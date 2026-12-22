#include "net/standards.h"
#include "common/text.h"
#include <algorithm>
#include <cmath>

std::wstring speedWord(double p) { return p >= 90 ? L"Very fast" : p >= 65 ? L"Fast" : p >= 35 ? L"Average" : p >= 15 ? L"Slow" : L"Very slow"; }
static Standing from(const Json& j, const std::wstring& country, Measure m, double value) {
    Standing s; auto& place = j[L"places"].fields; auto k = place.find(country); auto& points = j[L"points"].items; if (k == place.end() || value <= 0 || (int)k->second[L"v"].items.size() <= (int)m) return s; auto& v = k->second[L"v"].items[(int)m].items; if (v.size() != points.size() || v.size() < 2) return s;
    // Between two known points the share grows with the logarithm of the speed. Past the ends it runs on, and stops at 1 and 99.
    size_t i = 1; while (i + 1 < v.size() && value > v[i].number) i++; double a = std::log((std::max)(.1, v[i - 1].number)), b = std::log((std::max)(.1, v[i].number)), pa = points[i - 1].number, pb = points[i].number, x = std::log(value);
    double p = b > a ? pa + (pb - pa) * (x - a) / (b - a) : x >= b ? pb : pa; p = std::clamp(p, 1., 99.); s.known = true; s.checked = k->second[L"checked"].flag; s.percent = m == Measure::Ping ? 100 - p : p; for (size_t q = 0; q < v.size(); q++) if (points[q].number == 50) s.middle = v[q].number; s.word = speedWord(s.percent); return s;
}
Standing standing(const std::string& data, const std::wstring& country, Measure m, double value) { Json j; return Json::parse(data, j) ? from(j, country, m, value) : Standing{}; }
std::wstring standingsJson(const std::string& data, const std::wstring& country, double down, double up, double ping) {
    Json j; if (!Json::parse(data, j)) return L"null"; auto one = [&](const std::wstring& c) { std::wstring o = L"["; Measure m[] = { Measure::Down, Measure::Up, Measure::Ping }; double v[] = { down, up, ping };
        for (int i = 0; i < 3; i++) { auto s = from(j, c, m[i], v[i]); wchar_t t[80]; swprintf_s(t, L",%.0f,%g,%s]", s.percent, s.middle, s.checked ? L"true" : L"false"); o += (i ? L",[" : L"[") + jsonQuote(s.word) + t; } return o + L"]"; };
    return L"{\"from\":" + jsonQuote(j[L"from"].text) + L",\"country\":" + jsonQuote(country) + L",\"here\":" + (j[L"places"].fields.count(country) && !country.empty() ? one(country) : L"null") + L",\"world\":" + one(L"") + L"}";
}
