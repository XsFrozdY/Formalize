#include "Render/ShapeGeo.h"
#include "Core/Trace.h"
#include "Doc/Print.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <unordered_map>

namespace fz {

ID2D1PathGeometry* BuildGeometry(const Shape& s) {
    FZ_TRACE();
    if (s.points.size() < 2) return nullptr;
    ID2D1PathGeometry* geo = nullptr;
    if (FAILED(gfx::Factory()->CreatePathGeometry(&geo))) return nullptr;
    ID2D1GeometrySink* sink = nullptr;
    geo->Open(&sink);
    sink->SetFillMode(D2D1_FILL_MODE_WINDING);
    sink->BeginFigure(gfx::P(s.points[0].p), s.closed ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
    for (int i = 0; i < s.SegmentCount(); ++i) {
        Vec2 a, b, c, d;
        SegmentControls(s, i, a, b, c, d);
        if (b == a && c == d) sink->AddLine(gfx::P(d));
        else sink->AddBezier(D2D1::BezierSegment(gfx::P(b), gfx::P(c), gfx::P(d)));
    }
    sink->EndFigure(s.closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
    sink->Close();
    sink->Release();
    return geo;
}

ID2D1PathGeometry* BuildPolyline(const std::vector<Vec2>& pts, bool closed) {
    FZ_TRACE();
    if (pts.size() < 2) return nullptr;
    ID2D1PathGeometry* geo = nullptr;
    if (FAILED(gfx::Factory()->CreatePathGeometry(&geo))) return nullptr;
    ID2D1GeometrySink* sink = nullptr;
    geo->Open(&sink);
    sink->BeginFigure(gfx::P(pts[0]), closed ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
    for (size_t i = 1; i < pts.size(); ++i) sink->AddLine(gfx::P(pts[i]));
    sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
    sink->Close();
    sink->Release();
    return geo;
}

namespace {
using Ramps = std::unordered_map<std::string, ID2D1GradientStopCollection*>;
std::map<ID2D1RenderTarget*, Ramps> g_ramps;

void Release(Ramps& r) { for (auto& e : r) e.second->Release(); r.clear(); }

// Pictures of whole Shapes, as large as they are on the target.
struct Picture { ID2D1BitmapRenderTarget* rt = nullptr; ID2D1Bitmap* bmp = nullptr; double pixels = 0; unsigned long long used = 0; };
struct Pictures { std::unordered_map<uint64_t, Picture> of; double pixels = 0; unsigned long long turn = 0; };
std::map<ID2D1RenderTarget*, Pictures> g_pictures;
constexpr double kMostPixels = 6e6;   // 24 MB
void Release(Pictures& p) { for (auto& e : p.of) { SafeRelease(e.second.bmp); SafeRelease(e.second.rt); } p.of.clear(); p.pixels = 0; }

// (the caller releases it)
ID2D1GradientStopCollection* Ramp(ID2D1RenderTarget* rt, const std::vector<D2D1_GRADIENT_STOP>& stops) {
    ID2D1GradientStopCollection* coll = nullptr;
    const auto kept = g_ramps.find(rt);
    if (kept == g_ramps.end()) { rt->CreateGradientStopCollection(stops.data(), (UINT32)stops.size(), &coll); return coll; }
    const std::string key((const char*)stops.data(), stops.size() * sizeof(D2D1_GRADIENT_STOP));
    if (const auto it = kept->second.find(key); it != kept->second.end()) { it->second->AddRef(); return it->second; }
    rt->CreateGradientStopCollection(stops.data(), (UINT32)stops.size(), &coll);
    if (!coll) return nullptr;
    if (kept->second.size() >= 1000) Release(kept->second);   // (a fade makes a new one for every picture)
    coll->AddRef();
    kept->second[key] = coll;
    return coll;
}
} // namespace

void KeepRamps(ID2D1RenderTarget* rt) { FZ_TRACE(); if (rt) g_ramps[rt]; }
void DropRamps(ID2D1RenderTarget* rt) {
    FZ_TRACE();
    const auto it = g_ramps.find(rt);
    if (it == g_ramps.end()) return;
    Release(it->second);
    g_ramps.erase(it);
    if (const auto p = g_pictures.find(rt); p != g_pictures.end()) { Release(p->second); g_pictures.erase(p); }
}

static ID2D1Brush* GradientBrush(ID2D1RenderTarget* rt, const Shape& s, float opacity) {
    FZ_TRACE();
    if (s.gradient.type == GradientType::None || s.gradient.stops.size() < 2) return nullptr;
    std::vector<D2D1_GRADIENT_STOP> stops;
    for (auto& st : s.gradient.stops)
        stops.push_back({ (float)std::clamp(st.offset, 0.0, 1.0), gfx::C(st.color, (float)st.opacity * opacity) });
    ID2D1GradientStopCollection* coll = Ramp(rt, stops);
    if (!coll) return nullptr;
    Rect b = s.Bounds();
    auto at = [&](Vec2 u) { return D2D1::Point2F((float)(b.l + u.x * b.W()), (float)(b.t + u.y * b.H())); };
    ID2D1Brush* out = nullptr;
    if (s.gradient.type == GradientType::Linear) {
        ID2D1LinearGradientBrush* lb = nullptr;
        rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(at(s.gradient.from), at(s.gradient.to)), coll, &lb);
        out = lb;
    } else {
        D2D1_POINT_2F c = at(s.gradient.from), e = at(s.gradient.to);
        float rad = std::max(1.f, std::hypot(e.x - c.x, e.y - c.y));
        ID2D1RadialGradientBrush* rb = nullptr;
        rt->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(c, D2D1::Point2F(0, 0), rad, rad), coll, &rb);
        out = rb;
    }
    coll->Release();
    return out;
}

void DrawShape(Gfx& g, const Shape& s, float opacity) {
    FZ_TRACE();
    ID2D1PathGeometry* geo = BuildGeometry(s);
    if (!geo) return;
    if (s.closed && s.fillOn) {
        if (ID2D1Brush* gb = GradientBrush(g.rt(), s, opacity)) {
            g.rt()->FillGeometry(geo, gb);
            gb->Release();
        } else {
            g.rt()->FillGeometry(geo, g.Brush(s.fill, opacity));
        }
    }
    if (s.strokeOn && s.strokeWidth > 0) {
        D2D1_CAP_STYLE cap = s.cap == LineCap::Rounded ? D2D1_CAP_STYLE_ROUND : s.cap == LineCap::Squared ? D2D1_CAP_STYLE_SQUARE : D2D1_CAP_STYLE_FLAT;
        ID2D1StrokeStyle* st = nullptr;
        gfx::Factory()->CreateStrokeStyle(D2D1::StrokeStyleProperties(cap, cap, cap, s.cap == LineCap::Rounded ? D2D1_LINE_JOIN_ROUND : D2D1_LINE_JOIN_MITER), nullptr, 0, &st);
        g.rt()->DrawGeometry(geo, g.Brush(s.stroke, opacity), (float)s.strokeWidth, st);
        SafeRelease(st);
        if (!s.closed && s.cap == LineCap::Pointed) DrawPointedEnds(g, s, opacity);
    }
    geo->Release();
}

void DrawShapeIn(Gfx& g, const Shape& s, float opacity, ID2D1Geometry* part, const Rect& box) {
    FZ_TRACE();
    ID2D1RenderTarget* rt = g.rt();
    const auto layered = [&] {
        ID2D1Layer* layer = nullptr;
        if (FAILED(rt->CreateLayer(&layer))) return;
        rt->PushLayer(D2D1::LayerParameters(gfx::R(box.Inset(-8)), part), layer);   // (one without an end is as large as the whole canvas)
        DrawShape(g, s, opacity);
        rt->PopLayer();
        layer->Release();
    };
    if (g_ramps.find(rt) == g_ramps.end()) { layered(); return; }
    D2D1_MATRIX_3X2_F view;
    rt->GetTransform(&view);
    FLOAT dx = 96, dy = 96;
    rt->GetDpi(&dx, &dy);
    Print key;
    key.Drawn(s);
    key.Num(opacity); key.Num(dx); key.Num(dy);
    key.Bytes(&view, sizeof view);
    Pictures& all = g_pictures[rt];
    ++all.turn;
    Picture& kept = all.of[key.h];
    const bool again = kept.used != 0;
    kept.used = all.turn;
    if (!kept.bmp && !again) {   // (a fill that fades or moves is never the same twice: nothing is kept of it)
        if (all.of.size() > 600)
            for (auto it = all.of.begin(); it != all.of.end();) { if (!it->second.bmp && it->second.used + 300 < all.turn) it = all.of.erase(it); else ++it; }
        layered();
        return;
    }
    // Where it is on the target, in whole pixels (what `part` cuts away needs no room).
    const Rect b = s.Bounds();
    Rect on{ 1e300, 1e300, -1e300, -1e300 };
    for (const Vec2 q : { Vec2{ b.l, b.t }, Vec2{ b.r, b.t }, Vec2{ b.r, b.b }, Vec2{ b.l, b.b } }) {
        const double x = q.x * view._11 + q.y * view._21 + view._31, y = q.x * view._12 + q.y * view._22 + view._32;
        on = { std::min(on.l, x), std::min(on.t, y), std::max(on.r, x), std::max(on.b, y) };
    }
    const double l = std::floor(on.l * dx / 96) - 2, t = std::floor(on.t * dy / 96) - 2, w = std::ceil(on.r * dx / 96) + 2 - l, h = std::ceil(on.b * dy / 96) + 2 - t;
    if (!(w > 0 && h > 0) || w * h > kMostPixels / 4 || std::fabs(view._11 * view._22 - view._12 * view._21) < 1e-9f) { layered(); return; }
    const D2D1_POINT_2F at{ (float)(l * 96 / dx), (float)(t * 96 / dy) };
    if (!kept.bmp) {
        while (all.pixels + w * h > kMostPixels) {   // the one not asked for the longest makes room
            auto old = all.of.end();
            for (auto it = all.of.begin(); it != all.of.end(); ++it) if (it->second.bmp && (old == all.of.end() || it->second.used < old->second.used)) old = it;
            if (old == all.of.end()) break;
            all.pixels -= old->second.pixels;
            SafeRelease(old->second.bmp);
            SafeRelease(old->second.rt);
            all.of.erase(old);
        }
        const D2D1_SIZE_U px{ (UINT32)w, (UINT32)h };
        const D2D1_SIZE_F dips{ (float)(w * 96 / dx), (float)(h * 96 / dy) };
        if (FAILED(rt->CreateCompatibleRenderTarget(&dips, &px, nullptr, D2D1_COMPATIBLE_RENDER_TARGET_OPTIONS_NONE, &kept.rt)) || !kept.rt) { layered(); return; }
        kept.rt->BeginDraw();
        kept.rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        kept.rt->SetTransform(D2D1::Matrix3x2F(view._11, view._12, view._21, view._22, view._31, view._32) * D2D1::Matrix3x2F::Translation(-at.x, -at.y));
        { Gfx own(kept.rt); DrawShape(own, s, opacity); }
        if (FAILED(kept.rt->EndDraw()) || FAILED(kept.rt->GetBitmap(&kept.bmp)) || !kept.bmp) { SafeRelease(kept.bmp); SafeRelease(kept.rt); layered(); return; }
        kept.pixels = w * h;
        all.pixels += kept.pixels;
    }
    // The picture lies on the target pixel by pixel, whatever the view does.
    D2D1::Matrix3x2F back(view._11, view._12, view._21, view._22, view._31, view._32);
    back.Invert();
    ID2D1BitmapBrush* brush = nullptr;
    if (FAILED(rt->CreateBitmapBrush(kept.bmp, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR),
                                     D2D1::BrushProperties(1.f, D2D1::Matrix3x2F::Translation(at.x, at.y) * back), &brush))) { layered(); return; }
    rt->FillGeometry(part, brush);
    brush->Release();
}

void DrawPointedEnds(Gfx& g, const Shape& s, float opacity) {
    FZ_TRACE();
    auto flat = s.Flatten(0.5);
    if (flat.size() < 2) return;
    auto tip = [&](Vec2 end, Vec2 prev) {
        Vec2 dir = (end - prev).Norm();
        Vec2 side = dir.Perp() * (s.strokeWidth / 2);
        std::vector<Vec2> tri = { end + side, end + dir * s.strokeWidth, end - side };
        if (ID2D1PathGeometry* t = BuildPolyline(tri, true)) { g.FillGeometry(t, s.stroke.WithAlpha(s.stroke.a * opacity)); t->Release(); }
    };
    tip(flat.back(), flat[flat.size() - 2]);
    tip(flat.front(), flat[1]);
}

} // namespace fz

