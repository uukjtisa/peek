// The saved accounts themselves: reading and writing them, finding the ones for a site, importing, and the check-up. No windows, no network.
#pragma once
#include <string>
#include <vector>

struct Account {
    std::wstring id, name, url, user, pass, note;      // id: Peek's own
    long long changed = 0, used = 0;                   // seconds since 1970
    std::wstring remote, revision;                     // the same account at Bitwarden, and the version of it Peek last saw
    bool dirty = false, gone = false, leaked = false;  // dirty: changed here since then. gone: forgotten here, still to be told to Bitwarden
};
struct SyncLogin { std::wstring email, device, refresh; std::string key; long long when = 0; };   // key: the vault key, never the master password
struct Vault { std::vector<Account> all; std::vector<std::wstring> never; SyncLogin sync; long long checked = 0; };   // never: sites that must not be asked about

std::wstring siteOf(const std::wstring& url);                                  // the host, without "www."
bool sameOwner(const std::wstring& a, const std::wstring& b);                 // two addresses of one site, whichever subdomain
bool sameSite(const std::wstring& saved, const std::wstring& page);            // exact host, or a page below the saved one: accounts.example.com for example.com. Never the other way round
std::vector<int> accountsFor(const Vault& v, const std::wstring& pageUrl);     // indexes; exact host first, then the most recently used
Account* findAccount(Vault& v, const std::wstring& id); Account newAccount(std::wstring url, std::wstring user, std::wstring pass, std::wstring name = L"");
std::wstring nameFor(const std::wstring& site);                                // "github.com" becomes "Github"

std::string writeVault(const Vault& v); bool readVault(const std::string& json, Vault& v);
struct Imported { int added = 0, updated = 0, already = 0, skipped = 0; };
bool readCsv(const std::string& file, std::vector<Account>& out);              // Chrome, Edge, Brave, Firefox and Bitwarden all name their columns; the names decide
Imported mergeAccounts(Vault& v, std::vector<Account> from); std::string writeCsv(const Vault& v);     // in the columns Chrome and Bitwarden read
bool isWeak(const std::wstring& pass); bool isReused(const Vault& v, const Account& a);
