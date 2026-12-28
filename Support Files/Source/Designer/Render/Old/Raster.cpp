#include "Render/Old/Raster.h"
#include <algorithm>
#include <cmath>

namespace fz::old {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr int kRows = 8;   // lines looked at in every row of pixels; along a line the share is exact

double Area(const std::vector<Pt>& p) {
    double s = 0;
    for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) s += p[j].x * p[i].y - p[i].x * p[j].y;
    return s;
}
void Add(Lines& out, std::vector<Pt> p) {
    if (p.size() < 3) return;
    if (Area(p) < 0) std::reverse(p.begin(), p.end());
    out.push_back({ std::move(p), true, true });
}
void Round(Lines& out, Pt m, double r, double off) {
    const int n = std::clamp((int)std::ceil(kPi / std::acos(std::clamp(1 - off / std::max(r, off * 1.01), -1.0, 0.99))), 8, 96);
    std::vector<Pt> p;
    for (int i = 0; i < n; ++i) p.push_back({ m.x + r * std::cos(2 * kPi * i / n), m.y + r * std::sin(2 * kPi * i / n) });
    Add(out, std::move(p));
}
void Cap(Lines& out, Pt at, Pt dir, double r, int kind, double off) {   // dir: away from the line
    const Pt s{ -dir.y * r, dir.x * r };
    if (kind == 2) Round(out, at, r, off);
    else if (kind == 1) Add(out, { { at.x + s.x, at.y + s.y }, { at.x + s.x + dir.x * r, at.y + s.y + dir.y * r }, { at.x - s.x + dir.x * r, at.y - s.y + dir.y * r }, { at.x - s.x, at.y - s.y } });
    else if (kind == 3) Add(out, { { at.x + s.x, at.y + s.y }, { at.x + dir.x * r, at.y + dir.y * r }, { at.x - s.x, at.y - s.y } });
}

void One(Lines& out, std::vector<Pt> p, bool closed, const Pen& pen, int start, int end, double off) {
    const double r = pen.width / 2;
    p.erase(std::unique(p.begin(), p.end(), [](Pt a, Pt b) { return std::hypot(a.x - b.x, a.y - b.y) < 1e-9; }), p.end());
    if (closed && p.size() > 1 && std::hypot(p.front().x - p.back().x, p.front().y - p.back().y) < 1e-9) p.pop_back();
    if (p.size() < 2) { if (!p.empty() && start == 2) Round(out, p[0], r, off); return; }
    const size_t n = p.size(), pieces = closed ? n : n - 1;
    std::vector<Pt> dir(pieces);
    for (size_t i = 0; i < pieces; ++i) {
        const Pt a = p[i], b = p[(i + 1) % n];
        const double len = std::hypot(b.x - a.x, b.y - a.y);
        dir[i] = { (b.x - a.x) / len, (b.y - a.y) / len };
        const Pt s{ -dir[i].y * r, dir[i].x * r };
        Add(out, { { a.x + s.x, a.y + s.y }, { b.x + s.x, b.y + s.y }, { b.x - s.x, b.y - s.y }, { a.x - s.x, a.y - s.y } });
    }
    for (size_t i = closed ? 0 : 1; i < pieces; ++i) {
        const Pt u = dir[(i + pieces - 1) % pieces], v = dir[i], m = p[i];
        const double cross = u.x * v.y - u.y * v.x, dot = u.x * v.x + u.y * v.y;
        if (std::fabs(cross) < 1e-9 && dot > 0) continue;
        if (pen.join == 2) { if (dot < 0.9999) Round(out, m, r, off); continue; }
        const double side = cross > 0 ? -1 : 1;   // the outer side
        const Pt a{ m.x - u.y * r * side, m.y + u.x * r * side }, b{ m.x - v.y * r * side, m.y + v.x * r * side };
        const double half = std::sqrt(std::max(0.0, (1 + dot) / 2));   // cos of half the turn
        if (pen.join == 0 && half > 1e-6 && 1 / half <= pen.miter) {
            Pt mid{ (a.x + b.x) / 2 - m.x, (a.y + b.y) / 2 - m.y };
            const double len = std::hypot(mid.x, mid.y);
            if (len > 1e-9) { Add(out, { m, a, { m.x + mid.x / len * r / half, m.y + mid.y / len * r / half }, b }); continue; }
        }
        Add(out, { m, a, b });
    }
    if (closed) return;
    Cap(out, p.front(), { -dir.front().x, -dir.front().y }, r, start, off);
    Cap(out, p.back(), dir.back(), r, end, off);
}
} // namespace

