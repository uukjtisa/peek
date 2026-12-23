#include "profile/profiles.h"
#include "common/text.h"
#include <algorithm>
#include <cwctype>
#include <random>

Profile* Profiles::find(const std::wstring& id) { for (auto& p : all) if (p.id == id) return &p; return nullptr; }
const Profile* Profiles::find(const std::wstring& id) const { return const_cast<Profiles*>(this)->find(id); }
bool goodProfileId(const std::wstring& id) {
    if (id == kMain || id == kGuest) return true;
    return id.size() == 9 && id[0] == L'p' && std::all_of(id.begin() + 1, id.end(), [](wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f'); });
}
std::wstring newProfileId(const Profiles& p) {
    std::random_device r; for (;;) { wchar_t b[16]; swprintf_s(b, L"p%08x", (unsigned)r()); if (!p.find(b)) return b; }
}
std::wstring cleanName(const std::wstring& name) { std::wstring o; for (wchar_t c : name) o += c < 32 ? L' ' : c; o = trim(o); if (o.size() > 24) { o.resize(24); if (o.back() >= 0xD800 && o.back() < 0xDC00) o.pop_back(); } return trim(o); }
std::wstring firstLetter(const std::wstring& n) { if (n.empty()) return L"?"; if (n.size() > 1 && n[0] >= 0xD800 && n[0] < 0xDC00) return n.substr(0, 2); return std::wstring(1, (wchar_t)towupper(n[0])); }
static bool goodPic(const std::wstring& p) {
    if (p.empty()) return true; if (p[0] != L'@') return p.size() == 4 && std::all_of(p.begin(), p.end(), [](wchar_t c) { return iswxdigit(c) && c < 128; });
    return p.size() > 5 && p.size() < 64 && p.compare(p.size() - 4, 4, L".png") == 0 && std::all_of(p.begin() + 1, p.end() - 4, [](wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') || c == L'-'; });
}
Profiles readProfiles(const std::string& text) {
    Profiles o; Json j; if (!Json::parse(text, j)) j = {};
    for (auto& k : j[L"profiles"].items) {
        Profile p; p.id = k[L"id"].text; p.name = cleanName(k[L"name"].text); p.pic = k[L"pic"].text; p.color = std::clamp((int)k[L"color"].number, 0, 7); p.lock = k[L"lock"].flag; p.line = k[L"line"].flag;
        if (!goodProfileId(p.id) || p.id == kGuest || o.find(p.id) || o.all.size() >= 50) continue; if (p.name.empty()) p.name = L"Unnamed"; if (!goodPic(p.pic)) p.pic.clear(); o.all.push_back(p);
    }
    auto m = std::find_if(o.all.begin(), o.all.end(), [](auto& p) { return p.id == kMain; }); if (m == o.all.end()) o.all.insert(o.all.begin(), Profile{ kMain, L"Personal" }); else std::rotate(o.all.begin(), m, m + 1);
    o.links = j[L"links"].text; if (!o.find(o.links)) o.links.clear(); o.straight = j[L"straight"].flag; return o;
}
std::string writeProfiles(const Profiles& p) {
    std::wstring s = L"{\"profiles\":["; auto yes = [](bool b) { return b ? L"true" : L"false"; };
    for (auto& k : p.all) s += (&k == &p.all[0] ? L"" : L",\n") + std::wstring(L"{\"id\":") + jsonQuote(k.id) + L",\"name\":" + jsonQuote(k.name) + L",\"pic\":" + jsonQuote(k.pic) + L",\"color\":" + std::to_wstring(k.color) + L",\"lock\":" + yes(k.lock) + L",\"line\":" + yes(k.line) + L"}";
    return toUtf8(s + L"],\"links\":" + jsonQuote(p.links) + L",\"straight\":" + yes(p.straight) + L"}\n");
}
std::wstring profileFolder(const std::wstring& root, const std::wstring& id) { return id == kMain || !goodProfileId(id) ? root : id == kGuest ? root + L"\\Guest" : root + L"\\Profiles\\" + id; }
std::wstring hubClass(const std::wstring& data) { unsigned h = 2166136261u; for (wchar_t c : lower(data)) h = (h ^ c) * 16777619u; return L"Peek." + std::to_wstring(h); }
std::wstring whereTo(const Profiles& p, bool asked, const std::wstring& last, const std::function<bool(const std::wstring&)>& running) {
    if (!p.many()) return kMain; bool known = p.find(last) != nullptr;
    if (!asked) return p.straight ? (known ? last : kMain) : L"";
    if (!p.links.empty()) return p.links;
    if (known && running(last)) return last;
    for (auto& k : p.all) if (running(k.id)) return k.id;
    return p.straight ? (known ? last : kMain) : L"";
}
