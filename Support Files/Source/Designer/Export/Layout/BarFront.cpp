// The front of a bar's fill (BarFront.h).
//
// The line may be sampled coarsely, step or shake a little; the front must not. So its angle isn't read off the
// piece of line under it: the line's direction is averaged over a stretch as long as the bar is wide (a distance,
// not a number of points), which leaves straight runs straight and lets a bend turn the front evenly through it.
// Where a bend is so tight that two fronts would cross inside the bar, the stretch grows until they don't.
// On top of that comes the lean: a slanted start or end carries its slant along the straight run it sits on.
#include "Export/Layout/BarFront.h"
#include "Core/Trace.h"

#include <algorithm>
#include <cmath>
#include <mutex>

namespace sx {

namespace {

constexpr double kPi = 3.14159265358979323846;

double Dist(Pt a, Pt b) { return std::hypot(a.x - b.x, a.y - b.y); }
double Dot(Pt a, Pt b) { return a.x * b.x + a.y * b.y; }
double Cross(Pt a, Pt b) { return a.x * b.y - a.y * b.x; }
double Ease(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }
double Folded(double a) { while (a > kPi / 2) a -= kPi; while (a < -kPi / 2) a += kPi; return a; }   // a line's angle: both ways are the same

// The nearest point of segment a-b: its distance, and how far along (0..1).
double Nearest(Pt p, Pt a, Pt b, double& t) {
    const Pt d{b.x - a.x, b.y - a.y};
    const double l2 = Dot(d, d);
    t = l2 > 0 ? std::clamp(Dot({p.x - a.x, p.y - a.y}, d) / l2, 0.0, 1.0) : 0;
    return Dist(p, {a.x + d.x * t, a.y + d.y * t});
}

struct Line {   // the Pathing line, by distance
    Poly p;
    std::vector<double> at;
    double Length() const { return at.back(); }
    Pt At(double s) const {
        const size_t j = std::min<size_t>(p.size() - 2, (size_t)std::max<ptrdiff_t>(0, std::upper_bound(at.begin(), at.end(), s) - at.begin() - 1));
        const double l = at[j + 1] - at[j], t = l > 0 ? std::clamp((s - at[j]) / l, 0.0, 1.0) : 0;
        return {p[j].x + (p[j + 1].x - p[j].x) * t, p[j].y + (p[j + 1].y - p[j].y) * t};
    }
};

// The value a run of samples starts with: a straight fit through the first `n`, so one crooked piece doesn't
// decide it; never outside what those samples hold (a bend further in must not throw it the other way).
double StartOf(const std::vector<double>& v, size_t n, bool fromEnd) {
    n = std::clamp<size_t>(n, 1, v.size());
    const auto at = [&](size_t i) { return fromEnd ? v[v.size() - 1 - i] : v[i]; };
    double sx = 0, sy = 0, sxx = 0, sxy = 0, lo = 1e18, hi = -1e18;
    for (size_t i = 0; i < n; ++i) {
        const double x = (double)i + 0.5, y = at(i);
        sx += x; sy += y; sxx += x * x; sxy += x * y;
        lo = std::min(lo, y); hi = std::max(hi, y);
    }
    const double k = (double)n, den = k * sxx - sx * sx;
    const double slope = den > 1e-9 ? (k * sxy - sx * sy) / den : 0;
    return std::clamp((sy - slope * sx) / k, lo, hi);
}

// Directions (one per step) averaged over `reach` steps to either side, one value per station (steps + 1).
// Past the ends they go on as they came, mirrored, so an arc isn't pulled straight there.
std::vector<double> Smooth(const std::vector<double>& dir, double reach) {
    const size_t n = dir.size(), r = std::max<size_t>(1, (size_t)std::lround(reach / 2)), pad = 2 * r + 2;
    const double first = StartOf(dir, 2 * r, false), last = StartOf(dir, 2 * r, true);
    std::vector<double> v(n + 2 * pad);
    for (size_t i = 0; i < pad; ++i) {
        v[pad - 1 - i] = 2 * first - dir[std::min(i, n - 1)];
        v[pad + n + i] = 2 * last - dir[n - 1 - std::min(i, n - 1)];
    }
    std::copy(dir.begin(), dir.end(), v.begin() + (ptrdiff_t)pad);
    // twice a plain average: over steps to stations, then over stations
    const auto average = [](const std::vector<double>& in, size_t span) {
        std::vector<double> out(in.size() - span + 1);
        double sum = 0;
        for (size_t i = 0; i < in.size(); ++i) {
            sum += in[i];
            if (i + 1 >= span) { out[i + 1 - span] = sum / (double)span; sum -= in[i + 1 - span]; }
        }
        return out;
    };
    const std::vector<double> once = average(v, 2 * r), twice = average(once, 2 * r + 1);
    // once[k] sits between v[k + r - 1] and v[k + r]; station 0 is the edge before v[pad]: k = pad - r, then r earlier
    std::vector<double> out(n + 1);
    for (size_t i = 0; i <= n; ++i) out[i] = twice[i + pad - 2 * r];
    return out;
}

// The slant of the edge an end of the line sits on, from square across (0 when there is no such edge).
// A short edge (a piece of a round end) or a point between two alike ones (a diamond's tip) has none of its own.
double EdgeLean(const std::vector<Poly>& polys, Pt p, double angle, double half) {
    const Pt d = BarFront::Ahead(angle), across{-d.y, d.x};
    double best = 1e18, t = 0;
    const auto each = [&](auto&& fn) {
        for (const Poly& poly : polys) for (size_t k = 0; k < poly.size(); ++k) {
            const Pt &a = poly[k], &b = poly[(k + 1) % poly.size()];
            if (const double l = Dist(a, b); l > 0.5) fn(a, b, l);
        }
    };
    each([&](Pt a, Pt b, double) { best = std::min(best, Nearest(p, a, b, t)); });
    if (best > 3.0) return 0;
    double lean = 1e18, other = 1e18, size = 0;
    each([&](Pt a, Pt b, double l) {
        if (Nearest(p, a, b, t) > best + 0.25) return;
        const Pt e{(b.x - a.x) / l, (b.y - a.y) / l};
        const double v = Folded(std::atan2(Cross(across, e), Dot(across, e)));
        if (std::fabs(v) < std::fabs(lean)) { other = lean; lean = v; size = l * std::cos(v); }
        else if (std::fabs(v) < std::fabs(other)) other = v;
    });
    if (lean > 1e17) return 0;
    const double own = Ease((size / std::max(1e-6, 2 * half) - 0.3) / 0.4);
    const double clear = other > 1e17 ? 1 : 1 - Ease((std::fabs(lean) / std::max(1e-6, std::fabs(other)) - 0.5) / 0.4);
    const double most = 70 * kPi / 180;
    return std::clamp(lean, -most, most) * own * clear;
}

struct Half { double nx, ny, c; };   // keep nx*x + ny*y <= c

// Any two neighbouring fronts that meet inside the bar: by how much, summed up.
double Crossed(const std::vector<BarFront::Station>& st) {
    double sum = 0;
    for (size_t i = 0; i + 1 < st.size(); ++i) {
        const BarFront::Station &a = st[i], &b = st[i + 1];
        const Pt m = BarFront::Ahead((a.angle + b.angle) / 2), da = BarFront::Ahead(a.angle), db = BarFront::Ahead(b.angle);
        const double step = b.s - a.s;
        for (int side : {-1, 1}) {
            const double r = side > 0 ? std::max(a.left, b.left) : std::max(a.right, b.right);
            const double ra = side * r / std::max(0.25, std::cos(a.lean)), rb = side * r / std::max(0.25, std::cos(b.lean));
            const Pt pa{a.p.x - da.y * ra, a.p.y + da.x * ra}, pb{b.p.x - db.y * rb, b.p.y + db.x * rb};
            const double on = Dot({pb.x - pa.x, pb.y - pa.y}, m);
            if (on < 0.02 * step) sum += 0.02 * step - on;
        }
    }
    return sum;
}

}  // namespace

Pt BarFront::Ahead(double angle) { return {std::cos(angle), std::sin(angle)}; }

void BarFront::Make(const std::vector<const Shape*>& regions, const Shape& pathShape) {
    FZ_TRACE();
    Line line;
    bool closedPath = false;
    for (const Pt& p : Flatten(pathShape, closedPath)) if (line.p.empty() || Dist(line.p.back(), p) > 0.01) line.p.push_back(p);
    if (line.p.size() < 2) { note = L"its Pathing line has fewer than 2 points"; return; }
    line.at.push_back(0);
    for (size_t j = 1; j < line.p.size(); ++j) line.at.push_back(line.at.back() + Dist(line.p[j - 1], line.p[j]));
    length = line.Length();
    if (length < 4) { note = L"its Pathing line is shorter than 4 pixels"; return; }
    for (const Shape* s : regions) {
        bool closed = false;
        Poly p = Flatten(*s, closed);
        if (!closed || p.size() < 3) { polys.push_back(Poly()); continue; }
        area += std::fabs(PolyArea(p));
        polys.push_back(std::move(p));
    }
    if (area <= 0.5) { note = L"it has no closed region to fill"; return; }
    half = area / (2 * length);

    // The line's direction, step by step (about 1.5 px), without full turns between neighbours.
    const size_t n = (size_t)std::clamp(std::ceil(length / 1.5), 24.0, 1600.0);
    const double step = length / (double)n;
    std::vector<Station> st(n + 1);
    for (size_t i = 0; i <= n; ++i) { st[i].s = i == n ? length : step * (double)i; st[i].p = line.At(st[i].s); }
    std::vector<double> dir(n);
    for (size_t i = 0; i < n; ++i) {
        const Pt d{st[i + 1].p.x - st[i].p.x, st[i + 1].p.y - st[i].p.y};
        dir[i] = Dot(d, d) > 1e-12 ? std::atan2(d.y, d.x) : (i ? dir[i - 1] : 0);
        if (i) { while (dir[i] - dir[i - 1] > kPi) dir[i] -= 2 * kPi; while (dir[i] - dir[i - 1] < -kPi) dir[i] += 2 * kPi; }
    }

    // How far the bar reaches to either side: each point of the outline belongs to the place on the line nearest
    // to it, so a neighbouring leg of the same bar is never taken along.
    std::vector<double> left(n + 1, 0), right(n + 1, 0);
    struct End { Pt q; bool last; };
    std::vector<End> past;
    double around = 0;
    for (const Poly& p : polys) for (size_t k = 0; k < p.size(); ++k) around += Dist(p[k], p[(k + 1) % p.size()]);
    const double apart = std::max({1.0, std::min(half / 2, 8.0), around / 4000});
    for (const Poly& poly : polys) for (size_t k = 0; k < poly.size(); ++k) {
        const Pt &a = poly[k], &b = poly[(k + 1) % poly.size()];
        const int parts = std::max(1, (int)std::ceil(Dist(a, b) / apart));
        for (int c = 0; c < parts; ++c) {
            const Pt q{a.x + (b.x - a.x) * c / parts, a.y + (b.y - a.y) * c / parts};
            double best = 1e18, s = 0, t = 0;
            size_t at = 0;
            for (size_t j = 0; j + 1 < line.p.size(); ++j)
                if (const double d = Nearest(q, line.p[j], line.p[j + 1], t); d < best) { best = d; at = j; s = line.at[j] + (line.at[j + 1] - line.at[j]) * t; }
            const size_t i = std::min(n, (size_t)std::lround(s / step));
            const Pt d{line.p[at + 1].x - line.p[at].x, line.p[at + 1].y - line.p[at].y}, o = line.At(s);
            double& side = Cross(d, {q.x - o.x, q.y - o.y}) >= 0 ? left[i] : right[i];
            side = std::max(side, best);
            if (s < 1e-6 || s > length - 1e-6) past.push_back({q, s > 1e-6});
        }
    }

    // One try: the directions averaged over `reach`, the ends' leans taken `much` of, the reaches spread to match.
    double reach = std::clamp(2 * half, std::min(10.0, length / 4), std::max(10.0, length / 4));
    const auto lay = [&](double over, double much) {
        const std::vector<double> way = Smooth(dir, over / step);
        lean0 = much > 0 ? EdgeLean(polys, line.p.front(), way.front(), half) * much : 0;
        lean1 = much > 0 ? EdgeLean(polys, line.p.back(), way.back(), half) * much : 0;
        // The straight run at each end, as far as the line keeps its direction (counted softly, no threshold),
        // but never shorter than the bar is wide.
        const auto run = [&](bool end) {
            double sum = 0, keeps = 1;
            for (size_t i = 1; i <= n && keeps > 0; ++i) {
                const double off = std::fabs(end ? way[n - i] - way[n] : way[i] - way[0]);
                keeps = std::min(keeps, std::clamp(1.5 - off / (10 * kPi / 180), 0.0, 1.0));
                sum += keeps * step;
            }
            return std::min(length, std::max(sum, 2 * half));
        };
        const double run0 = run(false), run1 = run(true);
        for (size_t i = 0; i <= n; ++i) {
            double w0 = Ease(1 - st[i].s / run0), w1 = Ease(1 - (length - st[i].s) / run1);
            if (w0 + w1 > 1) { const double t = w0 + w1; w0 /= t; w1 /= t; }
            st[i].lean = lean0 * w0 + lean1 * w1;
            st[i].angle = way[i] + st[i].lean;
            st[i].left = st[i].right = 0;
        }
        for (size_t i = 0; i <= n; ++i) {
            if (left[i] <= 0 && right[i] <= 0) continue;
            const double side = std::max(left[i], right[i]), slant = std::tan(std::min(1.25, std::fabs(st[i].lean)));
            const size_t spread = (size_t)std::ceil((apart + over / 2 + side * slant) / step) + 1;
            for (size_t j = i > spread ? i - spread : 0; j <= std::min(n, i + spread); ++j) {
                st[j].left = std::max(st[j].left, left[i]);
                st[j].right = std::max(st[j].right, right[i]);
            }
        }
        return Crossed(st);
    };
    // Tight bends first (without the ends' leans), then the leans on what is left.
    double least = 1e18, pick = reach;
    for (double over = reach; ; over *= 1.25) {
        const double c = lay(over, 0);
        if (c < least - 1e-9) { least = c; pick = over; }
        if (c <= 1e-9 || over * 1.25 > length / 2) break;
    }
    double much = 1;
    while (lay(pick, much) > least + 1e-9 && much > 0.05) much *= 0.8;
    if (much <= 0.05) lay(pick, 0);

    // What sticks out past the ends goes with the first and the last piece.
    const Pt d0 = Ahead(st.front().angle), d1 = Ahead(st.back().angle);
    for (const End& e : past) {
        if (e.last) ahead = std::max(ahead, Dot({e.q.x - st.back().p.x, e.q.y - st.back().p.y}, d1));
        else behind = std::max(behind, -Dot({e.q.x - st.front().p.x, e.q.y - st.front().p.y}, d0));
    }

    // Only as many stations as the front needs: between two of them place and angle run evenly.
    size_t i = 0;
    while (true) {
        Station keep = st[i];
        if (i == n) { stations.push_back(keep); break; }
        size_t j = i + 1;
        const auto fits = [&](size_t to) {
            const double span = st[to].s - st[i].s;
            for (size_t k = i + 1; k < to; ++k) {
                const double t = (st[k].s - st[i].s) / span, wide = std::max({st[k].left, st[k].right, 1.0});
                if (std::fabs(st[i].angle + (st[to].angle - st[i].angle) * t - st[k].angle) * wide > 0.15) return false;
                if (std::hypot(st[i].p.x + (st[to].p.x - st[i].p.x) * t - st[k].p.x, st[i].p.y + (st[to].p.y - st[i].p.y) * t - st[k].p.y) > 0.05) return false;
            }
            return std::fabs(st[to].angle - st[i].angle) < 0.35;
        };
        while (j < n && fits(j + 1)) ++j;
        for (size_t k = i; k <= j; ++k) { keep.left = std::max(keep.left, st[k].left); keep.right = std::max(keep.right, st[k].right); }
        stations.push_back(keep);
        i = j;
    }
    ok = true;
    whole.resize(stations.empty() ? 0 : stations.size() - 1);
    for (size_t k = 0; k < whole.size(); ++k) Piece(k, 0, 1e18, 0, whole[k].pieces);
}

std::shared_ptr<const BarFront> BarFront::Of(const std::vector<const Shape*>& regions, const Shape& path) {
    FZ_TRACE();
    std::vector<double> key;
    const auto add = [&](const Shape& s) {
        key.push_back(s.closed ? 1 : 0);
        key.push_back((double)s.nodes.size());
        for (const Node& n : s.nodes) key.insert(key.end(), {n.x, n.y, n.inX, n.inY, n.outX, n.outY});
    };
    for (const Shape* s : regions) add(*s);
    add(path);
    static std::mutex lock;
    static std::vector<std::pair<std::vector<double>, std::shared_ptr<const BarFront>>> known;   // the last used first
    {
        std::lock_guard<std::mutex> hold(lock);
        for (size_t i = 0; i < known.size(); ++i) if (known[i].first == key) {
            std::rotate(known.begin(), known.begin() + (ptrdiff_t)i, known.begin() + (ptrdiff_t)i + 1);
            return known.front().second;
        }
    }
    auto made = std::make_shared<BarFront>();
    made->Make(regions, path);
    std::lock_guard<std::mutex> hold(lock);
    known.insert(known.begin(), {std::move(key), made});
    if (known.size() > 128) known.pop_back();
    return made;
}

BarFront::Station BarFront::At(double s) const {
    s = std::clamp(s, 0.0, length);
    const size_t j = (size_t)std::clamp<ptrdiff_t>(std::upper_bound(stations.begin(), stations.end(), s, [](double v, const Station& q) { return v < q.s; }) - stations.begin() - 1, 0, (ptrdiff_t)stations.size() - 2);
    const Station &a = stations[j], &b = stations[j + 1];
    const double t = std::clamp((s - a.s) / std::max(1e-12, b.s - a.s), 0.0, 1.0);
    Station out = a;
    out.s = s;
    out.p = {a.p.x + (b.p.x - a.p.x) * t, a.p.y + (b.p.y - a.p.y) * t};
    out.angle = a.angle + (b.angle - a.angle) * t;
    out.lean = a.lean + (b.lean - a.lean) * t;
    return out;
}

bool BarFront::Across(double s, Pt& a, Pt& b) const {
    const Station at = At(std::clamp(s, std::min(0.5, length / 4), length - std::min(0.5, length / 4)));
    const Pt q = at.p, m = Ahead(at.angle), t{-m.y, m.x};
    double lo = -1e18, hi = 1e18;
    for (const Poly& p : polys) for (size_t k = 0; k < p.size(); ++k) {
        const Pt &c = p[k], &d = p[(k + 1) % p.size()];
        const double sc = Dot({c.x - q.x, c.y - q.y}, m), sd = Dot({d.x - q.x, d.y - q.y}, m);
        if ((sc > 0) == (sd > 0)) continue;
        const double f = sc / (sc - sd), u = Dot({c.x + (d.x - c.x) * f - q.x, c.y + (d.y - c.y) * f - q.y}, t);
        if (u >= -0.01) hi = std::min(hi, u);
        if (u <= 0.01) lo = std::max(lo, u);
    }
    const double most = 4 + 4 * std::max(at.left, at.right);   // (further out is another part of the shape, or none)
    if (lo < -most || hi > most || hi - lo < 0.5) return false;
    a = {q.x + t.x * hi, q.y + t.y * hi};
    b = {q.x + t.x * lo, q.y + t.y * lo};
    return true;
}

std::vector<std::pair<size_t, Poly>> BarFront::Cut(double from, double to, double grow, Box& box, double& sum) const {
    std::vector<std::pair<size_t, Poly>> pieces;
    sum = 0;
    const double eps = 1e-7;
    for (size_t j = 0; j + 1 < stations.size(); ++j) {
        const Station &a = stations[j], &b = stations[j + 1];
        if (b.s <= from + eps || a.s >= to - eps) continue;
        const size_t first = pieces.size();
        if (j < whole.size() && from <= a.s && (b.s < to - eps || (b.s >= length - eps && b.s <= to))) pieces.insert(pieces.end(), whole[j].pieces.begin(), whole[j].pieces.end());
        else Piece(j, from, to, grow, pieces);
        for (size_t k = first; k < pieces.size(); ++k) {
            sum += std::fabs(PolyArea(pieces[k].second));
            for (const Pt& q : pieces[k].second) box.Add(q.x, q.y);
        }
    }
    return pieces;
}

void BarFront::Piece(size_t j, double from, double to, double grow, std::vector<std::pair<size_t, Poly>>& pieces) const {
    const double eps = 1e-7, edge = 0.25;
        const Station &a = stations[j], &b = stations[j + 1];
        const Station x = At(std::max(from, a.s)), y = At(std::min(to, b.s));
        const Pt nx = Ahead(x.angle), ny = Ahead(y.angle);
        const double l = Dist(a.p, b.p);
        const Pt d = l > 1e-6 ? Pt{(b.p.x - a.p.x) / l, (b.p.y - a.p.y) / l} : Ahead(a.angle - a.lean), side{-d.y, d.x};
        const double np = Dot(side, a.p);
        const Half cuts[4] = {
            {side.x, side.y, np + a.left + edge},
            {-side.x, -side.y, -np + a.right + edge},
            {-nx.x, -nx.y, -Dot(nx, x.p) + (x.s <= eps ? behind + edge : 0)},
            {ny.x, ny.y, Dot(ny, y.p) + (y.s >= length - eps ? ahead + edge : y.s >= to - eps ? grow : 0)},
        };
        for (size_t r = 0; r < polys.size(); ++r) {
            if (polys[r].size() < 3) continue;
            Poly piece = polys[r];
            for (const Half& h : cuts) {
                piece = ClipHalfPlane(piece, h.nx, h.ny, h.c, true);
                if (piece.size() < 3) break;
            }
            if (piece.size() < 3) continue;
            const double part = std::fabs(PolyArea(piece));
            if (part < 0.001) continue;
            pieces.push_back({r, std::move(piece)});
        }
}

}  // namespace sx
