#include "vault/sync.h"
#include "common/text.h"
#include "vault/crypto.h"
#include <algorithm>
#include <cstring>
#include <ctime>
#include <cwctype>

std::string lockText(const Bytes& key, const std::string& plain) { Bytes iv = randomBytes(16), c = aesEncrypt(key.substr(0, 32), iv, plain); return "2." + base64(iv) + "|" + base64(c) + "|" + base64(hmacSha256(key.substr(32), iv + c)); }
bool openText(const Bytes& key, const std::string& s, std::string& plain) {
    plain.clear(); if (key.size() != 64 || s.compare(0, 2, "2.")) return false; size_t a = s.find('|'), b = a == std::string::npos ? a : s.find('|', a + 1); if (b == std::string::npos) return false; Bytes iv, c, mac;   // one without a seal is refused
    return unbase64(s.substr(2, a - 2), iv) && unbase64(s.substr(a + 1, b - a - 1), c) && unbase64(s.substr(b + 1), mac) && sameBytes(mac, hmacSha256(key.substr(32), iv + c)) && aesDecrypt(key.substr(0, 32), iv, c, plain);
}
static std::string escaped(const std::string& s) { static const char x[] = "0123456789ABCDEF"; std::string o; for (unsigned char c : s) if (isalnum(c) || strchr("-_.~", c)) o += c; else { o += '%'; o += x[c >> 4]; o += x[c & 15]; } return o; }
static Json str(const std::string& s) { Json j; j.kind = Json::String; j.text = toWide(s); return j; }
static const Json& any(const Json& j, const wchar_t* name) {   // servers write names both ways: "Key" and "key"
    if (auto k = j.fields.find(name); k != j.fields.end()) return k->second; std::wstring n = name; n[0] = (wchar_t)(iswlower(n[0]) ? towupper(n[0]) : towlower(n[0])); static const Json none; auto k = j.fields.find(n); return k == j.fields.end() ? none : k->second;
}
static std::vector<std::pair<std::wstring, std::wstring>> headers(const wchar_t* type, const std::wstring& token = L"") {
    std::vector<std::pair<std::wstring, std::wstring>> h = { { L"Accept", L"application/json" }, { L"Device-Type", L"23" }, { L"Bitwarden-Client-Name", L"cli" }, { L"Bitwarden-Client-Version", L"2026.11.0" } }; if (*type) h.push_back({ L"Content-Type", type }); if (!token.empty()) h.push_back({ L"Authorization", L"Bearer " + token }); return h;
}
static const wchar_t* const kForm = L"application/x-www-form-urlencoded; charset=utf-8", * const kJson = L"application/json";

