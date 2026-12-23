#include "Tools/BarPath.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace fz {

namespace {

// One flattened outline sample with where it came from.
struct OSample { Vec2 p; double key; };   // key = segment + t (monotonic around the outline)

std::vector<OSample> FlattenKeyed(const Shape& s) {
    FZ_TRACE();
    std::vector<OSample> out;
    int segs = s.SegmentCount();
    for (int i = 0; i < segs; ++i) {
        Vec2 a, b, c, d;
        SegmentControls(s, i, a, b, c, d);
        bool straight = b == a && c == d;
        int steps = straight ? 1 : 32;
        for (int k = 0; k < steps; ++k) {
            double t = (double)k / steps;
            out.push_back({ CubicAt(a, b, c, d, t), i + t });
        }
    }
    return out;
}

std::vector<Vec2> Resample(const std::vector<Vec2>& line, int n) {
    FZ_TRACE();
    std::vector<Vec2> out;
    if (line.size() < 2) { out.assign((size_t)n, line.empty() ? Vec2{} : line[0]); return out; }
    std::vector<double> acc(line.size(), 0);
    for (size_t i = 1; i < line.size(); ++i) acc[i] = acc[i - 1] + Dist(line[i - 1], line[i]);
    double total = acc.back();
    size_t j = 1;
    for (int k = 0; k < n; ++k) {
        double want = total * k / (n - 1);
        while (j < line.size() - 1 && acc[j] < want) ++j;
        double seg = acc[j] - acc[j - 1];
        double t = seg > 1e-12 ? (want - acc[j - 1]) / seg : 0;
        out.push_back(Lerp(line[j - 1], line[j], std::clamp(t, 0.0, 1.0)));
    }
    return out;
}

bool InsidePoly(const std::vector<Vec2>& poly, Vec2 p) {
    FZ_TRACE();
    bool in = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
        if (((poly[i].y > p.y) != (poly[j].y > p.y)) &&
            (p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x))
            in = !in;
    return in;
}

// Inside, or on the outline itself (within eps): a midpoint on an end cap is not "outside".
bool InsideOrOn(const std::vector<Vec2>& poly, Vec2 p, double eps) {
    FZ_TRACE();
    if (InsidePoly(poly, p)) return true;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        Vec2 a = poly[j], ab = poly[i] - poly[j];
        double l2 = ab.x * ab.x + ab.y * ab.y;
        double t = l2 > 1e-12 ? std::clamp(((p - a).x * ab.x + (p - a).y * ab.y) / l2, 0.0, 1.0) : 0.0;
        if (Dist(p, a + ab * t) <= eps) return true;
    }
    return false;
}

double DistToOutline(const std::vector<Vec2>& poly, Vec2 p) {
    double best = 1e300;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        Vec2 a = poly[j], ab = poly[i] - poly[j];
        double l2 = ab.x * ab.x + ab.y * ab.y;
        double t = l2 > 1e-12 ? std::clamp(((p - a).x * ab.x + (p - a).y * ab.y) / l2, 0.0, 1.0) : 0.0;
        best = std::min(best, Dist(p, a + ab * t));
    }
    return best;
}

// How well a path runs through the middle: the smallest distance to the outline along its middle
// part (the ends sit on the outline). -1 when it leaves the shape or misses the green / red point.
double Clearance(const std::vector<Vec2>& poly, const std::vector<Vec2>& path, Vec2 S, Vec2 E, double size) {
    if (path.size() < 2) return -1;
    if (Dist(path.front(), S) > size * 0.02 || Dist(path.back(), E) > size * 0.02) return -1;
    double c = 1e300;
    const size_t n = path.size();
    for (size_t i = 1; i + 1 < n; ++i) if (!InsideOrOn(poly, path[i], size * 0.002)) return -1;
    for (size_t i = n / 8; i <= n - 1 - n / 8; ++i) c = std::min(c, DistToOutline(poly, path[i]));
    return c;
}

