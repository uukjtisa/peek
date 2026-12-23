#include "ui/face.h"
#include "common/text.h"
#include "ui/theme.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <shlwapi.h>
using Microsoft::WRL::ComPtr;

namespace {
ID2D1Factory* d2d() { static ComPtr<ID2D1Factory> f = [] { ComPtr<ID2D1Factory> p; D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, p.GetAddressOf()); return p; }(); return f.Get(); }
IDWriteFactory* dw() { static ComPtr<IDWriteFactory> f = [] { ComPtr<IDWriteFactory> p; DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)p.GetAddressOf()); return p; }(); return f.Get(); }
IWICImagingFactory* wic() { static ComPtr<IWICImagingFactory> f = [] { ComPtr<IWICImagingFactory> p; CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&p)); return p; }(); return f.Get(); }
Picture paint(UINT px, const std::function<void(ID2D1RenderTarget*)>& draw) {
    Picture b; ComPtr<ID2D1RenderTarget> t; auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (!wic() || !d2d() || FAILED(wic()->CreateBitmap(px, px, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &b)) || FAILED(d2d()->CreateWicBitmapRenderTarget(b.Get(), p, &t))) return nullptr;
    t->BeginDraw(); t->Clear(D2D1_COLOR_F{}); t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); draw(t.Get()); return SUCCEEDED(t->EndDraw()) ? b : nullptr;
}
void put(ID2D1RenderTarget* t, const Picture& p, float x, float y, float size) { ComPtr<ID2D1Bitmap> b; if (p && SUCCEEDED(t->CreateBitmapFromWicBitmap(p.Get(), &b))) t->DrawBitmap(b.Get(), D2D1::RectF(x, y, x + size, y + size), 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR); }
std::string png(const Picture& p) {
    ComPtr<IStream> s; ComPtr<IWICBitmapEncoder> e; ComPtr<IWICBitmapFrameEncode> f; if (!p || FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &s)) || FAILED(wic()->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e)) || FAILED(e->Initialize(s.Get(), WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&f, nullptr)) || FAILED(f->Initialize(nullptr)) || FAILED(f->WriteSource(p.Get(), nullptr)) || FAILED(f->Commit()) || FAILED(e->Commit())) return "";
    STATSTG st{}; s->Stat(&st, STATFLAG_NONAME); std::string o((size_t)st.cbSize.QuadPart, 0); LARGE_INTEGER z{}; s->Seek(z, STREAM_SEEK_SET, nullptr); ULONG n = 0; s->Read(o.data(), (ULONG)o.size(), &n); o.resize(n); return o;
}
}
Picture facePicture(const Face& f, UINT px) {
    if (!f.file.empty()) if (auto p = loadPicture(f.file, px)) return p;
    return paint(px, [&](ID2D1RenderTarget* t) {
        float r = px / 2.f; ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(faceColor(f.color), &b); t->FillEllipse(D2D1::Ellipse({ r, r }, r, r), b.Get()); b->SetColor(theme().white);
        std::wstring s = f.symbol ? std::wstring(1, f.symbol) : f.letter; ComPtr<IDWriteTextFormat> k;
        if (FAILED(dw()->CreateTextFormat(f.symbol ? L"Segoe Fluent Icons" : L"Segoe UI", nullptr, f.symbol ? DWRITE_FONT_WEIGHT_NORMAL : DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px * .52f, L"", &k))) return;
        k->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); k->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); k->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); t->DrawText(s.c_str(), (UINT32)s.size(), k.Get(), D2D1::RectF(0, 0, (float)px, (float)px), b.Get()); });
}
Picture appPicture(UINT px) {
    Picture b; HICON i = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, px, px, 0); if (!i) return nullptr; ComPtr<IWICBitmap> raw; if (wic()) wic()->CreateBitmapFromHICON(i, &raw); DestroyIcon(i);
    ComPtr<IWICFormatConverter> c; if (raw && SUCCEEDED(wic()->CreateFormatConverter(&c)) && SUCCEEDED(c->Initialize(raw.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) wic()->CreateBitmapFromSource(c.Get(), WICBitmapCacheOnLoad, &b); return b;
}
std::string facePng(const Face& f, UINT px) { return png(facePicture(f, px)); }
bool keepFace(const std::vector<BYTE>& image, const std::wstring& file) {
    auto p = loadImage(image); UINT w = 0, h = 0; if (!p || FAILED(p->GetSize(&w, &h)) || !w || !h || w > 12000 || h > 12000) return false; constexpr UINT px = 256;
    auto out = paint(px, [&](ID2D1RenderTarget* t) {
        ComPtr<ID2D1Bitmap> b; ComPtr<ID2D1BitmapBrush> k; UINT side = (std::min)(w, h); ComPtr<IWICBitmapClipper> cut; ComPtr<IWICBitmapScaler> fit; WICRect r{ (INT)((w - side) / 2), (INT)((h - side) / 2), (INT)side, (INT)side };
        if (FAILED(wic()->CreateBitmapClipper(&cut)) || FAILED(cut->Initialize(p.Get(), &r)) || FAILED(wic()->CreateBitmapScaler(&fit)) || FAILED(fit->Initialize(cut.Get(), px, px, WICBitmapInterpolationModeFant)) || FAILED(t->CreateBitmapFromWicBitmap(fit.Get(), &b)) || FAILED(t->CreateBitmapBrush(b.Get(), &k))) return;
        t->FillEllipse(D2D1::Ellipse({ px / 2.f, px / 2.f }, px / 2.f, px / 2.f), k.Get()); });
    auto s = png(out); return !s.empty() && writeFile(file, s);
}
bool badgeIcon(const Face& f, const std::wstring& file) {
    const int sizes[] = { 16, 20, 24, 32, 40, 48, 64, 256 }; std::vector<std::string> all;
    for (int px : sizes) {
        auto app = appPicture(px); float part = std::round(px * (px <= 24 ? .56f : .48f)), edge = (std::max)(1.f, px / 32.f); auto face = facePicture(f, (UINT)(part - 2 * edge)); if (!app || !face) return false;
        // The app's picture makes room, so the face sits on its corner at every size and isn't cut off.
        auto one = paint(px, [&](ID2D1RenderTarget* t) { float in = px * .08f; put(t, app, 0, in, px - in); ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(theme().white, &b); float r = part / 2; t->FillEllipse(D2D1::Ellipse({ px - r, r }, r, r), b.Get()); put(t, face, px - part + edge, edge, part - 2 * edge); });
        auto s = png(one); if (s.empty()) return false; all.push_back(s);
    }
    auto le = [](size_t v, int n) { std::string o; while (n--) { o += (char)(v & 255); v >>= 8; } return o; };
    std::string head = le(0, 2) + le(1, 2) + le(all.size(), 2), body; size_t at = 6 + 16 * all.size();
    for (size_t i = 0; i < all.size(); i++) { head += le(sizes[i] & 255, 1) + le(sizes[i] & 255, 1) + le(0, 2) + le(1, 2) + le(32, 2) + le(all[i].size(), 4) + le(at + body.size(), 4); body += all[i]; }
    return writeFile(file, head + body);
}
std::string pngOf(const Picture& p) { return png(p); }
Picture fitPicture(const Picture& p, UINT most) {
    UINT w = 0, h = 0; if (!p || FAILED(p->GetSize(&w, &h)) || !w || !h) return nullptr; if (w <= most && h <= most) return p; double k = (double)most / (std::max)(w, h); ComPtr<IWICBitmapScaler> s; Picture o;
    if (FAILED(wic()->CreateBitmapScaler(&s)) || FAILED(s->Initialize(p.Get(), (std::max)(1u, (UINT)(w * k)), (std::max)(1u, (UINT)(h * k)), WICBitmapInterpolationModeFant))) return nullptr; wic()->CreateBitmapFromSource(s.Get(), WICBitmapCacheOnLoad, &o); return o;
}
Picture cutPicture(const Picture& p, RECT b) {
    UINT w = 0, h = 0; if (!p || FAILED(p->GetSize(&w, &h))) return nullptr; RECT all{ 0, 0, (LONG)w, (LONG)h }, r; if (!IntersectRect(&r, &all, &b)) return nullptr; WICRect k{ r.left, r.top, r.right - r.left, r.bottom - r.top }; ComPtr<IWICBitmapClipper> c; Picture o;
    if (FAILED(wic()->CreateBitmapClipper(&c)) || FAILED(c->Initialize(p.Get(), &k))) return nullptr; wic()->CreateBitmapFromSource(c.Get(), WICBitmapCacheOnLoad, &o); return o;
}
