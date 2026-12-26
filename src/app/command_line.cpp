#include "app/command_line.h"
#include "browser/address.h"
#include "common/text.h"
#include <windows.h>
#include <shlwapi.h>

const wchar_t* const kUsage =
    L"peek [--phone] [address or file ...]\n\n"
    L"  peek mock.html            open a file, or bring its tab forward if it is open\n"
    L"  peek 127.0.0.1:8788/mock  open an address\n"
    L"  peek --phone mock.html    open it at phone width\n"
    L"  peek --reload mock.html   the same, and load it again if it was already open\n"
    L"  peek --add-extension DIR  add an unpacked extension\n"
    L"  peek --profile ID ...     open it in that profile (its shortcut has the ID)\n"
    L"  peek --guest ...          open it in a guest window, which keeps nothing\n"
    L"  peek agent ...            for AI agents: peek agent help\n"
    L"  peek --headless ...       a bare page for tests, never on screen: --remote-debugging-port=N, --user-data-dir=DIR,\n"
    L"                            --window-size=W,H, --screenshot=FILE, --dump-dom, --load-extension=DIR, and an address\n"
    L"  peek --setup              change, repair, move or remove Peek\n"
    L"  peek --install [--preset needed|full] [--with NAMES] [--without NAMES] [--dir FOLDER] [--silent]\n"
    L"  peek --repair, --uninstall [--data keep|remove] [--silent]\n"
    L"  peek --version\n\n"
    L"Exit codes: 0 opened, 1 Peek couldn't start, 2 bad option, 3 file not found\n"
    L"Setup: 0 done, 1 failed, 2 bad option\n";

// A path that names a file which isn't there. Without this, "mock.html" would be taken for a web address.
static bool missingFile(const std::wstring& a, const std::wstring& cwd) {
    std::wstring low = lower(a), base = a.substr(0, a.find_first_of(L"?#")), path;
    auto there = [](const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; };
    if (startsWith(low, L"file:")) { auto p = pathOf(a); return !p.empty() && !there(p); }
    if (a.find(L"://") != std::wstring::npos || startsWith(low, L"about:") || startsWith(low, L"data:")) return false;
    bool absolute = a.size() > 1 && (a[1] == L':' || startsWith(a, L"\\\\"));
    if (absolute) return !there(a) && !there(base);
    if (there(cwd + L"\\" + a) || there(cwd + L"\\" + base)) return false;
    std::wstring first = base.substr(0, base.find_first_of(L"/\\")), name = lower(base); size_t dot = name.rfind(L'.');
    bool page = dot != std::wstring::npos && (name.substr(dot) == L".html" || name.substr(dot) == L".htm");
    bool host = first.find(L':') != std::wstring::npos || first == L"localhost" || (first != base && first.find(L'.') != std::wstring::npos && first[0] != L'.');
    return base.find(L'\\') != std::wstring::npos || base[0] == L'.' || (page && !host);
}

CommandLine parseCommandLine(const std::vector<std::wstring>& args, const std::wstring& cwd) {
    CommandLine c;
    auto full = [&](const std::wstring& p) {
        wchar_t b[4096];
        bool abs = p.size() > 1 && (p[1] == L':' || p[0] == L'\\');
        std::wstring in = abs || cwd.empty() ? p : cwd + L"\\" + p;
        DWORD n = GetFullPathNameW(in.c_str(), 4096, b, nullptr);
        return n && n < 4096 ? std::wstring(b) : in;
    };
    bool plain = false;
    for (size_t i = 0; i < args.size(); i++) {
        const std::wstring& a = args[i];
        if (plain || a.empty() || a[0] != L'-') { if (missingFile(a, cwd)) { c.missing = true; c.error = L"File not found: " + a; break; } auto u = toUrl(a, cwd); if (!u.empty()) c.open.push_back(u); }
        else if (a == L"--") plain = true;
        else if (a == L"--phone") c.phone = true;
        else if (a == L"--reload") c.reload = true;
        else if (a == L"--host") c.host = true;
        else if (a == L"--guest") c.profile = L"guest";
        else if (a == L"--start") c.start = true; else if (a == L"--behind") c.behind = true; else if (a == L"--seed") c.seed = true; else if (a == L"--forget-guest") c.forgetGuest = true;   // Peek's own helpers
        else if (a == L"--profile" && i + 1 < args.size()) c.profile = args[++i];
        else if (a == L"--move" && i + 1 < args.size()) c.move = args[++i];
        else if (a == L"--forget-room" && i + 1 < args.size()) c.forgetRoom = args[++i];
        else if (a == L"--after" && i + 1 < args.size()) c.after = wcstoul(args[++i].c_str(), nullptr, 10);
        else if (a == L"--help" || a == L"-h") c.help = true;
        else if (a == L"--version") c.version = true;
        else if (a == L"--add-extension" || a == L"--data") {
            if (i + 1 >= args.size()) { c.error = a + L" needs a folder"; break; }
            (a == L"--data" ? c.data : c.addExtension) = full(args[++i]);
        } else { c.error = L"Unknown option " + a; break; }
    }
    return c;
}
