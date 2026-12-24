#include "app/private_tabs.h"
#include "app/owner.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/theme.h"
#include <algorithm>

static const int kWait[] = { -1, 0, 60, 300, 900 };   // seconds in the background until they lock: never, right away, 1, 5 and 15 minutes
static const int kPanic = VK_BACK | 0x100 | 0x400;    // Ctrl+Shift+Backspace. The low byte is the key, then Ctrl, Alt and Shift
int PrivateTabs::number(const wchar_t* k) const { auto i = s_.store.number.find(k); return i == s_.store.number.end() ? 0 : i->second; }
void PrivateTabs::begin() {
    choosePrivateLook(number(L"privlook")); std::string t; sites_.clear(); if (readFile(s_.data + L"\\private-sites.txt", t)) for (auto& l : split(toWide(t), L'\n')) if (auto h = trim(l); !h.empty()) sites_.push_back(h);
}
int PrivateTabs::any() const { int n = 0; for (auto& w : s_.windows) for (int i = 0; i < w->count(); i++) n += w->tab(i)->secret; return n; }
void PrivateTabs::redraw() { for (auto& w : s_.windows) { if (w->count()) w->showNow(); shade(w.get()); InvalidateRect(w->hwnd(), nullptr, FALSE); } s_.refreshAll(); }

// ---- the lock ----
void PrivateTabs::lock() { if (locked_ || !any()) return; locked_ = true; note("private", L"locked"); redraw(); }
void PrivateTabs::front(bool peek) {
    int mode = std::clamp(number(L"privlock"), 0, 4); if (!mode) return;
    if (!peek) { if (asking_) return; away_ = GetTickCount64(); if (mode == 1) lock(); else if (s_.last) s_.last->after((UINT)kWait[mode] * 1000 + 200, [this, at = away_] { if (away_ == at) lock(); }); return; }   // it locks out there too, since the window may still be in sight
    if (away_ && mode > 1 && GetTickCount64() - away_ >= (ULONGLONG)kWait[mode] * 1000) lock(); away_ = 0;
}
void PrivateTabs::unlock(Window* w) {
    if (!locked_ || asking_) return; asking_ = true; askOwner(w->hwnd(), s_.hub, kLater, L"Show your private tabs", [this](bool ok) { asking_ = false; if (!ok) return; locked_ = false; away_ = 0; note("private", L"unlocked"); redraw(); });
}

// ---- the panic key ----
bool PrivateTabs::panicKey(UINT vk, bool c, bool a, bool s) const { int k = number(L"privpanic"); if (!k) k = kPanic; return k > 0 && (UINT)(k & 0xFF) == vk && ((k & 0x100) != 0) == c && ((k & 0x200) != 0) == a && ((k & 0x400) != 0) == s; }
void PrivateTabs::panic(Window* w) {
    int n = any(); if (!n) return; std::vector<Window*> all; for (auto& k : s_.windows) all.push_back(k.get());
    for (auto* k : all) for (int i = k->count() - 1; i >= 0; i--) if (i < k->count() && k->tab(i)->secret) { bool alive = std::any_of(s_.windows.begin(), s_.windows.end(), [&](auto& o) { return o.get() == k; }); if (!alive) break; k->closeTab(i); }
    locked_ = false; note("private", L"closed all with the panic key"); if (std::any_of(s_.windows.begin(), s_.windows.end(), [&](auto& o) { return o.get() == w; })) w->say(std::to_wstring(n) + (n == 1 ? L" private tab closed and wiped" : L" private tabs closed and wiped"));
}
std::wstring PrivateTabs::keyName() const {
    int k = number(L"privpanic"); if (!k) k = kPanic; if (k < 0) return L""; wchar_t n[40]{}; UINT vk = k & 0xFF, sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC); if (vk == VK_BACK) wcscpy_s(n, L"Backspace"); else if (vk == VK_DELETE) wcscpy_s(n, L"Delete"); else GetKeyNameTextW((LONG)(sc << 16), n, 40);
    return std::wstring(k & 0x100 ? L"Ctrl+" : L"") + (k & 0x200 ? L"Alt+" : L"") + (k & 0x400 ? L"Shift+" : L"") + n;
}

