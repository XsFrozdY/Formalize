// The addon export: geometry for bars that fill along their Pathing line.
//
// A bar's region (its closed shape) is cut into slices along the Pathing line. Where the cuts lie and how they are
// turned comes from the front's profile (BarFront.cpp): one per finished line, steady through bends and noise.
// The addon shows slices 1..k-1 fully and reveals slice k part-way; full is always the whole shape.
#include "Export/Layout/BarFront.h"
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

bool SliceAlongPath(const std::vector<const Shape*>& regions, const Shape& pathShape, std::vector<Slice>& out,
                    double& length, std::wstring& note) {
    FZ_TRACE();
    out.clear();
    length = 0;
    const auto front = BarFront::Of(regions, pathShape);
    if (!front->ok) { note = front->note; return false; }
    length = front->length;
    // The game can only wipe a slice straight across (right, left, up or down). Where the front stands that way
    // itself, slices are long and wiped. Where it is turned, a straight wipe would be a notch that runs along the
    // front, over and over: there the slices are thin and fade in whole, so the front stays as it is.
    const int steps = std::clamp(static_cast<int>(length / 2), 16, 1200);
    std::vector<double> need(1, 0.0);
    std::vector<bool> turned;
    for (int i = 0; i < steps; ++i) {
        const Pt n = BarFront::Ahead(front->At(length * (i + 0.5) / steps).angle);
        const double lo = std::min(std::fabs(n.x), std::fabs(n.y)), hi = std::max(std::fabs(n.x), std::fabs(n.y));
        const double skew = 2 * front->half * lo / hi;   // how far apart its two ends are, the way of the wipe
        turned.push_back(skew > 1.5);
        need.push_back(need.back() + length / steps / (turned.back() ? 6 : 64));
    }
    const int n = std::clamp(static_cast<int>(std::ceil(need.back() - 1e-9)), 2, 96);
    const auto placeOf = [&](int i) {
        if (i <= 0) return 0.0;
        if (i >= n) return length;
        const double want = need.back() * i / n;
        const size_t k = static_cast<size_t>(std::upper_bound(need.begin(), need.end(), want) - need.begin());
        return length * (static_cast<double>(k - 1) + (want - need[k - 1]) / (need[k] - need[k - 1])) / steps;
    };
    const double overlap = 0.75;   // each slice reaches a little into the next, so no seam shows
    double covered = 0;
    for (int i = 0; i < n; ++i) {
        const double a = placeOf(i), b = placeOf(i + 1);
        Slice slice;
        Box box;
        double area = 0;
        slice.pieces = front->Cut(a, b, i < n - 1 ? overlap : 0.0, box, area);
        covered += area;
        if (slice.pieces.empty()) continue;
        slice.x0 = static_cast<int>(std::floor(box.x0)) - 1;
        slice.y0 = static_cast<int>(std::floor(box.y0)) - 1;
        slice.x1 = static_cast<int>(std::ceil(box.x1)) + 1;
        slice.y1 = static_cast<int>(std::ceil(box.y1)) + 1;
        // The way this slice fills: the way its front looks.
        const Pt d = BarFront::Ahead(front->At((a + b) / 2).angle);
        if (std::fabs(d.x) >= std::fabs(d.y)) slice.dir = d.x >= 0 ? L"RIGHT" : L"LEFT";
        else slice.dir = d.y >= 0 ? L"DOWN" : L"UP";   // design y grows downwards
        slice.f0 = a / length;   // where on the line this slice sits (0..1)
        slice.f1 = b / length;
        for (int k = std::clamp(static_cast<int>(a / length * steps), 0, steps - 1); k < steps && length * k / steps < b - 1e-9; ++k) slice.fade = slice.fade || turned[k];
        slice.hasEdge = front->Across(a, slice.from[0], slice.from[1]) && front->Across(b, slice.to[0], slice.to[1]);
        out.push_back(std::move(slice));
    }
    if (out.empty()) {
        note = L"no part of its region lies along its Pathing line";
        return false;
    }
    if (covered < front->area * 0.95) {
        note = L"its slices cover only " + std::to_wstring(static_cast<int>(covered / front->area * 100)) +
               L"% of its region (is the Pathing line far outside the shape?)";
    }
    return true;
}

bool FillAlongPath(const std::vector<const Shape*>& regions, const Shape& pathShape, double fraction, std::vector<Poly>& out) {
    FZ_TRACE();
    out.clear();
    const auto front = BarFront::Of(regions, pathShape);
    if (!front->ok) return false;
    if (fraction <= 0) return true;
    if (fraction >= 1) {   // full is the shape itself
        for (const Poly& p : front->polys) if (p.size() >= 3) out.push_back(p);
        return true;
    }
    Box box;
    double area = 0;
    for (auto& pc : front->Cut(0, front->length * fraction, 0.0, box, area)) out.push_back(std::move(pc.second));
    return true;
}

double FillLean(const std::vector<const Shape*>& regions, const Shape& pathShape, bool atEnd) {
    FZ_TRACE();
    const auto front = BarFront::Of(regions, pathShape);
    return !front->ok ? 0 : atEnd ? front->lean1 : front->lean0;
}

double FrontLeanAt(const std::vector<const Shape*>& regions, const Shape& pathShape, double fraction) {
    FZ_TRACE();
    const auto front = BarFront::Of(regions, pathShape);
    return front->ok ? front->At(std::clamp(fraction, 0.0, 1.0) * front->length).lean : 0;
}

bool FrontAt(const std::vector<const Shape*>& regions, const Shape& pathShape, double fraction, Pt& at, Pt& ahead) {
    FZ_TRACE();
    const auto front = BarFront::Of(regions, pathShape);
    if (!front->ok) return false;
    const BarFront::Station s = front->At(std::clamp(fraction, 0.0, 1.0) * front->length);
    at = s.p;
    ahead = BarFront::Ahead(s.angle);
    return true;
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
    const auto front = BarFront::Of(regions, *pathShape);
    if (!front->ok) return out;
    for (int i = 1; i < n; ++i) {
        Mark m;
        m.fifth = i % 5 == 0;
        if (front->Across(front->length * i / n, m.b, m.a)) out.push_back(m);
    }
    return out;
}

}  // namespace sx
