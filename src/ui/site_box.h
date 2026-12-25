// What a page asks its reader: a message, yes or no, a line to type, a name and password. The box stands at the top of its own page and leaves the rest of Peek usable.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include <windows.h>

struct SiteField { std::wstring label, value; bool secret = false; };
struct SiteAsk { std::wstring title, body, yes = L"OK", no; std::vector<SiteField> fields; std::wstring extra; };   // no: empty when there is nothing to refuse. extra: a third choice in small letters
class SiteBox {
public:
    enum How { No, Yes, Extra };
    SiteBox(HWND owner, SiteAsk ask, std::function<void(How, std::vector<std::wstring>)> done); ~SiteBox();
    void place(HWND owner, RECT page, bool show);   // page: on the screen
    void focus(); void answer(How how); void type(const std::wstring& first); HWND hwnd() const { return h_; }
private:
    HWND h_ = nullptr; SiteAsk a_; std::function<void(How, std::vector<std::wstring>)> done_; std::vector<HWND> edits_; HFONT font_ = nullptr; HBRUSH back_ = nullptr; int hot_ = -1, at_ = 1; float wide_ = 420, high_ = 0, text_ = 0, scroll_ = 0; bool shown_ = false;
    float fieldAt(int i) const; struct Spot { float x, y, w, h; }; Spot button(int i) const; int under(float x, float y) const; void step(int by); void paint(); LRESULT on(UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM); static LRESULT CALLBACK edit(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
};