// ---- sites that always open in a private tab ----
std::wstring PrivateTabs::siteOf(const std::wstring& url) { if (!startsWith(url, L"http")) return L""; auto h = lower(hostOf(url)); if (size_t c = h.find(L':'); c != std::wstring::npos) h = h.substr(0, c); return startsWith(h, L"www.") ? h.substr(4) : h; }
bool PrivateTabs::always(const std::wstring& url) const { if (sites_.empty()) return false; auto h = siteOf(url); return !h.empty() && std::any_of(sites_.begin(), sites_.end(), [&](auto& s) { return h == s || (h.size() > s.size() && h.compare(h.size() - s.size() - 1, std::wstring::npos, L"." + s) == 0); }); }
void PrivateTabs::setAlways(const std::wstring& url, bool on) {
    auto h = siteOf(url.find(L"://") == std::wstring::npos ? L"https://" + trim(url) : trim(url)); if (h.empty() || h.find(L'.') == std::wstring::npos) { if (s_.last) s_.last->say(L"That isn't a site address."); return; }
    std::erase(sites_, h); if (on && sites_.size() < 300) sites_.push_back(h); std::sort(sites_.begin(), sites_.end()); std::wstring o; for (auto& s : sites_) o += s + L"\n"; writeFile(s_.data + L"\\private-sites.txt", toUtf8(o)); s_.tellSettings();
}

// ---- out of screenshots ----
void PrivateTabs::shade(Window* w) {
    if (!w->count()) return; bool hide = false; if (number(L"privshot") == 1) for (int i = 0; i < w->count(); i++) hide |= w->tab(i)->secret && w->shows(w->tab(i)); DWORD now = 0; GetWindowDisplayAffinity(w->hwnd(), &now); if ((now == WDA_MONITOR) != hide) SetWindowDisplayAffinity(w->hwnd(), hide ? WDA_MONITOR : WDA_NONE);
}

// ---- peek://settings ----
std::wstring PrivateTabs::json() const {
    std::wstring o = L"{\"look\":" + std::to_wstring(number(L"privlook")) + L",\"lock\":" + std::to_wstring(number(L"privlock")) + L",\"shot\":" + (number(L"privshot") == 1 ? L"true" : L"false") + L",\"strict\":" + (number(L"privstrict") == 1 ? L"true" : L"false") + L",\"key\":" + jsonQuote(keyName()) + L",\"sites\":[";
    for (size_t i = 0; i < sites_.size(); i++) o += (i ? L"," : L"") + jsonQuote(sites_[i]); return o + L"]}";
}
void PrivateTabs::asked(Window* w, const std::wstring& what, const std::wstring& id) {
    auto& n = s_.store.number; int v = _wtoi(id.c_str());
    if (what == L"look") { n[L"privlook"] = std::clamp(v, 0, 2); choosePrivateLook(n[L"privlook"]); redraw(); }
    else if (what == L"lock") { n[L"privlock"] = std::clamp(v, 0, 4); if (!n[L"privlock"] && locked_) { n[L"privlock"] = 1; unlock(w); } }   // switching the lock off is no way around it
    else if (what == L"shot") { n[L"privshot"] = n[L"privshot"] != 1; redraw(); }
    else if (what == L"strict") { n[L"privstrict"] = n[L"privstrict"] != 1; w->say(n[L"privstrict"] == 1 ? L"New private tabs run no extensions. Open ones stay as they are." : L"New private tabs can run extensions again."); }
    else if (what == L"key") { bool plain = (v & 0xFF) >= 0x30 && (v & 0xFF) <= 0x5A; n[L"privpanic"] = v < 0 ? -1 : v && ((v & 0x300) || !plain) ? v & 0x7FF : 0; }
    else if (what == L"site") { setAlways(id, true); return; } else if (what == L"site-off") { std::erase(sites_, id); setAlways(id, false); return; } else return;
    s_.store.saveNumbers(); s_.tellSettings();
}
