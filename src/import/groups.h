// The tab groups another browser has saved, open or closed, with their names, colours and tabs. No Windows calls, so it can be tested.
#pragma once
#include "import/snss.h"
#include <map>
#include <string>
#include <vector>

struct OtherGroup { std::string id; std::wstring title; int color = 0; long long at = 0; std::vector<OtherTab> tabs; };   // color: Peek's own number. at: last changed
std::map<std::string, std::string> readTable(const std::vector<std::string>& tables, const std::vector<std::string>& logs, const std::string& prefix);   // what a LevelDB folder holds now, from the bytes of its .ldb and .log files
std::vector<OtherGroup> readGroups(const std::map<std::string, std::string>& saved);   // of Chrome, Brave and other browsers made from its engine
