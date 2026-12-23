// Splitting a tab: the empty half shows the other open tabs, with a picture of each, and the user picks the one that goes there.
#include "app/shared.h"
#include "app/window.h"
#include "browser/address.h"
#include "common/text.h"
#include <algorithm>
#include <shlwapi.h>
#include <wincrypt.h>
using Microsoft::WRL::Callback;

static const wchar_t* const kPick = L"peek://split/";
bool Window::picker(const TabPtr& t) { return t && t->url == kPick; }
void Window::splitPick() {
    auto t = current(); if (float_) return; if (picker(t)) { closeTab(cur_); return; } if (mateOf(t)) { unpair(t); return; }
    auto n = addTab(kPick, L"Choose a tab", false, (std::max)(cur_ + 1, pins())); pair(t, n, true); handsUntil_ = 0; paneButtons();
}
// A small copy of a page's picture, as text a page can show. Never written to disk.
static std::wstring smallShot(const std::vector<BYTE>& full) {
    auto p = loadImage(full); UINT w = 0, h = 0; if (!p || FAILED(p->GetSize(&w, &h)) || w < 40 || h < 40) return L""; const UINT to = 480; UINT cut = (std::min)(h, w * 10 / 16); ComPtr<IWICImagingFactory> f; if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) return L"";
    ComPtr<IWICBitmapClipper> c; ComPtr<IWICBitmapScaler> s; ComPtr<IWICFormatConverter> k; WICRect r{ 0, 0, (INT)w, (INT)cut }; if (FAILED(f->CreateBitmapClipper(&c)) || FAILED(c->Initialize(p.Get(), &r)) || FAILED(f->CreateBitmapScaler(&s)) || FAILED(s->Initialize(c.Get(), to, (std::max)(1u, cut * to / w), WICBitmapInterpolationModeFant))) return L"";
    if (FAILED(f->CreateFormatConverter(&k)) || FAILED(k->Initialize(s.Get(), GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return L"";
    ComPtr<IStream> st; st.Attach(SHCreateMemStream(nullptr, 0)); ComPtr<IWICBitmapEncoder> e; ComPtr<IWICBitmapFrameEncode> fr; WICPixelFormatGUID g = GUID_WICPixelFormat24bppBGR; if (!st || FAILED(f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &e)) || FAILED(e->Initialize(st.Get(), WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&fr, nullptr)) || FAILED(fr->Initialize(nullptr)) || FAILED(fr->SetSize(to, (std::max)(1u, cut * to / w))) || FAILED(fr->SetPixelFormat(&g)) || FAILED(fr->WriteSource(k.Get(), nullptr)) || FAILED(fr->Commit()) || FAILED(e->Commit())) return L"";
    STATSTG x{}; LARGE_INTEGER z{}; st->Stat(&x, STATFLAG_NONAME); std::vector<BYTE> b((size_t)x.cbSize.QuadPart); ULONG n = 0; st->Seek(z, STREAM_SEEK_SET, nullptr); st->Read(b.data(), (ULONG)b.size(), &n); DWORD len = 0; CryptBinaryToStringW(b.data(), n, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &len); std::wstring o(len, 0); CryptBinaryToStringW(b.data(), n, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, o.data(), &len); o.resize(len); return L"data:image/jpeg;base64," + o;
}
void Window::pickAsked(const TabPtr& p, const std::wstring& what, const std::wstring& id) {
    auto from = mateOf(p); if (what == L"no") { closeTab(indexOf(p.get())); return; } if (what == L"new") { if (from && from->secret) { auto n = addSecret(L"", indexOf(p.get()), false); bool right = p->right; pair(from, n, right); closeTab(indexOf(p.get())); } else goHome(p); return; }
    if (what == L"go") { auto u = toUrl(id.substr(0, 4000)); if (u.empty()) return; if (!from) { navigate(p, u); return; } bool right = p->right; auto n = from->secret ? addSecret(u, indexOf(p.get()), false) : addTab(u, L"", false, indexOf(p.get())); pair(from, n, right); closeTab(indexOf(p.get())); return; }
    if (what == L"pick") { TabPtr t; for (auto& k : tabs_) if (k->id == _wtoi(id.c_str())) t = k; if (!t || t == p) return; if (!from || from == t) { closeTab(indexOf(p.get())); select(indexOf(t.get())); return; } bool right = p->right; pair(from, t, right); closeTab(indexOf(p.get())); return; }
    if (what != L"hello" || !p->view) return;
    std::vector<TabPtr> all; for (auto& t : tabs_) if (t != p && t != from && !t->url.empty() && !picker(t)) all.push_back(t); std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a->turn > b->turn; });
    std::wstring j = L"{\"split\":["; for (size_t i = 0; i < all.size(); i++) { auto& t = all[i]; j += (i ? L",[" : L"[") + std::to_wstring(t->id) + L"," + jsonQuote(t->title.empty() ? shortAddress(t->url) : t->title) + L"," + jsonQuote(t->secret ? L"" : t->url) + L"," + jsonQuote(shortAddress(t->url)) + L"," + jsonQuote(t->thumb) + L"]"; } p->view->PostWebMessageAsJson((j + L"]}").c_str());
    auto left = std::make_shared<std::vector<std::weak_ptr<Tab>>>(); for (auto& t : all) if (left->size() < 40) left->push_back(t); std::reverse(left->begin(), left->end()); nextShot(p, left);
}
// One page at a time: a page out of sight draws nothing, so it is lit beside the window for a moment.
void Window::nextShot(std::weak_ptr<Tab> page, std::shared_ptr<std::vector<std::weak_ptr<Tab>>> left) {
    auto p = page.lock(); if (!p || p->win != this || !p->view || !picker(p) || left->empty()) return; auto t = left->back().lock(); left->pop_back(); auto on = [this, page, left] { nextShot(page, left); };
    if (!t || t->win != this) { on(); return; } auto tell = [page, w = std::weak_ptr<Tab>(t)](const std::vector<BYTE>& b) { auto p = page.lock(), t = w.lock(); if (!p || !t || !p->view || !picker(p)) return; auto s = smallShot(b); if (s.empty()) return; t->thumb = s; p->view->PostWebMessageAsJson((L"{\"shot\":[" + std::to_wstring(t->id) + L"," + jsonQuote(s) + L"]}").c_str()); };
    if (!t->view || t->waking || t->leaving) { if (!t->ghost.empty()) tell(t->ghost); after(0, on); return; }   // let go: its picture was kept
    bool hidden = !shows(t); if (hidden) { RECT r = pageRect(); if (r.right - r.left < 200 || r.bottom - r.top < 200) r = { 0, 0, 1200, 800 }; t->ctl->put_Bounds(aside(r)); t->ctl->put_IsVisible(TRUE); t->suspended = false; }
    auto done = std::make_shared<bool>(false); auto end = [this, t, hidden, done, on] { if (*done) return; *done = true; if (hidden && t->win && !t->win->shows(t) && !t->leaving) t->win->showView(t, false); after(0, on); };
    after(1500, end);   // a page that can't be pictured keeps its icon
    after(hidden ? 200 : 0, [t, tell, end, done] {
        ComPtr<IStream> s; s.Attach(SHCreateMemStream(nullptr, 0)); if (*done || !s || !t->view) return;
        t->view->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_JPEG, s.Get(), Callback<ICoreWebView2CapturePreviewCompletedHandler>([s, tell, end](HRESULT hr) {
            STATSTG x{}; LARGE_INTEGER z{}; if (SUCCEEDED(hr) && SUCCEEDED(s->Stat(&x, STATFLAG_NONAME)) && x.cbSize.QuadPart < 16 << 20) { std::vector<BYTE> b((size_t)x.cbSize.QuadPart); ULONG n = 0; s->Seek(z, STREAM_SEEK_SET, nullptr); s->Read(b.data(), (ULONG)b.size(), &n); tell(b); } end(); return S_OK; }).Get()); });
}