bool Matrix::Back(Matrix& o) const {
    const double det = a * d - b * c;
    if (std::fabs(det) < 1e-12) return false;
    o = { d / det, -b / det, -c / det, a / det, 0, 0 };
    o.e = -(e * o.a + f * o.c);
    o.f = -(e * o.b + f * o.d);
    return true;
}
double Matrix::Scale() const { return std::sqrt(std::fabs(a * d - b * c)); }

void Curve(std::vector<Pt>& out, Pt a, Pt b, Pt c, Pt d, double off) {
    const double bend = std::max(std::hypot(a.x - 2 * b.x + c.x, a.y - 2 * b.y + c.y), std::hypot(b.x - 2 * c.x + d.x, b.y - 2 * c.y + d.y));
    const int n = std::clamp((int)std::ceil(std::sqrt(0.75 * bend / std::max(off, 1e-6))), 1, 200);
    for (int i = 1; i <= n; ++i) {
        const double t = (double)i / n, u = 1 - t, k0 = u * u * u, k1 = 3 * u * u * t, k2 = 3 * u * t * t, k3 = t * t * t;
        out.push_back({ k0 * a.x + k1 * b.x + k2 * c.x + k3 * d.x, k0 * a.y + k1 * b.y + k2 * c.y + k3 * d.y });
    }
}

Lines Stroke(const Lines& of, const Pen& pen, double off) {
    Lines out;
    double round = 0;
    for (const double d : pen.dashes) round += d * pen.width;
    for (const Line& l : of) {
        if (l.p.empty()) continue;
        if (round < 1e-6) { One(out, l.p, l.closed, pen, pen.start, pen.end, off); continue; }
        // cut into dashes; those at the very ends have the line's own caps
        std::vector<Pt> p = l.p;
        if (l.closed) p.push_back(p.front());
        double at = std::fmod(pen.dashFrom * pen.width, round);
        if (at < 0) at += round;
        size_t k = 0;
        while (at >= pen.dashes[k] * pen.width) { at -= pen.dashes[k] * pen.width; k = (k + 1) % pen.dashes.size(); }
        double left = pen.dashes[k] * pen.width - at;
        bool on = k % 2 == 0, first = true;
        std::vector<Pt> now;
        if (on) now.push_back(p[0]);
        for (size_t i = 0; i + 1 < p.size(); ++i) {
            const double len = std::hypot(p[i + 1].x - p[i].x, p[i + 1].y - p[i].y);
            double s = 0;
            while (len - s > left) {
                s += left;
                const Pt q{ p[i].x + (p[i + 1].x - p[i].x) * s / len, p[i].y + (p[i + 1].y - p[i].y) * s / len };
                if (on) { now.push_back(q); One(out, now, false, pen, first && !l.closed ? pen.start : pen.dash, pen.dash, off); now.clear(); }
                else now = { q };
                on = !on;
                first = false;
                k = (k + 1) % pen.dashes.size();
                left = std::max(1e-6, pen.dashes[k] * pen.width);
            }
            left -= len - s;
            if (on) now.push_back(p[i + 1]);
        }
        if (on && now.size() > 1) One(out, now, false, pen, first && !l.closed ? pen.start : pen.dash, l.closed ? pen.dash : pen.end, off);
    }
    return out;
}

