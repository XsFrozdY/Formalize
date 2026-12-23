#include "Ui/Cursors.h"
#include "Core/Trace.h"
#include "Render/Gfx.h"
#include "Render/ShapeGeo.h"
#include <vector>

namespace fz::cursors {

namespace {
HCURSOR g_cache[(int)CursorKind::Count] = {};

const Color kInk = Color::Rgb(0xFFFFFF);
const Color kEdge = Color::Rgb(0x0B1118);
const Color kBlue = Color::Rgb(0x4FA3FF);

// Draws a filled polygon with a dark edge (readable on any background).
void Poly(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* br, std::vector<Vec2> pts, Color fill, float s) {
    FZ_TRACE();
    for (auto& p : pts) p = p * s;
    ID2D1PathGeometry* g = BuildPolyline(pts, true);
    if (!g) return;
    br->SetColor(gfx::C(kEdge)); rt->DrawGeometry(g, br, 2.2f * s);
    br->SetColor(gfx::C(fill)); rt->FillGeometry(g, br);
    g->Release();
}

void Stroke(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* br, Vec2 a, Vec2 b, float s, Color c = kInk, float w = 1.6f) {
    FZ_TRACE();
    br->SetColor(gfx::C(kEdge)); rt->DrawLine(gfx::P(a * s), gfx::P(b * s), br, (w + 1.6f) * s, Gfx::RoundCaps());
    br->SetColor(gfx::C(c)); rt->DrawLine(gfx::P(a * s), gfx::P(b * s), br, w * s, Gfx::RoundCaps());
}

void Dot(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* br, Vec2 c, float r, float s, Color fill) {
    FZ_TRACE();
    br->SetColor(gfx::C(kEdge)); rt->FillEllipse(D2D1::Ellipse(gfx::P(c * s), (r + 1.1f) * s, (r + 1.1f) * s), br);
    br->SetColor(gfx::C(fill)); rt->FillEllipse(D2D1::Ellipse(gfx::P(c * s), r * s, r * s), br);
}

void Arrow(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* br, float s) {
    FZ_TRACE();
    Poly(rt, br, { {2, 2}, {2, 18}, {6.5, 14}, {9.5, 20.5}, {12, 19.3}, {9.2, 13}, {14.5, 13} }, kInk, s);
}

// Two-headed arrow along dir through the centre.
void DoubleArrow(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* br, Vec2 dir, float s) {
    FZ_TRACE();
    Vec2 c{ 12, 12 }, d = dir.Norm(), n = d.Perp();
    Vec2 a = c - d * 8, b = c + d * 8;
    Stroke(rt, br, a + d * 3, b - d * 3, s, kInk, 2.f);
    Poly(rt, br, { b, b - d * 5 + n * 4, b - d * 5 - n * 4 }, kInk, s);
    Poly(rt, br, { a, a + d * 5 + n * 4, a + d * 5 - n * 4 }, kInk, s);
}

void Pen(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* br, float s) {
    FZ_TRACE();
    Poly(rt, br, { {2, 2}, {9, 5}, {17, 13}, {13, 17}, {5, 9} }, kInk, s);
    Dot(rt, br, { 5.5, 5.5 }, 1.2f, s, kEdge);
}

void Badge(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* br, int kind, float s) {
    FZ_TRACE();
    Vec2 c{ 19, 19 };
    Dot(rt, br, c, 4.6f, s, kind == 3 ? Color::Rgb(0xD9534F) : kBlue);
    switch (kind) {
    case 0: Stroke(rt, br, c + Vec2(-2.4, 0), c + Vec2(2.4, 0), s, kInk, 1.4f); Stroke(rt, br, c + Vec2(0, -2.4), c + Vec2(0, 2.4), s, kInk, 1.4f); break; // add
    case 1: br->SetColor(gfx::C(kInk)); rt->DrawEllipse(D2D1::Ellipse(gfx::P(c * s), 2.4f * s, 2.4f * s), br, 1.3f * s); break;              // close
    case 2: Stroke(rt, br, c + Vec2(-2.5, 1.5), c + Vec2(2.5, -1.5), s, kInk, 1.4f); break;                                                    // continue
    case 3: Stroke(rt, br, c + Vec2(-2.4, 0), c + Vec2(2.4, 0), s, kInk, 1.4f); break;                                                         // delete
    case 4: Stroke(rt, br, c + Vec2(-2.4, 2), c + Vec2(0, -2.4), s, kInk, 1.3f); Stroke(rt, br, c + Vec2(0, -2.4), c + Vec2(2.4, 2), s, kInk, 1.3f); break; // convert
    case 5: Dot(rt, br, c, 1.8f, s, kInk); break;                                                                                              // move point
    }
}

void Hand(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* br, bool grab, float s) {
    FZ_TRACE();
    if (grab) Poly(rt, br, { {6, 10}, {18, 10}, {19, 14}, {17, 20}, {8, 20}, {5, 15} }, kInk, s);
    else {
        Poly(rt, br, { {6, 12}, {6, 5}, {8.5, 5}, {8.5, 10}, {9, 3}, {11.5, 3}, {11.5, 10}, {12, 4}, {14.5, 4}, {14.5, 10.5},
                       {15, 6}, {17.5, 6}, {17.5, 15}, {15.5, 20}, {8.5, 20}, {5, 15} }, kInk, s);
    }
}

void DrawKind(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* br, CursorKind k, float s, POINT& hot) {
    FZ_TRACE();
    hot = { (LONG)(2 * s), (LONG)(2 * s) };
    switch (k) {
    case CursorKind::Arrow: Arrow(rt, br, s); break;
    case CursorKind::Select: Arrow(rt, br, s);
        br->SetColor(gfx::C(kBlue)); rt->DrawRectangle(D2D1::RectF(14 * s, 15 * s, 22 * s, 22 * s), br, 1.4f * s, Gfx::Dashed()); break;
    case CursorKind::Move:
        DoubleArrow(rt, br, { 1, 0 }, s); DoubleArrow(rt, br, { 0, 1 }, s); hot = { (LONG)(12 * s), (LONG)(12 * s) }; break;
    case CursorKind::ResizeNS: DoubleArrow(rt, br, { 0, 1 }, s); hot = { (LONG)(12 * s), (LONG)(12 * s) }; break;
    case CursorKind::ResizeEW: DoubleArrow(rt, br, { 1, 0 }, s); hot = { (LONG)(12 * s), (LONG)(12 * s) }; break;
    case CursorKind::ResizeNWSE: DoubleArrow(rt, br, { 1, 1 }, s); hot = { (LONG)(12 * s), (LONG)(12 * s) }; break;
    case CursorKind::ResizeNESW: DoubleArrow(rt, br, { 1, -1 }, s); hot = { (LONG)(12 * s), (LONG)(12 * s) }; break;
    case CursorKind::Rotate: {
        ID2D1PathGeometry* g = nullptr;
        gfx::Factory()->CreatePathGeometry(&g);
        ID2D1GeometrySink* sk = nullptr; g->Open(&sk);
        sk->BeginFigure(D2D1::Point2F(5 * s, 12 * s), D2D1_FIGURE_BEGIN_HOLLOW);
        sk->AddArc(D2D1::ArcSegment(D2D1::Point2F(17 * s, 9 * s), D2D1::SizeF(7 * s, 7 * s), 0, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
        sk->EndFigure(D2D1_FIGURE_END_OPEN); sk->Close(); sk->Release();
        br->SetColor(gfx::C(kEdge)); rt->DrawGeometry(g, br, 3.6f * s, Gfx::RoundCaps());
        br->SetColor(gfx::C(kInk)); rt->DrawGeometry(g, br, 2.f * s, Gfx::RoundCaps());
        g->Release();
        Poly(rt, br, { {14, 5}, {20, 9.5}, {14, 12} }, kInk, s);
        hot = { (LONG)(12 * s), (LONG)(12 * s) };
        break;
    }
    case CursorKind::AddPoint: Pen(rt, br, s); Badge(rt, br, 0, s); break;
    case CursorKind::ClosePath: Pen(rt, br, s); Badge(rt, br, 1, s); break;
    case CursorKind::Continue: Pen(rt, br, s); Badge(rt, br, 2, s); break;
    case CursorKind::DeletePoint: Pen(rt, br, s); Badge(rt, br, 3, s); break;
    case CursorKind::ConvertPoint: Arrow(rt, br, s); Badge(rt, br, 4, s); break;
    case CursorKind::MovePoint: Arrow(rt, br, s); Badge(rt, br, 5, s); break;
    case CursorKind::Draw: Pen(rt, br, s); break;
    case CursorKind::PathStart: case CursorKind::PathEnd: {
        Color c = k == CursorKind::PathStart ? Color::Rgb(0x3FBF5F) : Color::Rgb(0xE04848);
        Stroke(rt, br, { 12, 3 }, { 12, 21 }, s, kInk, 1.4f);
        Stroke(rt, br, { 3, 12 }, { 21, 12 }, s, kInk, 1.4f);
        br->SetColor(gfx::C(c)); rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(12 * s, 12 * s), 5 * s, 5 * s), br, 2.2f * s);
        hot = { (LONG)(12 * s), (LONG)(12 * s) };
        break;
    }
    case CursorKind::Stretch:
        Arrow(rt, br, s);
        Stroke(rt, br, { 13, 18 }, { 22, 18 }, s, kBlue, 1.6f);
        Poly(rt, br, { {22, 18}, {19, 15.5}, {19, 20.5} }, kBlue, s);
        Poly(rt, br, { {13, 18}, {16, 15.5}, {16, 20.5} }, kBlue, s);
        break;
    case CursorKind::Pan: Hand(rt, br, false, s); hot = { (LONG)(12 * s), (LONG)(12 * s) }; break;
    case CursorKind::PanGrab: Hand(rt, br, true, s); hot = { (LONG)(12 * s), (LONG)(12 * s) }; break;
    case CursorKind::Text:
        Stroke(rt, br, { 12, 4 }, { 12, 20 }, s, kInk, 1.6f);
        Stroke(rt, br, { 9, 4 }, { 15, 4 }, s, kInk, 1.6f);
        Stroke(rt, br, { 9, 20 }, { 15, 20 }, s, kInk, 1.6f);
        hot = { (LONG)(12 * s), (LONG)(12 * s) };
        break;
    case CursorKind::No:
        Arrow(rt, br, s);
        Dot(rt, br, { 18, 18 }, 4.5f, s, Color::Rgb(0xD9534F));
        Stroke(rt, br, { 15.5, 20.5 }, { 20.5, 15.5 }, s, kInk, 1.4f);
        break;
    case CursorKind::Busy: {
        Arrow(rt, br, s);
        Dot(rt, br, { 18, 18 }, 4.6f, s, kBlue);
        Stroke(rt, br, { 18, 18 }, { 18, 15 }, s, kInk, 1.3f);
        Stroke(rt, br, { 18, 18 }, { 20, 19 }, s, kInk, 1.3f);
        break;
    }
    default: Arrow(rt, br, s); break;
    }
}

HCURSOR Build(CursorKind k) {
    FZ_TRACE();
    HDC screen = GetDC(nullptr);
    float s = GetDeviceCaps(screen, LOGPIXELSX) / 96.f;
    ReleaseDC(nullptr, screen);
    int size = (int)(24 * s + 0.5f);
    if (!gfx::Wic()) return LoadCursorW(nullptr, IDC_ARROW);
    IWICBitmap* bmp = nullptr;
    gfx::Wic()->CreateBitmap(size, size, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp);
    if (!bmp) return LoadCursorW(nullptr, IDC_ARROW);
    ID2D1RenderTarget* rt = nullptr;
    gfx::Factory()->CreateWicBitmapRenderTarget(bmp, D2D1::RenderTargetProperties(), &rt);
    POINT hot{};
    if (rt) {
        ID2D1SolidColorBrush* br = nullptr;
        rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &br);
        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        DrawKind(rt, br, k, s, hot);
        rt->EndDraw();
        SafeRelease(br);
        SafeRelease(rt);
    }
    std::vector<BYTE> px((size_t)size * size * 4);
    bmp->CopyPixels(nullptr, size * 4, (UINT)px.size(), px.data());
    bmp->Release();

    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof bi; bi.bV5Width = size; bi.bV5Height = -size; bi.bV5Planes = 1; bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS; bi.bV5RedMask = 0x00FF0000; bi.bV5GreenMask = 0x0000FF00; bi.bV5BlueMask = 0x000000FF; bi.bV5AlphaMask = 0xFF000000;
    void* bits = nullptr;
    HDC dc = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(dc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    if (!color) return LoadCursorW(nullptr, IDC_ARROW);
    memcpy(bits, px.data(), px.size());
    HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
    ICONINFO ii{ FALSE, (DWORD)hot.x, (DWORD)hot.y, mask, color };
    HCURSOR c = (HCURSOR)CreateIconIndirect(&ii);
    DeleteObject(color);
    DeleteObject(mask);
    return c ? c : LoadCursorW(nullptr, IDC_ARROW);
}
} // namespace

HCURSOR Get(CursorKind k) {
    FZ_TRACE();
    int i = (int)k;
    if (i < 0 || i >= (int)CursorKind::Count) i = 0;
    if (!g_cache[i]) g_cache[i] = Build((CursorKind)i);
    return g_cache[i];
}

void Reset() {
    FZ_TRACE();
    for (auto& c : g_cache) if (c) { DestroyCursor(c); c = nullptr; }
}

} // namespace fz::cursors
