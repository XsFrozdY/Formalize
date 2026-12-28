#include "Doc/Shape.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>

namespace fz {

const char* PointTypeName(PointType t) {
    FZ_TRACE();
    switch (t) {
    case PointType::Corner: return "corner";
    case PointType::Smooth: return "smooth";
    case PointType::OneHandle: return "one-handle";
    case PointType::ExclusiveCurve: return "exclusive curve";
    case PointType::NonExclusiveCurve: return "non-exclusive curve";
    }
    return "corner";
}

PointType NextPointType(PointType t) { return (PointType)(((int)t + 1) % 5); }

Vec2 CubicAt(Vec2 a, Vec2 b, Vec2 c, Vec2 d, double t) {
    FZ_TRACE();
    double u = 1 - t;
    return a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t);
}

int Shape::SegmentCount() const {
    FZ_TRACE();
    int n = (int)points.size();
    if (n < 2) return 0;
    return closed ? n : n - 1;
}

void SegmentControls(const Shape& s, int seg, Vec2& a, Vec2& b, Vec2& c, Vec2& d) {
    FZ_TRACE();
    int n = (int)s.points.size();
    const PathPoint& p0 = s.points[(size_t)(seg % n)];
    const PathPoint& p1 = s.points[(size_t)((seg + 1) % n)];
    a = p0.p;
    b = p0.p + p0.out;
    c = p1.p + p1.in;
    d = p1.p;
}

Vec2 Shape::SegmentPoint(int seg, double t) const {
    FZ_TRACE();
    if (SegmentCount() == 0) return points.empty() ? Vec2{} : points[0].p;
    seg = std::clamp(seg, 0, SegmentCount() - 1);
    Vec2 a, b, c, d;
    SegmentControls(*this, seg, a, b, c, d);
    return CubicAt(a, b, c, d, t);
}

std::vector<Vec2> Shape::Flatten(double tol) const {
    FZ_TRACE();
    std::vector<Vec2> out;
    if (points.empty()) return out;
    out.push_back(points[0].p);
    for (int s = 0; s < SegmentCount(); ++s) {
        Vec2 a, b, c, d;
        SegmentControls(*this, s, a, b, c, d);
        bool straight = (b == a) && (c == d);
        if (straight) { out.push_back(d); continue; }
        double len = Dist(a, b) + Dist(b, c) + Dist(c, d);
        int steps = std::clamp((int)std::ceil(len / std::max(tol * 4, 0.5)), 4, 256);
        for (int i = 1; i <= steps; ++i) out.push_back(CubicAt(a, b, c, d, (double)i / steps));
    }
    if (closed && out.size() > 1 && Dist(out.front(), out.back()) < 1e-9) out.pop_back();
    return out;
}

void Shape::EnsureIds() {
    int top = 0;
    std::vector<int> seen;
    seen.reserve(points.size());
    for (auto& p : points) top = std::max(top, p.id);
    for (auto& p : points) {
        if (p.id <= 0 || std::find(seen.begin(), seen.end(), p.id) != seen.end()) p.id = ++top;
        seen.push_back(p.id);
    }
}

int Shape::IndexOf(int pointId) const {
    for (size_t i = 0; i < points.size(); ++i) if (points[i].id == pointId) return (int)i;
    return -1;
}

Rect Shape::Bounds() const {
    FZ_TRACE();
    if (points.empty()) return {};
    bool bent = false;
    for (const PathPoint& p : points) if (p.in.x != 0 || p.in.y != 0 || p.out.x != 0 || p.out.y != 0) { bent = true; break; }
    if (!bent) {   // straight lines only: its points
        Rect r = Rect::FromPoint(points[0].p);
        for (auto& p : points) r.Add(p.p);
        return r;
    }
    // Asked for over and over for every picture: kept by the points themselves, so it can't go stale.
    uint64_t key = closed ? 0x9E3779B97F4A7C15ull : 0xC2B2AE3D27D4EB4Full;
    for (const PathPoint& p : points)
        for (const double v : { p.p.x, p.p.y, p.in.x, p.in.y, p.out.x, p.out.y }) { uint64_t u; std::memcpy(&u, &v, 8); key = (key ^ u) * 0xff51afd7ed558ccdull; key ^= key >> 32; }
    thread_local std::unordered_map<uint64_t, Rect> known;
    if (const auto it = known.find(key); it != known.end()) return it->second;
    std::vector<Vec2> f = Flatten(1.0);
    Rect r = Rect::FromPoint(f[0]);
    for (auto& p : f) r.Add(p);
    if (known.size() > 20000) known.clear();
    known[key] = r;
    return r;
}

void Shape::Translate(Vec2 d) {
    FZ_TRACE();
    for (auto& p : points) p.p += d;
    for (auto& p : barPath) p += d;
}

void Shape::Transform(const Rect& from, const Rect& to) {
    FZ_TRACE();
    double sx = from.W() > 1e-9 ? to.W() / from.W() : 1;
    double sy = from.H() > 1e-9 ? to.H() / from.H() : 1;
    auto map = [&](Vec2 p) { return Vec2{ to.l + (p.x - from.l) * sx, to.t + (p.y - from.t) * sy }; };
    for (auto& p : points) {
        p.p = map(p.p);
        p.in = { p.in.x * sx, p.in.y * sy };
        p.out = { p.out.x * sx, p.out.y * sy };
    }
    for (auto& p : barPath) p = map(p);
}

