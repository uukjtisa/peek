// Keeps the saved accounts: the locked file, the Windows PIN, filling in and offering to save, the check-up, and phone sync.
// The lists and rules are in src/vault. A password leaves here only to the page it belongs to, or after the PIN.
#pragma once
#include "vault/accounts.h"
#include "vault/sync.h"
#include <windows.h>
#include <functional>
#include <memory>
#include <string>

struct Shared; struct Tab;
struct KeeperNews { enum { Synced, SignedIn, Checked } what; SyncResult sync; SignInAnswer in; Vault after; int edits = 0; std::vector<std::wstring> leaked; bool ok = false; };
class Keeper {
public:
    explicit Keeper(Shared& s) : s_(s) {}
    void askAgain() { if (!unlocked_ && !session_) return; session_ = false; unlocked_ = 0; tell(); }      // Windows was locked
    void ifOwner(const std::wstring& why, std::function<void()> then, bool always = false);          // runs `then` once Windows says it is the owner
    void begin(); void tick(); void news(KeeperNews n);
    void asked(Tab* page, const std::wstring& what, const std::wstring& id);                       // peek://accounts
    void field(const std::shared_ptr<Tab>& t, const std::wstring& at);                             // a login box got the focus: where it is on the page
    void typed(const std::shared_ptr<Tab>& t, const std::wstring& user, const std::wstring& pass);  // a login was sent off
    void settled(const std::shared_ptr<Tab>& t);                                                   // its page finished loading: the time to offer to save
    std::wstring agentFill(const std::shared_ptr<Tab>& t, const std::wstring& who); std::vector<Account> agentList(const std::wstring& site, bool secret) const;   // for an agent with full control. Fills in and gives the user name, or lists
    static const wchar_t* script();                                                                // watches for login boxes, in every page
private:
    Shared& s_; Vault v_; int edits_ = 0; bool session_ = false, busy_ = false, checking_ = false; ULONGLONG unlocked_ = 0; std::wstring found_, trouble_, unread_; std::vector<Account> waiting_; DWORD copied_ = 0;
    std::wstring file() const; void save(bool changed = true); std::wstring json() const; void tell(); void answer(const std::wstring& json);
    bool on(const wchar_t* off) const; void copy(const std::wstring& text, bool secret);
    void fill(const std::shared_ptr<Tab>& t, const std::wstring& account); void offer(const std::shared_ptr<Tab>& t); void look(const std::wstring& path); void pick(); void import(); void exportAll(); void signOut(const std::wstring& url);
    void sync(); void check(bool all); void signInTo(const std::wstring& form);
};
