#include "app/file_types.h"
#include "app/version.h"
#include "common/text.h"
#include <windows.h>
#include <shlobj.h>

namespace {
struct Kind { const wchar_t* id; const wchar_t* name; int icon; const wchar_t* types; };
// PeekHTML came first and once stood for everything, so it keeps its name.
const Kind kKinds[] = { { L"PeekHTML", L"Web page", 30, L".html .htm .xhtml .mhtml" }, { L"PeekPDF", L"PDF", 31, L".pdf" }, { L"PeekPicture", L"Picture", 32, L".png .jpg .jpeg .jfif .gif .webp .avif .svg" },
    { L"PeekVideo", L"Video", 33, L".mp4 .m4v .webm .ogv .mov .mkv .avi .wmv .mpg .mpeg .m2ts .vob .flv .f4v .3gp .3g2 .divx .asf" }, { L"PeekSound", L"Sound", 34, L".mp3 .m4a .aac .flac .wav .ogg .opus .oga .m4b .weba .mka .wma .ape .wv .amr .ac3 .dts .aiff .aif .caf .au .mp2" }, { L"PeekText", L"Text", 35, L".txt .log .srt .vtt .lrc" }, { L"PeekData", L"Data", 36, L".json .xml .csv .yaml .yml .toml .ini" },
    { L"PeekMarkdown", L"Markdown", 37, L".md .markdown" }, { L"PeekBook", L"Book", 38, L".epub .cbz" } };
const std::wstring kClasses = L"Software\\Classes\\", kCap = L"Software\\Peek\\Capabilities";
void set(const std::wstring& k, const wchar_t* n, const std::wstring& v) { RegSetKeyValueW(HKEY_CURRENT_USER, k.c_str(), n, REG_SZ, v.c_str(), (DWORD)((v.size() + 1) * 2)); }
std::wstring get(const std::wstring& k, const wchar_t* n) { wchar_t b[1024]; DWORD z = sizeof b; return RegGetValueW(HKEY_CURRENT_USER, k.c_str(), n, RRF_RT_REG_SZ, nullptr, b, &z) ? L"" : b; }
std::wstring self() { wchar_t e[MAX_PATH]; GetModuleFileNameW(nullptr, e, MAX_PATH); return e; }
std::wstring command() { return L"\"" + self() + L"\" \"%1\""; }
}
void registerFileTypes() {
    auto exe = self(); for (auto& k : kKinds) {
        auto at = kClasses + k.id; set(at, nullptr, k.name); set(at + L"\\DefaultIcon", nullptr, exe + L",-" + std::to_wstring(k.icon)); set(at + L"\\shell\\open\\command", nullptr, command());
        for (auto& e : split(k.types, L' ')) set(kCap + L"\\FileAssociations", e.c_str(), k.id); }
    set(kCap, L"PeekVersion", PEEK_VERSION); set(kCap, L"ApplicationName", L"Peek"); set(kCap, L"ApplicationDescription", L"A small browser for pages and mockups"); set(kCap, L"ApplicationIcon", exe + L",0"); for (auto e : { L"http", L"https" }) set(kCap + L"\\URLAssociations", e, L"PeekHTML");
    set(L"Software\\RegisteredApplications", L"Peek", kCap); SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
bool refreshFileTypes() {
    if (lower(get(kClasses + L"PeekHTML\\shell\\open\\command", nullptr)) != lower(command())) return false;
    if (get(kCap, L"PeekVersion") != PEEK_VERSION) registerFileTypes(); return true;   // every new version lists itself again: it may open more kinds of file
}
void moveFileTypes(const std::wstring& from) { if (lower(get(kClasses + L"PeekHTML\\shell\\open\\command", nullptr)) == lower(L"\"" + from + L"\" \"%1\"")) registerFileTypes(); }
static std::wstring chosen(const std::wstring& at) { auto k = get(at + L"\\UserChoiceLatest\\ProgId", L"ProgId"); return k.empty() ? get(at + L"\\UserChoice", L"ProgId") : k; }   // newer Windows 11 writes the choice in a second place and leaves the old one as it was
std::vector<std::wstring> oldIconTypes() {
    std::vector<std::wstring> o; for (auto& k : kKinds) if (k.id != kKinds[0].id) for (auto& e : split(k.types, L' ')) {
        auto at = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\" + e; if (chosen(at) == L"PeekHTML") o.push_back(e); }
    return o;
}
bool fileTypesOf(const std::wstring& exe) { return !exe.empty() && lower(get(kClasses + L"PeekHTML\\shell\\open\\command", nullptr)) == lower(L"\"" + exe + L"\" \"%1\""); }
void dropFileTypes() { for (auto& k : kKinds) RegDeleteTreeW(HKEY_CURRENT_USER, (kClasses + k.id).c_str()); RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Peek"); RegDeleteKeyValueW(HKEY_CURRENT_USER, L"Software\\RegisteredApplications", L"Peek"); SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr); }
