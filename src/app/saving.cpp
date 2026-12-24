#include "app/saving.h"
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/log.h"
#include "common/text.h"
#include "ui/save_panel.h"
#include <algorithm>
using Microsoft::WRL::Callback; using Microsoft::WRL::ComPtr;

namespace {
std::wstring sizeText(double b, const wchar_t* unit = nullptr) { const wchar_t* u[] = { L"B", L"KB", L"MB", L"GB", L"TB" }; int i = 0; while (i < 4 && (unit ? wcscmp(u[i], unit) != 0 : b >= 1000)) { b /= 1024; i++; } wchar_t t[40]; swprintf_s(t, i > 1 && b < 99.95 ? L"%.1f" : L"%.0f", b); return unit ? t : std::wstring(t) + L" " + u[i]; }
std::wstring ofText(long long got, long long all) { auto whole = sizeText((double)all); return sizeText((double)got, whole.substr(whole.find(L' ') + 1).c_str()) + L" of " + whole; }
std::wstring timeText(double s) { int n = (int)(s + .5); if (n < 60) return std::to_wstring((std::max)(1, n)) + L" s left"; if (n < 3600) return std::to_wstring((n + 30) / 60) + L" min left"; return std::to_wstring(n / 3600) + L" h " + std::to_wstring(n % 3600 / 60) + L" min left"; }
constexpr ULONGLONG kStay = 12000;                                    // how long the button stays in the bar after the last one ended
}
Saving::Live* Saving::of(const std::wstring& path) const { for (auto& l : live_) if (l->file->path == path) return l.get(); return nullptr; }
// Everything is here, but the engine doesn't call it done: its check of unsafe files waits for an answer.
bool Saving::held(const Live& l) const { return !l.ended && !l.paused && l.whole && GetTickCount64() - l.whole > 2500; }
void Saving::read(Live& l) {
    INT64 got = 0, all = -1; l.op->get_BytesReceived(&got); l.op->get_TotalBytesToReceive(&all); auto now = GetTickCount64(); if (l.at && now > l.at) { double v = (got - l.got) * 1000. / (now - l.at); l.speed = l.speed <= 0 ? v : l.speed * .8 + v * .2; } l.at = now; l.got = got; l.total = all; if (all > 0 && got >= all) { if (!l.whole) l.whole = now; } else l.whole = 0;
}
void Saving::add(ICoreWebView2DownloadOperation* op, const std::shared_ptr<Saved>& file, const std::shared_ptr<Tab>& tab, std::function<void()> over) {
    auto l = std::make_shared<Live>(); l->op = op; l->file = file; l->tab = tab; l->over = std::move(over); s_.downloads++; note("download", L"starts"); std::erase_if(live_, [&](auto& k) { return k->ended && lower(k->file->path) == lower(file->path); }); live_.insert(live_.begin(), l); read(*l);
    std::weak_ptr<Live> weak = l; op->add_StateChanged(Callback<ICoreWebView2StateChangedEventHandler>([this, weak](ICoreWebView2DownloadOperation*, IUnknown*) { if (auto k = weak.lock()) changed(k); return S_OK; }).Get(), nullptr);
    SetTimer(s_.hub, kSavingTimer, 400, nullptr);
}
void Saving::changed(const std::shared_ptr<Live>& l) {
    COREWEBVIEW2_DOWNLOAD_STATE x; COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON why = COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_NONE; l->op->get_State(&x); l->op->get_InterruptReason(&why); CoText path; l->op->get_ResultFilePath(&path); if (!path.str().empty()) l->file->path = path.str(); auto was = l->file->state;
    if (x == COREWEBVIEW2_DOWNLOAD_STATE_INTERRUPTED && why == COREWEBVIEW2_DOWNLOAD_INTERRUPT_REASON_USER_PAUSED) { l->paused = true; l->speed = 0; note("download", L"paused"); tick(); return; }   // the engine calls a pause an interruption too
    l->paused = false; if (x == COREWEBVIEW2_DOWNLOAD_STATE_IN_PROGRESS) { l->ended = 0; l->at = 0; if (!l->counted) { l->counted = true; s_.downloads++; } l->file->state = 0; note("download", L"goes on"); }
    else { l->ended = GetTickCount64(); l->file->state = x == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED ? 1 : 2; if (l->counted) { l->counted = false; s_.downloads = (std::max)(0, s_.downloads - 1); } note("download", x == COREWEBVIEW2_DOWNLOAD_STATE_COMPLETED ? L"finished" : L"stopped, reason " + std::to_wstring((int)why)); if (l->over) l->over(); }
    if (was != l->file->state) { s_.store.saveDownloads(); s_.tellPages(); } SetTimer(s_.hub, kSavingTimer, 400, nullptr); tick();
}
std::wstring Saving::badge() const { double got = 0, all = 0; int n = 0; bool ask = false; for (auto& l : live_) if (!l->ended) { n++; got += l->got; if (l->total > 0) all += l->total; else all = -1e18; ask = ask || held(*l); } return ask ? L"!" : !n ? L"" : all > 0 ? std::to_wstring((int)(std::min)(99., got * 100 / all)) + L"%" : std::to_wstring(n); }
std::wstring Saving::tip() const { int n = (int)std::count_if(live_.begin(), live_.end(), [](auto& l) { return !l->ended; }); return !n ? L"Downloads" : n == 1 ? L"1 download is running" : std::to_wstring(n) + L" downloads are running"; }
std::vector<SaveRow> Saving::rows() {
    std::vector<std::shared_ptr<Saved>> list; for (auto& d : s_.store.downloads) if (d->state == 0) list.push_back(d); for (auto& d : s_.store.downloads) if (d->state != 0 && list.size() < 5) list.push_back(d); if (list.size() > 7) list.resize(7); std::vector<SaveRow> o;
    for (auto& d : list) {
        SaveRow r; r.key = d->path; r.name = d->path.substr(d->path.find_last_of(L"\\/") + 1); r.icon = s_.icons.of(toUrl(d->path)); auto* l = of(d->path); std::wstring from; for (auto& f : d->from) if (from.empty() && startsWith(f.url, L"http")) from = shortAddress(f.url).substr(0, shortAddress(f.url).find(L'/')); bool file = std::any_of(d->from.begin(), d->from.end(), [](auto& f) { return f.kind == L"file"; });
        if (l && !l->ended) { r.share = l->total > 0 ? (float)((double)l->got / l->total) : -2; r.faint = true; auto done = l->total > 0 ? ofText(l->got, l->total) : sizeText((double)l->got);
            if (held(*l)) { r.line = L"Windows isn\u2019t sure this file is safe"; r.share = -1; r.acts = { SaveAct::Review, SaveAct::Cancel }; } else if (l->paused) { r.line = L"Paused at " + done; if (r.share < 0) r.share = 0; r.acts = { SaveAct::Resume, SaveAct::Cancel }; }
            else { r.line = done + (l->speed > 0 ? L" \u00b7 " + sizeText(l->speed) + L"/s" : L"") + (l->total > 0 && l->speed > 1 ? L" \u00b7 " + timeText((l->total - l->got) / l->speed) : L""); r.acts = { SaveAct::Pause, SaveAct::Cancel }; } }
        else if (d->state == 0) { r.line = L"An extension is saving it"; r.share = -2; r.faint = true; }
        else if (d->state == 2) { BOOL can = FALSE; if (l) l->op->get_CanResume(&can); r.line = L"Stopped"; r.faint = true; if (can || file) r.acts = { SaveAct::Again }; }
        else if (missing(d->path)) { r.line = L"Moved or deleted"; r.faint = true; if (file) r.acts = { SaveAct::Again }; }
        else { if (l && l->got > 0) r.line = sizeText((double)l->got); if (!from.empty()) r.line += (r.line.empty() ? L"" : L" \u00b7 ") + from; if (r.line.empty()) r.line = L"Done"; r.acts = { SaveAct::Folder }; }
        o.push_back(std::move(r)); }
    return o;
}
POINT Saving::corner(Window* w) const { return w->saveCorner(); }
void Saving::act(SaveAct a, const std::wstring& path) {
    auto* w = on_; if (!w || std::none_of(s_.windows.begin(), s_.windows.end(), [&](auto& k) { return k.get() == w; })) w = s_.last; if (!w) return; auto* l = of(path);
    switch (a) {
    case SaveAct::All: s_.openUrl(L"peek://downloads/", false); return;
    case SaveAct::Open: w->openPath(path, false); return; case SaveAct::Folder: w->openPath(path, true); return;
    case SaveAct::Pause: if (l) l->op->Pause(); break; case SaveAct::Resume: if (l) l->op->Resume(); break; case SaveAct::Cancel: if (l) l->op->Cancel(); break;
    case SaveAct::Again: { BOOL can = FALSE; if (l) l->op->get_CanResume(&can); if (can) l->op->Resume(); else s_.fetchAgain(path); break; }
    case SaveAct::Review: if (l) if (auto t = l->tab.lock(); t && t->win) { t->win->raise(); t->win->showTab(t->win->indexOf(t.get())); ComPtr<ICoreWebView2_9> v; if (t->view && SUCCEEDED(t->view.As(&v))) v->OpenDefaultDownloadDialog(); } return;
    }
    tick();
}
void Saving::pop(Window* w) {
    if (!w || w->floating() || s_.quiet || IsIconic(w->hwnd())) return; HWND front = GetForegroundWindow(); if (front && GetAncestor(front, GA_ROOTOWNER) != w->hwnd()) return;   // never over another program; the button in the bar tells then
    on_ = w; showSavePanel(w->hwnd(), corner(w), true, rows(), [this](SaveAct a, const std::wstring& p) { act(a, p); });
}
void Saving::press(Window* w) { if (savePanelOwner() || savePanelClosedJustNow()) { closeSavePanel(); return; } on_ = w; showSavePanel(w->hwnd(), corner(w), false, rows(), [this](SaveAct a, const std::wstring& p) { act(a, p); }); }
void Saving::tick() {
    bool busy = false; auto now = GetTickCount64(); for (auto& l : live_) if (!l->ended) { if (!l->paused) read(*l); if (!held(*l) || now - l->whole < 20000) busy = true; }
    if (!busy && !savePanelOwner()) std::erase_if(live_, [&](auto& l) { return now - l->ended > kStay; });
    if (savePanelOwner() && on_ && std::any_of(s_.windows.begin(), s_.windows.end(), [&](auto& k) { return k.get() == on_; })) updateSavePanel(corner(on_), rows(), busy);
    auto say = std::to_wstring(live_.size()) + badge(); if (say != said_) { said_ = say; s_.refreshAll(); } if (live_.empty() && !savePanelOwner()) KillTimer(s_.hub, kSavingTimer);
}
