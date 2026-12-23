#include "Doc/ShapeGen.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace fz::shapegen {

namespace {
const double kK = 0.5522847498;   // cubic circle constant

void Clear(Shape& s, bool closed) {
    FZ_TRACE();
    s.points.clear();
    s.closed = closed;
    s.pathStart = {};
    s.pathEnd = {};
    s.barPath.clear();
}
void Corner(Shape& s, Vec2 p) { PathPoint q; q.p = p; s.points.push_back(q); }
void Smooth(Shape& s, Vec2 p, Vec2 in, Vec2 out) {
    FZ_TRACE();
    PathPoint q; q.p = p; q.in = in; q.out = out; q.type = PointType::Smooth; s.points.push_back(q);
}
// An ellipse made of four smooth points.
void Ellipse(Shape& s, const Rect& b) {
    FZ_TRACE();
    Vec2 c = b.Center();
    double rx = b.W() / 2, ry = b.H() / 2;
    Smooth(s, { c.x, b.t }, { -rx * kK, 0 }, { rx * kK, 0 });
    Smooth(s, { b.r, c.y }, { 0, -ry * kK }, { 0, ry * kK });
    Smooth(s, { c.x, b.b }, { rx * kK, 0 }, { -rx * kK, 0 });
    Smooth(s, { b.l, c.y }, { 0, ry * kK }, { 0, -ry * kK });
}
// A rectangle whose corners are quarter-ellipses of radius r (per corner; 0 = sharp).
void RoundRect(Shape& s, const Rect& b, double tl, double tr, double br, double bl, double k = kK) {
    FZ_TRACE();
    double m = std::min(b.W(), b.H()) / 2;
    tl = std::clamp(tl, 0.0, m); tr = std::clamp(tr, 0.0, m); br = std::clamp(br, 0.0, m); bl = std::clamp(bl, 0.0, m);
    auto arc = [&](Vec2 a, Vec2 aOut, Vec2 z, Vec2 zIn) {
        PathPoint p; p.p = a; p.out = aOut; p.type = PointType::OneHandle; s.points.push_back(p);
        PathPoint q; q.p = z; q.in = zIn; q.type = PointType::OneHandle; s.points.push_back(q);
    };
    if (tr > 0) arc({ b.r - tr, b.t }, { tr * k, 0 }, { b.r, b.t + tr }, { 0, -tr * k }); else Corner(s, { b.r, b.t });
    if (br > 0) arc({ b.r, b.b - br }, { 0, br * k }, { b.r - br, b.b }, { br * k, 0 }); else Corner(s, { b.r, b.b });
    if (bl > 0) arc({ b.l + bl, b.b }, { -bl * k, 0 }, { b.l, b.b - bl }, { 0, bl * k }); else Corner(s, { b.l, b.b });
    if (tl > 0) arc({ b.l, b.t + tl }, { 0, -tl * k }, { b.l + tl, b.t }, { -tl * k, 0 }); else Corner(s, { b.l, b.t });
    // Remove doubled points where a side has zero length.
    for (size_t i = 0; i + 1 < s.points.size();) {
        if (Dist(s.points[i].p, s.points[i + 1].p) < 1e-9) {
            s.points[i].out = s.points[i + 1].out;
            s.points.erase(s.points.begin() + (long)i + 1);
        } else ++i;
    }
}
// Points on an ellipse arc, as smooth cubic segments of at most 90 degrees.
void Arc(Shape& s, Vec2 c, double rx, double ry, double a0, double a1, bool startCorner, bool endCorner) {
    FZ_TRACE();
    int n = std::max(1, (int)std::ceil(std::fabs(a1 - a0) / (kPi / 2) - 1e-9));
    double step = (a1 - a0) / n;
    double h = 4.0 / 3.0 * std::tan(step / 4);
    for (int i = 0; i <= n; ++i) {
        double a = a0 + step * i;
        Vec2 p{ c.x + rx * std::cos(a), c.y + ry * std::sin(a) };
        Vec2 tan{ -rx * std::sin(a) * h, ry * std::cos(a) * h };
        PathPoint q; q.p = p;
        q.in = i == 0 ? Vec2{} : -tan;
        q.out = i == n ? Vec2{} : tan;
        q.type = (i == 0 && startCorner) || (i == n && endCorner) ? PointType::OneHandle : PointType::Smooth;
        s.points.push_back(q);
    }
}
} // namespace

