#include "app/skills.h"
#include "app/file_types.h"
#include "app/launch.h"
#include "app/version.h"
#include "common/log.h"
#include "common/text.h"
#include "net/release.h"
#include "vault/crypto.h"
#include <windows.h>
#include <shlobj.h>
#include <algorithm>

// What earlier versions wrote, so theirs is not taken for a file someone changed. Later ones are in the record.
static const char* const kShipped[] = { "93A241FE9A7C9AD5DD9EABF3E6A149644AB5E7C01D7D010C5458CA9F3DE7ADF8", "7B26CC3954599CB8C38F2E57825D06B98F9F5725B14823EEB27EB3FD8603F2C4", "81E659826A5D877F0B010CC6C6C84ED3ADE23D0F381B8954F9B4C7149769F2DE", "4AA744F5F10516FE5F6D7F33B37B3814C85E455264362E84A81360FBB228BACF" };
static const wchar_t* const kPrograms[] = { L"claude", L"codex" };
static std::string plain(std::string s) { s.erase(std::remove(s.begin(), s.end(), '\r'), s.end()); return s; }
static std::string sum(const std::string& s) { return hex(sha256(plain(s))); }
static std::wstring testHome() { wchar_t t[MAX_PATH]; return GetEnvironmentVariableW(L"PEEK_TEST_DESKTOP", t, MAX_PATH) ? t : L""; }
static std::wstring folderFor(const std::wstring& program) {
    auto home = testHome(); if (home.empty()) { PWSTR p = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &p))) home = p; CoTaskMemFree(p); if (home.empty()) return L""; }
    return home + (program == L"codex" ? L"\\.agents" : L"\\.claude") + L"\\skills\\peek";
}
static Json record(const std::wstring& root) { std::string t; Json j; if (!readFile(root + L"\\agent-skills.json", t) || !Json::parse(t, j) || j.kind != Json::Object) { j = {}; j.kind = Json::Object; } return j; }
static void remember(const std::wstring& root, const std::wstring& program, const std::string* wrote, bool byItself) {
    auto j = record(root); if (!wrote) j.fields.erase(program); else { Json k; k.kind = Json::Object; auto put = [&](const wchar_t* n, const std::wstring& v) { Json x; x.kind = Json::String; x.text = v; k.fields[n] = x; }; put(L"sum", toWide(sum(*wrote))); put(L"version", PEEK_VERSION); Json b; b.kind = Json::Bool; b.flag = byItself; k.fields[L"auto"] = b; j.fields[program] = k; } writeFile(root + L"\\agent-skills.json", toUtf8(jsonText(j)));
}
std::wstring skillText() {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(27), RT_RCDATA); if (!r) return L""; auto s = toWide(plain(std::string((const char*)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r)))); size_t at = s.find(L"{version}"); if (at != std::wstring::npos) s.replace(at, 9, PEEK_VERSION); return s;
}
SkillInfo skillOf(const std::wstring& root, const std::wstring& program) {
    SkillInfo o; std::string now; auto dir = folderFor(program); if (dir.empty() || !readFile(dir + L"\\SKILL.md", now)) return o; auto all = record(root); auto& k = all[program]; auto s = sum(now); o.version = k[L"version"].text; o.byItself = k[L"auto"].flag;
    if (now.find("Peek wrote this file") == std::string::npos) { o.is = SkillIs::Other; return o; } if (s == sum(toUtf8(skillText()))) { o.is = SkillIs::Current; o.version = PEEK_VERSION; return o; }
    bool ours = toWide(s) == k[L"sum"].text || std::any_of(std::begin(kShipped), std::end(kShipped), [&](auto x) { return s == x; }); o.is = ours ? SkillIs::Old : SkillIs::Changed; return o;
}
static bool write(const std::wstring& root, const std::wstring& program, bool byItself) { auto dir = folderFor(program); auto t = toUtf8(skillText()); if (dir.empty() || t.empty()) return false; SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); if (!writeFile(dir + L"\\SKILL.md", t)) return false; remember(root, program, &t, byItself); return true; }
std::wstring putSkill(const std::wstring& root, const std::wstring& program) {
    std::wstring who = program == L"codex" ? L"Codex" : L"Claude Code"; auto was = skillOf(root, program); if (was.is == SkillIs::Other) return who + L" already has another skill called peek. Peek left it alone.";
    if (was.is == SkillIs::Current) { auto t = toUtf8(skillText()); if (record(root)[program].kind != Json::Object) remember(root, program, &t, false); return L"Already up to date. Nothing changed."; }
    if (was.is == SkillIs::Changed && !CopyFileW((folderFor(program) + L"\\SKILL.md").c_str(), (folderFor(program) + L"\\changed-by-you.md").c_str(), FALSE)) return L"The changed skill couldn't be kept, so nothing was replaced.";
    if (!write(root, program, false)) return L"The skill couldn't be written.";
    if (was.is == SkillIs::None) return L"Added. " + who + L" knows Peek from its next session."; if (was.is == SkillIs::Old) return L"Updated" + (was.version.empty() ? L"" : L" from " + was.version) + L" to " PEEK_VERSION L". " + who + L" uses it from its next session.";
    return L"Peek's version is back. Yours is beside it, as changed-by-you.md.";
}
std::wstring dropSkill(const std::wstring& root, const std::wstring& program) {
    auto is = skillOf(root, program).is; if (is != SkillIs::Current && is != SkillIs::Old) return L"That file isn't as Peek wrote it, so Peek leaves it."; auto dir = folderFor(program); if (!DeleteFileW((dir + L"\\SKILL.md").c_str())) return L"The skill couldn't be removed."; RemoveDirectoryW(dir.c_str()); remember(root, program, nullptr, false); return L"Removed.";
}
void refreshAfterUpdate(const std::wstring& root) {
    if (lower(root) != lower(defaultRoot()) && testHome().empty()) return;   // a copy with its own folder never touches what the real one put there
    for (auto p : kPrograms) if (auto k = skillOf(root, p); k.is == SkillIs::Old && (k.version.empty() || compareVersions(k.version, PEEK_VERSION) <= 0)) note("agent", (write(root, p, true) ? L"updated the skill for " : L"couldn't update the skill for ") + std::wstring(p)); else if (k.is == SkillIs::Changed) note("agent", L"left the changed skill for " + std::wstring(p));
    if (!testHome().empty()) return; wchar_t e[MAX_PATH]; GetModuleFileNameW(nullptr, e, MAX_PATH); std::wstring self = e, file = root + L"\\exe.txt"; std::string t; readFile(file, t); auto was = toWide(t); if (lower(was) == lower(self)) return;
    if (!was.empty() && GetFileAttributesW(was.c_str()) != INVALID_FILE_ATTRIBUTES) return;   // the other one is still there: this is only a second copy
    if (!was.empty()) { note("peek", L"was moved; its shortcuts and file types follow"); for (auto& p : loadProfiles(root).all) freshShortcuts(root, p); moveFileTypes(was); } writeFile(file, toUtf8(self));
}
