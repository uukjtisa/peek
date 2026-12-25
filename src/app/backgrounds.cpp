// The user's own pictures and videos behind the home screen. Peek keeps a copy of each in Backgrounds, and home.json says which are used and how.
#include "app/shared.h"
#include "app/thumbs.h"
#include "app/window.h"
#include "common/log.h"
#include "common/text.h"
#include <bcrypt.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <filesystem>
#include <thread>

static const std::wstring kPics = L"|jpg|jpeg|png|webp|gif|bmp|avif|", kFilms = L"|mp4|m4v|webm|mov|mkv|";
static std::wstring endOf(const std::wstring& path) { size_t i = path.find_last_of(L"./\\"); return i == std::wstring::npos || path[i] != L'.' ? L"" : lower(path.substr(i + 1)); }
static bool isIn(const std::wstring& all, const std::wstring& end) { return !end.empty() && all.find(L"|" + end + L"|") != std::wstring::npos; }
static std::wstring freshName() { unsigned char b[12]{}; BCryptGenRandom(nullptr, b, sizeof b, BCRYPT_USE_SYSTEM_PREFERRED_RNG); std::wstring s; for (auto c : b) { wchar_t x[3]; swprintf_s(x, L"%02x", c); s += x; } return s; }   // a site can't guess it
static std::wstring sniff(const std::string& b) {   // by what is in it, for a picture from a site
    auto at = [&](size_t i, const char* s) { return b.compare(i, strlen(s), s) == 0; }; if (b.size() < 64) return L"";
    return at(0, "\xFF\xD8\xFF") ? L"jpg" : at(1, "PNG\r\n") ? L"png" : at(0, "GIF8") ? L"gif" : at(0, "RIFF") && at(8, "WEBP") ? L"webp" : at(4, "ftypavi") ? L"avif" : at(0, "BM") ? L"bmp" : L"";
}
std::wstring Shared::ownFolder() const { return data + L"\\Backgrounds"; }
// Home pages read the files from here, with everything a video needs. Other sites can't read them, and don't know their names.
void Shared::ownOpen(ICoreWebView2* v) const {
    CreateDirectoryW(ownFolder().c_str(), nullptr); ComPtr<ICoreWebView2_3> v3; if (v && SUCCEEDED(v->QueryInterface(IID_PPV_ARGS(&v3)))) v3->SetVirtualHostNameToFolderMapping(L"own.peekfile", ownFolder().c_str(), COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);
}
void Shared::ownPick() {
    ComPtr<IFileOpenDialog> d; if (!last || FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    COMDLG_FILTERSPEC f[] = { { L"Pictures and videos", L"*.jpg;*.jpeg;*.png;*.webp;*.gif;*.bmp;*.avif;*.mp4;*.m4v;*.webm;*.mov;*.mkv" } }; d->SetFileTypes(1, f); DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_ALLOWMULTISELECT | FOS_FILEMUSTEXIST | FOS_FORCEFILESYSTEM | FOS_DONTADDTORECENT); d->SetTitle(L"Choose your backgrounds");
    ComPtr<IShellItemArray> all; if (FAILED(d->Show(last->hwnd())) || FAILED(d->GetResults(&all))) return; DWORD n = 0; all->GetCount(&n); std::vector<std::wstring> paths;
    for (DWORD i = 0; i < n && i < 50; i++) { ComPtr<IShellItem> k; PWSTR p = nullptr; if (SUCCEEDED(all->GetItemAt(i, &k)) && SUCCEEDED(k->GetDisplayName(SIGDN_FILESYSPATH, &p))) { paths.push_back(p); CoTaskMemFree(p); } } ownTake(paths);
}
void Shared::ownTake(const std::vector<std::wstring>& paths) {
    if (paths.empty() || !last) return; last->say(paths.size() == 1 ? L"Adding your background\u2026" : L"Adding " + std::to_wstring(paths.size()) + L" backgrounds\u2026"); CreateDirectoryW(ownFolder().c_str(), nullptr);
    std::thread([this, paths, dir = ownFolder(), to = hub] {
        std::vector<OwnFile> got; std::wstring why;
        for (auto& p : paths) {
            auto end = endOf(p); bool film = isIn(kFilms, end); if (!film && !isIn(kPics, end)) { why = L"That isn't a picture or a video Peek can show."; continue; }
            WIN32_FILE_ATTRIBUTE_DATA a{}; ULARGE_INTEGER room{}; GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a); GetDiskFreeSpaceExW(dir.c_str(), &room, nullptr, nullptr); unsigned long long size = (unsigned long long)a.nFileSizeHigh << 32 | a.nFileSizeLow;
            if (room.QuadPart < size + (1ull << 30)) { why = L"There isn't enough room on this drive for that one."; continue; }   // a gigabyte stays free
            OwnFile k{ freshName() + L"." + end, film ? L"film" : L"pic", std::filesystem::path(p).stem().wstring().substr(0, 80) }; auto file = dir + L"\\" + k.file; if (!CopyFileW(p.c_str(), file.c_str(), TRUE)) { why = L"That file can't be read."; continue; }
            SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_NORMAL); std::string head; if (end == L"gif") k.kind = L"moves"; else if (end == L"webp" && size < 80 << 20 && readFile(file, head) && head.substr(0, 64).find("ANIM") != std::string::npos) k.kind = L"moves";
            auto look = lookAtFile(file, true); if (!look.png.empty()) writeFile(file + L".png", look.png); got.push_back(k);
        }
        auto* go = new std::function<void()>([this, got, why] { ownAdded(got, why); }); if (!PostMessageW(to, kLater, 0, (LPARAM)go)) delete go; }).detach();
}
void Shared::ownTakeBytes(const std::string& b) {   // from a site
    auto end = sniff(b); if (end.empty()) { if (last) last->say(L"That picture can't be read. Save it first, then drop the file on your home screen."); return; }
    wchar_t dir[MAX_PATH]; GetTempPathW(MAX_PATH, dir); auto f = std::wstring(dir) + L"Peek " + freshName() + L"." + end; if (!writeFile(f, b)) return; ownTake({ f }); if (last) last->after(15000, [f] { DeleteFileW(f.c_str()); });
}
void Shared::ownAdded(const std::vector<OwnFile>& got, const std::wstring& why) {
    if (!got.empty()) {
        std::string t; Json j; auto f = data + L"\\home.json"; if (!readFile(f, t) || !Json::parse(t, j) || j.kind != Json::Object) { j = Json{}; j.kind = Json::Object; } auto& s = j.fields[L"S"]; s.kind = Json::Object; auto text = [](const std::wstring& v) { Json k; k.kind = Json::String; k.text = v; return k; }; auto number = [](double v) { Json k; k.kind = Json::Number; k.number = v; return k; };
        auto& own = s.fields[L"own"]; own.kind = Json::Object; auto& list = own.fields[L"list"]; list.kind = Json::Array; int at = (int)list.items.size();
        for (auto& k : got) { Json o; o.kind = Json::Object; o.fields[L"f"] = text(k.file); o.fields[L"k"] = text(k.kind); o.fields[L"n"] = text(k.name); list.items.push_back(o); }
        own.fields[L"at"] = number(at); s.fields[L"sky"] = text(L"own"); writeFile(f, toUtf8(jsonText(j))); forgetStart(); note("home", std::to_wstring(got.size()) + L" backgrounds added");
        for (auto& w : windows) for (int i = 0; i < w->count(); i++) if (auto k = w->tab(i); k->view && k->home) ownOpen(k->view.Get()); tellHome();
    }
    if (last) last->say(!why.empty() ? why : got.size() == 1 ? L"It's your background now." : std::to_wstring(got.size()) + L" backgrounds added.");
}
void Shared::ownDrop(const std::wstring& file) {   // names only, as they were given out here
    if (file.size() < 26 || file.size() > 40 || file.find_first_not_of(L"0123456789abcdefghijklmnopqrstuvwxyz.") != std::wstring::npos || file.find(L"..") != std::wstring::npos) return; auto f = ownFolder() + L"\\" + file; forgetStart();
    if (last) last->after(1500, [f] { DeleteFileW(f.c_str()); DeleteFileW((f + L".png").c_str()); });   // the page has let go of it by then
}
