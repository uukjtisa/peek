// Used while building: puts the files of one part into a .pack, and writes the list of parts that goes into the exe.
//   pack out.pack file...            pack --list out.h name=file.pack...
#include "common/text.h"
#include "parts/pack.h"
#include <cstdio>

int wmain(int n, wchar_t** a) {
    if (n < 3) return 2; const std::wstring first = a[1];
    if (first == L"--list") {
        std::string o = "// Made while building: the parts this exe belongs with.\n#pragma once\n#include \"parts/pack.h\"\ninline constexpr PartFile kParts[] = {\n";
        for (int i = 3; i < n; i++) { std::wstring s = a[i]; auto at = s.find(L'='); std::string b; if (at == std::wstring::npos || !readFile(s.substr(at + 1), b)) { fwprintf(stderr, L"pack: can't read %s\n", s.c_str()); return 1; } o += "    { L\"" + toUtf8(s.substr(0, at)) + "\", " + std::to_string(b.size()) + ", \"" + printOf(b) + "\" },\n"; }
        o += "};\n"; std::string was; if (readFile(a[2], was) && was == o) return 0; return writeFile(a[2], o) ? 0 : 1; }
    std::vector<std::pair<std::string, std::string>> all;
    for (int i = 2; i < n; i++) { std::wstring p = a[i]; std::string b; if (!readFile(p, b)) { fwprintf(stderr, L"pack: can't read %s\n", p.c_str()); return 1; } all.push_back({ toUtf8(p.substr(p.find_last_of(L"\\/") + 1)), std::move(b) }); }
    return writeFile(first, writePack(all)) ? 0 : 1;
}
