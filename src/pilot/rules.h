// What agents may do in Peek: the user's rules, how a command is read, and which clicks look like sending or deleting.
// No window code, so it can be tested. See app/pilot for the part that acts.
#pragma once
#include <map>
#include <string>
#include <vector>

struct AgentIn { std::wstring key, name, program; long long since = 0; std::wstring session; };   // an agent that was let in. key: the program it runs in and its name. session: the ID its program gives everything it starts, if it has one
enum class Lock { Soft, Hard, Off };   // Soft: the agent is told and follows the user's rule. Hard: Peek holds it until the user answers
struct AgentRules {
    bool on = false, ask = true, cursor = true;                            // ask: a new session needs the user's yes
    int mine = 0;                                                          // the user in the same tab: 0 the agent waits, 1 both go on, 2 the user's clicks are ignored
    int pill = 0; bool wide = false, left = false; int px = -1, py = -1;   // the pill: 0 in the bar, and above everything while Peek can't be seen; 1 in the bar; 2 always above everything. wide: its whole text
    Lock send = Lock::Soft, remove = Lock::Soft;
    bool full = false, read = false;                                       // full: private tabs and sites, and logins, without asking. read: also the text of saved passwords
    std::vector<std::wstring> sites;                                       // private ones, by host; what is below a host too
    std::vector<AgentIn> in; std::vector<std::wstring> stopped;            // stopped by the user: these always ask again
    const AgentIn* find(const std::wstring& key) const;
};
AgentRules readAgentRules(const std::string& json); std::string writeAgentRules(const AgentRules& r);
bool privateSite(const AgentRules& r, const std::wstring& url);
std::wstring hostWord(const std::wstring& typed);                           // what the user typed as a site, as a host; empty when it isn't one
std::wstring agentName(const std::wstring& given);                          // fit to show: one line, not too long
bool sealedPage(const std::wstring& url);                                   // Peek's own pages no agent may read or click: its rules, and the accounts

enum class Risk { None, Send, Remove };
struct Target { std::wstring label, tag, type, href; bool form = false, search = false, login = false; };   // what a click would land on. form: it sends one that isn't a search
Risk riskOf(const Target& t);

std::vector<std::wstring> agentWords(const std::wstring& line);             // like a shell: quotes keep words together, a backslash keeps a quote
struct AgentCall { std::vector<std::wstring> words; std::map<std::wstring, std::wstring> options; bool has(const wchar_t* k) const { return options.count(k) != 0; } std::wstring get(const wchar_t* k) const { auto i = options.find(k); return i == options.end() ? L"" : i->second; } std::wstring word(size_t i) const { return i < words.size() ? words[i] : L""; } std::wstring rest(size_t from) const; int number(const wchar_t* k, int otherwise) const; };
bool readAgentCall(const std::vector<std::wstring>& args, AgentCall& out, std::wstring& why);
