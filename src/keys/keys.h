// Keyboard shortcuts: what Peek can do, which keys start it, and the user's own shortcuts. Plain rules, so they are tested; app/shortcuts does what they say.
#pragma once
#include <map>
#include <string>
#include <vector>

struct Combo {
    unsigned vk = 0; bool ctrl = false, alt = false, shift = false;
    bool operator==(const Combo& o) const { return vk == o.vk && ctrl == o.ctrl && alt == o.alt && shift == o.shift; } explicit operator bool() const { return vk != 0; }
};
std::wstring comboText(const Combo& c);                                  // Ctrl+Shift+T
Combo comboOf(const std::wstring& text);                                 // empty when it isn't one
std::wstring comboTaken(const Combo& c);                                 // what these keys are needed for everywhere ("copying"). Empty: free to give away
struct Act { const wchar_t *id, *group, *name; unsigned icon; const wchar_t* keys; bool engine = false; };   // keys: from the start, with a | between two ways. engine: the page engine does those by itself
const std::vector<Act>& acts(); const Act* actOf(const std::wstring& id);

// One of the user's own. kind: site, group, search, act, text, steps. a: an address, a group's number, an address with %s, an act, or the text. how: tab, here, window, top, private.
struct OwnStep { std::wstring kind, a, how; };
struct Own { int id = 0; std::wstring name, kind, a, how, word; std::vector<Combo> keys; bool everywhere = false, home = false; std::vector<OwnStep> steps; };

class Keys {
public:
    std::vector<Combo> of(const std::wstring& id) const;                 // id: an act's name, or "own3"
    std::wstring holder(const Combo& c) const;                           // who has these keys now. Empty: nobody
    bool wasEngines(const Combo& c) const;                               // the engine does something with them by itself, and Peek knows what
    bool changed(const std::wstring& act) const;
    void give(const std::wstring& id, size_t i, const Combo& c);         // its i-th keys become these; whoever had them gets the old ones instead
    void drop(const std::wstring& id, size_t i); void back(const std::wstring& act); void backAll();
    int put(Own o);                                                      // new when its id is 0. Its keys are taken from whoever had them
    void remove(int id); const Own* own(int id) const; const std::vector<Own>& all() const { return own_; }
    const Own* byWord(const std::wstring& typed, std::wstring& rest) const;   // "wiki sea stars": the shortcut with the word wiki, and "sea stars"
    bool read(const std::string& json); std::string text() const;
private:
    std::map<std::wstring, std::vector<Combo>> changed_; std::vector<Own> own_; int next_ = 1; void set(const std::wstring& id, std::vector<Combo> k);
};
std::wstring searchTemplate(const std::wstring& url);                    // an address of a page of results becomes one with %s in the place of the words
std::wstring fillWords(const std::wstring& address, const std::wstring& words);
std::wstring fillText(const std::wstring& text, const std::wstring& date, const std::wstring& time, const std::wstring& clipboard);