namespace fz {

void DrawShapeWithLook(Gfx& g, const Shape& s0, float opacity, const look::Fx& fx) {
    FZ_TRACE();
    Shape screened;
    if (fx.blend == "SCREEN") { screened = s0; look::ScreenShape(screened); }
    const Shape& s = fx.blend == "SCREEN" ? screened : s0;
    // Blend mode preview: Add draws additively, Opaque ignores opacity, Multiply shows as darken
    // (Direct2D has no multiply here; the game uses the real one).
    const bool mixes = fx.blend == "ADD" || fx.blend == "MOD";
    struct Restore { ID2D1RenderTarget* rt; D2D1_PRIMITIVE_BLEND b; ~Restore() { if (rt) gfx::SetBlend(rt, b); } } restore{
        mixes ? g.rt() : nullptr, mixes ? gfx::SetBlend(g.rt(), fx.blend == "ADD" ? D2D1_PRIMITIVE_BLEND_ADD : D2D1_PRIMITIVE_BLEND_MIN) : D2D1_PRIMITIVE_BLEND_SOURCE_OVER };
    if (fx.blend == "DISABLE") opacity = 1;
    if (!fx.Any()) { DrawShape(g, s, opacity); return; }
    ID2D1PathGeometry* geo = BuildGeometry(s);
    if (!geo) { DrawShape(g, s, opacity); return; }
    ID2D1RenderTarget* rt = g.rt();
    ID2D1StrokeStyle* round = nullptr;
    gfx::Factory()->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                                  D2D1_LINE_JOIN_ROUND), nullptr, 0, &round);
    auto soft = [&](Color c, double size, bool fill) {
        for (int k = look::kSteps; k >= 1; --k) {
            Color step = c.WithAlpha(look::StepAlpha(c.a, k) * opacity);
            if (fill && k == 1) rt->FillGeometry(geo, g.Brush(step));
            rt->DrawGeometry(geo, g.Brush(step), (float)look::StepWidth(size, k), round);
        }
    };
    // Behind: drop shadow (moved down-right), then the outer glow.
    if (fx.shadow) {
        D2D1_MATRIX_3X2_F old;
        rt->GetTransform(&old);
        Vec2 o = fx.ShadowOffset();
        rt->SetTransform(D2D1::Matrix3x2F::Translation((float)o.x, (float)o.y) * old);
        soft(fx.shadowColor, fx.shadowSize, s.closed);
        rt->SetTransform(old);
    }
    if (fx.outer) soft(fx.outerColor, fx.outerSize, false);
    DrawShape(g, s, opacity);
    // On top: the inner glow, clipped to the shape.
    if (fx.inner && s.closed) {
        ID2D1Layer* layer = nullptr;
        rt->CreateLayer(nullptr, &layer);
        if (layer) {
            rt->PushLayer(D2D1::LayerParameters(gfx::R(s.Bounds().Inset(-2)), geo), layer);
            soft(fx.innerColor, fx.innerSize, false);
            rt->PopLayer();
            layer->Release();
        }
    }
    SafeRelease(round);
    geo->Release();
}

} // namespace fz