// Any closed shape (triangles, diamonds, notches, rings): the inside is laid on a grid, each cell
// knows its distance to the outline, and the route from the green point to the red one is the
// cheapest where a step costs more the nearer it is to the outline. So it keeps to the middle
// (the shape's ridge), goes round notches, and never leaves the shape. Then smoothed, kept inside.
std::vector<Vec2> FieldPath(const std::vector<Vec2>& poly, Vec2 S, Vec2 E, int samples) {
    FZ_TRACE();
    std::vector<Vec2> out;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (auto& p : poly) { x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y); }
    const double size = std::max(x1 - x0, y1 - y0);
    if (size <= 1e-9) return out;
    const double h = size / 160.0;
    const int W = (int)std::ceil((x1 - x0) / h) + 1, H = (int)std::ceil((y1 - y0) / h) + 1;
    auto at = [&](int x, int y) { return Vec2{ x0 + (x + 0.5) * h, y0 + (y + 0.5) * h }; };
    std::vector<double> clear((size_t)W * H, -1);
    double maxC = 0;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            Vec2 c = at(x, y);
            if (!InsidePoly(poly, c)) continue;
            double d = DistToOutline(poly, c);
            clear[(size_t)y * W + x] = d;
            maxC = std::max(maxC, d);
        }
    if (maxC <= 0) return out;
    auto nearestCell = [&](Vec2 p) {
        int best = -1; double bd = 1e300;
        for (int i = 0; i < W * H; ++i) if (clear[(size_t)i] >= 0) {
            double d = Dist(at(i % W, i / W), p);
            if (d < bd) { bd = d; best = i; }
        }
        return best;
    };
    const int a = nearestCell(S), b = nearestCell(E);
    if (a < 0 || b < 0) return out;
    std::vector<double> cost((size_t)W * H, 1e300);
    std::vector<int> prev((size_t)W * H, -1);
    using Item = std::pair<double, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> q;
    cost[(size_t)a] = 0; q.push({ 0, a });
    const int dx[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, dy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    while (!q.empty()) {
        auto [c, i] = q.top(); q.pop();
        if (c > cost[(size_t)i]) continue;
        if (i == b) break;
        const int x = i % W, y = i / W;
        for (int k = 0; k < 8; ++k) {
            const int nx = x + dx[k], ny = y + dy[k];
            if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
            const int j = ny * W + nx;
            const double cl = clear[(size_t)j];
            if (cl < 0) continue;
            const double w = maxC / std::max(cl, h * 0.25);
            const double nc = c + (k < 4 ? 1.0 : 1.41421356) * w * w;
            if (nc < cost[(size_t)j]) { cost[(size_t)j] = nc; prev[(size_t)j] = i; q.push({ nc, j }); }
        }
    }
    if (cost[(size_t)b] >= 1e300) return out;
    std::vector<Vec2> route;
    for (int i = b; i >= 0; i = prev[(size_t)i]) route.push_back(at(i % W, i / W));
    std::reverse(route.begin(), route.end());
    route.insert(route.begin(), S);
    route.push_back(E);
    // smooth out the grid's steps; a point only moves where it stays inside
    for (int pass = 0; pass < 40; ++pass)
        for (size_t i = 1; i + 1 < route.size(); ++i) {
            Vec2 m = route[i] * 0.5 + (route[i - 1] + route[i + 1]) * 0.25;
            if (InsidePoly(poly, m)) route[i] = m;
        }
    out = Resample(route, samples);
    out.front() = S; out.back() = E;
    return out;
}

} // namespace

double NearestOnOutline(const Shape& s, Vec2 p, OutlinePos& out) {
    FZ_TRACE();
    double best = 1e300;
    int segs = s.SegmentCount();
    for (int i = 0; i < segs; ++i) {
        Vec2 a, b, c, d;
        SegmentControls(s, i, a, b, c, d);
        bool straight = b == a && c == d;
        if (straight) {
            Vec2 ab = d - a;
            double t = ab.Len2() > 1e-12 ? std::clamp(Dot(p - a, ab) / ab.Len2(), 0.0, 1.0) : 0;
            double dd = Dist(p, a + ab * t);
            if (dd < best) { best = dd; out = { i, t }; }
        } else {
            // Coarse then fine search on the curve.
            double bt = 0, bd = 1e300;
            for (int k = 0; k <= 64; ++k) {
                double t = k / 64.0;
                double dd = Dist(p, CubicAt(a, b, c, d, t));
                if (dd < bd) { bd = dd; bt = t; }
            }
            double lo = std::max(0.0, bt - 1 / 64.0), hi = std::min(1.0, bt + 1 / 64.0);
            for (int it = 0; it < 30; ++it) {
                double m1 = lo + (hi - lo) / 3, m2 = hi - (hi - lo) / 3;
                if (Dist(p, CubicAt(a, b, c, d, m1)) < Dist(p, CubicAt(a, b, c, d, m2))) hi = m2; else lo = m1;
            }
            bt = (lo + hi) / 2;
            bd = Dist(p, CubicAt(a, b, c, d, bt));
            if (bd < best) { best = bd; out = { i, bt }; }
        }
    }
    return best;
}

std::vector<std::pair<OutlinePos, Vec2>> OutlineSnapPoints(const Shape& s) {
    FZ_TRACE();
    std::vector<std::pair<OutlinePos, Vec2>> v;
    for (int i = 0; i < s.SegmentCount(); ++i) {
        v.push_back({ { i, 0.0 }, s.SegmentPoint(i, 0) });
        v.push_back({ { i, 0.5 }, s.SegmentPoint(i, 0.5) });
    }
    return v;
}

