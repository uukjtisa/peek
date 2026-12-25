// What each site may use: the camera, your location, notifications. The engine keeps the answers; this lists them and takes them back.
#pragma once
#include <vector>
#include <string>
struct Shared; struct Tab; struct ICoreWebView2;
class Permissions {
public:
    explicit Permissions(Shared& s) : s_(s) {}
    void wire(ICoreWebView2* v);          // answers for the user where the setting says so; everything else is asked by the engine
    struct Rule { std::wstring origin; int kind, state; }; int bring(const std::vector<Rule>& all);   // from another browser: what the user already said here stays
    void asked(const std::wstring& what, const std::wstring& id);   // from peek://settings
    void look();                          // reads them again, then tells the page
    std::wstring json() const;            // the last list
private:
    Shared& s_; std::wstring list_ = L"[]"; bool off(const wchar_t* k, bool start) const;
};
