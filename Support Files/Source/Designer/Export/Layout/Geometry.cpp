// The addon export: geometry for bars that fill along their Pathing line.
//
// A bar's region (its closed shape) is cut into slices across the Pathing line,
// at equal steps of arc length. Each slice holds the part of the region whose
// nearest point on the line lies inside the slice's stretch of the line (the cut
// is square to the line, as the designer's preview draws it):
//   - inside a straight piece of the line, a cut is the line square to it;
//   - at a corner of the line, the cut is the corner's bisector, so the pieces
//     on either side of a corner meet without gaps or overlaps;
//   - before the first point and after the last point the slices reach out, so
//     the round or slanted ends of the region are covered too.
// Each slice is the region clipped by four half-planes (two cuts and two sides
// a little wider than the bar), so the clipping is plain Sutherland-Hodgman.
// The addon shows slices 1..k-1 fully and reveals slice k part-way.

#include "Model.h"
#include "Core/Trace.h"

#include <algorithm>
#include <cmath>

namespace sx {

namespace {

double Dist(Pt a, Pt b) { return std::hypot(a.x - b.x, a.y - b.y); }

Pt Cubic(Pt p0, Pt p1, Pt p2, Pt p3, double t) {
    FZ_TRACE();
    double u = 1 - t;
    double a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
    return {a * p0.x + b * p1.x + c * p2.x + d * p3.x, a * p0.y + b * p1.y + c * p2.y + d * p3.y};
}

void AddSegment(Poly& out, const Node& a, const Node& b) {
    FZ_TRACE();
    bool straight = a.outX == a.x && a.outY == a.y && b.inX == b.x && b.inY == b.y;
    Pt p0{a.x, a.y}, p1{a.outX, a.outY}, p2{b.inX, b.inY}, p3{b.x, b.y};
    if (straight) {
        out.push_back(p3);
        return;
    }
    double len = Dist(p0, p1) + Dist(p1, p2) + Dist(p2, p3);
    int steps = std::max(4, std::min(64, static_cast<int>(std::ceil(len / 3.0))));
    for (int i = 1; i <= steps; ++i) out.push_back(Cubic(p0, p1, p2, p3, double(i) / steps));
}

double PointSegDist(Pt p, Pt a, Pt b) {
    FZ_TRACE();
    double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    double t = l2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2 : 0;
    t = std::max(0.0, std::min(1.0, t));
    return Dist(p, {a.x + dx * t, a.y + dy * t});
}

void Simplify(const Poly& in, size_t i0, size_t i1, double tol, std::vector<bool>& keep) {
    FZ_TRACE();
    if (i1 <= i0 + 1) return;
    double best = -1;
    size_t at = i0;
    for (size_t i = i0 + 1; i < i1; ++i) {
        double d = PointSegDist(in[i], in[i0], in[i1]);
        if (d > best) { best = d; at = i; }
    }
    if (best > tol) {
        keep[at] = true;
        Simplify(in, i0, at, tol, keep);
        Simplify(in, at, i1, tol, keep);
    }
}

struct Half {
    double nx, ny, c;   // keep nx*x + ny*y <= c
};

}  // namespace

Poly Flatten(const Shape& s, bool& closed) {
    FZ_TRACE();
    Poly out;
    closed = s.closed;
    if (s.nodes.empty()) return out;
    out.push_back({s.nodes[0].x, s.nodes[0].y});
    for (size_t i = 1; i < s.nodes.size(); ++i) AddSegment(out, s.nodes[i - 1], s.nodes[i]);
    if (closed && s.nodes.size() > 2) {
        AddSegment(out, s.nodes.back(), s.nodes.front());
        if (out.size() > 1 && Dist(out.front(), out.back()) < 1e-9) out.pop_back();
    }
    return out;
}

double PolyArea(const Poly& p) {
    FZ_TRACE();
    double a = 0;
    for (size_t i = 0, n = p.size(); i < n; ++i) {
        const Pt& u = p[i];
        const Pt& v = p[(i + 1) % n];
        a += u.x * v.y - v.x * u.y;
    }
    return a / 2;
}

Poly ClipHalfPlane(const Poly& p, double nx, double ny, double c, bool closed) {
    FZ_TRACE();
    Poly out;
    size_t n = p.size();
    if (n == 0) return out;
    auto inside = [&](const Pt& q) { return nx * q.x + ny * q.y <= c; };
    auto cross = [&](const Pt& a, const Pt& b) {
        double da = nx * a.x + ny * a.y - c, db = nx * b.x + ny * b.y - c;
        double t = da / (da - db);
        return Pt{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
    };
    size_t edges = closed ? n : n - 1;
    if (!closed && inside(p[0])) out.push_back(p[0]);
    for (size_t i = 0; i < edges; ++i) {
        const Pt& a = p[i];
        const Pt& b = p[(i + 1) % n];
        bool ia = inside(a), ib = inside(b);
        if (ia && ib) {
            out.push_back(b);
        } else if (ia && !ib) {
            out.push_back(cross(a, b));
        } else if (!ia && ib) {
            out.push_back(cross(a, b));
            out.push_back(b);
        }
    }
    return out;
}

namespace {
// Signed angle (radians) from a to b, both unit vectors.
double AngleBetween(const Pt& a, const Pt& b) { return std::atan2(a.x * b.y - a.y * b.x, a.x * b.x + a.y * b.y); }
Pt Rotated(const Pt& v, double rad) {
    const double c = std::cos(rad), s = std::sin(rad);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}

// Everything a bar's slices are cut from: its centre line (the Pathing line) and its regions.
// The front of the fill is a cut across the shape that turns with the line's direction of travel;
// its lean starts at the start edge's angle and blends, as it travels, into the end edge's angle
// (a left-leaning start and a right-leaning end lean left, then stand straight in the middle, then
// lean right), so it never flips side on the way.
struct Slicer {
    Poly path;
    std::vector<double> at;
    std::vector<Pt> dir;
    size_t segs = 0;
    double length = 0, W = 0, regionArea = 0;
    double lean0 = 0, lean1 = 0;   // radians, from straight across
    double run0 = 0, run1 = 0;     // the straight runs at the start and the end (their lengths)
    std::vector<Poly> polys;

    bool Setup(const std::vector<const Shape*>& regions, const Shape& pathShape, std::wstring& note) {
        bool closedPath = false;
        Poly raw = Flatten(pathShape, closedPath);
        for (const Pt& p : raw) if (path.empty() || Dist(path.back(), p) > 0.01) path.push_back(p);
        if (path.size() < 2) { note = L"its Pathing line has fewer than 2 points"; return false; }
        {
            std::vector<bool> keep(path.size(), false);
            keep.front() = keep.back() = true;
            Simplify(path, 0, path.size() - 1, 0.6, keep);
            Poly s;
            for (size_t i = 0; i < path.size(); ++i) if (keep[i]) s.push_back(path[i]);
            path.swap(s);
        }
        segs = path.size() - 1;
        at.assign(path.size(), 0.0);
        dir.resize(segs);
        for (size_t j = 0; j < segs; ++j) {
            double l = Dist(path[j], path[j + 1]);
            at[j + 1] = at[j] + l;
            dir[j] = {(path[j + 1].x - path[j].x) / l, (path[j + 1].y - path[j].y) / l};
        }
        length = at.back();
        if (length < 4) { note = L"its Pathing line is shorter than 4 pixels"; return false; }
        double width = 0;
        for (const Shape* s : regions) {
            bool closed = false;
            Poly p = Flatten(*s, closed);
            if (!closed || p.size() < 3) { polys.push_back(Poly()); continue; }
            regionArea += std::fabs(PolyArea(p));
            for (const Pt& q : p) {
                double best = 1e18;
                for (size_t j = 0; j < segs; ++j) best = std::min(best, PointSegDist(q, path[j], path[j + 1]));
                width = std::max(width, best);
            }
            polys.push_back(std::move(p));
        }
        if (regionArea <= 0.5) { note = L"it has no closed region to fill"; return false; }
        W = std::min(4000.0, width + 2.0);
        lean0 = EdgeLean(path.front(), dir.front());
        lean1 = EdgeLean(path.back(), dir.back());
        // The straight runs at each end: as far as the line keeps the direction it starts (ends) in.
        const double keep = std::cos(4.0 * 3.14159265358979323846 / 180.0);
        size_t j0 = 0;
        while (j0 + 1 < segs && dir[j0 + 1].x * dir[0].x + dir[j0 + 1].y * dir[0].y > keep) ++j0;
        run0 = at[j0 + 1];
        size_t j1 = segs - 1;
        while (j1 > 0 && dir[j1 - 1].x * dir[segs - 1].x + dir[j1 - 1].y * dir[segs - 1].y > keep) --j1;
        run1 = length - at[j1];
        // (a run shorter than the bar is wide still turns the front over at least that far)
        run0 = std::min(length, std::max(run0, std::min(W, length)));
        run1 = std::min(length, std::max(run1, std::min(W, length)));
        return true;
    }

    // The lean of the front at arc position s. The start edge's angle carries along the straight
    // run it starts on and turns over to square-on by where the line begins to bend; the end edge's
    // angle comes in the same way along the last straight run; through bends the front stands
    // square to the direction of travel. A bar that is straight all the way blends evenly from the
    // start edge's angle into the end's. (user's Path_example sequence, 2026-12-22)
    double LeanAt(double s) const {
        double w0 = run0 > 0 ? std::clamp(1.0 - s / run0, 0.0, 1.0) : 0.0;
        double w1 = run1 > 0 ? std::clamp(1.0 - (length - s) / run1, 0.0, 1.0) : 0.0;
        if (w0 + w1 > 1.0) { const double t = w0 + w1; w0 /= t; w1 /= t; }
        return lean0 * w0 + lean1 * w1;
    }

    // The lean of the outline edge an end of the line sits on, from straight across the line
    // (folded into -70..70 degrees; 0 when the end isn't on an edge).
    double EdgeLean(const Pt& p, const Pt& d) const {
        const Pt across{-d.y, d.x};
        const double half = 3.14159265358979323846 / 2;
        auto leanOf = [&](const Pt& edge) {
            double a = AngleBetween(across, edge);
            while (a > half) a -= 2 * half;
            while (a < -half) a += 2 * half;
            return a;
        };
        // The edge the end sits on; at a corner (two edges meet there) the one that runs more
        // across the bar is its end edge, not the long side.
        double best = 1e18, bestLean = 0;
        for (const Poly& poly : polys)
            for (size_t k = 0; k < poly.size(); ++k)
                if (Dist(poly[k], poly[(k + 1) % poly.size()]) > 0.5) best = std::min(best, PointSegDist(p, poly[k], poly[(k + 1) % poly.size()]));
        double pick = 1e18;
        for (const Poly& poly : polys) {
            for (size_t k = 0; k < poly.size(); ++k) {
                const Pt& a = poly[k];
                const Pt& b = poly[(k + 1) % poly.size()];
                const double l = Dist(a, b);
                if (l <= 0.5 || PointSegDist(p, a, b) > best + 0.25) continue;
                const double ln = leanOf(Pt{(b.x - a.x) / l, (b.y - a.y) / l});
                if (std::fabs(ln) < pick) { pick = std::fabs(ln); bestLean = ln; }
            }
        }
        if (best > 3.0) return 0;
        const double lim = 70.0 * 3.14159265358979323846 / 180.0;
        return std::clamp(bestLean, -lim, lim);
    }

    // The cut's normal at arc position s on segment direction d: d turned by the lean there.
    Pt CutNormal(const Pt& d, double s) const {
        return Rotated(d, LeanAt(s));
    }
    Pt Bisector(size_t j) const {
        Pt m{dir[j - 1].x + dir[j].x, dir[j - 1].y + dir[j].y};
        double l = std::hypot(m.x, m.y);
        if (l < 1e-6) return dir[j];
        return Pt{m.x / l, m.y / l};
    }

    // The region between arc positions a and b; `grow` reaches a little past b (no seams).
    // An `a` of 0 takes everything before the start; a `b` of the whole length everything after.
    std::vector<std::pair<size_t, Poly>> Cut(double a, double b, double grow, Box& box, double& area) const {
        const double eps = 1e-7;
        std::vector<std::pair<size_t, Poly>> pieces;
        area = 0;
        for (size_t j = 0; j < segs; ++j) {
            if (at[j + 1] <= a + eps || at[j] >= b - eps) continue;
            double a2 = std::max(a, at[j]), b2 = std::min(b, at[j + 1]);
            const Pt d = dir[j];
            const Pt nn{-d.y, d.x};
            const Pt& p = path[j];
            double np = nn.x * p.x + nn.y * p.y;
            std::vector<Half> hs;
            hs.push_back({nn.x, nn.y, np + W});
            hs.push_back({-nn.x, -nn.y, -np + W});
            if (a2 <= at[j] + eps) {
                if (j == 0) {
                    hs.push_back({-d.x, -d.y, -(d.x * p.x + d.y * p.y) + W + 2});
                } else {
                    Pt m = Rotated(Bisector(j), LeanAt(at[j]));
                    hs.push_back({-m.x, -m.y, -(m.x * p.x + m.y * p.y)});
                }
            } else {
                Pt q{p.x + d.x * (a2 - at[j]), p.y + d.y * (a2 - at[j])};
                Pt m = CutNormal(d, a2);
                hs.push_back({-m.x, -m.y, -(m.x * q.x + m.y * q.y)});
            }
            double g = (b2 >= b - eps) ? grow : 0.0;
            if (b2 >= at[j + 1] - eps) {
                const Pt& e = path[j + 1];
                if (j + 1 == segs) {
                    hs.push_back({d.x, d.y, d.x * e.x + d.y * e.y + W + 2});
                } else {
                    Pt m = Rotated(Bisector(j + 1), LeanAt(at[j + 1]));
                    hs.push_back({m.x, m.y, m.x * e.x + m.y * e.y + g});
                }
            } else {
                Pt q{p.x + d.x * (b2 - at[j]), p.y + d.y * (b2 - at[j])};
                Pt m = CutNormal(d, b2);
                hs.push_back({m.x, m.y, m.x * q.x + m.y * q.y + g});
            }
            for (size_t r = 0; r < polys.size(); ++r) {
                if (polys[r].size() < 3) continue;
                Poly piece = polys[r];
                for (const Half& h : hs) {
                    piece = ClipHalfPlane(piece, h.nx, h.ny, h.c, true);
                    if (piece.size() < 3) break;
                }
                if (piece.size() < 3) continue;
                double pa = std::fabs(PolyArea(piece));
                if (pa < 0.01) continue;
                area += pa;
                for (const Pt& q : piece) box.Add(q.x, q.y);
                pieces.push_back({r, std::move(piece)});
            }
        }
        return pieces;
    }
};
}  // namespace

bool SliceAlongPath(const std::vector<const Shape*>& regions, const Shape& pathShape, std::vector<Slice>& out,
                    double& length, std::wstring& note) {
    FZ_TRACE();
    out.clear();
    length = 0;
    Slicer sl;
    if (!sl.Setup(regions, pathShape, note)) return false;
    length = sl.length;
    int n = static_cast<int>(std::lround(length / 10.0));
    n = length < 48 ? std::max(2, static_cast<int>(std::lround(length / 2.0))) : std::max(24, std::min(64, n));
    const double overlap = 0.75;   // each slice reaches a little into the next, so no seam shows
    double covered = 0;
    for (int i = 0; i < n; ++i) {
        double a = length * i / n, b = length * (i + 1) / n;
        Slice slice;
        Box box;
        double area = 0;
        slice.pieces = sl.Cut(a, b, i < n - 1 ? overlap : 0.0, box, area);
        covered += area;
        if (slice.pieces.empty()) continue;
        slice.x0 = static_cast<int>(std::floor(box.x0)) - 1;
        slice.y0 = static_cast<int>(std::floor(box.y0)) - 1;
        slice.x1 = static_cast<int>(std::ceil(box.x1)) + 1;
        slice.y1 = static_cast<int>(std::ceil(box.y1)) + 1;
        // The way this slice fills: the line's direction at the middle of the slice.
        double mid = (a + b) / 2;
        size_t j = 0;
        while (j + 1 < sl.segs && sl.at[j + 1] < mid) ++j;
        const Pt d = sl.dir[j];
        if (std::fabs(d.x) >= std::fabs(d.y)) slice.dir = d.x >= 0 ? L"RIGHT" : L"LEFT";
        else slice.dir = d.y >= 0 ? L"DOWN" : L"UP";   // design y grows downwards
        slice.f0 = double(i) / n;   // where on the line this slice sits (0..1)
        slice.f1 = double(i + 1) / n;
        out.push_back(std::move(slice));
    }
    if (out.empty()) {
        note = L"no part of its region lies along its Pathing line";
        return false;
    }
    if (covered < sl.regionArea * 0.95) {
        note = L"its slices cover only " + std::to_wstring(static_cast<int>(covered / sl.regionArea * 100)) +
               L"% of its region (is the Pathing line far outside the shape?)";
    }
    return true;
}

bool FillAlongPath(const std::vector<const Shape*>& regions, const Shape& pathShape, double fraction, std::vector<Poly>& out) {
    FZ_TRACE();
    out.clear();
    Slicer sl;
    std::wstring note;
    if (!sl.Setup(regions, pathShape, note)) return false;
    fraction = std::clamp(fraction, 0.0, 1.0);
    if (fraction <= 0) return true;
    Box box;
    double area = 0;
    const double b = fraction >= 1 ? sl.length : sl.length * fraction;
    for (auto& pc : sl.Cut(0, b, 0.0, box, area)) out.push_back(std::move(pc.second));
    return true;
}

double FillLean(const std::vector<const Shape*>& regions, const Shape& pathShape, bool atEnd) {
    FZ_TRACE();
    Slicer sl;
    std::wstring note;
    if (!sl.Setup(regions, pathShape, note)) return 0;
    return atEnd ? sl.lean1 : sl.lean0;
}

double FrontLeanAt(const std::vector<const Shape*>& regions, const Shape& pathShape, double fraction) {
    FZ_TRACE();
    Slicer sl;
    std::wstring note;
    if (!sl.Setup(regions, pathShape, note)) return 0;
    return sl.LeanAt(std::clamp(fraction, 0.0, 1.0) * sl.length);
}

std::vector<Mark> BarMarks(const std::vector<const Shape*>& regions, const Shape* pathShape, int n) {
    FZ_TRACE();
    std::vector<Mark> out;
    if (n < 2 || regions.empty()) return out;
    Shape across;
    if (!pathShape) {
        Box b;
        for (const Shape* s : regions) for (const Node& q : s->nodes) b.Add(q.x, q.y);
        const double y = (b.y0 + b.y1) / 2;
        Node from, to;
        from.x = from.inX = from.outX = b.x0; to.x = to.inX = to.outX = b.x1;
        from.y = from.inY = from.outY = to.y = to.inY = to.outY = y;
        across.nodes = {from, to};
        pathShape = &across;
    }
    Slicer sl;
    std::wstring note;
    if (!sl.Setup(regions, *pathShape, note)) return out;
    for (int i = 1; i < n; ++i) {
        const double s = sl.length * i / n;
        size_t j = 0;
        while (j + 1 < sl.segs && sl.at[j + 1] < s) ++j;
        const Pt d = sl.dir[j], q{sl.path[j].x + d.x * (s - sl.at[j]), sl.path[j].y + d.y * (s - sl.at[j])}, m = sl.CutNormal(d, s), t{-m.y, m.x};
        // as far as the shape's edge on either side of the line
        double lo = -1e18, hi = 1e18;
        for (const Poly& p : sl.polys)
            for (size_t k = 0; k < p.size(); ++k) {
                const Pt &a = p[k], &b = p[(k + 1) % p.size()];
                const double sa = (a.x - q.x) * m.x + (a.y - q.y) * m.y, sb = (b.x - q.x) * m.x + (b.y - q.y) * m.y;
                if ((sa > 0) == (sb > 0)) continue;
                const double f = sa / (sa - sb), u = (a.x + (b.x - a.x) * f - q.x) * t.x + (a.y + (b.y - a.y) * f - q.y) * t.y;
                if (u >= -0.01) hi = std::min(hi, u);
                if (u <= 0.01) lo = std::max(lo, u);
            }
        if (lo < -sl.W * 2 || hi > sl.W * 2 || hi - lo < 0.5) continue;
        out.push_back({{q.x + t.x * lo, q.y + t.y * lo}, {q.x + t.x * hi, q.y + t.y * hi}, i % 5 == 0});
    }
    return out;
}

}  // namespace sx