void Fill(const Lines& shape, bool evenOdd, const Box& in, const std::function<void(int, int, int, const float*)>& row) {
    struct Edge { double x0, y0, x1, y1; int way; };
    std::vector<Edge> edges;
    double top = 1e300, bottom = -1e300, left = 1e300, right = -1e300;
    for (const Line& l : shape) {
        if (!l.filled || l.p.size() < 3) continue;
        for (size_t i = 0, j = l.p.size() - 1; i < l.p.size(); j = i++) {
            const Pt a = l.p[j], b = l.p[i];
            if (!std::isfinite(a.x + a.y + b.x + b.y)) return;
            left = std::min(left, a.x); right = std::max(right, a.x); top = std::min(top, a.y); bottom = std::max(bottom, a.y);
            if (a.y == b.y) continue;
            if (a.y < b.y) edges.push_back({ a.x, a.y, b.x, b.y, 1 }); else edges.push_back({ b.x, b.y, a.x, a.y, -1 });
        }
    }
    if (edges.empty()) return;
    const int y0 = (int)std::max((double)in.t, std::floor(top)), y1 = (int)std::min((double)in.b, std::ceil(bottom));
    const int x0 = (int)std::max((double)in.l, std::floor(left)), x1 = (int)std::min((double)in.r, std::ceil(right));
    if (y0 >= y1 || x0 >= x1) return;
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.y0 < b.y0; });
    std::vector<size_t> active;
    std::vector<std::pair<double, int>> hits;
    std::vector<float> step((size_t)(x1 - x0) + 2), cover((size_t)(x1 - x0) + 2);
    size_t next = 0;
    for (int y = y0; y < y1; ++y) {
        while (next < edges.size() && edges[next].y0 < y + 1) active.push_back(next++);
        active.erase(std::remove_if(active.begin(), active.end(), [&](size_t e) { return edges[e].y1 <= y; }), active.end());
        if (active.empty()) continue;
        std::fill(step.begin(), step.end(), 0.f);     // whole pixels: where a stretch begins and ends
        std::fill(cover.begin(), cover.end(), 0.f);   // the shares at both ends
        bool any = false;
        for (int s = 0; s < kRows; ++s) {
            const double at = y + (s + 0.5) / kRows;
            hits.clear();
            for (const size_t e : active) { const Edge& q = edges[e]; if (q.y0 <= at && at < q.y1) hits.push_back({ q.x0 + (q.x1 - q.x0) * (at - q.y0) / (q.y1 - q.y0), q.way }); }
            std::sort(hits.begin(), hits.end());
            int wind = 0;
            for (size_t i = 0; i + 1 < hits.size(); ++i) {
                wind += hits[i].second;
                if (evenOdd ? !(i % 2 == 0) : wind == 0) continue;
                const double a = std::max(hits[i].first, (double)x0) - x0, b = std::min(hits[i + 1].first, (double)x1) - x0;
                if (b <= a) continue;
                any = true;
                const int ia = (int)a, ib = (int)b;
                if (ia == ib) { cover[(size_t)ia] += (float)(b - a); continue; }
                cover[(size_t)ia] += (float)(ia + 1 - a);
                cover[(size_t)ib] += (float)(b - ib);
                step[(size_t)ia + 1] += 1;
                step[(size_t)ib] -= 1;
            }
        }
        if (!any) continue;
        float whole = 0;
        for (int x = 0; x < x1 - x0; ++x) { whole += step[(size_t)x]; cover[(size_t)x] = std::min(1.f, (cover[(size_t)x] + whole) / kRows); }
        row(y, x0, x1, cover.data());
    }
}

bool Inside(const Lines& shape, bool evenOdd, Pt p) {
    int wind = 0, n = 0;
    for (const Line& l : shape) {
        if (!l.filled) continue;
        for (size_t i = 0, j = l.p.size() - 1; i < l.p.size(); j = i++) {
            const Pt a = l.p[j], b = l.p[i];
            if ((a.y <= p.y) == (b.y <= p.y)) continue;
            if (a.x + (b.x - a.x) * (p.y - a.y) / (b.y - a.y) > p.x) { wind += a.y < b.y ? 1 : -1; ++n; }
        }
    }
    return evenOdd ? n % 2 == 1 : wind != 0;
}

} // namespace fz::old