void Shape::RotateAround(Vec2 c, double rad) {
    FZ_TRACE();
    for (auto& p : points) {
        p.p = Rotate(p.p, c, rad);
        p.in = Rotate(p.in, {}, rad);
        p.out = Rotate(p.out, {}, rad);
    }
    for (auto& p : barPath) p = Rotate(p, c, rad);
}

static Json VecJson(Vec2 v) { Json a = Json::Array(); a.Push(v.x); a.Push(v.y); return a; }
static Vec2 JsonVec(const Json& j) { return { j[0].AsNumber(), j[1].AsNumber() }; }

Json Shape::ToJson() const {
    FZ_TRACE();
    Json j = Json::Object();
    Json pts = Json::Array();
    // Point numbers are only written when they aren't simply 1, 2, 3, ...
    bool ids = false;
    for (size_t i = 0; i < points.size(); ++i) if (points[i].id > 0 && points[i].id != (int)i + 1) ids = true;
    for (auto& p : points) {
        Json o = Json::Object();
        o.Set("p", VecJson(p.p));
        if (!p.in.IsZero()) o.Set("in", VecJson(p.in));
        if (!p.out.IsZero()) o.Set("out", VecJson(p.out));
        if (p.type != PointType::Corner) o.Set("type", (int)p.type);
        if (ids && p.id > 0) o.Set("id", p.id);
        pts.Push(o);
    }
    j.Set("points", pts);
    j.Set("closed", closed);
    j.Set("fillOn", fillOn);
    j.Set("fill", fill.ToHex(fill.a < 1));
    if (gradient.type != GradientType::None) {
        Json g = Json::Object();
        g.Set("type", gradient.type == GradientType::Linear ? "linear" : "radial");
        g.Set("from", VecJson(gradient.from));
        g.Set("to", VecJson(gradient.to));
        Json st = Json::Array();
        for (auto& s : gradient.stops) {
            Json o = Json::Object();
            o.Set("offset", s.offset);
            o.Set("color", s.color.ToHex());
            o.Set("opacity", s.opacity);
            st.Push(o);
        }
        g.Set("stops", st);
        j.Set("gradient", g);
    }
    j.Set("strokeOn", strokeOn);
    j.Set("stroke", stroke.ToHex(stroke.a < 1));
    j.Set("strokeWidth", strokeWidth);
    const char* caps[] = { "rounded", "flat", "squared", "pointed" };
    j.Set("cap", caps[(int)cap]);
    if (pathStart.Valid() && pathEnd.Valid()) {
        Json path = Json::Object();
        Json s = Json::Array(); s.Push(pathStart.segment); s.Push(pathStart.t);
        Json e = Json::Array(); e.Push(pathEnd.segment); e.Push(pathEnd.t);
        path.Set("start", s);
        path.Set("end", e);
        Json line = Json::Array();
        for (auto& p : barPath) line.Push(VecJson(p));
        path.Set("line", line);
        j.Set("barPath", path);
    }
    return j;
}

Shape Shape::FromJson(const Json& j) {
    FZ_TRACE();
    Shape s;
    for (auto& o : j.Get("points").Items()) {
        PathPoint p;
        p.p = JsonVec(o.Get("p"));
        if (o.Has("in")) p.in = JsonVec(o.Get("in"));
        if (o.Has("out")) p.out = JsonVec(o.Get("out"));
        p.type = (PointType)std::clamp(o.Get("type").AsInt(0), 0, 4);
        p.id = o.Has("id") ? std::clamp(o.Get("id").AsInt(0), 0, 1000000) : (int)s.points.size() + 1;
        s.points.push_back(p);
    }
    s.EnsureIds();
    s.closed = j.Get("closed").AsBool(false);
    s.fillOn = j.Get("fillOn").AsBool(true);
    s.fill = Color::Hex(j.Get("fill").Str(), s.fill);
    const Json& g = j.Get("gradient");
    if (g.IsObject()) {
        s.gradient.type = g.Get("type").Str() == "radial" ? GradientType::Radial : GradientType::Linear;
        if (g.Has("from")) s.gradient.from = JsonVec(g.Get("from"));
        if (g.Has("to")) s.gradient.to = JsonVec(g.Get("to"));
        for (auto& o : g.Get("stops").Items())
            s.gradient.stops.push_back({ o.Get("offset").AsNumber(), Color::Hex(o.Get("color").Str()), o.Get("opacity").AsNumber(1) });
    }
    s.strokeOn = j.Get("strokeOn").AsBool(true);
    s.stroke = Color::Hex(j.Get("stroke").Str(), s.stroke);
    s.strokeWidth = j.Get("strokeWidth").AsNumber(2);
    std::string cap = j.Get("cap").Str("rounded");
    s.cap = cap == "flat" ? LineCap::Flat : cap == "squared" ? LineCap::Squared : cap == "pointed" ? LineCap::Pointed : LineCap::Rounded;
    const Json& bp = j.Get("barPath");
    if (bp.IsObject()) {
        s.pathStart = { bp.Get("start")[0].AsInt(-1), bp.Get("start")[1].AsNumber() };
        s.pathEnd = { bp.Get("end")[0].AsInt(-1), bp.Get("end")[1].AsNumber() };
        for (auto& p : bp.Get("line").Items()) s.barPath.push_back(JsonVec(p));
    }
    return s;
}

} // namespace fz
