// Used while building: puts the files of one part into a .pack, and writes the list of parts that goes into the exe.
//   pack out.pack file...            pack --list out.h name=file.pack...
#include "common/text.h"
#include "parts/pack.h"
#include <cstdio>

static std::string literal(const std::wstring& s) { std::string o = "L\""; for (wchar_t c : s.substr(0, 300)) if (c == L'"' || c == L'\\') { o += '\\'; o += (char)c; } else if (c >= 32 && c < 127) o += (char)c; else { char h[8]; sprintf_s(h, "\\u%04X", (unsigned)c); o += h; } return o + "\""; }

int wmain(int n, wchar_t** a) {
    if (n < 3) return 2; const std::wstring first = a[1];
    if (first == L"--list") {
        std::string o = "// Made while building: the parts this exe belongs with.\n#pragma once\n#include \"parts/pack.h\"\ninline constexpr PartFile kParts[] = {\n";
        for (int i = 3; i < n; i++) { std::wstring s = a[i]; auto at = s.find(L'='); std::string b; if (at == std::wstring::npos || !readFile(s.substr(at + 1), b)) { fwprintf(stderr, L"pack: can't read %s\n", s.c_str()); return 1; } o += "    { L\"" + toUtf8(s.substr(0, at)) + "\", " + std::to_string(b.size()) + ", \"" + printOf(b) + "\""; Pack k; Json j; std::string about; if (k.open(b) && k.has("part.json")) { if (!Json::parse(k.read("part.json"), j) || j[L"title"].text.empty()) { fwprintf(stderr, L"pack: part.json of %s has no title\n", s.c_str()); return 1; } about = ", " + literal(j[L"title"].text) + ", " + literal(j[L"about"].text) + ", " + literal(j[L"game"].text); } o += about + " },\n"; }
        o += "};\n"; std::string was; if (readFile(a[2], was) && was == o) return 0; return writeFile(a[2], o) ? 0 : 1; }
    std::vector<std::pair<std::string, std::string>> all;
    for (int i = 2; i < n; i++) { std::wstring p = a[i]; std::string b; if (!readFile(p, b)) { fwprintf(stderr, L"pack: can't read %s\n", p.c_str()); return 1; } all.push_back({ toUtf8(p.substr(p.find_last_of(L"\\/") + 1)), std::move(b) }); }
    return writeFile(first, writePack(all)) ? 0 : 1;
}
