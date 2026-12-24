// The page about one extension: where it may work, its button and shortcut, and what it is.
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/text.h"
#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <thread>

void Window::extensionAsked(const TabPtr& t, const std::wstring& what, const std::wstring& id) {
    Json j; if (!Json::parse(toUtf8(id), j) || j.items.empty()) return; auto name = j.items[0].text; auto v = j.items.size() > 1 ? j.items[1] : Json(); int i = ext_.find(name); if (i < 0) return; auto& e = ext_.all()[i];
    if (what == L"size") {   // counted beside the window: some have thousands of files
        auto* hub = s_.hub; std::thread([hub, folder = e.folder, name, w = std::weak_ptr<Tab>(t)] { unsigned long long all = 0; std::error_code bad; for (std::filesystem::recursive_directory_iterator k(folder, std::filesystem::directory_options::skip_permission_denied, bad), end; k != end && !bad; k.increment(bad)) { std::error_code x; if (k->is_regular_file(x)) all += k->file_size(x); }
            auto* go = new std::function<void()>([=] { if (auto t = w.lock(); t && t->view) t->view->PostWebMessageAsJson((L"{\"size\":[" + jsonQuote(name) + L"," + std::to_wstring(all) + L"]}").c_str()); }); if (!PostMessageW(hub, kLater, 0, (LPARAM)go)) delete go; }).detach(); return; }
    if (what == L"popup") { if (!e.popup.empty() && e.enabled) { auto n = addTab(L"chrome-extension://" + e.id + L"/" + e.popup, e.name, true); after(1200, [n] { if (n->view) n->view->OpenDevToolsWindow(); }); } return; }
    if (what == L"folder") { ShellExecuteW(h_, L"explore", e.folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL); return; }
    if (what == L"pin") { ext_.keepInBar(i, !e.pinned); return; }
    auto a = ext_.how(e);
    if (what == L"mode") { a.mode = (SiteAccess::Mode)std::clamp((int)v.number, 0, 2); a.now.clear(); }
    else if (what == L"site") { auto h = shieldHost(v.text.find(L"://") == std::wstring::npos ? L"https://" + trim(v.text) : trim(v.text)); if (h.empty()) { say(L"That isn't a site address."); return; } if (std::find(a.sites.begin(), a.sites.end(), h) == a.sites.end()) a.sites.push_back(h); }
    else if (what == L"site-off") std::erase(a.sites, v.text);
    else if (what == L"files") a.files = !a.files;
    else if (what == L"guest") a.guest = !a.guest;
    else if (what == L"private") a.priv = !a.priv;
    else if (what == L"key") { if (!v.text.empty() && v.text != L"none" && !goodShortcut(v.text)) return; for (auto& o : ext_.all()) if (!v.text.empty() && o.id != e.id && ext_.shortcutOf(o) == v.text) { say(o.name + L" already uses " + v.text + L"."); s_.tellPages(t.get()); return; } a.key = v.text; }
    else return;
    ext_.allow(i, a); if (what == L"private") { s_.room.allowed(name, a.priv); say(a.priv ? L"It works in private tabs now." : L"It stays out of private tabs now."); s_.tellPages(t.get()); return; }
    if (what == L"guest") { auto file = s_.root + L"\\guest-extensions.txt", folder = e.folder; std::string was; readFile(file, was); std::wstring o; for (auto& f : split(toWide(was), L'\n')) if (!f.empty() && lower(f) != lower(folder)) o += f + L"\n"; if (a.guest) o += folder + L"\n";   // other profiles have theirs in it
         writeFile(file, toUtf8(o)); say(a.guest ? L"The next guest window has it too." : L"Guest windows won't have it any more."); }
}
