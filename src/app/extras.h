// peek://extras: Peek's home in other browsers and on phones, links and files sent to this PC, and the ambient screen.
// A small web server answers them. It listens on this PC only, until the user shares it on the Wi-Fi, and knows every device by a key of its own.
#pragma once
#include "extras/ask.h"
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include <windows.h>

struct Shared; class Window; struct Tab;
class Extras {
public:
    explicit Extras(Shared& s) : s_(s) {} ~Extras();
    void begin(); void asked(Tab* page, Window* w, const std::wstring& what, const std::wstring& id); std::wstring json(); void changed();   // changed: the user's home screen was, so the others follow
    std::string ambientPage(), scenes();
    static bool ours(const std::wstring& folder); static void refuse(Window* w);                                    // someone adds the extension to Peek itself
private:
    struct Device { std::string print, name, kind; long long seen = 0; };              // print: the fingerprint of its key; the key itself is only on the device
    struct Sent { std::wstring what, from; long long at = 0; bool file = false; };
    struct Reply { int code = 200; std::string type = "text/plain; charset=utf-8", body, more; };
    Shared& s_; std::mutex lock_; std::vector<Device> all_; std::string own_; Pairing pair_; std::map<std::string, std::pair<int, std::string>> asks_;   // asks: a device waiting for the user's yes. 0 waits, 1 yes with its key, 2 no
    std::vector<Sent> sent_; std::map<std::string, long long> browsers_; bool share_ = false, sync_ = false, codes_ = true, open_ = false, send_ = true, ambient_ = true, home_ = true, links_ = false; std::wstring folder_, drop_; int port_ = 4790; std::string state_, page_; long long rev_ = 1; std::set<std::string> leave_;
    std::shared_ptr<std::atomic<bool>> live_; unsigned long long door_ = ~0ull; bool wide_ = false; std::atomic<int> busy_ = 0; unsigned long long knock_ = 0;
    void load(); void save(); void listen(); void close(); void serve(unsigned long long k, unsigned long from); Reply answer(const WebAsk& a, const std::string& body, bool here, unsigned long long k, std::string& rest); int who(const WebAsk& a, bool here, std::string& name);
    void onWindow(std::function<void()> f); void tell(); void arrived(Sent s); void setUp(const std::wstring& browser); std::wstring extFolder() const; bool writeExtension(); std::string homePage(bool phone); void signIns(const std::string& json); std::wstring dropFolder() const;
};