namespace {
// Bars and rings: the outline split at the two ends into two sides, the path through their middle.
std::vector<Vec2> ChainPath(const Shape& s, OutlinePos start, OutlinePos end, int samples) {
    FZ_TRACE();
    std::vector<Vec2> path;
    if (!s.closed || s.SegmentCount() < 2 || !start.Valid() || !end.Valid()) return path;
    auto outline = FlattenKeyed(s);
    if (outline.size() < 3) return path;
    double segs = s.SegmentCount();
    double k0 = std::fmod(start.segment + start.t, segs), k1 = std::fmod(end.segment + end.t, segs);
    Vec2 S = s.SegmentPoint(start.segment, start.t), E = s.SegmentPoint(end.segment, end.t);
    // Chain A: S -> E going forward around the outline. Chain B: S -> E going backward.
    std::vector<Vec2> A{ S }, B{ S };
    auto between = [&](double k, double from, double to) {
        if (from <= to) return k > from && k < to;
        return k > from || k < to;
    };
    // Forward samples in order starting after k0.
    std::vector<OSample> fwd;
    size_t startIdx = 0;
    for (size_t i = 0; i < outline.size(); ++i) if (outline[i].key > k0) { startIdx = i; break; }
    for (size_t n = 0; n < outline.size(); ++n) fwd.push_back(outline[(startIdx + n) % outline.size()]);
    for (auto& o : fwd) if (between(o.key, k0, k1)) A.push_back(o.p);
    A.push_back(E);
    for (auto it = fwd.rbegin(); it != fwd.rend(); ++it) if (between(it->key, k1, k0)) B.push_back(it->p);
    B.push_back(E);
    if (Dist(S, E) < 1e-9) return path;
    // The start and end edges (the caps the green and red points sit on) belong to neither side:
    // the sides are paired from the cap's corners on, so a slanted or longer cap doesn't pull the
    // line into a curl at the start or the end, and it runs as straight as the shape allows.
    const bool capS = start.t > 1e-6 && start.t < 1 - 1e-6, capE = end.t > 1e-6 && end.t < 1 - 1e-6;
    auto trim = [&](std::vector<Vec2>& chain, Vec2 cornerS, Vec2 cornerE) {
        size_t a0 = 0, a1 = chain.size() - 1;
        if (capS) for (size_t k = 1; k < chain.size(); ++k) if (Dist(chain[k], cornerS) < 1e-6) { a0 = k; break; }
        if (capE) for (size_t k = chain.size() - 1; k-- > a0;) if (Dist(chain[k], cornerE) < 1e-6) { a1 = k; break; }
        if (a1 > a0 + 1) chain = std::vector<Vec2>(chain.begin() + (long)a0, chain.begin() + (long)a1 + 1);
    };
    {
        const int segsN = s.SegmentCount();
        // forward chain A leaves S towards the start segment's end, B towards its beginning
        Vec2 sFwd = s.SegmentPoint((start.segment + 1) % segsN, 0), sBack = s.SegmentPoint(start.segment, 0);
        Vec2 eFwd = s.SegmentPoint(end.segment, 0), eBack = s.SegmentPoint((end.segment + 1) % segsN, 0);
        trim(A, sFwd, eFwd);
        trim(B, sBack, eBack);
    }
    const int fine = samples * 4;
    auto ra = Resample(A, fine), rb = Resample(B, fine);
    std::vector<Vec2> poly;
    for (auto& o : outline) poly.push_back(o.p);
    // Each point of one side is paired with the nearest point of the other, in order along both
    // (the cheapest monotone matching, a time warp): on a ring the outer side is longer than the
    // inner, so pairing by equal fractions of length would drift the line inwards; the nearest
    // pairs keep its middle on the centre wherever the sides differ in length.
    const size_t na = ra.size(), nb = rb.size();
    std::vector<double> cost(na * nb, 1e300);
    std::vector<unsigned char> from(na * nb, 0);   // 0 diagonal, 1 from (i-1, j), 2 from (i, j-1)
    for (size_t i = 0; i < na; ++i)
        for (size_t j = 0; j < nb; ++j) {
            const double d = Dist(ra[i], rb[j]);
            if (i == 0 && j == 0) { cost[0] = d; continue; }
            double best = 1e300; unsigned char how = 0;
            if (i > 0 && j > 0 && cost[(i - 1) * nb + j - 1] < best) { best = cost[(i - 1) * nb + j - 1]; how = 0; }
            if (i > 0 && cost[(i - 1) * nb + j] < best) { best = cost[(i - 1) * nb + j]; how = 1; }
            if (j > 0 && cost[i * nb + j - 1] < best) { best = cost[i * nb + j - 1]; how = 2; }
            cost[i * nb + j] = best + d;
            from[i * nb + j] = how;
        }
    std::vector<Vec2> mids;
    for (size_t i = na - 1, j = nb - 1;;) {
        mids.push_back((ra[i] + rb[j]) * 0.5);
        if (i == 0 && j == 0) break;
        const unsigned char how = from[i * nb + j];
        if (how == 0) { --i; --j; } else if (how == 1) --i; else --j;
    }
    std::reverse(mids.begin(), mids.end());
    std::vector<Vec2> uniq;
    for (auto& m : mids) if (uniq.empty() || Dist(uniq.back(), m) > 1e-6) uniq.push_back(m);
    auto even = uniq.size() >= 2 ? Resample(uniq, fine) : uniq;
    for (int i = 0; i < (int)even.size(); ++i) {
        Vec2 m = even[(size_t)i];
        // Locked inside the region: a point that falls outside is pulled in towards the sides' middle.
        if (i > 0 && i + 1 < (int)even.size() && !InsideOrOn(poly, m, 0.01)) {
            const size_t k = std::min(ra.size() - 1, (size_t)i), q = std::min(rb.size() - 1, (size_t)i);
            Vec2 alt = Lerp(ra[k], rb[q], 0.25);
            m = InsidePoly(poly, alt) ? alt : Lerp(ra[k], rb[q], 0.75);
        }
        path.push_back(m);
    }
    // The ends sit on the outline points themselves.
    path.front() = (ra.front() + rb.front()) * 0.5;
    path.back() = (ra.back() + rb.back()) * 0.5;
    // Light smoothing (keeps it steady while the shape is edited).
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 1; i + 1 < path.size(); ++i) path[i] = path[i] * 0.5 + (path[i - 1] + path[i + 1]) * 0.25;
    return Resample(path, samples);
}
} // namespace

