// Flicker-free drawing on a window in 96-dpi units. Software Direct2D: no GPU memory for a 36 px bar.
#pragma once
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <string>
#include <vector>

using Picture = Microsoft::WRL::ComPtr<IWICBitmap>;
Picture loadPicture(const std::vector<BYTE>& bytes, UINT size = 32);
Picture loadPicture(const std::wstring& file, UINT size = 32);
Picture loadImage(const std::vector<BYTE>& bytes);     // at its own size
float scaleOf(HWND h);

enum class Align { Left, Center, Right };
struct TextStyle { float size = 13; bool bold = false; Align align = Align::Left; bool wrap = false; };

class Canvas {
public:
    explicit Canvas(HWND h, bool part = false);        // BeginPaint. part: only what has to be drawn again gets a picture, for something small that moves in something big
    ~Canvas();                      // copies to the window, EndPaint
    float width() const { return w_; }
    float height() const { return h_; }
    void clear(const D2D1_COLOR_F& c);
    void box(float x, float y, float w, float h, const D2D1_COLOR_F& c, float r = 0, float opacity = 1);
    void ring(float x, float y, float w, float h, const D2D1_COLOR_F& c, float r = 4, float thick = 2);
    void dash(float x, float y, float w, float h, const D2D1_COLOR_F& c, float r = 4, float thick = 1);   // a ring of short strokes: a private tab
    void mask(float x, float y, float size, const D2D1_COLOR_F& c, float opacity = 1);                    // the mask that stands for private
    void line(float x0, float y0, float x1, float y1, const D2D1_COLOR_F& c);
    void stroke(float x0, float y0, float x1, float y1, const D2D1_COLOR_F& c, float thick);              // a line with round ends
    void text(const std::wstring& s, float x, float y, float w, float h, const D2D1_COLOR_F& c, TextStyle st = {}, float opacity = 1);
    void icon(wchar_t glyph, float x, float y, float w, float h, const D2D1_COLOR_F& c, float size = 14);
    void picture(const Picture& p, float x, float y, float size, float opacity = 1);
    void image(const Picture& p, float x, float y);      // pixel for pixel
    void arc(float cx, float cy, float r, float from, float share, const D2D1_COLOR_F& c, float thick);   // from and share: parts of a turn
    void glow(float cx, float cy, float r, const D2D1_COLOR_F& c, float opacity);
    void spinner(float x, float y, float size, float turn);
    void clip(float x, float y, float w, float h);
    void unclip();
    static float measure(const std::wstring& s, TextStyle st = {}, float maxWidth = 10000, float* height = nullptr);
private:
    HWND hwnd_; PAINTSTRUCT ps_{}; HDC mem_ = nullptr; HBITMAP bmp_ = nullptr; HGDIOBJ old_ = nullptr;
    int pw_ = 0, ph_ = 0, ox_ = 0, oy_ = 0; float w_ = 0, h_ = 0; bool on_ = false;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
    ID2D1SolidColorBrush* ink(const D2D1_COLOR_F& c, float opacity = 1);
};
