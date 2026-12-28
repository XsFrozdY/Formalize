#include "Render/Old/Draw.h"
#include "Core/Trace.h"
#include "Render/Old/Com.h"
#include "Render/Old/Raster.h"
#include "Render/Old/Words.h"
#include <wincodec.h>
// (these are Windows' interfaces: how they are written isn't up to us)
#pragma clang diagnostic ignored "-Wmicrosoft-exception-spec"
#pragma clang diagnostic ignored "-Woverloaded-virtual"
#pragma clang diagnostic ignored "-Winconsistent-missing-override"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <set>

namespace fz::old {

namespace {
struct Tint { float r = 0, g = 0, b = 0, a = 0; };   // (colours times their opacity)
struct Pixels { int w = 0, h = 0; std::vector<Tint> px; };

ID2D1Factory* g_factory = nullptr;
std::set<ID2D1RenderTarget*>& Targets() { static std::set<ID2D1RenderTarget*> t; return t; }

Matrix Of(const D2D1_MATRIX_3X2_F& m) { return { m._11, m._12, m._21, m._22, m._31, m._32 }; }
D2D1_MATRIX_3X2_F To(const Matrix& m) { return D2D1::Matrix3x2F((float)m.a, (float)m.b, (float)m.c, (float)m.d, (float)m.e, (float)m.f); }
Tint Of(const D2D1_COLOR_F& c, float by = 1) { const float a = std::clamp(c.a * by, 0.f, 1.f); return { c.r * a, c.g * a, c.b * a, a }; }
Tint Mix(const Tint& a, const Tint& b, float k) { return { a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k, a.a + (b.a - a.a) * k }; }

template <class I> class Thing : public Com<I> {
public:
    void STDMETHODCALLTYPE GetFactory(ID2D1Factory** f) const override { *f = g_factory; if (g_factory) g_factory->AddRef(); }
};

// ---------------------------------------------------------------- shapes

class Path;
class Sink final : public Com<ID2D1GeometrySink> {
public:
    explicit Sink(Path* p);
    ~Sink() override;
    void STDMETHODCALLTYPE SetFillMode(D2D1_FILL_MODE m) override;
    void STDMETHODCALLTYPE SetSegmentFlags(D2D1_PATH_SEGMENT) override {}
    void STDMETHODCALLTYPE BeginFigure(D2D1_POINT_2F p, D2D1_FIGURE_BEGIN b) override;
    void STDMETHODCALLTYPE AddLines(const D2D1_POINT_2F* p, UINT n) override { for (UINT i = 0; i < n; ++i) AddLine(p[i]); }
    void STDMETHODCALLTYPE AddBeziers(const D2D1_BEZIER_SEGMENT* b, UINT n) override { for (UINT i = 0; i < n; ++i) AddBezier(&b[i]); }
    void STDMETHODCALLTYPE EndFigure(D2D1_FIGURE_END e) override;
    HRESULT STDMETHODCALLTYPE Close() override { return S_OK; }
    void STDMETHODCALLTYPE AddLine(D2D1_POINT_2F p) override;
    void STDMETHODCALLTYPE AddBezier(const D2D1_BEZIER_SEGMENT* b) override;
    void STDMETHODCALLTYPE AddQuadraticBezier(const D2D1_QUADRATIC_BEZIER_SEGMENT* b) override;
    void STDMETHODCALLTYPE AddQuadraticBeziers(const D2D1_QUADRATIC_BEZIER_SEGMENT* b, UINT n) override { for (UINT i = 0; i < n; ++i) AddQuadraticBezier(&b[i]); }
    void STDMETHODCALLTYPE AddArc(const D2D1_ARC_SEGMENT* a) override;
private:
    Path* p_;
};

class Path final : public Thing<ID2D1PathGeometry> {
public:
    struct Piece { bool curve = false; Pt b, c, d; };
    struct Figure { Pt from; std::vector<Piece> pieces; bool closed = false, filled = true; };
    std::vector<Figure> figures;
    bool evenOdd = true;   // (Direct2D's own beginning)