// The two ways, and the better one: the sides' middle where the shape is a bar (it is exact and
// smooth there), the middle-of-the-shape route wherever that runs clearer of the outline (complex
// shapes, where the two sides don't face each other) or the sides' middle fails.
std::vector<Vec2> MakeBarPath(const Shape& s, OutlinePos start, OutlinePos end, int samples) {
    FZ_TRACE();
    if (!s.closed || s.SegmentCount() < 2 || !start.Valid() || !end.Valid()) return {};
    auto outline = FlattenKeyed(s);
    if (outline.size() < 3) return {};
    std::vector<Vec2> poly;
    for (auto& o : outline) poly.push_back(o.p);
    const Vec2 S = s.SegmentPoint(start.segment, start.t), E = s.SegmentPoint(end.segment, end.t);
    if (Dist(S, E) < 1e-9) return {};
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (auto& p : poly) { x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y); }
    const double size = std::max(x1 - x0, y1 - y0);
    std::vector<Vec2> chain = ChainPath(s, start, end, samples);
    // Straight where it can be: when the straight line from green to red stays inside the shape
    // (a diamond corner to corner, a triangle side to side, a straight bar) it is the path.
    std::vector<Vec2> straight;
    for (int i = 0; i < samples; ++i) straight.push_back(Lerp(S, E, (double)i / (samples - 1)));
    // a bar's end sits in the middle of its cap: the sides' path counts as reaching the point
    // when it starts on the same cap
    std::vector<Vec2> chainChk = chain;
    if (!chainChk.empty()) { chainChk.front() = S; chainChk.back() = E; }
    const double cChain = Clearance(poly, chainChk, S, E, size);
    const bool capped = !chain.empty() && Dist(chain.front(), S) <= size * 0.25 && Dist(chain.back(), E) <= size * 0.25;
    const double cStraight = Clearance(poly, straight, S, E, size);
    if (cStraight > size * 0.01) return straight;   // inside, not running along an edge
    if (cChain >= 0 && capped) {
        // quick: a bar's sides' path runs near the widest inside distance (half the bar's width),
        // so the map isn't needed
        double widest = 0;
        const double g = size / 48.0;
        for (double y = y0 + g / 2; y < y1; y += g)
            for (double x = x0 + g / 2; x < x1; x += g)
                if (InsidePoly(poly, { x, y })) widest = std::max(widest, DistToOutline(poly, { x, y }));
        if (cChain >= widest * 0.6) return chain;
    }
    std::vector<Vec2> field = FieldPath(poly, S, E, samples);
    const double cField = Clearance(poly, field, S, E, size);
    if (cChain >= 0 && capped && cChain >= cField * 0.75) return chain;
    if (cField >= 0) return field;
    return chain;
}

} // namespace fz