const std::vector<Kind>& Kinds() {
    FZ_TRACE();
    static const std::vector<Kind> k = {
        { "square", L"Square" }, { "rectangle", L"Rectangle" }, { "rounded", L"Rounded rectangle" },
        { "squircle", L"Squircle" }, { "recle", L"Recle (rectangle squircle)" }, { "oval", L"Oval" }, { "circle", L"Circle" },
        { "star", L"Star" }, { "cs.dr", L"Circle-square (down right)" }, { "cs.dl", L"Circle-square (down left)" },
        { "cs.ul", L"Circle-square (up left)" }, { "cs.ur", L"Circle-square (up right)" },
        { "parallelogram", L"Parallelogram" }, { "chevron", L"Chevron" }, { "gon", L"*gon (any number of sides)" },
        { "arcband", L"Arc band" }, { "ring", L"Ring (C shape)" }, { "line", L"Line" }, { "curve", L"Curved line" },
    };
    return k;
}

bool IsLineKind(const std::string& k) { return k == "line" || k == "curve"; }

Rect PickBox(const std::string& kind, const Rect& box) {
    FZ_TRACE();
    Rect b = box;
    double w = b.W(), h = b.H();
    const Vec2 c = b.Center();
    if (w < 1 && h < 1) { w = 160; h = 96; }
    if (kind == "line") return { c.x - std::max(w, 1.0) / 2, b.t, c.x + std::max(w, 1.0) / 2, b.b };
    // a line's box has no height (or no width): a shape needs one
    if (h < w * 0.04) h = w * (kind == "curve" ? 0.3 : 0.6);
    if (w < h * 0.04) w = kind == "curve" ? h / 0.3 : h / 0.6;
    const bool square = kind == "square" || kind == "circle" || kind == "squircle";
    const bool wide = kind == "rectangle" || kind == "recle" || kind == "oval" || kind == "rounded";
    if (square) w = h = std::min(w, h);
    else if (wide && w / h > 0.9 && w / h < 1.1) w = h / 0.6;   // a rectangle, not a square; an oval, not a circle
    return { c.x - w / 2, c.y - h / 2, c.x + w / 2, c.y + h / 2 };
}

