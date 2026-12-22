// Phone sync: Peek as a small Bitwarden client. Everything is encrypted before it leaves this PC, in Bitwarden's own format,
// so their app reads it. The master password is used once, to sign in, and is never kept.
#pragma once
#include "vault/accounts.h"
#include <functional>
#include <map>

struct HttpAnswer { int status = 0; std::string body; };       // status 0: no answer
using Http = std::function<HttpAnswer(const std::string& method, const std::wstring& url, const std::vector<std::pair<std::wstring, std::wstring>>& headers, const std::string& body)>;
struct SyncServer { std::wstring identity = L"https://identity.bitwarden.com", api = L"https://api.bitwarden.com"; };

enum class SignIn { Done, WrongPassword, NeedsCode, NeedsEmailCode, Unsupported, Offline, Refused };   // NeedsCode: two-step login. NeedsEmailCode: Bitwarden mailed one, because this device is new
struct SignInAnswer { SignIn state = SignIn::Offline; std::wstring message; bool byEmail = false; };
SignInAnswer signIn(const Http& http, const SyncServer& at, const std::wstring& email, const std::string& master, const std::wstring& code, bool codeIsForDevice, bool codeByEmail, SyncLogin& login);

struct SyncResult { bool ok = false, signedOut = false; std::wstring why; int down = 0, up = 0, skipped = 0; };   // skipped: shared items of an organisation, and what couldn't be read
SyncResult syncNow(const Http& http, const SyncServer& at, Vault& v);

std::string lockText(const std::string& key, const std::string& plain); bool openText(const std::string& key, const std::string& text, std::string& plain);   // "2.iv|text|mac"
