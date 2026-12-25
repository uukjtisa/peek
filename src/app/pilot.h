// Agents in Peek: lets them in, keeps the user's rules, runs what they ask for, and shows the user what is going on.
// They come over a pipe only this Windows user can open, through `peek agent ...` (pilot_client). While it is off there is no pipe.
#pragma once
#include "browser/engine.h"
#include "common/text.h"
#include "pilot/rules.h"
#include <atomic>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <set>
#include <string>

struct Shared; struct Tab; class Window; struct BarModel;
using TabRef = std::shared_ptr<Tab>;
// The rules file, shared by every open profile. Tied to this Windows user, so it can't be changed by simply writing to it.
AgentRules loadAgentRules(const std::wstring& root); bool saveAgentRules(const std::wstring& root, const AgentRules& r);
std::wstring agentPipe(const std::wstring& data);
struct Caller { std::wstring key, program; bool broken = false; };   // broken: something in between has ended, so the program can't be seen any more
                        // the program behind a `peek agent` process: the first above it that isn't a shell
Caller callerOf(DWORD pid);

struct Seen { std::wstring id, url, type, session; int status = 0; };   // a request a watched page made
struct Watch { std::vector<Seen> net; std::vector<std::wstring> console; };
struct AgentSession {                                              // only touched on the window thread
    std::wstring name, doing; int tab = 0; HWND own = nullptr; bool behind = true; ULONGLONG active = 0; int actions = 0;
    std::set<int> tabs; std::set<std::wstring> hosts, sends;       // private ones the user opened to it, and sites it may send on
};
struct Question { std::wstring id, title, body; std::vector<std::wstring> buttons; std::function<void(int)> then; ULONGLONG at = 0; };
struct Answer { int code = 0; std::wstring text; std::vector<std::pair<std::wstring, std::string>> files; std::vector<std::wstring> to; std::wstring mail; std::vector<std::pair<std::wstring, std::string>> mailed; };   // mail: what the user wrote to the agent meanwhile, and the user's pictures. to: where the client should put each file, when a step of a run said so.
                                                                                                                                                                // code: 0 done, 1 failed, 3 needs the user, 4 off, 5 not let in, 6 the user touched the tab

class Pilot {
public:
    explicit Pilot(Shared& s) : s_(s) {}
    void begin(); void prune(); void changed(); void tick(); const AgentRules& rules() const { return r_; }
    void asked(Tab* page, const std::wstring& what, const std::wstring& id); void tell();       // peek://agents
    void dress(const Window* w, BarModel& m) const; void menu(Window* w); void menuAt(Window* w, HWND owner, POINT at, bool fromRight); void goTo(const std::wstring& key); void side(bool left); void stop(); void stopOne(const std::wstring& key);          // the name in the bar
    void loaded(const TabRef& t); void leaving(int tab) { ready_.erase(tab); } void gone(const Window* w);                                   // a page is there: changes kept for its site go in
    void input(HRAWINPUT h); bool keepLit(const TabRef& t);
    std::wstring latest() const; bool works(const std::wstring& key) const; void wrote(const std::wstring& name) { did(L"You", L"Wrote to " + name, L""); }   // for the window the user writes to them in
    std::wstring userOf(const Tab* t) const;                                                    // the agent that is using it now, by its key
    bool busyWith(const Tab* t) const;                                                          // an agent is using it: it stays awake
private:
    friend struct AgentJob; Shared& s_; AgentRules r_; std::shared_ptr<std::atomic<bool>> open_; std::map<std::wstring, AgentSession> all_; std::vector<Question> asks_; std::map<std::wstring, std::pair<int, ULONGLONG>> said_;
    std::map<int, std::shared_ptr<Watch>> watch_; std::map<int, int> worlds_; std::map<int, ULONGLONG> used_; std::set<int> lit_, bound_, ran_, filled_, ready_; bool paused_ = false, moved_ = false; DWORD lastInput_ = 0; POINT lastPos_{}; const Window* where_ = nullptr; ULONGLONG whenThere_ = 0; void* shown_ = nullptr;
    void save(); void listen(); void ask(Question q); void nextQuestion(); void answered(const std::wstring& id, int i); void did(const std::wstring& name, const std::wstring& what, const std::wstring& where); void refreshBars(); void pill(); std::wstring called(const AgentIn& a, bool when = false) const; void watchHands(); void listenForPresses(bool on); void pressed(POINT p); bool pressesOn_ = false; int whereTab_ = 0; std::wstring json() const; void end(const std::wstring& key, bool byUser); void byHand(const TabRef& t, std::vector<std::wstring> args); void hears(const TabRef& t);
};
int runAgentClient(const std::vector<std::wstring>& args, const std::wstring& root, const std::wstring& cwd);   // `peek agent ...`
std::wstring agentPrompt();                                   // "claude" or "codex"
