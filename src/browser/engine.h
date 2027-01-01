// The one WebView2 environment, and the DevTools calls extensions need.
#pragma once
#include <windows.h>
#include <wrl.h>
#include <functional>
#include <string>
#include "WebView2.h"

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

// Takes a string the engine allocated.
struct CoText { LPWSTR p = nullptr; ~CoText() { CoTaskMemFree(p); } LPWSTR* operator&() { return &p; } std::wstring str() const { return p ? p : L""; } };

class Engine {
public:
    // `clickless` is the one extension allowed to capture tab sound from Peek's button (see extensions.cpp).
    void start(const std::wstring& profile, const std::wstring& clickless, std::function<void(HRESULT)> ready, bool split = false);   // split: big downloads over three connections
    bool ready() const { return env_ != nullptr; }
    static void ahead(const std::wstring& data);   // asks the disk for the small files the engine is about to read, all at once: a spinning disk fetches them in one sweep instead of one trip each
    void early();        // the first page view is made before there is a window for it: the engine's own start is the longest part of Peek's, so it runs beside the rest
    void drop() { env_.Reset(); if (first_) first_->Close(); first_.Reset(); early_ = 0; }
    ICoreWebView2Environment* environment() const { return env_.Get(); }
    void createView(HWND parent, std::function<void(HRESULT, ICoreWebView2Controller*)> done, bool secret = false);   // secret: in a profile that only lives in memory
    static void cdp(ICoreWebView2* view, const std::wstring& session, const wchar_t* method, const std::wstring& params, std::function<void(bool, const std::wstring&)> done = {});
private:
    ComPtr<ICoreWebView2Environment> env_;
    int tries_ = 0, early_ = 0; HWND porch_ = nullptr; ComPtr<ICoreWebView2Controller> first_; std::function<void(HRESULT, ICoreWebView2Controller*)> waits_;   // early_: 1 on its way, 2 here
};
