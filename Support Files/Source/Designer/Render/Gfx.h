// Anti-aliased vector drawing with Direct2D + DirectWrite (checklist 1.2).
// Every panel owns a render target; Gfx wraps it with small helpers.
// Coordinates are DIPs (device-independent pixels); the target's DPI follows
// the monitor, so everything stays sharp at any scale.
#pragma once
#include "Doc/Color.h"
#include "Doc/Vec.h"
#include <d2d1_1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <string>

namespace fz {

template <class T> void SafeRelease(T*& p) { if (p) { p->Release(); p = nullptr; } }

namespace gfx {
bool Init();
void Shutdown();
ID2D1Factory1* Factory();
IDWriteFactory* Write();
// Height of wrapped text at `width` (DIPs), without a window or render target.
float MeasureTextHeight(const std::wstring& s, float width, float size, bool bold = false);
IWICImagingFactory* Wic();
inline D2D1_COLOR_F C(Color c, float alphaMul = 1.f) { return D2D1::ColorF(c.r, c.g, c.b, c.a * alphaMul); }
inline D2D1_RECT_F R(const Rect& r) { return D2D1::RectF((float)r.l, (float)r.t, (float)r.r, (float)r.b); }
inline D2D1_POINT_2F P(Vec2 p) { return D2D1::Point2F((float)p.x, (float)p.y); }
} // namespace gfx

enum class Align { Left, Center, Right };

class Gfx {
public:
    explicit Gfx(ID2D1RenderTarget* rt);
    ~Gfx();
    ID2D1RenderTarget* rt() const { return rt_; }
    ID2D1SolidColorBrush* Brush(Color c, float alphaMul = 1.f);

    void Clear(Color c);
    void FillRect(const Rect& r, Color c);
    void DrawRect(const Rect& r, Color c, float w = 1.f);
    void FillRound(const Rect& r, float radius, Color c);
    void DrawRound(const Rect& r, float radius, Color c, float w = 1.f);
    void Line(Vec2 a, Vec2 b, Color c, float w = 1.f, ID2D1StrokeStyle* style = nullptr);
    void FillCircle(Vec2 c, float r, Color col);
    void DrawCircle(Vec2 c, float r, Color col, float w = 1.f);
    void FillGeometry(ID2D1Geometry* g, Color c);
    void DrawGeometry(ID2D1Geometry* g, Color c, float w, ID2D1StrokeStyle* style = nullptr);

    // Text. Size in DIPs. Returns the width used.
    float Text(const std::wstring& s, const Rect& r, float size, Color c, Align a = Align::Left,
               bool bold = false, bool vcenter = true, bool wrap = false);
    float TextWidth(const std::wstring& s, float size, bool bold = false);
    // Code: one line in a fixed-width face; every character is CodeWidth() wide.
    void Code(const std::wstring& s, const Rect& r, Color c, bool right);
    double CodeWidth();
    float TextHeight(const std::wstring& s, float width, float size, bool bold = false);

    // An SVG icon from Support Files\Icons (or built in), drawn into r.
    bool Icon(const std::string& name, const Rect& r, float alpha = 1.f);

    void PushClip(const Rect& r);
    void PopClip();

    static ID2D1StrokeStyle* Dashed();
    static ID2D1StrokeStyle* RoundCaps();

private:
    ID2D1RenderTarget* rt_;
    ID2D1SolidColorBrush* brush_ = nullptr;
};

IDWriteTextFormat* TextFormat(float size, bool bold, Align a, bool wrap);

} // namespace fz
