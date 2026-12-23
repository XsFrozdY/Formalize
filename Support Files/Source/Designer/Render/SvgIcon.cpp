#include "Render/SvgIcon.h"
#include "Core/Trace.h"
#include "Render/Gfx.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include <cstring>
#include <map>
#include <memory>
#include <vector>

// Third-party code: its own warnings are not ours to fix.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#elif defined(_MSC_VER)
#pragma warning(push, 0)
#endif
// (declarations only: the implementation is compiled in NanoSvgImpl.cpp)
#include <nanosvg.h>
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace fz::svg {

namespace {

struct Part {
    ID2D1PathGeometry* geo = nullptr;
    bool fill = false, stroke = false;
    D2D1_COLOR_F fillC{}, strokeC{};
    float strokeW = 1;
    D2D1_CAP_STYLE cap = D2D1_CAP_STYLE_FLAT;
    D2D1_LINE_JOIN join = D2D1_LINE_JOIN_MITER;
    float opacity = 1;
};

struct Icon {
    float w = 32, h = 32;
    std::vector<Part> parts;
    ~Icon() { for (auto& p : parts) SafeRelease(p.geo); }
};

std::map<std::string, std::unique_ptr<Icon>> g_cache;
std::map<std::string, std::string>& BuiltIn() { static std::map<std::string, std::string> m; return m; }

D2D1_COLOR_F FromNsvg(unsigned int c, float opacity) {
    FZ_TRACE();
    return D2D1::ColorF((c & 255) / 255.f, ((c >> 8) & 255) / 255.f, ((c >> 16) & 255) / 255.f, ((c >> 24) & 255) / 255.f * opacity);
}

std::unique_ptr<Icon> Build(const std::string& text) {
    FZ_TRACE();
    std::vector<char> buf(text.begin(), text.end());
    buf.push_back(0);
    NSVGimage* img = nsvgParse(buf.data(), "px", 96.f);
    if (!img) return nullptr;
    auto icon = std::make_unique<Icon>();
    icon->w = img->width > 0 ? img->width : 32;
    icon->h = img->height > 0 ? img->height : 32;
    for (NSVGshape* s = img->shapes; s; s = s->next) {
        if (!(s->flags & NSVG_FLAGS_VISIBLE)) continue;
        Part part;
        if (FAILED(gfx::Factory()->CreatePathGeometry(&part.geo))) continue;
        ID2D1GeometrySink* sink = nullptr;
        part.geo->Open(&sink);
        sink->SetFillMode(s->fillRule == NSVG_FILLRULE_EVENODD ? D2D1_FILL_MODE_ALTERNATE : D2D1_FILL_MODE_WINDING);
        for (NSVGpath* p = s->paths; p; p = p->next) {
            if (p->npts < 1) continue;
            sink->BeginFigure(D2D1::Point2F(p->pts[0], p->pts[1]), D2D1_FIGURE_BEGIN_FILLED);
            for (int i = 0; i + 3 < p->npts; i += 3) {
                float* q = &p->pts[i * 2];
                sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(q[2], q[3]), D2D1::Point2F(q[4], q[5]), D2D1::Point2F(q[6], q[7])));
            }
            sink->EndFigure(p->closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
        }
        sink->Close();
        sink->Release();
        part.opacity = s->opacity;
        if (s->fill.type == NSVG_PAINT_COLOR) { part.fill = true; part.fillC = FromNsvg(s->fill.color, s->opacity); }
        else if (s->fill.type == NSVG_PAINT_LINEAR_GRADIENT || s->fill.type == NSVG_PAINT_RADIAL_GRADIENT) {
            // Gradients in icons are drawn with their first stop's colour.
            if (s->fill.gradient && s->fill.gradient->nstops > 0) { part.fill = true; part.fillC = FromNsvg(s->fill.gradient->stops[0].color, s->opacity); }
        }
        if (s->stroke.type == NSVG_PAINT_COLOR && s->strokeWidth > 0) {
            part.stroke = true;
            part.strokeC = FromNsvg(s->stroke.color, s->opacity);
            part.strokeW = s->strokeWidth;
        }
        part.cap = s->strokeLineCap == NSVG_CAP_ROUND ? D2D1_CAP_STYLE_ROUND : s->strokeLineCap == NSVG_CAP_SQUARE ? D2D1_CAP_STYLE_SQUARE : D2D1_CAP_STYLE_FLAT;
        part.join = s->strokeLineJoin == NSVG_JOIN_ROUND ? D2D1_LINE_JOIN_ROUND : s->strokeLineJoin == NSVG_JOIN_BEVEL ? D2D1_LINE_JOIN_BEVEL : D2D1_LINE_JOIN_MITER;
        icon->parts.push_back(part);
    }
    nsvgDelete(img);
    return icon;
}

Icon* Get(const std::string& name) {
    FZ_TRACE();
    auto it = g_cache.find(name);
    if (it != g_cache.end()) return it->second.get();
    std::string text;
    std::unique_ptr<Icon> icon;
    if (paths::ReadFile(paths::Support(L"Icons\\" + Widen(name) + L".svg"), text)) icon = Build(text);
    if (!icon) {
        auto b = BuiltIn().find(name);
        if (b != BuiltIn().end()) icon = Build(b->second);
    }
    Icon* raw = icon.get();
    g_cache[name] = std::move(icon);   // a miss is cached too (nullptr)
    return raw;
}

} // namespace

void RegisterBuiltIn(const std::string& name, const char* t) { BuiltIn()[name] = t; }

bool Has(const std::string& name) { return Get(name) != nullptr; }

void ClearCache() { g_cache.clear(); }

bool Draw(ID2D1RenderTarget* rt, const std::string& name, const Rect& r, float alpha) {
    FZ_TRACE();
    Icon* ic = Get(name);
    if (!ic) return false;
    D2D1_MATRIX_3X2_F old;
    rt->GetTransform(&old);
    float s = (float)std::min(r.W() / ic->w, r.H() / ic->h);
    float ox = (float)(r.l + (r.W() - ic->w * s) / 2), oy = (float)(r.t + (r.H() - ic->h * s) / 2);
    rt->SetTransform(D2D1::Matrix3x2F::Scale(s, s) * D2D1::Matrix3x2F::Translation(ox, oy) * old);
    ID2D1SolidColorBrush* br = nullptr;
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &br);
    for (auto& p : ic->parts) {
        if (p.fill) { D2D1_COLOR_F c = p.fillC; c.a *= alpha; br->SetColor(c); rt->FillGeometry(p.geo, br); }
        if (p.stroke) {
            ID2D1StrokeStyle* st = nullptr;
            gfx::Factory()->CreateStrokeStyle(D2D1::StrokeStyleProperties(p.cap, p.cap, p.cap, p.join), nullptr, 0, &st);
            D2D1_COLOR_F c = p.strokeC; c.a *= alpha; br->SetColor(c);
            rt->DrawGeometry(p.geo, br, p.strokeW, st);
            SafeRelease(st);
        }
    }
    SafeRelease(br);
    rt->SetTransform(old);
    return true;
}

} // namespace fz::svg
