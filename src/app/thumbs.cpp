#include "app/thumbs.h"
#include <windows.h>
#include <shlobj.h>
#include <propkey.h>
#include <propvarutil.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "common/text.h"
using Microsoft::WRL::ComPtr;

// Windows makes the picture in a process of its own, so a file with a broken inside can't take Peek down.
static std::string pictureOf(const std::wstring& path, UINT side = 320, bool small_ = false) {
    ComPtr<IShellItemImageFactory> f; HBITMAP h = nullptr; if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&f))) || FAILED(f->GetImage(small_ ? SIZE{ (LONG)side, (LONG)side } : SIZE{ 320, 240 }, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &h)) || !h) return "";
    std::string out; ComPtr<IWICBitmapSource> from; ComPtr<IWICImagingFactory> w; ComPtr<IWICBitmap> b; ComPtr<IWICBitmapScaler> z; ComPtr<IStream> s; ComPtr<IWICBitmapEncoder> e; ComPtr<IWICBitmapFrameEncode> p; ComPtr<IPropertyBag2> o; UINT x = 0, y = 0;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&w))) && SUCCEEDED(w->CreateBitmapFromHBITMAP(h, nullptr, WICBitmapIgnoreAlpha, &b)) && SUCCEEDED(b->GetSize(&x, &y)) && x && y && SUCCEEDED(w->CreateBitmapScaler(&z)) && SUCCEEDED(z->Initialize(b.Get(), x > side ? side : x, x > side ? (y * side / x > 0 ? y * side / x : 1) : y, WICBitmapInterpolationModeFant)) && SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &s)) && SUCCEEDED(w->CreateEncoder(small_ ? GUID_ContainerFormatJpeg : GUID_ContainerFormatPng, nullptr, &e)) && (!small_ ? (from = z, true) : SUCCEEDED(WICConvertBitmapSource(GUID_WICPixelFormat24bppBGR, z.Get(), &from))) && SUCCEEDED(e->Initialize(s.Get(), WICBitmapEncoderNoCache))
        && SUCCEEDED(e->CreateNewFrame(&p, &o)) && SUCCEEDED(p->Initialize(o.Get())) && SUCCEEDED(z->GetSize(&x, &y)) && SUCCEEDED(p->SetSize(x, y)) && SUCCEEDED(p->WriteSource(from.Get(), nullptr)) && SUCCEEDED(p->Commit()) && SUCCEEDED(e->Commit())) {
        STATSTG t{}; HGLOBAL g = nullptr; if (SUCCEEDED(s->Stat(&t, STATFLAG_NONAME)) && SUCCEEDED(GetHGlobalFromStream(s.Get(), &g))) if (void* m = GlobalLock(g)) { out.assign((const char*)m, (size_t)t.cbSize.QuadPart); GlobalUnlock(g); } }
    DeleteObject(h); return out;
}
SongLook lookAtSong(const std::wstring& path) {
    SongLook o; ComPtr<IPropertyStore> s; if (SUCCEEDED(SHGetPropertyStoreFromParsingName(path.c_str(), nullptr, GPS_DEFAULT, IID_PPV_ARGS(&s)))) {
        auto text = [&](const PROPERTYKEY& k) { PROPVARIANT v; PropVariantInit(&v); PWSTR t = nullptr; std::string r; if (SUCCEEDED(s->GetValue(k, &v)) && v.vt != VT_EMPTY && SUCCEEDED(PropVariantToStringAlloc(v, &t)) && t) r = toUtf8(std::wstring(t).substr(0, 300)); CoTaskMemFree(t); PropVariantClear(&v); return r; };
        o.title = text(PKEY_Title); o.artist = text(PKEY_Music_Artist); PROPVARIANT v; PropVariantInit(&v); ULONGLONG t = 0; if (SUCCEEDED(s->GetValue(PKEY_Media_Duration, &v)) && SUCCEEDED(PropVariantToUInt64(v, &t)) && t < 36000000000000ull) o.seconds = (int)(t / 10000000); PropVariantClear(&v); }
    o.jpg = pictureOf(path, 96, true); return o;
}
FileLook lookAtFile(const std::wstring& path, bool picture) {
    FileLook o; if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return o;
    { ComPtr<IPropertyStore> s; PROPVARIANT v; PropVariantInit(&v); ULONGLONG t = 0; if (SUCCEEDED(SHGetPropertyStoreFromParsingName(path.c_str(), nullptr, GPS_DEFAULT, IID_PPV_ARGS(&s))) && SUCCEEDED(s->GetValue(PKEY_Media_Duration, &v)) && SUCCEEDED(PropVariantToUInt64(v, &t)) && t < 36000000000000ull) o.seconds = (int)(t / 10000000); PropVariantClear(&v); }
    if (picture) o.png = pictureOf(path); CoUninitialize(); return o;
}
