// Makeovers: a site the way the user wants it, each time it opens. An agent makes one, the user sees it at once, and it can be switched off, changed back or removed any time.
#pragma once
#include "common/text.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

struct Shared; struct Tab; class Window; using TabRef = std::shared_ptr<Tab>;
struct LookBody { std::wstring css, js; std::vector<Json> ops; long long at = 0; bool empty() const { return css.empty() && js.empty() && ops.empty(); } };   // ops: changes to the page itself, as page.js keeps them
struct Makeover { std::wstring id, site, path, name, by; bool on = true; LookBody now; std::vector<LookBody> older; };                                        // older: newest first, ten at most
class Makeovers {
public:
    explicit Makeovers(Shared& s) : s_(s) {}
    void begin(); const std::vector<Makeover>& all() const { return all_; } std::vector<int> of(const std::wstring& url) const;   // the numbers of those for this page's site
    void dress(const TabRef& t); void gone(int tab) { trial_.erase(tab); ids_.erase(tab); }
    void attempt(const TabRef& t, Makeover l); const Makeover* trial(const Tab& t) const; void drop(const TabRef& t);   // only in that tab, until it is kept
    int keep(Makeover l);                                                     // the same name on the same site: a new version of it
    void set(size_t i, bool on); void remove(size_t i); void back(size_t i, size_t version); void rename(size_t i, const std::wstring& name);
    void told(const TabRef& t, const std::wstring& who, int i, bool fresh); std::wstring json() const;
private:
    Shared& s_; std::vector<Makeover> all_; std::map<int, Makeover> trial_; struct Ids { std::vector<std::wstring> on; int turn = 0; }; std::map<int, Ids> ids_;
    void save(const Makeover& l); void changed(const std::wstring& site); std::vector<std::wstring> scripts(const Tab& t) const;
};
