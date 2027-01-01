#include "ui/canvas.h"
#include "ui/theme.h"
#include <cmath>
#include <map>
#include <shlwapi.h>
using Microsoft::WRL::ComPtr;

namespace {
ID2D1Factory* d2d() { static ComPtr<ID2D1Factory> f = [] { ComPtr<ID2D1Factory> p; D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, p.GetAddressOf()); return p; }(); return f.Get(); }
IDWriteFactory* dw() { static ComPtr<IDWriteFactory> f = [] { ComPtr<IDWriteFactory> p; DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)p.GetAddressOf()); return p; }(); return f.Get(); }
IWICImagingFactory* wic() { static ComPtr<IWICImagingFactory> f = [] { ComPtr<IWICImagingFactory> p; CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&p)); return p; }(); return f.Get(); }
ComPtr<ID2D1DCRenderTarget> target;
ID2D1DCRenderTarget* rt() {
    if (!target) {
        auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
        d2d()->CreateDCRenderTarget(&p, &target);
    }
    return target.Get();
}
bool hasFont(const wchar_t* name) {
    ComPtr<IDWriteFontCollection> c; UINT32 i; BOOL ok = FALSE;
    if (SUCCEEDED(dw()->GetSystemFontCollection(&c))) c->FindFamilyName(name, &i, &ok);
    return ok;
}
IDWriteTextFormat* format(float size, bool bold, bool icon) {
    static std::map<int, ComPtr<IDWriteTextFormat>> all;
    static const wchar_t* text = hasFont(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
    static const wchar_t* glyphs = hasFont(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
    auto& f = all[(int)(size * 10) * 4 + bold * 2 + icon];
    if (!f) dw()->CreateTextFormat(icon ? glyphs : text, nullptr, bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &f);
    return f.Get();
}
ComPtr<IDWriteTextLayout> shape(const std::wstring& s, const TextStyle& st, float w, float h) {
    ComPtr<IDWriteTextLayout> l;
    auto* f = format(st.size, st.bold, false);
    if (!f || FAILED(dw()->CreateTextLayout(s.c_str(), (UINT32)s.size(), f, (std::max)(0.f, w), h, &l))) return nullptr;
    l->SetTextAlignment(st.align == Align::Center ? DWRITE_TEXT_ALIGNMENT_CENTER : st.align == Align::Right ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
    l->SetWordWrapping(st.wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    if (!st.wrap) {
        ComPtr<IDWriteInlineObject> dots; DWRITE_TRIMMING t{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
        l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if (SUCCEEDED(dw()->CreateEllipsisTrimmingSign(f, &dots))) l->SetTrimming(&t, dots.Get());
    }
    return l;
}
Picture decode(IWICBitmapDecoder* d, UINT size) {
    ComPtr<IWICBitmapFrameDecode> frame; ComPtr<IWICFormatConverter> conv; ComPtr<IWICBitmapScaler> scale; Picture out;
    if (FAILED(d->GetFrame(0, &frame)) || FAILED(wic()->CreateFormatConverter(&conv)) || FAILED(wic()->CreateBitmapScaler(&scale))) return nullptr;
    if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return nullptr;
    if (FAILED(scale->Initialize(conv.Get(), size, size, WICBitmapInterpolationModeFant))) return nullptr;
    wic()->CreateBitmapFromSource(scale.Get(), WICBitmapCacheOnLoad, &out);
    return out;
}
}
float scaleOf(HWND h) { UINT d = GetDpiForWindow(h); return d ? d / 96.f : 1; }
Picture loadPicture(const std::vector<BYTE>& b, UINT size) {
    if (b.empty() || !wic()) return nullptr;
    ComPtr<IStream> s; s.Attach(SHCreateMemStream(b.data(), (UINT)b.size())); ComPtr<IWICBitmapDecoder> d;
    if (!s || FAILED(wic()->CreateDecoderFromStream(s.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &d))) return nullptr;
    return decode(d.Get(), size);
}
Picture loadImage(const std::vector<BYTE>& b) {
    if (b.empty() || !wic()) return nullptr;
    ComPtr<IStream> s; s.Attach(SHCreateMemStream(b.data(), (UINT)b.size())); ComPtr<IWICBitmapDecoder> d; UINT w = 0, h = 0; ComPtr<IWICBitmapFrameDecode> f;
    if (!s || FAILED(wic()->CreateDecoderFromStream(s.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetFrame(0, &f)) || FAILED(f->GetSize(&w, &h))) return nullptr;
    ComPtr<IWICFormatConverter> c; Picture out; if (FAILED(wic()->CreateFormatConverter(&c)) || FAILED(c->Initialize(f.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return nullptr;
    wic()->CreateBitmapFromSource(c.Get(), WICBitmapCacheOnLoad, &out); return out;
}
Picture loadPicture(const std::wstring& file, UINT size) {
    ComPtr<IWICBitmapDecoder> d;
    if (!wic() || FAILED(wic()->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d))) return nullptr;
    return decode(d.Get(), size);
}

Canvas::Canvas(HWND h, bool part) : hwnd_(h) {
    BeginPaint(h, &ps_);
    RECT r; GetClientRect(h, &r); pw_ = r.right; ph_ = r.bottom;
    float s = scaleOf(h); w_ = pw_ / s; h_ = ph_ / s;
    if (part) { auto& p = ps_.rcPaint; ox_ = p.left; oy_ = p.top; pw_ = p.right - p.left; ph_ = p.bottom - p.top; r = { 0, 0, pw_, ph_ }; }
    if (pw_ <= 0 || ph_ <= 0 || !rt()) return;
    mem_ = CreateCompatibleDC(ps_.hdc); bmp_ = CreateCompatibleBitmap(ps_.hdc, pw_, ph_); old_ = SelectObject(mem_, bmp_);
    if (FAILED(rt()->BindDC(mem_, &r))) return;
    rt()->SetDpi(96 * s, 96 * s); rt()->BeginDraw(); rt()->SetTransform(D2D1::Matrix3x2F::Translation(-ox_ / s, -oy_ / s));
    rt()->CreateSolidColorBrush(theme().text, &brush_); on_ = brush_ != nullptr;
}
Canvas::~Canvas() {
    brush_.Reset();
    if (on_ && rt()->EndDraw() == D2DERR_RECREATE_TARGET) target.Reset();
    if (mem_) { BitBlt(ps_.hdc, ox_, oy_, pw_, ph_, mem_, 0, 0, SRCCOPY); SelectObject(mem_, old_); DeleteObject(bmp_); DeleteDC(mem_); }
    EndPaint(hwnd_, &ps_);
}
ID2D1SolidColorBrush* Canvas::ink(const D2D1_COLOR_F& c, float o) { brush_->SetColor(c); brush_->SetOpacity(o); return brush_.Get(); }
void Canvas::clear(const D2D1_COLOR_F& c) { if (on_) rt()->Clear(c); }
void Canvas::box(float x, float y, float w, float h, const D2D1_COLOR_F& c, float r, float o) {
    if (on_) rt()->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), r, r), ink(c, o));
}
void Canvas::ring(float x, float y, float w, float h, const D2D1_COLOR_F& c, float r, float t) {
    if (on_) rt()->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + t / 2, y + t / 2, x + w - t / 2, y + h - t / 2), r, r), ink(c), t);
}
void Canvas::dash(float x, float y, float w, float h, const D2D1_COLOR_F& c, float r, float t) {
    if (!on_) return; static ComPtr<ID2D1StrokeStyle> k = [] { ComPtr<ID2D1StrokeStyle> s; float d[] = { 3.4f, 2.6f }; auto p = D2D1::StrokeStyleProperties(); p.dashStyle = D2D1_DASH_STYLE_CUSTOM; d2d()->CreateStrokeStyle(p, d, 2, &s); return s; }();
    rt()->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + t / 2, y + t / 2, x + w - t / 2, y + h - t / 2), r, r), ink(c), t, k.Get());
}
void Canvas::mask(float x, float y, float size, const D2D1_COLOR_F& c, float o) {
    if (!on_) return; static ComPtr<ID2D1PathGeometry> g = [] {   // drawn on a field of 20 by 20, the same shape as in res/pages/private.html
        ComPtr<ID2D1PathGeometry> p; ComPtr<ID2D1GeometrySink> s; if (FAILED(d2d()->CreatePathGeometry(&p)) || FAILED(p->Open(&s))) return p; s->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
        auto to = [&](float a, float b, float c, float d, float e, float f) { s->AddBezier({ { a, b }, { c, d }, { e, f } }); };
        s->BeginFigure({ 1.4f, 6.6f }, D2D1_FIGURE_BEGIN_FILLED); to(3.7f, 4.9f, 7, 4.8f, 10, 6.3f); to(13, 4.8f, 16.3f, 4.9f, 18.6f, 6.6f); to(19.1f, 10.8f, 17.3f, 15, 13.7f, 15); to(11.8f, 15, 11.2f, 13.3f, 10, 13.3f); to(8.8f, 13.3f, 8.2f, 15, 6.3f, 15); to(2.7f, 15, .9f, 10.8f, 1.4f, 6.6f); s->EndFigure(D2D1_FIGURE_END_CLOSED);
        s->BeginFigure({ 4.3f, 9.3f }, D2D1_FIGURE_BEGIN_FILLED); to(5.1f, 10.8f, 7.2f, 11.3f, 8.6f, 10.2f); to(7.8f, 8.7f, 5.7f, 8.2f, 4.3f, 9.3f); s->EndFigure(D2D1_FIGURE_END_CLOSED);
        s->BeginFigure({ 11.4f, 10.2f }, D2D1_FIGURE_BEGIN_FILLED); to(12.8f, 11.3f, 14.9f, 10.8f, 15.7f, 9.3f); to(14.3f, 8.2f, 12.2f, 8.7f, 11.4f, 10.2f); s->EndFigure(D2D1_FIGURE_END_CLOSED); s->Close(); return p; }();
    if (!g) return; D2D1_MATRIX_3X2_F was; rt()->GetTransform(&was); rt()->SetTransform(D2D1::Matrix3x2F::Scale(size / 20, size / 20) * D2D1::Matrix3x2F::Translation(x, y) * was); rt()->FillGeometry(g.Get(), ink(c, o)); rt()->SetTransform(was);
}
void Canvas::line(float a, float b, float c, float d, const D2D1_COLOR_F& k) { if (on_) rt()->DrawLine({ a, b }, { c, d }, ink(k), 1); }
void Canvas::text(const std::wstring& s, float x, float y, float w, float h, const D2D1_COLOR_F& c, TextStyle st, float o) {
    if (!on_ || w <= 0) return;
    if (auto l = shape(s, st, w, h)) rt()->DrawTextLayout({ x, y }, l.Get(), ink(c, o), D2D1_DRAW_TEXT_OPTIONS_CLIP | D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
}
void Canvas::icon(wchar_t g, float x, float y, float w, float h, const D2D1_COLOR_F& c, float size) {
    if (g == 0xE727) { float k = size * 1.22f; mask(x + (w - k) / 2, y + (h - k) / 2, k, c); return; }   // Peek's own sign for private, wherever the engine's hatched square would be
    auto* f = on_ ? format(size, false, true) : nullptr; if (!f) return;
    f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    rt()->DrawText(&g, 1, f, D2D1::RectF(x, y, x + w, y + h), ink(c));
}
void Canvas::picture(const Picture& p, float x, float y, float size, float o) {
    ComPtr<ID2D1Bitmap> b;
    if (on_ && p && SUCCEEDED(rt()->CreateBitmapFromWicBitmap(p.Get(), nullptr, &b))) rt()->DrawBitmap(b.Get(), D2D1::RectF(x, y, x + size, y + size), o);
}
void Canvas::image(const Picture& p, float x, float y) {
    ComPtr<ID2D1Bitmap> b; UINT w = 0, h = 0; if (!on_ || !p || FAILED(p->GetSize(&w, &h)) || FAILED(rt()->CreateBitmapFromWicBitmap(p.Get(), nullptr, &b))) return;
    float s = scaleOf(hwnd_); rt()->DrawBitmap(b.Get(), D2D1::RectF(x, y, x + w / s, y + h / s));
}
static ID2D1StrokeStyle* rounded() { static ComPtr<ID2D1StrokeStyle> k = [] { ComPtr<ID2D1StrokeStyle> k; d2d()->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND), nullptr, 0, &k); return k; }(); return k.Get(); }
void Canvas::stroke(float a, float b, float c, float d, const D2D1_COLOR_F& k, float thick) { if (on_) rt()->DrawLine({ a, b }, { c, d }, ink(k), thick, rounded()); }
void Canvas::arc(float cx, float cy, float r, float from, float share, const D2D1_COLOR_F& c, float thick) {
    if (!on_) return; if (share >= 1) { rt()->DrawEllipse(D2D1::Ellipse({ cx, cy }, r, r), ink(c), thick); return; }
    ComPtr<ID2D1PathGeometry> g; ComPtr<ID2D1GeometrySink> s; if (FAILED(d2d()->CreatePathGeometry(&g)) || FAILED(g->Open(&s))) return; float a = from * 6.2832f, b = (from + share) * 6.2832f;
    s->BeginFigure({ cx + r * cosf(a), cy + r * sinf(a) }, D2D1_FIGURE_BEGIN_HOLLOW); s->AddArc(D2D1::ArcSegment({ cx + r * cosf(b), cy + r * sinf(b) }, { r, r }, 0, D2D1_SWEEP_DIRECTION_CLOCKWISE, share > .5f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
    s->EndFigure(D2D1_FIGURE_END_OPEN); s->Close(); rt()->DrawGeometry(g.Get(), ink(c), thick, rounded());
}
void Canvas::glow(float cx, float cy, float r, const D2D1_COLOR_F& c, float o) {
    if (!on_) return; D2D1_GRADIENT_STOP k[] = { { 0, { c.r, c.g, c.b, o } }, { .5f, { c.r, c.g, c.b, o * .36f } }, { 1, { c.r, c.g, c.b, 0 } } }; ComPtr<ID2D1GradientStopCollection> all; ComPtr<ID2D1RadialGradientBrush> b;
    if (SUCCEEDED(rt()->CreateGradientStopCollection(k, 3, &all)) && SUCCEEDED(rt()->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({ cx, cy }, {}, r, r), all.Get(), &b))) rt()->FillEllipse(D2D1::Ellipse({ cx, cy }, r, r), b.Get());
}
void Canvas::spinner(float x, float y, float size, float turn) {
    if (!on_) return;
    float r = size / 2 - 1, cx = x + size / 2, cy = y + size / 2;
    rt()->DrawEllipse(D2D1::Ellipse({ cx, cy }, r, r), ink(theme().line), 2);
    ComPtr<ID2D1PathGeometry> g; ComPtr<ID2D1GeometrySink> s;
    if (FAILED(d2d()->CreatePathGeometry(&g)) || FAILED(g->Open(&s))) return;
    float a = turn * 6.2832f, b = a + 1.7f;
    s->BeginFigure({ cx + r * cosf(a), cy + r * sinf(a) }, D2D1_FIGURE_BEGIN_HOLLOW);
    s->AddArc(D2D1::ArcSegment({ cx + r * cosf(b), cy + r * sinf(b) }, { r, r }, 0, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
    s->EndFigure(D2D1_FIGURE_END_OPEN); s->Close(); rt()->DrawGeometry(g.Get(), ink(theme().accent), 2);
}
void Canvas::clip(float x, float y, float w, float h) { if (on_) rt()->PushAxisAlignedClip(D2D1::RectF(x, y, x + w, y + h), D2D1_ANTIALIAS_MODE_ALIASED); }
void Canvas::unclip() { if (on_) rt()->PopAxisAlignedClip(); }
float Canvas::measure(const std::wstring& s, TextStyle st, float maxW, float* height) {
    auto l = shape(s, st, maxW, 10000); DWRITE_TEXT_METRICS m{}; if (l) l->GetMetrics(&m);
    if (height) *height = m.height;
    return m.widthIncludingTrailingWhitespace;
}
