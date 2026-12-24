#include <set>
#include "app/permissions.h"
#include "app/shared.h"
#include "app/window.h"
#include "common/log.h"
#include "common/text.h"
using Microsoft::WRL::Callback;

static ComPtr<ICoreWebView2Profile4> profileOf(ICoreWebView2* v) { ComPtr<ICoreWebView2_13> a; ComPtr<ICoreWebView2Profile> p; ComPtr<ICoreWebView2Profile4> o; if (v && SUCCEEDED(v->QueryInterface(IID_PPV_ARGS(&a))) && SUCCEEDED(a->get_Profile(&p))) p.As(&o); return o; }
bool Permissions::off(const wchar_t* k, bool start) const { auto i = s_.store.number.find(k); return i == s_.store.number.end() || !i->second ? start : i->second == 2; }   // 1: may ask, 2: may not
void Permissions::wire(ICoreWebView2* v) {
    v->add_PermissionRequested(Callback<ICoreWebView2PermissionRequestedEventHandler>([this](ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* a) {
        COREWEBVIEW2_PERMISSION_KIND k; a->get_PermissionKind(&k); bool no = (k == COREWEBVIEW2_PERMISSION_KIND_NOTIFICATIONS && off(L"asknotify", true)) || (k == COREWEBVIEW2_PERMISSION_KIND_GEOLOCATION && off(L"askplace", false)); if (!no) return S_OK;
        a->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY); if (ComPtr<ICoreWebView2PermissionRequestedEventArgs3> b; SUCCEEDED(a->QueryInterface(IID_PPV_ARGS(&b)))) b->put_SavesInProfile(FALSE); return S_OK; }).Get(), nullptr);   // not saved: turning the switch on lets the site ask again
}
void Permissions::look() {
    ICoreWebView2* v = nullptr; for (auto& w : s_.windows) if ((v = w->anyView())) break; auto p = profileOf(v); if (!p) return;
    p->GetNonDefaultPermissionSettings(Callback<ICoreWebView2GetNonDefaultPermissionSettingsCompletedHandler>([this](HRESULT hr, ICoreWebView2PermissionSettingCollectionView* all) {
        std::wstring j = L"["; UINT n = 0; if (SUCCEEDED(hr) && all) all->get_Count(&n); bool first = true;
        for (UINT i = 0; i < n; i++) { ComPtr<ICoreWebView2PermissionSetting> x; if (FAILED(all->GetValueAtIndex(i, &x))) continue; COREWEBVIEW2_PERMISSION_KIND k; COREWEBVIEW2_PERMISSION_STATE st; CoText o; x->get_PermissionKind(&k); x->get_PermissionState(&st); x->get_PermissionOrigin(&o); if (startsWith(o.str(), L"peek:") || startsWith(o.str(), L"chrome-extension:")) continue; j += (first ? L"[" : L",[") + jsonQuote(o.str()) + L"," + std::to_wstring((int)k) + L"," + std::to_wstring((int)st) + L"]"; first = false; }
        list_ = j + L"]"; s_.tellSettings(); return S_OK; }).Get());
}
std::wstring Permissions::json() const { return L"{\"list\":" + list_ + L",\"notify\":" + (off(L"asknotify", true) ? L"false" : L"true") + L",\"place\":" + (off(L"askplace", false) ? L"false" : L"true") + L"}"; }
int Permissions::bring(const std::vector<Rule>& all) {
    ICoreWebView2* v = nullptr; for (auto& w : s_.windows) if ((v = w->anyView())) break; auto p = profileOf(v); if (!p) return 0; Json now; Json::parse(toUtf8(list_), now); std::set<std::pair<std::wstring, int>> have; for (auto& x : now.items) if (x.items.size() == 3) have.insert({ x.items[0].text, (int)x.items[1].number });
    int n = 0; for (auto& r : all) { if (have.count({ r.origin, r.kind }) || n >= 1500) continue; if (SUCCEEDED(p->SetPermissionState((COREWEBVIEW2_PERMISSION_KIND)r.kind, r.origin.c_str(), (COREWEBVIEW2_PERMISSION_STATE)r.state, Callback<ICoreWebView2SetPermissionStateCompletedHandler>([](HRESULT) { return S_OK; }).Get()))) { n++; have.insert({ r.origin, r.kind }); } } if (n) look(); return n;
}
void Permissions::asked(const std::wstring& what, const std::wstring& id) {
    if (what == L"notify" || what == L"place") { const wchar_t* k = what == L"notify" ? L"asknotify" : L"askplace"; s_.store.number[k] = off(k, what == L"notify") ? 1 : 2; s_.store.saveNumbers(); return; }
    if (what != L"set") { look(); return; } Json j; if (!Json::parse(toUtf8(id), j) || j.items.size() != 3) return; int k = (int)j.items[1].number, st = (int)j.items[2].number; if (k < 1 || k > 15 || st < 0 || st > 2) return;
    ICoreWebView2* v = nullptr; for (auto& w : s_.windows) if ((v = w->anyView())) break; auto p = profileOf(v); if (!p) return; note("permission", L"kind " + std::to_wstring(k) + (st == 0 ? L" taken back" : st == 1 ? L" allowed" : L" blocked"));
    p->SetPermissionState((COREWEBVIEW2_PERMISSION_KIND)k, j.items[0].text.c_str(), (COREWEBVIEW2_PERMISSION_STATE)st, Callback<ICoreWebView2SetPermissionStateCompletedHandler>([this](HRESULT) { look(); return S_OK; }).Get());
}