bool Make(Shape& s, const std::string& kind, const Rect& box, const Params& p) {
    FZ_TRACE();
    std::vector<int> ids;   // the points keep their IDs, so their keyframes stay with them
    for (auto& q : s.points) ids.push_back(q.id);
    struct KeepIds {
        Shape& s; std::vector<int>& ids;
        ~KeepIds() { for (size_t i = 0; i < s.points.size(); ++i) s.points[i].id = i < ids.size() ? ids[i] : 0; s.EnsureIds(); }
    } keep{ s, ids };
    Rect b = box;
    if (b.W() < 1) b.r = b.l + 1;
    if (b.H() < 1) b.b = b.t + 1;
    Vec2 c = b.Center();
    double m = std::min(b.W(), b.H());
    if (kind == "square") { b.r = b.l + m; b.b = b.t + m; Clear(s, true); RoundRect(s, b, 0, 0, 0, 0); }
    else if (kind == "rectangle") { Clear(s, true); RoundRect(s, b, 0, 0, 0, 0); }
    else if (kind == "rounded") { Clear(s, true); RoundRect(s, b, p.radius, p.radius, p.radius, p.radius); }
    else if (kind == "squircle") { Clear(s, true); double r = m * 0.42; RoundRect(s, b, r, r, r, r, 0.9); }
    else if (kind == "recle") { Clear(s, true); double r = m * 0.42; RoundRect(s, b, r, r, r, r, 0.9); }   // a squircle's corners on a rectangle
    else if (kind == "oval") { Clear(s, true); Ellipse(s, b); }
    else if (kind == "circle") { Clear(s, true); Ellipse(s, { c.x - m / 2, c.y - m / 2, c.x + m / 2, c.y + m / 2 }); }
    else if (kind == "star") {
        Clear(s, true);
        int n = std::clamp(p.points, 3, 100);
        double in = std::clamp(p.inner, 0.1, 0.95);
        for (int i = 0; i < n * 2; ++i) {
            double a = -kPi / 2 + i * kPi / n;
            double f = i % 2 ? in : 1.0;
            Corner(s, { c.x + std::cos(a) * b.W() / 2 * f, c.y + std::sin(a) * b.H() / 2 * f });
        }
    }
    else if (kind.rfind("cs.", 0) == 0) {
        // Round on three corners, square on the named one.
        Clear(s, true);
        double r = m / 2;
        std::string d = kind.substr(3);
        RoundRect(s, b, d == "ul" ? 0 : r, d == "ur" ? 0 : r, d == "dr" ? 0 : r, d == "dl" ? 0 : r);
    }
    else if (kind == "parallelogram") {
        Clear(s, true);
        double k = b.W() * std::clamp(p.slant, 0.0, 0.9);
        Corner(s, { b.l + k, b.t }); Corner(s, { b.r, b.t }); Corner(s, { b.r - k, b.b }); Corner(s, { b.l, b.b });
    }
    else if (kind == "chevron") {
        Clear(s, true);
        double k = b.W() * std::clamp(p.slant, 0.0, 0.9);
        Corner(s, { b.l, b.t }); Corner(s, { b.r - k, b.t }); Corner(s, { b.r, c.y });
        Corner(s, { b.r - k, b.b }); Corner(s, { b.l, b.b }); Corner(s, { b.l + k, c.y });
    }
    else if (kind == "gon" || kind == "hexagon") {   // ("hexagon": files made before *gon)
        Clear(s, true);
        const int n = kind == "hexagon" ? 6 : std::clamp(p.sides, 3, 100);
        // odd counts stand on a side with a tip up; 4 is a diamond; 8, 12, ... stand on a flat side
        const double a0 = n % 2 ? -kPi / 2 : n % 4 == 0 && n > 4 ? kPi / n : 0;
        for (int i = 0; i < n; ++i) {
            double a = a0 + i * 2 * kPi / n;
            Corner(s, { c.x + std::cos(a) * b.W() / 2, c.y + std::sin(a) * b.H() / 2 });
        }
    }
    else if (kind == "arcband" || kind == "ring") {
        Clear(s, true);
        double sweep = std::clamp(kind == "ring" ? p.sweep : std::min(p.sweep, 180.0), 10.0, 359.0) * kPi / 180;
        double a0 = -kPi / 2 - sweep / 2 + (kind == "ring" ? kPi / 2 : 0), a1 = a0 + sweep;
        double rx = b.W() / 2, ry = b.H() / 2;
        double t = std::clamp(p.thickness, 0.05, 0.95);
        Arc(s, c, rx, ry, a0, a1, true, true);
        Arc(s, c, rx * (1 - t), ry * (1 - t), a1, a0, true, true);
    }
    else if (kind == "line") { Clear(s, false); Corner(s, { b.l, c.y }); Corner(s, { b.r, c.y }); }
    else if (kind == "curve") {
        Clear(s, false);
        // An arc from end to end: its top touches the box's other side (a cubic peaks at 3/4 of its handles).
        const bool down = p.bend < 0;
        const double w = b.W(), h = std::fabs(p.bend) < 1e8 ? w * std::fabs(p.bend) / 100 : box.H();
        const double y = down ? b.t : b.b, up = (down ? 1 : -1) * h * 4 / 3, in = w / 3 * (1 - std::min(1.0, 2 * h / w));
        PathPoint a; a.p = { b.l, y }; a.out = { in, up }; a.type = PointType::OneHandle;
        PathPoint z; z.p = { b.r, y }; z.in = { -in, up }; z.type = PointType::OneHandle;
        s.points = { a, z };
    }
    else return false;
    // Keep the box: shapes made on an ellipse inside it (star tips, hexagon, arc band, C shape) are
    // stretched to fill it exactly, so a new parameter never makes the Component smaller.
    if (kind == "star" || kind == "gon" || kind == "hexagon" || kind == "arcband" || kind == "ring") {
        Rect got = s.Bounds();
        if (got.W() > 1e-6 && got.H() > 1e-6) s.Transform(got, b);
    }
    return true;
}

