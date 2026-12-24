// What Peek offers once this profile is signed in to Google: the apps on the home screen, Lens, Translate and search suggestions.
// Signed in means Google's own login cookie is there. Its value is never read, kept or logged, and nothing here works without it.
#pragma once
#include "browser/engine.h"
#include "ui/canvas.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct Shared; struct Tab;
// Finds the account's picture on the account page.
inline constexpr const wchar_t* kAccountPicture = L"(()=>{if(!location.host)return '';if(location.host!='myaccount.google.com')return 'login';const i=[...document.querySelectorAll('img')].map(x=>x.src).find(s=>/^https:\\/\\/lh3\\.googleusercontent\\.com\\/a[\\/-]/.test(s));return i?i.replace(/=s\\d+[^=]*$/,'=s256-c'):''})()";
class Google {
public:
    explicit Google(Shared& s) : s_(s) {}
    bool on() const { return on_; }
    void check();                                              // a Google page has loaded, or a home screen asks
    std::wstring json() const;                                 // for the home screen
    std::wstring settings() const; void asked(const std::wstring& what, const std::wstring& id);
    std::wstring language() const;                             // translate into, by its name
    bool canTranslate(const std::wstring& page) const;         // Google fetches the page itself, so only public ones
    std::wstring translatePage(const std::wstring& page) const, translateText(const std::wstring& text) const;
    void lens(const Picture& p);                               // sends this picture and opens the answer in a new tab
    void lensOf(const std::shared_ptr<Tab>& t, const std::wstring& address);   // a picture on that page
    void pictureOf(const std::shared_ptr<Tab>& t, const std::wstring& address, std::function<void(const std::string&)> done);   // its bytes, empty when they can't be had
    bool suggests() const;
    void suggest(const std::wstring& words, std::function<void(std::vector<std::wstring>)> done);
    void picture(std::function<void(std::wstring)> done);      // the address of the account's picture; empty when there is none. No window opens
private:
    Shared& s_; bool on_ = false, icons_ = false; ComPtr<ICoreWebView2Controller> quiet_; void fetchIcons(); void lensFailed(); bool engineReadyFor(ComPtr<ICoreWebView2Environment2>& e) const;
};
