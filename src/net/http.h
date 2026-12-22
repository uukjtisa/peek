// One https request, waiting for the answer. For background threads only.
#pragma once
#include <string>
#include <vector>

struct WebAnswer { int status = 0; std::string body; };       // 0: no answer
WebAnswer webCall(const std::string& method, const std::wstring& url, const std::vector<std::pair<std::wstring, std::wstring>>& headers = {}, const std::string& body = "", size_t most = 64 << 20);