void CopyOutline(const Shape& from, Shape& to, CopyMode mode) {
    FZ_TRACE();
    Rect tb = to.Bounds();
    Rect fb = from.Bounds();
    std::vector<PathPoint> pts = from.points;
    auto flipX = [&](PathPoint& q) { q.p.x = fb.l + fb.r - q.p.x; q.in.x = -q.in.x; q.out.x = -q.out.x; };
    auto flipY = [&](PathPoint& q) { q.p.y = fb.t + fb.b - q.p.y; q.in.y = -q.in.y; q.out.y = -q.out.y; };
    for (auto& q : pts) {
        if (mode == CopyMode::Mirrored || mode == CopyMode::TurnedAround) flipX(q);
        if (mode == CopyMode::UpsideDown || mode == CopyMode::TurnedAround) flipY(q);
    }
    // A single flip reverses the winding; keep the direction the outline runs in.
    if (mode == CopyMode::Mirrored || mode == CopyMode::UpsideDown) {
        std::reverse(pts.begin(), pts.end());
        for (auto& q : pts) std::swap(q.in, q.out);
    }
    Vec2 d{ tb.Empty() ? 0 : tb.l - fb.l, tb.Empty() ? 0 : tb.t - fb.t };
    for (auto& q : pts) q.p += d;
    to.points = std::move(pts);
    to.closed = from.closed;
    to.pathStart = {};
    to.pathEnd = {};
    to.barPath.clear();
}

void MakeWave(Shape& s, const Rect& b, const Wave& w) {
    FZ_TRACE();
    Clear(s, false);
    std::mt19937 rng((unsigned)w.seed);
    std::uniform_real_distribution<double> jit(-1, 1);
    double wl = std::max(4.0, w.wavelength);
    double half = wl / 2 + std::max(0.0, w.spacing);
    double cy = b.Center().y;
    int n = std::max(2, (int)std::ceil(b.W() / half) + 1);
    for (int i = 0; i < n; ++i) {
        double x = std::min(b.l + i * half, b.r);
        double amp = w.amplitude * (w.seed ? 1 + 0.35 * jit(rng) : 1);
        double y = cy + ((i + (int)std::floor(w.phase)) % 2 ? amp : -amp);
        x += w.skew * (y - cy) * 0.5;
        PathPoint q; q.p = { x, y };
        if (w.curved) { double h = half * 0.38; q.in = { -h, 0 }; q.out = { h, 0 }; q.type = PointType::Smooth; }
        s.points.push_back(q);
    }
    if (w.curved && !s.points.empty()) { s.points.front().in = {}; s.points.back().out = {}; }
}

void SplineThrough(Shape& s, const std::vector<Vec2>& pts, bool closed) {
    FZ_TRACE();
    Clear(s, closed);
    size_t n = pts.size();
    for (size_t i = 0; i < n; ++i) {
        Vec2 prev = i > 0 ? pts[i - 1] : (closed ? pts[n - 1] : pts[i]);
        Vec2 next = i + 1 < n ? pts[i + 1] : (closed ? pts[0] : pts[i]);
        Vec2 tan = (next - prev) / 6.0;   // Catmull-Rom to Bezier
        PathPoint q; q.p = pts[i]; q.in = -tan; q.out = tan; q.type = PointType::Smooth;
        if (!closed && (i == 0 || i + 1 == n)) q.type = PointType::OneHandle;
        if (!closed && i == 0) q.in = {};
        if (!closed && i + 1 == n) q.out = {};
        s.points.push_back(q);
    }
}

} // namespace fz::shapegen