SignInAnswer signIn(const Http& http, const SyncServer& at, const std::wstring& typed, const std::string& master, const std::wstring& code, bool forDevice, bool byEmail, SyncLogin& login) {
    auto email = toUtf8(lower(trim(typed))); Json j; if (login.device.empty()) { auto r = toWide(hex(randomBytes(16))); for (auto& c : r) c = (wchar_t)towlower(c); r[12] = L'4'; r[16] = L'8'; login.device = r.substr(0, 8) + L"-" + r.substr(8, 4) + L"-" + r.substr(12, 4) + L"-" + r.substr(16, 4) + L"-" + r.substr(20); }
    auto a = http("POST", at.identity + L"/accounts/prelogin", headers(kJson), "{\"email\":" + toUtf8(jsonQuote(toWide(email))) + "}"); if (!a.status) return { SignIn::Offline, L"Bitwarden didn't answer. Check your connection." };
    if (a.status != 200 || !Json::parse(a.body, j)) return { SignIn::Refused, L"Bitwarden refused the request (" + std::to_wstring(a.status) + L")." };
    int kdf = (int)any(j, L"kdf").number; unsigned rounds = (unsigned)any(j, L"kdfIterations").number, mb = (unsigned)any(j, L"kdfMemory").number, lanes = (unsigned)any(j, L"kdfParallelism").number;
    // A server that asks for a weak key could be trying to get at the master password. Bitwarden itself has never gone below these.
    if ((kdf == 0 && (rounds < 5000 || rounds > 2000000)) || (kdf == 1 && (rounds < 2 || rounds > 10 || mb < 15 || mb > 1024 || lanes < 1 || lanes > 16)) || kdf < 0 || kdf > 1) return { SignIn::Unsupported, L"This account's key settings aren't supported." };
    Bytes key = kdf ? argon2id(master, sha256(email), rounds, mb * 1024, lanes) : pbkdf2(master, email, rounds); if (key.size() != 32) return { SignIn::Unsupported, L"The key couldn't be made. There may not be enough free memory." };
    std::string print = base64(pbkdf2(key, master, 1)), stretched = hkdfExpand(key, "enc") + hkdfExpand(key, "mac"); wipe(key);
    std::string body = "grant_type=password&scope=api%20offline_access&client_id=cli&deviceType=23&deviceName=Peek&deviceIdentifier=" + escaped(toUtf8(login.device)) + "&username=" + escaped(email) + "&password=" + escaped(print);
    if (!code.empty()) body += forDevice ? "&newDeviceOtp=" + escaped(toUtf8(trim(code))) : "&twoFactorToken=" + escaped(toUtf8(trim(code))) + "&twoFactorProvider=" + (byEmail ? "1" : "0") + "&twoFactorRemember=1";
    auto h = headers(kForm); h.push_back({ L"Auth-Email", toWide(base64(email, true)) }); a = http("POST", at.identity + L"/connect/token", h, body); wipe(body);
    if (!a.status) return { SignIn::Offline, L"Bitwarden didn't answer. Check your connection." }; if (!Json::parse(a.body, j)) return { SignIn::Refused, L"Bitwarden refused the request (" + std::to_wstring(a.status) + L")." };
    if (a.status != 200) {
        auto say = any(any(j, L"ErrorModel"), L"Message").text, what = lower(j[L"error_description"].text + L" " + say); auto& kinds = any(j, L"TwoFactorProviders");
        if (what.find(L"new device verification") != std::wstring::npos) return { SignIn::NeedsEmailCode, code.empty() ? L"Bitwarden sent a code to your email, because Peek is a new device." : L"That code didn't work. Check your email for the newest one." };
        if (kinds.kind == Json::Array && !kinds.items.empty()) {
            bool app = false, mail = false; for (auto& k : kinds.items) { int n = k.kind == Json::String ? _wtoi(k.text.c_str()) : (int)k.number; app |= n == 0; mail |= n == 1; } if (!app && !mail) return { SignIn::Unsupported, L"This account uses a two-step login Peek can't do. An authenticator app or email codes work." };
            if (!app) http("POST", at.api + L"/two-factor/send-email-login", headers(kJson), "{\"email\":" + toUtf8(jsonQuote(toWide(email))) + ",\"masterPasswordHash\":\"" + print + "\",\"deviceIdentifier\":\"" + toUtf8(login.device) + "\"}");
            return { SignIn::NeedsCode, app ? L"Type the code from your authenticator app." : L"Bitwarden sent a code to your email.", !app }; }
        if (!code.empty()) return { forDevice ? SignIn::NeedsEmailCode : SignIn::NeedsCode, L"That code didn't work. Try the newest one.", byEmail };
        if (what.find(L"invalid_username_or_password") != std::wstring::npos || what.find(L"incorrect") != std::wstring::npos) return { SignIn::WrongPassword, L"That email or master password isn't right." };
        return { SignIn::Refused, say.empty() ? L"Bitwarden refused to sign in (" + std::to_wstring(a.status) + L")." : say }; }
    auto wrapped = toUtf8(any(j, L"Key").text); if (wrapped.empty()) wrapped = toUtf8(any(any(any(j, L"UserDecryptionOptions"), L"MasterPasswordUnlock"), L"MasterKeyEncryptedUserKey").text); std::string vault; bool ok = openText(stretched, wrapped, vault) && vault.size() == 64; wipe(stretched);
    if (!ok) return { SignIn::Unsupported, L"This account uses a newer kind of encryption that Peek can't read yet." }; login.email = toWide(email); login.key = vault; login.refresh = j[L"refresh_token"].text; return { SignIn::Done, L"" };
}

