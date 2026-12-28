#include "Render/ShapeGeo.h"
#include "Core/Trace.h"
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
    ID2D1DeviceContext* dc = nullptr;
    if (!fx.blend.empty()) g.rt()->QueryInterface(__uuidof(ID2D1DeviceContext), (void**)&dc);
    D2D1_PRIMITIVE_BLEND oldBlend = D2D1_PRIMITIVE_BLEND_SOURCE_OVER;
    if (dc) {
        oldBlend = dc->GetPrimitiveBlend();
        if (fx.blend == "ADD") dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_ADD);
        else if (fx.blend == "MOD") dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_MIN);
    }
    if (fx.blend == "DISABLE") opacity = 1;
    struct Restore { ID2D1DeviceContext* dc; D2D1_PRIMITIVE_BLEND b; ~Restore() { if (dc) { dc->SetPrimitiveBlend(b); dc->Release(); } } } restore{ dc, oldBlend };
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
            rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), geo), layer);
            soft(fx.innerColor, fx.innerSize, false);
            rt->PopLayer();
            layer->Release();
        }
    }
    SafeRelease(round);
    geo->Release();
}

} // namespace fz
