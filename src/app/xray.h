// Looks through a page as the shield sees it: every frame, also those of other sites, with what lies over what, where it leads and who listens to clicks.
// Every call waits for the page, so it never runs on the window thread. The script inside each frame is res/pilot/scan.js.
#pragma once
#include "common/text.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct Shared; struct Tab;
struct Thing { int frame = 0, n = 0; std::wstring host, kind, sel, name, tag, to, z; double x = 0, y = 0, w = 0, h = 0; bool film = false, clear = false, thru = false; };   // host: the frame's own site. to: where a click leads. x..h: on the page as the user sees it
struct Under { std::vector<Thing> list; int pick = -1; };                  // front to back, and the one the user most likely means
struct Listener { std::wstring host, script, types; bool opens = false; };  // hears clicks anywhere on the page. script: its address, empty when it stands in the page itself
struct Server { std::wstring host, what; int n = 0, blocked = 0; };
struct Survey { std::vector<std::pair<std::wstring, std::wstring>> frames; std::vector<Thing> things; std::vector<Listener> ears; std::vector<Server> servers; std::vector<std::wstring> films; };
class Xray {
public:
    using Call = std::function<Json(const wchar_t* method, const std::wstring& params, const std::wstring& session)>;   // throws when the page doesn't answer
    explicit Xray(Call c, std::wstring skip = L"") : call_(std::move(c)), skip_(std::move(skip)) {}
    ~Xray() { close(); }
    void open(); void close(); bool ready() const { return !frames_.empty(); }
    Under at(double x, double y); Survey look(); Thing of(const std::wstring& selector); std::wstring top() const { return frames_.empty() ? L"" : frames_[0].host; }
    Json in(const std::wstring& host, const std::wstring& js, bool page = false);   // runs in every frame of that site; page: as the page itself would. Gives back the first answer
    std::vector<std::wstring> hosts() const;
private:
    struct Frame { std::wstring id, parent, session, host, url; int up = -1, world = 0, n = 0; };
    Json eval(const Frame& f, const std::wstring& js, bool page = false); void add(const Json& tree, const std::wstring& session, int up); bool place(int i, double& x, double& y, double& kx, double& ky); Thing thing(const Json& v, int i, double x, double y, double kx, double ky) const;
    Call call_; std::wstring skip_, script_; std::vector<Frame> frames_; std::vector<std::wstring> sessions_;
};
Xray::Call pageCall(Shared& s, std::weak_ptr<Tab> t, std::shared_ptr<bool> stop);   // for a thread of its own
std::wstring pilotText(int resource);
