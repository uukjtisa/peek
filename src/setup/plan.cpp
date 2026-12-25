#include "setup/plan.h"
#include "common/text.h"
#include "net/release.h"
#include <algorithm>

SetupWish wishFor(Preset p, const std::vector<SetupPart>& all) {
    SetupWish w; w.preset = p; if (p == Preset::Needed) { w.desktop = w.word = w.open = false; return w; } for (auto& k : all) if (!k.game || k.id == L"chess_engine") w.parts.push_back(k.id); return w;   // chess against the computer was always part of the games
}
bool isSetup(const std::vector<std::wstring>& a) { return !a.empty() && (a[0] == L"--install" || a[0] == L"--uninstall" || a[0] == L"--repair" || a[0] == L"--setup"); }
bool readSetup(const std::vector<std::wstring>& a, const std::vector<SetupPart>& all, SetupWish& w, std::wstring& bad) {
    if (!isSetup(a)) return false; bool remove = a[0] == L"--uninstall", repair = a[0] == L"--repair"; auto preset = Preset::Full; std::wstring dir; std::vector<std::pair<std::wstring, bool>> more; bool silent = false, keep = true, data = false;
    auto known = [&](const std::wstring& n) { return n == L"desktop" || n == L"word" || n == L"open" || n == L"agents" || n == L"start" || std::any_of(all.begin(), all.end(), [&](auto& p) { return p.id == n; }); };
    for (size_t i = 1; i < a.size(); i++) {
        auto& k = a[i]; auto next = [&](std::wstring& to) { if (i + 1 >= a.size()) { bad = k + L" needs a value"; return false; } to = a[++i]; return true; }; std::wstring v;
        if (k == L"--silent") silent = true; else if (k == L"--take-data") data = true; else if (k == L"--dir") { if (!next(dir)) return false; }
        else if (k == L"--preset") { if (!next(v)) return false; if (v == L"needed") preset = Preset::Needed; else if (v == L"full") preset = Preset::Full; else { bad = L"--preset is needed or full, not " + v; return false; } }
        else if (k == L"--data") { if (!next(v)) return false; if (v != L"keep" && v != L"remove") { bad = L"--data is keep or remove, not " + v; return false; } keep = v == L"keep"; }
        else if (k == L"--with" || k == L"--without") { if (!next(v)) return false; for (auto& n : split(v, L',')) if (auto t = trim(n); !t.empty()) { if (!known(t)) { bad = L"There is nothing called " + t + L" to choose"; return false; } more.push_back({ t, k == L"--with" }); } }
        else { bad = L"Unknown option: " + k; return false; } }
    w = wishFor(preset, all); w.remove = remove; w.repair = repair; w.window = a[0] == L"--setup"; w.silent = silent; w.keep = keep; w.data = data; w.dir = dir;
    for (auto& [n, on] : more) { if (n == L"desktop") w.desktop = on; else if (n == L"word") w.word = on; else if (n == L"open") w.open = on; else if (n == L"agents") w.agents = on; else if (n == L"start") w.start = on; else { std::erase(w.parts, n); if (on) w.parts.push_back(n); } }
    if (!dir.empty()) bad = dirTrouble(dir); return bad.empty();
}
SetupCase setupCase(bool bare, const std::wstring& self, const std::wstring& version, const Installed& now, bool used) {
    if (!bare || (!now.exe.empty() && lower(now.exe) == lower(self))) return SetupCase::Off; if (now.exe.empty()) return used ? SetupCase::Off : SetupCase::New;
    int c = now.version.empty() ? 1 : compareVersions(version, now.version); return c > 0 ? SetupCase::Newer : c < 0 ? SetupCase::Off : SetupCase::Same;
}
static std::wstring plain(std::wstring s) { s = lower(trim(s)); if (s.size() > 1 && s.front() == L'"' && s.back() == L'"') s = s.substr(1, s.size() - 2); while (s.size() > 3 && s.back() == L'\\') s.pop_back(); return s; }
std::wstring pathWithout(const std::wstring& path, const std::wstring& dir) { std::wstring o; bool first = true, cut = false; for (auto& p : split(path, L';')) { if (plain(p) == plain(dir)) { cut = true; continue; } o += (first ? L"" : L";") + p; first = false; } return cut ? o : path; }
std::wstring pathWith(const std::wstring& path, const std::wstring& dir) { for (auto& p : split(path, L';')) if (plain(p) == plain(dir)) return path; auto o = path; while (!o.empty() && o.back() == L';') o.pop_back(); return o.empty() ? dir : o + L";" + dir; }
std::wstring dirTrouble(const std::wstring& d) {
    auto l = lower(d); if (d.size() < 4 || d[1] != L':' || d[2] != L'\\' || d.find(L"..") != std::wstring::npos || d.find_first_of(L"/*?\"<>|", 0) != std::wstring::npos) return L"Choose a folder on a drive of this PC, such as D:\\Programs\\Peek";
    if (startsWith(l.substr(1), L":\\windows") || startsWith(l.substr(1), L":\\program files")) return L"Windows guards that folder, so Peek couldn\u2019t update itself there. Choose another one"; return L"";
}