SyncResult syncNow(const Http& http, const SyncServer& at, Vault& v) {
    SyncResult r; Json j; auto a = http("POST", at.identity + L"/connect/token", headers(kForm), "grant_type=refresh_token&client_id=cli&refresh_token=" + escaped(toUtf8(v.sync.refresh)));
    if (!a.status) { r.why = L"Bitwarden didn't answer."; return r; } if (a.status == 400 || a.status == 401) { r.signedOut = true; r.why = L"Bitwarden signed Peek out. Sign in again to go on syncing."; return r; }
    if (a.status != 200 || !Json::parse(a.body, j) || j[L"access_token"].text.empty()) { r.why = L"Bitwarden refused the request (" + std::to_wstring(a.status) + L")."; return r; }
    auto token = j[L"access_token"].text; if (auto n = j[L"refresh_token"].text; !n.empty()) v.sync.refresh = n;
    a = http("GET", at.api + L"/sync?excludeDomains=true", headers(L"", token), ""); if (a.status != 200 || !Json::parse(a.body, j) || any(j, L"ciphers").kind != Json::Array) { r.why = L"The accounts couldn't be fetched (" + std::to_wstring(a.status) + L")."; return r; }

    struct Item { Json raw; Bytes key; Account now; bool matched = false; }; std::map<std::wstring, Item> there; std::vector<std::wstring> unread;
    for (auto& c : any(j, L"ciphers").items) {
        if ((int)any(c, L"type").number != 1 || !any(c, L"deletedDate").text.empty()) continue; auto id = any(c, L"id").text; Item it; it.raw = c; it.key = v.sync.key; bool fine = any(c, L"organizationId").text.empty(); if (auto own = toUtf8(any(c, L"key").text); fine && !own.empty()) fine = openText(v.sync.key, own, it.key) && it.key.size() == 64;
        auto& l = any(c, L"login"); auto read = [&](const std::wstring& s) { std::string p; if (s.empty()) return std::wstring(); if (!openText(it.key, toUtf8(s), p)) { fine = false; return std::wstring(); } auto w = toWide(p); wipe(p); return w; };
        if (fine) { auto& us = any(l, L"uris"); it.now.name = read(any(c, L"name").text); it.now.user = read(any(l, L"username").text); it.now.pass = read(any(l, L"password").text); it.now.note = read(any(c, L"notes").text); it.now.url = read(us.items.empty() ? any(l, L"uri").text : any(us.items[0], L"uri").text); it.now.revision = any(c, L"revisionDate").text; it.now.remote = id; }
        if (fine) there[id] = std::move(it); else { unread.push_back(id); r.skipped++; } }

    // What Bitwarden has, into Peek. A change made here and not sent yet wins; the other password is kept in the account's history there.
    for (auto& [id, it] : there) for (auto& b : v.all) if (b.remote == id) { it.matched = true; if (!b.dirty && !b.gone && b.revision != it.now.revision) { if (b.pass != it.now.pass) b.leaked = false; b.name = it.now.name; b.user = it.now.user; b.pass = it.now.pass; b.note = it.now.note; b.url = it.now.url; b.changed = time(nullptr); r.down++; } if (!b.dirty) b.revision = it.now.revision; }
    for (auto& [id, it] : there) if (!it.matched && !it.now.pass.empty() && !siteOf(it.now.url).empty()) {
        Account* same = nullptr; for (auto& b : v.all) if (b.remote.empty() && !b.gone && siteOf(b.url) == siteOf(it.now.url) && lower(b.user) == lower(it.now.user)) { same = &b; break; }
        if (same) { same->remote = id; same->revision = it.now.revision; same->dirty = same->pass != it.now.pass; } else { auto n = newAccount(it.now.url, it.now.user, it.now.pass, it.now.name); n.note = it.now.note; n.remote = id; n.revision = it.now.revision; n.dirty = false; v.all.push_back(std::move(n)); r.down++; } }
    v.all.erase(std::remove_if(v.all.begin(), v.all.end(), [&](auto& b) { bool lost = !b.remote.empty() && !there.count(b.remote) && std::find(unread.begin(), unread.end(), b.remote) == unread.end(); if (lost && b.dirty && !b.gone) { b.remote.clear(); b.revision.clear(); return false; } return lost || (b.gone && b.remote.empty()); }), v.all.end());   // deleted on the phone. One changed here since then is sent again as new

    // What Peek has, to Bitwarden.
    auto send = [&](const char* method, const std::wstring& path, const std::string& body) { return http(method, at.api + path, headers(kJson, token), body); };
    for (size_t i = 0; i < v.all.size();) { auto& b = v.all[i];
        if (b.gone) { auto k = send("PUT", L"/ciphers/" + b.remote + L"/delete", ""); if (k.status >= 200 && k.status < 300) { v.all.erase(v.all.begin() + i); r.up++; continue; } r.why = L"Some changes couldn't be sent. Peek tries again next time."; i++; continue; }   // to the trash there, where it can be brought back for 30 days
        if (b.remote.empty() || b.dirty) {
            Json c, l; c.kind = l.kind = Json::Object; Bytes key = v.sync.key; bool old = !b.remote.empty() && there.count(b.remote); if (!b.remote.empty() && !old) { i++; continue; } if (old) { c = there[b.remote].raw; key = there[b.remote].key; }
            auto put = [](Json& o, const wchar_t* n, Json x) { std::wstring up = n; up[0] = (wchar_t)towupper(up[0]); o.fields.erase(up); o.fields[n] = std::move(x); }; auto lock = [&](const std::wstring& s) { if (s.empty()) return Json(); auto p = toUtf8(s); auto o = str(lockText(key, p)); wipe(p); return o; }; Json one; one.kind = Json::Number; one.number = 1; Json zero = one; zero.number = 0;
            if (old) l = any(c, L"login"); put(l, L"username", lock(b.user)); put(l, L"password", lock(b.pass)); Json us = any(l, L"uris"); if (us.kind != Json::Array) { us = {}; us.kind = Json::Array; } if (!old || us.items.empty() || there[b.remote].now.url != b.url) { Json k; k.kind = Json::Object; put(k, L"uri", lock(b.url)); if (key != v.sync.key) put(k, L"uriChecksum", str(lockText(key, base64(sha256(toUtf8(b.url)))))); if (us.items.empty()) us.items.push_back(k); else us.items[0] = k; } put(l, L"uris", us); l.fields.erase(L"uri"); l.fields.erase(L"Uri");
            put(c, L"type", one); put(c, L"name", lock(b.name.empty() ? siteOf(b.url) : b.name)); put(c, L"notes", lock(b.note)); put(c, L"login", l);
            if (old) { put(c, L"lastKnownRevisionDate", str(toUtf8(there[b.remote].now.revision))); if (there[b.remote].now.pass != b.pass && !there[b.remote].now.pass.empty()) { Json past = any(c, L"passwordHistory"); if (past.kind != Json::Array) { past = {}; past.kind = Json::Array; } Json k; k.kind = Json::Object; put(k, L"password", lock(there[b.remote].now.pass)); time_t t = time(nullptr); tm g; gmtime_s(&g, &t); char d[40]; strftime(d, 40, "%Y-%m-%dT%H:%M:%S.000Z", &g); put(k, L"lastUsedDate", str(d)); past.items.insert(past.items.begin(), k); if (past.items.size() > 5) past.items.resize(5); put(c, L"passwordHistory", past); } } else { put(c, L"reprompt", zero); }
            auto k = old ? send("PUT", L"/ciphers/" + b.remote, toUtf8(jsonText(c))) : send("POST", L"/ciphers", toUtf8(jsonText(c))); Json got;
            if (k.status == 200 && Json::parse(k.body, got) && !any(got, L"id").text.empty()) { b.remote = any(got, L"id").text; b.revision = any(got, L"revisionDate").text; b.dirty = false; r.up++; } else { r.why = L"Some changes couldn't be sent. Peek tries again next time."; if (k.status == 429) break; } }
        i++; }
    v.sync.when = time(nullptr); r.ok = true; return r;
}
