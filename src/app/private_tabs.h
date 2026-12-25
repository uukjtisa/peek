// What the user can set for private tabs: how they look, a lock with the user's PIN, a panic key, staying out of screenshots, and sites that always open in one.
#pragma once
#include <windows.h>
#include <memory>
#include <string>
#include <vector>

struct Shared; struct Tab; class Window;
class PrivateTabs {
public:
    explicit PrivateTabs(Shared& s) : s_(s) {}
    void begin(); std::wstring json() const; void asked(Window* w, const std::wstring& what, const std::wstring& id);   // from peek://settings
    bool locked() const { return locked_; } void lock(); void unlock(Window* w); void front(bool peek);                 // front: Peek came to the front, or went behind another program
    bool panicKey(UINT vk, bool ctrl, bool alt, bool shift) const; void panic(Window* w);                              // closes every private tab, and what they left goes with them
    bool always(const std::wstring& url) const; void setAlways(const std::wstring& url, bool on); static std::wstring siteOf(const std::wstring& url);
    void shade(Window* w);                                                                                              // black in screenshots while a private tab shows
private:
    Shared& s_; std::vector<std::wstring> sites_; bool locked_ = false, asking_ = false; ULONGLONG away_ = 0; int number(const wchar_t* k) const; int any() const; void redraw(); std::wstring keyName() const;
};