    Lines Flat(const Matrix& m, double off) const {
        Lines out;
        for (const Figure& f : figures) {
            Line l;
            l.closed = f.closed; l.filled = f.filled;
            Pt at = m.Of(f.from);
            l.p.push_back(at);
            for (const Piece& q : f.pieces) {
                const Pt d = m.Of(q.d);
                if (q.curve) Curve(l.p, at, m.Of(q.b), m.Of(q.c), d, off); else l.p.push_back(d);
                at = d;
            }
            out.push_back(std::move(l));
        }
        return out;
    }
    HRESULT STDMETHODCALLTYPE Open(ID2D1GeometrySink** s) override { *s = new Sink(this); return S_OK; }
    HRESULT STDMETHODCALLTYPE Stream(ID2D1GeometrySink*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetSegmentCount(UINT32* n) const override { *n = 0; for (const Figure& f : figures) *n += (UINT32)f.pieces.size(); return S_OK; }
    HRESULT STDMETHODCALLTYPE GetFigureCount(UINT32* n) const override { *n = (UINT32)figures.size(); return S_OK; }
    HRESULT STDMETHODCALLTYPE GetBounds(const D2D1_MATRIX_3X2_F* m, D2D1_RECT_F* b) const override {
        *b = { 1e30f, 1e30f, -1e30f, -1e30f };
        for (const Line& l : Flat(m ? Of(*m) : Matrix{}, 0.1)) for (const Pt& p : l.p) *b = { std::min(b->left, (float)p.x), std::min(b->top, (float)p.y), std::max(b->right, (float)p.x), std::max(b->bottom, (float)p.y) };
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetWidenedBounds(FLOAT, ID2D1StrokeStyle*, const D2D1_MATRIX_3X2_F*, FLOAT, D2D1_RECT_F*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE StrokeContainsPoint(D2D1_POINT_2F p, FLOAT w, ID2D1StrokeStyle* s, const D2D1_MATRIX_3X2_F* m, FLOAT off, BOOL* in) const override;
    HRESULT STDMETHODCALLTYPE FillContainsPoint(D2D1_POINT_2F p, const D2D1_MATRIX_3X2_F* m, FLOAT off, BOOL* in) const override { *in = Inside(Flat(m ? Of(*m) : Matrix{}, off), evenOdd, { p.x, p.y }); return S_OK; }
    HRESULT STDMETHODCALLTYPE CompareWithGeometry(ID2D1Geometry*, const D2D1_MATRIX_3X2_F*, FLOAT, D2D1_GEOMETRY_RELATION*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Simplify(D2D1_GEOMETRY_SIMPLIFICATION_OPTION, const D2D1_MATRIX_3X2_F*, FLOAT, ID2D1SimplifiedGeometrySink*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Tessellate(const D2D1_MATRIX_3X2_F*, FLOAT, ID2D1TessellationSink*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CombineWithGeometry(ID2D1Geometry*, D2D1_COMBINE_MODE, const D2D1_MATRIX_3X2_F*, FLOAT, ID2D1SimplifiedGeometrySink*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Outline(const D2D1_MATRIX_3X2_F*, FLOAT, ID2D1SimplifiedGeometrySink*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE ComputeArea(const D2D1_MATRIX_3X2_F*, FLOAT, FLOAT*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE ComputeLength(const D2D1_MATRIX_3X2_F*, FLOAT, FLOAT*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE ComputePointAtLength(FLOAT, const D2D1_MATRIX_3X2_F*, FLOAT, D2D1_POINT_2F*, D2D1_POINT_2F*) const override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Widen(FLOAT, ID2D1StrokeStyle*, const D2D1_MATRIX_3X2_F*, FLOAT, ID2D1SimplifiedGeometrySink*) const override { return E_NOTIMPL; }
};

Sink::Sink(Path* p) : p_(p) { p_->AddRef(); }
Sink::~Sink() { p_->Release(); }
void Sink::SetFillMode(D2D1_FILL_MODE m) { p_->evenOdd = m == D2D1_FILL_MODE_ALTERNATE; }
void Sink::BeginFigure(D2D1_POINT_2F p, D2D1_FIGURE_BEGIN b) { p_->figures.push_back({ { p.x, p.y }, {}, false, b == D2D1_FIGURE_BEGIN_FILLED }); }
void Sink::EndFigure(D2D1_FIGURE_END e) { if (!p_->figures.empty()) p_->figures.back().closed = e == D2D1_FIGURE_END_CLOSED; }
void Sink::AddLine(D2D1_POINT_2F p) { if (!p_->figures.empty()) p_->figures.back().pieces.push_back({ false, {}, {}, { p.x, p.y } }); }
void Sink::AddBezier(const D2D1_BEZIER_SEGMENT* b) {
    if (!p_->figures.empty()) p_->figures.back().pieces.push_back({ true, { b->point1.x, b->point1.y }, { b->point2.x, b->point2.y }, { b->point3.x, b->point3.y } });
}
void Sink::AddQuadraticBezier(const D2D1_QUADRATIC_BEZIER_SEGMENT* q) {
    if (p_->figures.empty()) return;
    const Path::Figure& f = p_->figures.back();
    const Pt a = f.pieces.empty() ? f.from : f.pieces.back().d, d{ q->point2.x, q->point2.y };
    p_->figures.back().pieces.push_back({ true, { a.x + (q->point1.x - a.x) * 2 / 3, a.y + (q->point1.y - a.y) * 2 / 3 }, { d.x + (q->point1.x - d.x) * 2 / 3, d.y + (q->point1.y - d.y) * 2 / 3 }, d });
}
void Sink::AddArc(const D2D1_ARC_SEGMENT* s) {
    FZ_TRACE();
    if (p_->figures.empty()) return;
    const Path::Figure& f = p_->figures.back();
    const Pt a = f.pieces.empty() ? f.from : f.pieces.back().d, d{ s->point.x, s->point.y };
    double rx = std::fabs(s->size.width), ry = std::fabs(s->size.height);
    if (rx < 1e-9 || ry < 1e-9) { AddLine(s->point); return; }
    const double turn = s->rotationAngle * 3.14159265358979323846 / 180, co = std::cos(turn), si = std::sin(turn);
    const double mx = (a.x - d.x) / 2, my = (a.y - d.y) / 2, x = (co * mx + si * my) / rx, y = (-si * mx + co * my) / ry, l = x * x + y * y;
    if (l < 1e-18) return;
    if (l > 1) { rx *= std::sqrt(l); ry *= std::sqrt(l); }
    const double x1 = (co * mx + si * my) / rx, y1 = (-si * mx + co * my) / ry, q = x1 * x1 + y1 * y1;
    const bool large = s->arcSize == D2D1_ARC_SIZE_LARGE, cw = s->sweepDirection == D2D1_SWEEP_DIRECTION_CLOCKWISE;
    const double k = std::sqrt(std::max(0.0, 1 / q - 1)) * (large == cw ? -1 : 1), cx = k * y1, cy = -k * x1;
    double from = std::atan2(y1 - cy, x1 - cx), sweep = std::atan2(-y1 - cy, -x1 - cx) - from;
    if (cw && sweep < 0) sweep += 2 * 3.14159265358979323846;
    if (!cw && sweep > 0) sweep -= 2 * 3.14159265358979323846;
    const int n = std::max(1, (int)std::ceil(std::fabs(sweep) / 1.5707963268 - 1e-9));
    const double step = sweep / n, h = 4.0 / 3 * std::tan(step / 4);
    const auto at = [&](double ux, double uy) { const double px = (ux + cx) * rx, py = (uy + cy) * ry; return D2D1::Point2F((float)(co * px - si * py + (a.x + d.x) / 2), (float)(si * px + co * py + (a.y + d.y) / 2)); };
    for (int i = 0; i < n; ++i, from += step) {
        const double c0 = std::cos(from), s0 = std::sin(from), c1 = std::cos(from + step), s1 = std::sin(from + step);
        const D2D1_BEZIER_SEGMENT b{ at(c0 - h * s0, s0 + h * c0), at(c1 + h * s1, s1 - h * c1), i + 1 == n ? s->point : at(c1, s1) };
        AddBezier(&b);
    }
}

class Style final : public Thing<ID2D1StrokeStyle> {
public:
    D2D1_STROKE_STYLE_PROPERTIES p{};
    std::vector<FLOAT> dashes;
    D2D1_CAP_STYLE STDMETHODCALLTYPE GetStartCap() const override { return p.startCap; }
    D2D1_CAP_STYLE STDMETHODCALLTYPE GetEndCap() const override { return p.endCap; }
    D2D1_CAP_STYLE STDMETHODCALLTYPE GetDashCap() const override { return p.dashCap; }
    FLOAT STDMETHODCALLTYPE GetMiterLimit() const override { return p.miterLimit; }
    D2D1_LINE_JOIN STDMETHODCALLTYPE GetLineJoin() const override { return p.lineJoin; }
    FLOAT STDMETHODCALLTYPE GetDashOffset() const override { return p.dashOffset; }
    D2D1_DASH_STYLE STDMETHODCALLTYPE GetDashStyle() const override { return p.dashStyle; }
    UINT32 STDMETHODCALLTYPE GetDashesCount() const override { return (UINT32)dashes.size(); }
    void STDMETHODCALLTYPE GetDashes(FLOAT* d, UINT n) const override { for (UINT i = 0; i < n && i < dashes.size(); ++i) d[i] = dashes[i]; }
};

Pen PenOf(ID2D1StrokeStyle* s, double width) {
    Pen p;
    p.width = width;
    if (!s) return p;
    p.start = (int)s->GetStartCap(); p.end = (int)s->GetEndCap(); p.dash = (int)s->GetDashCap();
    p.join = s->GetLineJoin() == D2D1_LINE_JOIN_ROUND ? 2 : s->GetLineJoin() == D2D1_LINE_JOIN_BEVEL ? 1 : 0;
    p.miter = std::max(1.f, s->GetMiterLimit());
    p.dashFrom = s->GetDashOffset();
    std::vector<FLOAT> d(s->GetDashesCount());
    if (!d.empty()) s->GetDashes(d.data(), (UINT)d.size());
    p.dashes.assign(d.begin(), d.end());
    if (p.dashes.size() % 2) p.dashes.insert(p.dashes.end(), d.begin(), d.end());
    return p;
}

HRESULT Path::StrokeContainsPoint(D2D1_POINT_2F p, FLOAT w, ID2D1StrokeStyle* s, const D2D1_MATRIX_3X2_F* m, FLOAT off, BOOL* in) const {
    *in = Inside(Stroke(Flat(m ? Of(*m) : Matrix{}, off), PenOf(s, w), off), false, { p.x, p.y });
    return S_OK;
}

// ---------------------------------------------------------------- pictures and brushes

class Bitmap final : public Thing<ID2D1Bitmap> {
public:
    std::shared_ptr<Pixels> px;
    float dx = 96, dy = 96;
    D2D1_SIZE_F Size() const { return { px->w * 96 / dx, px->h * 96 / dy }; }
#ifdef WIDL_EXPLICIT_AGGREGATE_RETURNS
    D2D1_SIZE_F* STDMETHODCALLTYPE GetSize(D2D1_SIZE_F* s) const override { *s = Size(); return s; }
    D2D1_SIZE_U* STDMETHODCALLTYPE GetPixelSize(D2D1_SIZE_U* s) const override { *s = { (UINT32)px->w, (UINT32)px->h }; return s; }
    D2D1_PIXEL_FORMAT* STDMETHODCALLTYPE GetPixelFormat(D2D1_PIXEL_FORMAT* f) const override { *f = { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED }; return f; }
#else
    D2D1_SIZE_F STDMETHODCALLTYPE GetSize() const override { return Size(); }
    D2D1_SIZE_U STDMETHODCALLTYPE GetPixelSize() const override { return { (UINT32)px->w, (UINT32)px->h }; }
    D2D1_PIXEL_FORMAT STDMETHODCALLTYPE GetPixelFormat() const override { return { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED }; }
#endif
    void STDMETHODCALLTYPE GetDpi(FLOAT* x, FLOAT* y) const override { *x = dx; *y = dy; }
    HRESULT STDMETHODCALLTYPE CopyFromBitmap(const D2D1_POINT_2U*, ID2D1Bitmap*, const D2D1_RECT_U*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CopyFromRenderTarget(const D2D1_POINT_2U*, ID2D1RenderTarget*, const D2D1_RECT_U*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CopyFromMemory(const D2D1_RECT_U* r, const void* from, UINT32 pitch) override {
        const D2D1_RECT_U a = r ? *r : D2D1_RECT_U{ 0, 0, (UINT32)px->w, (UINT32)px->h };
        for (UINT32 y = a.top; y < a.bottom && y < (UINT32)px->h; ++y) {
            const BYTE* q = (const BYTE*)from + (size_t)pitch * (y - a.top);
            for (UINT32 x = a.left; x < a.right && x < (UINT32)px->w; ++x, q += 4) px->px[(size_t)y * (size_t)px->w + x] = { q[2] / 255.f, q[1] / 255.f, q[0] / 255.f, q[3] / 255.f };
        }
        return S_OK;
    }
    // u, v in pixels
    Tint At(double u, double v, bool smooth, D2D1_EXTEND_MODE mx = D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE my = D2D1_EXTEND_MODE_CLAMP) const {
        const auto in = [](int i, int n, D2D1_EXTEND_MODE m) {
            if (m == D2D1_EXTEND_MODE_CLAMP) return std::clamp(i, 0, n - 1);
            const int k = m == D2D1_EXTEND_MODE_MIRROR ? 2 * n : n;
            i %= k; if (i < 0) i += k;
            return i < n ? i : k - 1 - i;
        };
        const auto get = [&](int x, int y) -> const Tint& { return px->px[(size_t)in(y, px->h, my) * (size_t)px->w + (size_t)in(x, px->w, mx)]; };
        if (!smooth) return get((int)std::floor(u), (int)std::floor(v));
        u -= 0.5; v -= 0.5;
        const int x = (int)std::floor(u), y = (int)std::floor(v);
        const float fx = (float)(u - x), fy = (float)(v - y);
        if (fx < 1e-4f && fy < 1e-4f) return get(x, y);
        return Mix(Mix(get(x, y), get(x + 1, y), fx), Mix(get(x, y + 1), get(x + 1, y + 1), fx), fy);
    }
};

class Stops final : public Thing<ID2D1GradientStopCollection> {
public:
    std::vector<D2D1_GRADIENT_STOP> s;
    D2D1_EXTEND_MODE mode = D2D1_EXTEND_MODE_CLAMP;
    std::vector<Tint> ramp;   // 1024 steps
    void Make() {
        std::stable_sort(s.begin(), s.end(), [](const auto& a, const auto& b) { return a.position < b.position; });
        ramp.resize(1024);
        for (size_t i = 0; i < ramp.size(); ++i) {
            const float t = (float)i / 1023;
            size_t k = 0;
            while (k < s.size() && s[k].position <= t) ++k;
            if (k == 0) ramp[i] = Of(s.front().color);
            else if (k == s.size()) ramp[i] = Of(s.back().color);
            else {   // (Direct2D mixes the plain colours, then applies the opacity)
                const D2D1_GRADIENT_STOP &a = s[k - 1], &b = s[k];
                const float f = (t - a.position) / std::max(1e-6f, b.position - a.position);
                ramp[i] = Of(D2D1_COLOR_F{ a.color.r + (b.color.r - a.color.r) * f, a.color.g + (b.color.g - a.color.g) * f, a.color.b + (b.color.b - a.color.b) * f, a.color.a + (b.color.a - a.color.a) * f });
            }
        }
    }
    const Tint& At(double t) const {
        if (mode == D2D1_EXTEND_MODE_WRAP) t -= std::floor(t);
        else if (mode == D2D1_EXTEND_MODE_MIRROR) { t = std::fmod(std::fabs(t), 2.0); if (t > 1) t = 2 - t; }
        return ramp[(size_t)(std::clamp(t, 0.0, 1.0) * 1023 + 0.5)];
    }
    UINT32 STDMETHODCALLTYPE GetGradientStopCount() const override { return (UINT32)s.size(); }
    void STDMETHODCALLTYPE GetGradientStops(D2D1_GRADIENT_STOP* o, UINT n) const override { for (UINT i = 0; i < n && i < s.size(); ++i) o[i] = s[i]; }
    D2D1_GAMMA STDMETHODCALLTYPE GetColorInterpolationGamma() const override { return D2D1_GAMMA_2_2; }
    D2D1_EXTEND_MODE STDMETHODCALLTYPE GetExtendMode() const override { return mode; }
};

struct Paint {   // the colour at a place (in the units things are drawn in)
    float opacity = 1;
    Matrix m;
    virtual ~Paint() = default;
    virtual bool Even(Tint&) const { return false; }   // the same everywhere
    virtual Tint At(Pt p) const = 0;
};
template <class I> class Brush : public Thing<I>, public Paint {
public:
    void Set(const D2D1_BRUSH_PROPERTIES* p) { if (p) { opacity = p->opacity; m = Of(p->transform); } }
    void STDMETHODCALLTYPE SetOpacity(FLOAT o) override { opacity = o; }
    void STDMETHODCALLTYPE SetTransform(const D2D1_MATRIX_3X2_F* t) override { m = Of(*t); }
    FLOAT STDMETHODCALLTYPE GetOpacity() const override { return opacity; }
    void STDMETHODCALLTYPE GetTransform(D2D1_MATRIX_3X2_F* t) const override { *t = To(m); }
};
class Plain final : public Brush<ID2D1SolidColorBrush> {
public:
    D2D1_COLOR_F c{};
    bool Even(Tint& t) const override { t = Of(c, opacity); return true; }
    Tint At(Pt) const override { return Of(c, opacity); }
    void STDMETHODCALLTYPE SetColor(const D2D1_COLOR_F* v) override { c = *v; }
#ifdef WIDL_EXPLICIT_AGGREGATE_RETURNS
    D2D1_COLOR_F* STDMETHODCALLTYPE GetColor(D2D1_COLOR_F* o) const override { *o = c; return o; }
#else
    D2D1_COLOR_F STDMETHODCALLTYPE GetColor() const override { return c; }
#endif
};
Tint Times(const Tint& t, float k) { return { t.r * k, t.g * k, t.b * k, t.a * k }; }
class Linear final : public Brush<ID2D1LinearGradientBrush> {
public:
    D2D1_POINT_2F a{}, b{};
    Stops* s = nullptr;
    ~Linear() override { if (s) s->Release(); }
    Tint At(Pt p) const override {
        const double x = b.x - a.x, y = b.y - a.y, l = x * x + y * y;
        return Times(s->At(l > 0 ? ((p.x - a.x) * x + (p.y - a.y) * y) / l : 1), opacity);
    }
    void STDMETHODCALLTYPE SetStartPoint(D2D1_POINT_2F p) override { a = p; }
    void STDMETHODCALLTYPE SetEndPoint(D2D1_POINT_2F p) override { b = p; }
#ifdef WIDL_EXPLICIT_AGGREGATE_RETURNS
    D2D1_POINT_2F* STDMETHODCALLTYPE GetStartPoint(D2D1_POINT_2F* o) const override { *o = a; return o; }
    D2D1_POINT_2F* STDMETHODCALLTYPE GetEndPoint(D2D1_POINT_2F* o) const override { *o = b; return o; }
#else
    D2D1_POINT_2F STDMETHODCALLTYPE GetStartPoint() const override { return a; }
    D2D1_POINT_2F STDMETHODCALLTYPE GetEndPoint() const override { return b; }
#endif
    void STDMETHODCALLTYPE GetGradientStopCollection(ID2D1GradientStopCollection** o) const override { *o = s; s->AddRef(); }
};
class Radial final : public Brush<ID2D1RadialGradientBrush> {
public:
    D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES p{};
    Stops* s = nullptr;
    ~Radial() override { if (s) s->Release(); }
    Tint At(Pt q) const override { return Times(s->At(std::hypot((q.x - p.center.x) / std::max(1e-6f, p.radiusX), (q.y - p.center.y) / std::max(1e-6f, p.radiusY))), opacity); }   // (its middle is never moved here)
    void STDMETHODCALLTYPE SetCenter(D2D1_POINT_2F c) override { p.center = c; }
    void STDMETHODCALLTYPE SetGradientOriginOffset(D2D1_POINT_2F o) override { p.gradientOriginOffset = o; }
    void STDMETHODCALLTYPE SetRadiusX(FLOAT r) override { p.radiusX = r; }
    void STDMETHODCALLTYPE SetRadiusY(FLOAT r) override { p.radiusY = r; }
#ifdef WIDL_EXPLICIT_AGGREGATE_RETURNS
    D2D1_POINT_2F* STDMETHODCALLTYPE GetCenter(D2D1_POINT_2F* o) const override { *o = p.center; return o; }
    D2D1_POINT_2F* STDMETHODCALLTYPE GetGradientOriginOffset(D2D1_POINT_2F* o) const override { *o = p.gradientOriginOffset; return o; }
#else
    D2D1_POINT_2F STDMETHODCALLTYPE GetCenter() const override { return p.center; }
    D2D1_POINT_2F STDMETHODCALLTYPE GetGradientOriginOffset() const override { return p.gradientOriginOffset; }
#endif
    FLOAT STDMETHODCALLTYPE GetRadiusX() const override { return p.radiusX; }
    FLOAT STDMETHODCALLTYPE GetRadiusY() const override { return p.radiusY; }
    void STDMETHODCALLTYPE GetGradientStopCollection(ID2D1GradientStopCollection** o) const override { *o = s; s->AddRef(); }
};
class Pattern final : public Brush<ID2D1BitmapBrush> {
public:
    D2D1_BITMAP_BRUSH_PROPERTIES p{};
    Bitmap* b = nullptr;
    ~Pattern() override { if (b) b->Release(); }
    Tint At(Pt q) const override { return Times(b->At(q.x * b->dx / 96, q.y * b->dy / 96, p.interpolationMode != D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, p.extendModeX, p.extendModeY), opacity); }
    void STDMETHODCALLTYPE SetExtendModeX(D2D1_EXTEND_MODE v) override { p.extendModeX = v; }
    void STDMETHODCALLTYPE SetExtendModeY(D2D1_EXTEND_MODE v) override { p.extendModeY = v; }
    void STDMETHODCALLTYPE SetInterpolationMode(D2D1_BITMAP_INTERPOLATION_MODE v) override { p.interpolationMode = v; }
    void STDMETHODCALLTYPE SetBitmap(ID2D1Bitmap* v) override { v->AddRef(); if (b) b->Release(); b = static_cast<Bitmap*>(v); }
    D2D1_EXTEND_MODE STDMETHODCALLTYPE GetExtendModeX() const override { return p.extendModeX; }
    D2D1_EXTEND_MODE STDMETHODCALLTYPE GetExtendModeY() const override { return p.extendModeY; }
    D2D1_BITMAP_INTERPOLATION_MODE STDMETHODCALLTYPE GetInterpolationMode() const override { return p.interpolationMode; }
    void STDMETHODCALLTYPE GetBitmap(ID2D1Bitmap** o) const override { *o = b; b->AddRef(); }
};
struct Stretched final : Paint {   // a picture laid into a box
    const Bitmap* b = nullptr;
    D2D1_RECT_F to{}, from{};      // from: in pixels
    bool smooth = true;
    Tint At(Pt p) const override {
        const double u = from.left + (p.x - to.left) / (to.right - to.left) * (from.right - from.left), v = from.top + (p.y - to.top) / (to.bottom - to.top) * (from.bottom - from.top);
        return Times(b->At(u, v, smooth), opacity);
    }
};

class Sheet final : public Thing<ID2D1Layer> {
public:
#ifdef WIDL_EXPLICIT_AGGREGATE_RETURNS
    D2D1_SIZE_F* STDMETHODCALLTYPE GetSize(D2D1_SIZE_F* s) const override { *s = { 0, 0 }; return s; }
#else
    D2D1_SIZE_F STDMETHODCALLTYPE GetSize() const override { return { 0, 0 }; }
#endif
};

const Paint* PaintOf(ID2D1Brush* b) {
    if (auto* p = dynamic_cast<Plain*>(b)) return p;
    if (auto* p = dynamic_cast<Linear*>(b)) return p;
    if (auto* p = dynamic_cast<Radial*>(b)) return p;
    if (auto* p = dynamic_cast<Pattern*>(b)) return p;
    return nullptr;
}

// ---------------------------------------------------------------- where it is drawn

class Core {   // the drawing itself, whatever the target is
public:
    std::shared_ptr<Pixels> px = std::make_shared<Pixels>();
    float dx = 96, dy = 96;
    Matrix view;
    D2D1_PRIMITIVE_BLEND blend = D2D1_PRIMITIVE_BLEND_SOURCE_OVER;

    void Size(int w, int h) { px->w = std::max(1, w); px->h = std::max(1, h); px->px.assign((size_t)px->w * (size_t)px->h, {}); }
    Matrix Whole() const { return view.Then({ dx / 96, 0, 0, dy / 96, 0, 0 }); }   // to pixels
    Box Seen() const {
        Box b{ 0, 0, px->w, px->h };
        for (const Cut& c : cuts_) { b.l = std::max(b.l, (int)std::floor(c.l)); b.t = std::max(b.t, (int)std::floor(c.t)); b.r = std::min(b.r, (int)std::ceil(c.r)); b.b = std::min(b.b, (int)std::ceil(c.b)); }
        return b;
    }
    static void Meet(Tint& d, const Tint& s, float k, D2D1_PRIMITIVE_BLEND how) {
        if (how == D2D1_PRIMITIVE_BLEND_ADD) { d = { std::min(1.f, d.r + s.r * k), std::min(1.f, d.g + s.g * k), std::min(1.f, d.b + s.b * k), std::min(1.f, d.a + s.a * k) }; return; }
        if (how == D2D1_PRIMITIVE_BLEND_MIN) { d = Mix(d, { std::min(d.r, s.r), std::min(d.g, s.g), std::min(d.b, s.b), std::min(d.a, s.a) }, k); return; }
        const float left = 1 - s.a * k;
        d = { s.r * k + d.r * left, s.g * k + d.g * left, s.b * k + d.b * left, s.a * k + d.a * left };
    }
    // shape: in pixels
    void Lay(const Lines& shape, bool evenOdd, const Paint& p) {
        const Matrix there = p.m.Then(Whole());
        Matrix back;
        if (!there.Back(back)) return;
        Tint even;
        const bool same = p.Even(even);
        if (same && even.a <= 0 && blend != D2D1_PRIMITIVE_BLEND_MIN) return;
        Pixels& to = *px;
        Fill(shape, evenOdd, Seen(), [&](int y, int x0, int x1, const float* cover) {
            Tint* d = &to.px[(size_t)y * (size_t)to.w];
            for (int x = x0; x < x1; ++x) {
                float k = cover[x - x0];
                if (k <= 0) continue;
                for (const Cut& c : cuts_) k *= c.At(x, y);
                if (k <= 0) continue;
                Meet(d[x], same ? even : p.At(back.Of({ x + 0.5, y + 0.5 })), k, blend);
            }
        });
    }
    void Cutting(const D2D1_RECT_F& r) {
        const Matrix m = Whole();
        Cut c{ 1e300, 1e300, -1e300, -1e300 };
        for (const Pt q : { Pt{ r.left, r.top }, Pt{ r.right, r.top }, Pt{ r.right, r.bottom }, Pt{ r.left, r.bottom } }) { const Pt p = m.Of(q); c = { std::min(c.l, p.x), std::min(c.t, p.y), std::max(c.r, p.x), std::max(c.b, p.y) }; }
        cuts_.push_back(c);
    }
    void Uncut() { if (!cuts_.empty()) cuts_.pop_back(); }
    void Push(const D2D1_LAYER_PARAMETERS& p) {
        Kept k;
        k.below = px;
        k.opacity = p.opacity;
        k.box = Seen();
        if (p.contentBounds.right - p.contentBounds.left < 1e6f) { Cutting(p.contentBounds); const Box b = Seen(); Uncut(); k.box = b; }
        if (p.geometricMask) {
            k.masked = true;
            const auto* path = static_cast<const Path*>(p.geometricMask);
            k.mask = path->Flat(Of(p.maskTransform).Then(Whole()), 0.1);
            k.evenOdd = path->evenOdd;
        }
        k.blend = blend;
        blend = D2D1_PRIMITIVE_BLEND_SOURCE_OVER;
        px = std::make_shared<Pixels>();
        px->w = k.below->w; px->h = k.below->h;
        px->px.assign(k.below->px.size(), {});
        layers_.push_back(std::move(k));
    }
    void Pop() {
        if (layers_.empty()) return;
        const Kept k = std::move(layers_.back());
        layers_.pop_back();
        const std::shared_ptr<Pixels> top = px;
        px = k.below;
        blend = k.blend;
        const auto lay = [&](int y, int x0, int x1, const float* cover) {
            Tint* d = &px->px[(size_t)y * (size_t)px->w];
            const Tint* s = &top->px[(size_t)y * (size_t)px->w];
            for (int x = x0; x < x1; ++x) {
                if (s[x].a <= 0 && s[x].r <= 0 && s[x].g <= 0 && s[x].b <= 0) continue;
                float q = k.opacity * (cover ? cover[x - x0] : 1);
                for (const Cut& c : cuts_) q *= c.At(x, y);
                if (q > 0) Meet(d[x], s[x], q, blend);
            }
        };
        if (k.masked) Fill(k.mask, k.evenOdd, k.box, lay);
        else for (int y = k.box.t; y < k.box.b; ++y) lay(y, k.box.l, k.box.r, nullptr);
    }
    void Empty(const Tint& t) {
        const Box b = Seen();
        for (int y = b.t; y < b.b; ++y) std::fill_n(&px->px[(size_t)y * (size_t)px->w + (size_t)b.l], std::max(0, b.r - b.l), t);
    }
    void Forget() { cuts_.clear(); while (!layers_.empty()) Pop(); }
    void Bytes(std::vector<BYTE>& out) const {
        out.resize(px->px.size() * 4);
        BYTE* q = out.data();
        const auto b = [](float v) { return (BYTE)(std::clamp(v, 0.f, 1.f) * 255 + 0.5f); };
        for (const Tint& t : px->px) { q[0] = b(t.b); q[1] = b(t.g); q[2] = b(t.r); q[3] = b(t.a); q += 4; }
    }

private:
    struct Cut {   // what can be seen, in pixels; half pixels count half
        double l, t, r, b;
        float At(int x, int y) const { return (float)(std::clamp(std::min(x + 1.0, r) - std::max((double)x, l), 0.0, 1.0) * std::clamp(std::min(y + 1.0, b) - std::max((double)y, t), 0.0, 1.0)); }
    };
    struct Kept { std::shared_ptr<Pixels> below; float opacity = 1; bool masked = false, evenOdd = false; Lines mask; Box box; D2D1_PRIMITIVE_BLEND blend = D2D1_PRIMITIVE_BLEND_SOURCE_OVER; };
    std::vector<Cut> cuts_;
    std::vector<Kept> layers_;
};

struct HasCore { virtual ~HasCore() = default; Core core; };

void Rounded(Path& p, const D2D1_RECT_F& r, float rx, float ry) {
    rx = std::min(std::fabs(rx), (r.right - r.left) / 2); ry = std::min(std::fabs(ry), (r.bottom - r.top) / 2);
    const float k = 0.5522847498f, x = rx * (1 - k), y = ry * (1 - k);
    Sink* s = new Sink(&p);
    const auto curve = [&](D2D1_POINT_2F a, D2D1_POINT_2F b, D2D1_POINT_2F c) { const D2D1_BEZIER_SEGMENT q{ a, b, c }; s->AddBezier(&q); };
    s->BeginFigure({ r.left + rx, r.top }, D2D1_FIGURE_BEGIN_FILLED);
    s->AddLine({ r.right - rx, r.top });
    curve({ r.right - x, r.top }, { r.right, r.top + y }, { r.right, r.top + ry });
    s->AddLine({ r.right, r.bottom - ry });
    curve({ r.right, r.bottom - y }, { r.right - x, r.bottom }, { r.right - rx, r.bottom });
    s->AddLine({ r.left + rx, r.bottom });
    curve({ r.left + x, r.bottom }, { r.left, r.bottom - y }, { r.left, r.bottom - ry });
    s->AddLine({ r.left, r.top + ry });
    curve({ r.left, r.top + y }, { r.left + x, r.top }, { r.left + rx, r.top });
    s->EndFigure(D2D1_FIGURE_END_CLOSED);
    s->Release();
}

HRESULT NewBitmapTarget(const Core& like, const D2D1_SIZE_F* size, const D2D1_SIZE_U* pixels, ID2D1BitmapRenderTarget** out);

template <class I> class Target : public Thing<I>, public HasCore {
public:
    Target() { Targets().insert(this); }
    ~Target() override { Targets().erase(this); }

    HRESULT STDMETHODCALLTYPE CreateBitmap(D2D1_SIZE_U size, const void* from, UINT32 pitch, const D2D1_BITMAP_PROPERTIES* p, ID2D1Bitmap** out) override {
        FZ_TRACE();
        auto* b = new Bitmap;
        b->px = std::make_shared<Pixels>();
        b->px->w = (int)std::max(1u, size.width); b->px->h = (int)std::max(1u, size.height);
        b->px->px.assign((size_t)b->px->w * (size_t)b->px->h, {});
        if (p && p->dpiX > 0) { b->dx = p->dpiX; b->dy = p->dpiY; }
        if (from) b->CopyFromMemory(nullptr, from, pitch);
        if (p && p->pixelFormat.alphaMode == D2D1_ALPHA_MODE_IGNORE) for (Tint& t : b->px->px) t.a = 1;
        *out = b;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateBitmapFromWicBitmap(IWICBitmapSource* w, const D2D1_BITMAP_PROPERTIES* p, ID2D1Bitmap** out) override {
        FZ_TRACE();
        UINT x = 0, y = 0;
        if (FAILED(w->GetSize(&x, &y)) || !x || !y) return E_FAIL;
        std::vector<BYTE> raw((size_t)x * y * 4);
        const HRESULT r = w->CopyPixels(nullptr, x * 4, (UINT)raw.size(), raw.data());   // (everyone converts to four bytes a pixel, colours times opacity, first)
        return FAILED(r) ? r : CreateBitmap({ x, y }, raw.data(), x * 4, p, out);
    }
    HRESULT STDMETHODCALLTYPE CreateSharedBitmap(REFIID, void*, const D2D1_BITMAP_PROPERTIES*, ID2D1Bitmap**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateBitmapBrush(ID2D1Bitmap* b, const D2D1_BITMAP_BRUSH_PROPERTIES* p, const D2D1_BRUSH_PROPERTIES* q, ID2D1BitmapBrush** out) override {
        auto* n = new Pattern;
        n->SetBitmap(b);
        n->p = p ? *p : D2D1::BitmapBrushProperties();
        n->Set(q);
        *out = n;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateSolidColorBrush(const D2D1_COLOR_F* c, const D2D1_BRUSH_PROPERTIES* q, ID2D1SolidColorBrush** out) override { auto* n = new Plain; n->c = *c; n->Set(q); *out = n; return S_OK; }
    HRESULT STDMETHODCALLTYPE CreateGradientStopCollection(const D2D1_GRADIENT_STOP* s, UINT n, D2D1_GAMMA, D2D1_EXTEND_MODE m, ID2D1GradientStopCollection** out) override {
        if (!n) return E_INVALIDARG;
        auto* c = new Stops;
        c->s.assign(s, s + n);
        c->mode = m;
        c->Make();
        *out = c;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateLinearGradientBrush(const D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES* p, const D2D1_BRUSH_PROPERTIES* q, ID2D1GradientStopCollection* s, ID2D1LinearGradientBrush** out) override {
        auto* n = new Linear;
        n->a = p->startPoint; n->b = p->endPoint; n->s = static_cast<Stops*>(s); s->AddRef(); n->Set(q);
        *out = n;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateRadialGradientBrush(const D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES* p, const D2D1_BRUSH_PROPERTIES* q, ID2D1GradientStopCollection* s, ID2D1RadialGradientBrush** out) override {
        auto* n = new Radial;
        n->p = *p; n->s = static_cast<Stops*>(s); s->AddRef(); n->Set(q);
        *out = n;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateCompatibleRenderTarget(const D2D1_SIZE_F* s, const D2D1_SIZE_U* p, const D2D1_PIXEL_FORMAT*, D2D1_COMPATIBLE_RENDER_TARGET_OPTIONS, ID2D1BitmapRenderTarget** out) override { return NewBitmapTarget(core, s, p, out); }
    HRESULT STDMETHODCALLTYPE CreateLayer(const D2D1_SIZE_F*, ID2D1Layer** out) override { *out = new Sheet; return S_OK; }
    HRESULT STDMETHODCALLTYPE CreateMesh(ID2D1Mesh**) override { return E_NOTIMPL; }

    void STDMETHODCALLTYPE DrawLine(D2D1_POINT_2F a, D2D1_POINT_2F b, ID2D1Brush* br, FLOAT w, ID2D1StrokeStyle* s) override {
        Path* p = new Path;
        p->figures.push_back({ { a.x, a.y }, { { false, {}, {}, { b.x, b.y } } }, false, true });
        DrawGeometry(p, br, w, s);
        p->Release();
    }
    void STDMETHODCALLTYPE DrawRectangle(const D2D1_RECT_F* r, ID2D1Brush* b, FLOAT w, ID2D1StrokeStyle* s) override { Path* p = Rectangle(*r); DrawGeometry(p, b, w, s); p->Release(); }
    void STDMETHODCALLTYPE FillRectangle(const D2D1_RECT_F* r, ID2D1Brush* b) override { Path* p = Rectangle(*r); FillGeometry(p, b, nullptr); p->Release(); }
    void STDMETHODCALLTYPE DrawRoundedRectangle(const D2D1_ROUNDED_RECT* r, ID2D1Brush* b, FLOAT w, ID2D1StrokeStyle* s) override { Path* p = new Path; Rounded(*p, r->rect, r->radiusX, r->radiusY); DrawGeometry(p, b, w, s); p->Release(); }
    void STDMETHODCALLTYPE FillRoundedRectangle(const D2D1_ROUNDED_RECT* r, ID2D1Brush* b) override { Path* p = new Path; Rounded(*p, r->rect, r->radiusX, r->radiusY); FillGeometry(p, b, nullptr); p->Release(); }
    void STDMETHODCALLTYPE DrawEllipse(const D2D1_ELLIPSE* e, ID2D1Brush* b, FLOAT w, ID2D1StrokeStyle* s) override { Path* p = Round(*e); DrawGeometry(p, b, w, s); p->Release(); }
    void STDMETHODCALLTYPE FillEllipse(const D2D1_ELLIPSE* e, ID2D1Brush* b) override { Path* p = Round(*e); FillGeometry(p, b, nullptr); p->Release(); }
    void STDMETHODCALLTYPE DrawGeometry(ID2D1Geometry* g, ID2D1Brush* b, FLOAT w, ID2D1StrokeStyle* s) override {
        FZ_TRACE();
        const Paint* p = PaintOf(b);
        if (!g || !p || w <= 0) return;
        // the pen is part of what is turned and stretched
        const Matrix m = core.Whole();
        const double fine = 0.1 / std::max(1e-6, m.Scale());
        Lines l = Stroke(static_cast<Path*>(g)->Flat({}, fine), PenOf(s, w), fine);
        for (Line& q : l) for (Pt& x : q.p) x = m.Of(x);   // (a mirror turns all of them round, so they still agree)
        core.Lay(l, false, *p);
    }
    void STDMETHODCALLTYPE FillGeometry(ID2D1Geometry* g, ID2D1Brush* b, ID2D1Brush*) override {
        FZ_TRACE();
        const Paint* p = PaintOf(b);
        if (!g || !p) return;
        const Path* path = static_cast<Path*>(g);
        core.Lay(path->Flat(core.Whole(), 0.1), path->evenOdd, *p);
    }
    void STDMETHODCALLTYPE FillMesh(ID2D1Mesh*, ID2D1Brush*) override {}
    void STDMETHODCALLTYPE FillOpacityMask(ID2D1Bitmap*, ID2D1Brush*, D2D1_OPACITY_MASK_CONTENT, const D2D1_RECT_F*, const D2D1_RECT_F*) override {}
    void STDMETHODCALLTYPE DrawBitmap(ID2D1Bitmap* bitmap, const D2D1_RECT_F* to, FLOAT opacity, D2D1_BITMAP_INTERPOLATION_MODE mode, const D2D1_RECT_F* from) override {
        FZ_TRACE();
        if (!bitmap) return;
        Stretched s;
        s.b = static_cast<Bitmap*>(bitmap);
        const D2D1_SIZE_F size = s.b->Size();
        s.to = to ? *to : D2D1_RECT_F{ 0, 0, size.width, size.height };
        const D2D1_RECT_F f = from ? *from : D2D1_RECT_F{ 0, 0, size.width, size.height };
        s.from = { f.left * s.b->dx / 96, f.top * s.b->dy / 96, f.right * s.b->dx / 96, f.bottom * s.b->dy / 96 };
        s.opacity = opacity;
        s.smooth = mode != D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR;
        if (s.to.right == s.to.left || s.to.bottom == s.to.top) return;
        Path* p = Rectangle(s.to);
        core.Lay(p->Flat(core.Whole(), 0.1), false, s);
        p->Release();
    }
    void STDMETHODCALLTYPE DrawText(const WCHAR* t, UINT n, IDWriteTextFormat* f, const D2D1_RECT_F* r, ID2D1Brush* b, D2D1_DRAW_TEXT_OPTIONS o, DWRITE_MEASURING_MODE) override {
        IDWriteFactory* w = NewWords();
        IDWriteTextLayout* l = nullptr;
        w->CreateTextLayout(t, n, f, r->right - r->left, r->bottom - r->top, &l);
        if (l) { DrawTextLayout({ r->left, r->top }, l, b, o); l->Release(); }
        w->Release();
    }
    void STDMETHODCALLTYPE DrawTextLayout(D2D1_POINT_2F at, IDWriteTextLayout* l, ID2D1Brush* b, D2D1_DRAW_TEXT_OPTIONS o) override {
        FZ_TRACE();
        const Paint* p = PaintOf(b);
        if (!l || !p) return;
        Lines shape = Letters(l);
        const Matrix m = Matrix{ 1, 0, 0, 1, at.x, at.y }.Then(core.Whole());
        for (Line& q : shape) for (Pt& x : q.p) x = m.Of(x);
        const bool cut = (o & D2D1_DRAW_TEXT_OPTIONS_CLIP) != 0;
        if (cut) core.Cutting({ at.x, at.y, at.x + l->GetMaxWidth(), at.y + l->GetMaxHeight() });
        core.Lay(shape, false, *p);
        if (cut) core.Uncut();
    }
    void STDMETHODCALLTYPE DrawGlyphRun(D2D1_POINT_2F, CONST DWRITE_GLYPH_RUN*, ID2D1Brush*, DWRITE_MEASURING_MODE) override {}
    void STDMETHODCALLTYPE SetTransform(const D2D1_MATRIX_3X2_F* m) override { core.view = Of(*m); }
    void STDMETHODCALLTYPE GetTransform(D2D1_MATRIX_3X2_F* m) const override { *m = To(core.view); }
    void STDMETHODCALLTYPE SetAntialiasMode(D2D1_ANTIALIAS_MODE) override {}
    D2D1_ANTIALIAS_MODE STDMETHODCALLTYPE GetAntialiasMode() const override { return D2D1_ANTIALIAS_MODE_PER_PRIMITIVE; }
    void STDMETHODCALLTYPE SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE) override {}
    D2D1_TEXT_ANTIALIAS_MODE STDMETHODCALLTYPE GetTextAntialiasMode() const override { return D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE; }
    void STDMETHODCALLTYPE SetTextRenderingParams(IDWriteRenderingParams*) override {}
    void STDMETHODCALLTYPE GetTextRenderingParams(IDWriteRenderingParams** p) const override { *p = nullptr; }
    void STDMETHODCALLTYPE SetTags(D2D1_TAG, D2D1_TAG) override {}
    void STDMETHODCALLTYPE GetTags(D2D1_TAG* a, D2D1_TAG* b) const override { if (a) *a = 0; if (b) *b = 0; }
    void STDMETHODCALLTYPE PushLayer(const D2D1_LAYER_PARAMETERS* p, ID2D1Layer*) override { core.Push(*p); }
    void STDMETHODCALLTYPE PopLayer() override { core.Pop(); }
    HRESULT STDMETHODCALLTYPE Flush(D2D1_TAG*, D2D1_TAG*) override { return S_OK; }
    void STDMETHODCALLTYPE SaveDrawingState(ID2D1DrawingStateBlock*) const override {}
    void STDMETHODCALLTYPE RestoreDrawingState(ID2D1DrawingStateBlock*) override {}
    void STDMETHODCALLTYPE PushAxisAlignedClip(const D2D1_RECT_F* r, D2D1_ANTIALIAS_MODE) override { core.Cutting(*r); }
    void STDMETHODCALLTYPE PopAxisAlignedClip() override { core.Uncut(); }
    void STDMETHODCALLTYPE Clear(const D2D1_COLOR_F* c) override { core.Empty(c ? Of(*c) : Tint{}); }
    void STDMETHODCALLTYPE BeginDraw() override { core.Forget(); }
    HRESULT STDMETHODCALLTYPE EndDraw(D2D1_TAG*, D2D1_TAG*) override { core.Forget(); return S_OK; }
    void STDMETHODCALLTYPE SetDpi(FLOAT x, FLOAT y) override { core.dx = x > 0 ? x : 96; core.dy = y > 0 ? y : 96; }
    void STDMETHODCALLTYPE GetDpi(FLOAT* x, FLOAT* y) const override { *x = core.dx; *y = core.dy; }
#ifdef WIDL_EXPLICIT_AGGREGATE_RETURNS
    D2D1_PIXEL_FORMAT* STDMETHODCALLTYPE GetPixelFormat(D2D1_PIXEL_FORMAT* f) const override { *f = { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED }; return f; }
    D2D1_SIZE_F* STDMETHODCALLTYPE GetSize(D2D1_SIZE_F* s) const override { *s = { core.px->w * 96 / core.dx, core.px->h * 96 / core.dy }; return s; }
    D2D1_SIZE_U* STDMETHODCALLTYPE GetPixelSize(D2D1_SIZE_U* s) const override { *s = { (UINT32)core.px->w, (UINT32)core.px->h }; return s; }
#else
    D2D1_PIXEL_FORMAT STDMETHODCALLTYPE GetPixelFormat() const override { return { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED }; }
    D2D1_SIZE_F STDMETHODCALLTYPE GetSize() const override { return { core.px->w * 96 / core.dx, core.px->h * 96 / core.dy }; }
    D2D1_SIZE_U STDMETHODCALLTYPE GetPixelSize() const override { return { (UINT32)core.px->w, (UINT32)core.px->h }; }
#endif
    UINT32 STDMETHODCALLTYPE GetMaximumBitmapSize() const override { return 16384; }
    BOOL STDMETHODCALLTYPE IsSupported(const D2D1_RENDER_TARGET_PROPERTIES*) const override { return TRUE; }

private:
    static Path* Rectangle(const D2D1_RECT_F& r) {
        Path* p = new Path;
        p->figures.push_back({ { r.left, r.top }, { { false, {}, {}, { r.right, r.top } }, { false, {}, {}, { r.right, r.bottom } }, { false, {}, {}, { r.left, r.bottom } } }, true, true });
        return p;
    }
    static Path* Round(const D2D1_ELLIPSE& e) { Path* p = new Path; Rounded(*p, { e.point.x - e.radiusX, e.point.y - e.radiusY, e.point.x + e.radiusX, e.point.y + e.radiusY }, e.radiusX, e.radiusY); return p; }
};

class OnBitmap final : public Target<ID2D1BitmapRenderTarget> {
public:
    HRESULT STDMETHODCALLTYPE GetBitmap(ID2D1Bitmap** out) override { auto* b = new Bitmap; b->px = core.px; b->dx = core.dx; b->dy = core.dy; *out = b; return S_OK; }
};
HRESULT NewBitmapTarget(const Core& like, const D2D1_SIZE_F* size, const D2D1_SIZE_U* pixels, ID2D1BitmapRenderTarget** out) {
    auto* t = new OnBitmap;
    t->core.dx = like.dx; t->core.dy = like.dy;
    if (pixels) {
        t->core.Size((int)pixels->width, (int)pixels->height);
        if (size && size->width > 0 && size->height > 0) { t->core.dx = pixels->width * 96 / size->width; t->core.dy = pixels->height * 96 / size->height; }
    } else if (size) t->core.Size((int)std::ceil(size->width * like.dx / 96), (int)std::ceil(size->height * like.dy / 96));
    else t->core.Size(like.px->w, like.px->h);
    *out = t;
    return S_OK;
}

class OnWic final : public Target<ID2D1RenderTarget> {
public:
    IWICBitmap* to = nullptr;
    ~OnWic() override { if (to) to->Release(); }
    HRESULT STDMETHODCALLTYPE EndDraw(D2D1_TAG*, D2D1_TAG*) override {
        FZ_TRACE();
        core.Forget();
        std::vector<BYTE> raw;
        core.Bytes(raw);
        WICRect r{ 0, 0, core.px->w, core.px->h };
        IWICBitmapLock* lock = nullptr;
        HRESULT hr = to->Lock(&r, WICBitmapLockWrite, &lock);
        if (FAILED(hr)) return hr;
        UINT stride = 0, size = 0;
        BYTE* d = nullptr;
        lock->GetStride(&stride);
        hr = lock->GetDataPointer(&size, &d);
        if (SUCCEEDED(hr)) for (int y = 0; y < core.px->h; ++y) std::memcpy(d + (size_t)stride * (size_t)y, &raw[(size_t)core.px->w * 4 * (size_t)y], (size_t)core.px->w * 4);
        lock->Release();
        return hr;
    }
};

class OnWindow final : public Target<ID2D1HwndRenderTarget> {
public:
    HWND w = nullptr;
    D2D1_WINDOW_STATE STDMETHODCALLTYPE CheckWindowState() override { return D2D1_WINDOW_STATE_NONE; }
    HRESULT STDMETHODCALLTYPE Resize(const D2D1_SIZE_U* s) override { core.Size((int)s->width, (int)s->height); return S_OK; }
    HWND STDMETHODCALLTYPE GetHwnd() const override { return w; }
    HRESULT STDMETHODCALLTYPE EndDraw(D2D1_TAG*, D2D1_TAG*) override {
        FZ_TRACE();
        core.Forget();
        static std::vector<BYTE> raw;
        core.Bytes(raw);
        BITMAPINFO i{};
        i.bmiHeader.biSize = sizeof i.bmiHeader;
        i.bmiHeader.biWidth = core.px->w; i.bmiHeader.biHeight = -core.px->h;
        i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = 32;
        if (HDC dc = GetDC(w)) {
            SetDIBitsToDevice(dc, 0, 0, (DWORD)core.px->w, (DWORD)core.px->h, 0, 0, 0, (UINT)core.px->h, raw.data(), &i, DIB_RGB_COLORS);
            ReleaseDC(w, dc);
        }
        return S_OK;
    }
};

class Drawing final : public Com<ID2D1Factory> {
public:
    ~Drawing() override { if (g_factory == this) g_factory = nullptr; }
    HRESULT STDMETHODCALLTYPE ReloadSystemMetrics() override { return S_OK; }
    void STDMETHODCALLTYPE GetDesktopDpi(FLOAT* x, FLOAT* y) override {
        HDC dc = GetDC(nullptr);
        *x = (float)GetDeviceCaps(dc, LOGPIXELSX); *y = (float)GetDeviceCaps(dc, LOGPIXELSY);
        ReleaseDC(nullptr, dc);
    }
    HRESULT STDMETHODCALLTYPE CreateRectangleGeometry(const D2D1_RECT_F*, ID2D1RectangleGeometry**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateRoundedRectangleGeometry(const D2D1_ROUNDED_RECT*, ID2D1RoundedRectangleGeometry**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateEllipseGeometry(const D2D1_ELLIPSE*, ID2D1EllipseGeometry**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateGeometryGroup(D2D1_FILL_MODE, ID2D1Geometry**, UINT, ID2D1GeometryGroup**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateTransformedGeometry(ID2D1Geometry*, const D2D1_MATRIX_3X2_F*, ID2D1TransformedGeometry**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreatePathGeometry(ID2D1PathGeometry** out) override { *out = new Path; return S_OK; }
    HRESULT STDMETHODCALLTYPE CreateStrokeStyle(const D2D1_STROKE_STYLE_PROPERTIES* p, const FLOAT* d, UINT n, ID2D1StrokeStyle** out) override {
        auto* s = new Style;
        s->p = *p;
        if (p->dashStyle == D2D1_DASH_STYLE_CUSTOM) s->dashes.assign(d, d + n);
        else if (p->dashStyle == D2D1_DASH_STYLE_DASH) s->dashes = { 2, 2 };
        else if (p->dashStyle == D2D1_DASH_STYLE_DOT) s->dashes = { 0, 2 };
        else if (p->dashStyle == D2D1_DASH_STYLE_DASH_DOT) s->dashes = { 2, 2, 0, 2 };
        else if (p->dashStyle == D2D1_DASH_STYLE_DASH_DOT_DOT) s->dashes = { 2, 2, 0, 2, 0, 2 };
        *out = s;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateDrawingStateBlock(const D2D1_DRAWING_STATE_DESCRIPTION*, IDWriteRenderingParams*, ID2D1DrawingStateBlock**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateWicBitmapRenderTarget(IWICBitmap* b, const D2D1_RENDER_TARGET_PROPERTIES* p, ID2D1RenderTarget** out) override {
        UINT x = 0, y = 0;
        if (!b || FAILED(b->GetSize(&x, &y))) return E_INVALIDARG;
        auto* t = new OnWic;
        t->to = b;
        b->AddRef();
        t->core.Size((int)x, (int)y);
        if (p) t->SetDpi(p->dpiX, p->dpiY);
        *out = t;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateHwndRenderTarget(const D2D1_RENDER_TARGET_PROPERTIES* p, const D2D1_HWND_RENDER_TARGET_PROPERTIES* h, ID2D1HwndRenderTarget** out) override {
        auto* t = new OnWindow;
        t->w = h->hwnd;
        t->core.Size((int)h->pixelSize.width, (int)h->pixelSize.height);
        if (p && p->dpiX > 0) t->SetDpi(p->dpiX, p->dpiY); else { float x, y; GetDesktopDpi(&x, &y); t->SetDpi(x, y); }
        *out = t;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateDxgiSurfaceRenderTarget(IDXGISurface*, const D2D1_RENDER_TARGET_PROPERTIES*, ID2D1RenderTarget**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE CreateDCRenderTarget(const D2D1_RENDER_TARGET_PROPERTIES*, ID2D1DCRenderTarget**) override { return E_NOTIMPL; }
};
} // namespace

ID2D1Factory* NewDrawing() { FZ_TRACE(); return g_factory = new Drawing; }
bool Mine(ID2D1RenderTarget* rt) { return Targets().count(rt) != 0; }
D2D1_PRIMITIVE_BLEND Blend(ID2D1RenderTarget* rt, D2D1_PRIMITIVE_BLEND mode) {
    FZ_TRACE();
    HasCore* h = Mine(rt) ? dynamic_cast<HasCore*>(rt) : nullptr;
    if (!h) return D2D1_PRIMITIVE_BLEND_SOURCE_OVER;
    const D2D1_PRIMITIVE_BLEND was = h->core.blend;
    h->core.blend = mode;
    return was;
}

} // namespace fz::old
