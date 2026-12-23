#include "Render/Vectorize.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace fz::vectorize {

namespace {

constexpr float kOpaque = 0.95f, kEmpty = 0.02f;
constexpr int kLevels = 14;        // steps of see-throughness
constexpr int kSolids = 28, kHues = 8;

struct Rgb { float c[3]; };
struct Sample { Rgb c; float weight; };

double Dist(const Rgb& a, const Rgb& b) { return std::sqrt((a.c[0] - b.c[0]) * (a.c[0] - b.c[0]) + (a.c[1] - b.c[1]) * (a.c[1] - b.c[1]) + (a.c[2] - b.c[2]) * (a.c[2] - b.c[2])); }

// Median cut: at most `most` colours, fewer when they are close together.
std::vector<Rgb> Palette(std::vector<Sample> s, int most, double close) {
    std::vector<Rgb> out;
    if (s.empty()) return out;
    struct Box { size_t a, b; };
    std::vector<Box> boxes{ { 0, s.size() } };
    auto widest = [&](const Box& b, int& axis) {
        double best = 0;
        axis = 0;
        for (int k = 0; k < 3; ++k) {
            float lo = 9, hi = -9;
            for (size_t i = b.a; i < b.b; ++i) { lo = std::min(lo, s[i].c.c[k]); hi = std::max(hi, s[i].c.c[k]); }
            if (hi - lo > best) { best = hi - lo; axis = k; }
        }
        return best;
    };
    while ((int)boxes.size() < most) {
        size_t pick = 0;
        int axis = 0;
        double most_ = 0;
        for (size_t i = 0; i < boxes.size(); ++i) { int ax; const double w = widest(boxes[i], ax); if (w <= close) continue;
            // (a wide area's gradient comes before the few mixed colours along an edge)
            const double q = w * std::sqrt((double)(boxes[i].b - boxes[i].a) / (double)s.size()); if (q > most_) { most_ = q; pick = i; axis = ax; } }
        if (most_ <= 0) break;
        const Box b = boxes[pick];
        float lo = 9, hi = -9;
        for (size_t i = b.a; i < b.b; ++i) { lo = std::min(lo, s[i].c.c[axis]); hi = std::max(hi, s[i].c.c[axis]); }
        const float mid = (lo + hi) / 2;   // the middle of the range: even steps along a gradient
        const size_t m = (size_t)(std::partition(s.begin() + (ptrdiff_t)b.a, s.begin() + (ptrdiff_t)b.b, [&](const Sample& q) { return q.c.c[axis] < mid; }) - s.begin());
        if (m == b.a || m == b.b) break;
        boxes[pick] = { b.a, m };
        boxes.push_back({ m, b.b });
    }
    for (const Box& b : boxes) {
        double sum[3] = {}, n = 0;
        for (size_t i = b.a; i < b.b; ++i) { for (int k = 0; k < 3; ++k) sum[k] += s[i].c.c[k] * s[i].weight; n += s[i].weight; }
        if (n > 0) out.push_back({ { (float)(sum[0] / n), (float)(sum[1] / n), (float)(sum[2] / n) } });
    }
    return out;
}

int Nearest(const std::vector<Rgb>& p, const Rgb& c) {
    int best = 0;
    double d = 1e9;
    for (size_t i = 0; i < p.size(); ++i) if (const double q = Dist(p[i], c); q < d) { d = q; best = (int)i; }
    return best;
}

std::string N1(double v) {
    long long t = std::llround(v * 10);
    std::string s = t < 0 ? "-" : "";
    t = std::llabs(t);
    s += std::to_string(t / 10);
    if (t % 10) { s += '.'; s += (char)('0' + t % 10); }
    return s == "-0" ? "0" : s;
}

void Simplify(const std::vector<Vec2>& p, size_t a, size_t b, double tol, std::vector<char>& keep) {
    if (b <= a + 1) return;
    const Vec2 d = p[b] - p[a];
    const double len = std::hypot(d.x, d.y);
    double far_ = -1;
    size_t at = a;
    for (size_t i = a + 1; i < b; ++i) {
        const Vec2 q = p[i] - p[a];
        const double e = len > 1e-9 ? std::fabs(d.x * q.y - d.y * q.x) / len : std::hypot(q.x, q.y);
        if (e > far_) { far_ = e; at = i; }
    }
    if (far_ <= tol) return;
    keep[at] = 1;
    Simplify(p, a, at, tol, keep);
    Simplify(p, at, b, tol, keep);
}

// The outlines of everything where in(x, y) is true. Holes turn the other way round, so any fill rule works.
template <class F> std::string Outlines(int w, int h, double scale, bool sharp, F in) {
    // Edges walked with the inside on their right; corner (x, y) = y * (w + 1) + x.
    constexpr int E = 1, S = 2, W = 4, N = 8;
    std::vector<uint8_t> edge((size_t)(w + 1) * (h + 1), 0);
    auto at = [&](int x, int y) -> uint8_t& { return edge[(size_t)y * (w + 1) + x]; };
    auto is = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && in(x, y); };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (!is(x, y)) continue;
            if (!is(x, y - 1)) at(x, y) |= E;
            if (!is(x + 1, y)) at(x + 1, y) |= S;
            if (!is(x, y + 1)) at(x + 1, y + 1) |= W;
            if (!is(x - 1, y)) at(x, y + 1) |= N;
        }
    std::string d;
    std::vector<Vec2> loop;
    for (int y0 = 0; y0 <= h; ++y0)
        for (int x0 = 0; x0 <= w; ++x0) {
            while (at(x0, y0)) {
                loop.clear();
                int x = x0, y = y0, dir = 0;
                do {
                    uint8_t& e = at(x, y);
                    // at a corner where two areas touch: turn right first, so they stay apart
                    int go = 0;
                    if (dir) for (int t : { dir == E ? S : dir == S ? W : dir == W ? N : E, dir, dir == E ? N : dir == N ? W : dir == W ? S : E }) if (e & t) { go = t; break; }
                    if (!go) go = e & E ? E : e & S ? S : e & W ? W : N;
                    e = (uint8_t)(e & ~go);
                    const int nx = x + (go == E) - (go == W), ny = y + (go == S) - (go == N);
                    if (sharp) loop.push_back({ (double)x, (double)y });   // squares keep their corners
                    else loop.push_back({ (x + nx) / 2.0, (y + ny) / 2.0 });
                    x = nx; y = ny; dir = go;
                } while (x != x0 || y != y0);
                double area = 0;
                for (size_t i = 0; i < loop.size(); ++i) { const Vec2 a = loop[i], b = loop[(i + 1) % loop.size()]; area += a.x * b.y - a.y * b.x; }
                if (std::fabs(area) / 2 < 1.2 || loop.size() < 4) continue;
                // simplified in two halves, from the first point and the one furthest from it
                size_t far_ = 1;
                double fd = -1;
                for (size_t i = 1; i < loop.size(); ++i) if (const double q = std::hypot(loop[i].x - loop[0].x, loop[i].y - loop[0].y); q > fd) { fd = q; far_ = i; }
                loop.push_back(loop[0]);
                const double tol = sharp ? 0.01 : 0.42;
                std::vector<char> keep(loop.size(), 0);
                keep[0] = keep[far_] = 1;
                Simplify(loop, 0, far_, tol, keep);
                Simplify(loop, far_, loop.size() - 1, tol, keep);
                std::string part;
                int n = 0;
                for (size_t i = 0; i + 1 < loop.size(); ++i)
                    if (keep[i]) { part += (n ? "L" : "M") + N1(loop[i].x / scale) + " " + N1(loop[i].y / scale); ++n; }
                if (n >= 3) d += part + "Z";
            }
        }
    return d;
}

std::string Hex(const Rgb& c) {
    char b[8];
    auto v = [](float f) { return (int)std::lround(std::clamp(f, 0.f, 1.f) * 255); };
    std::snprintf(b, sizeof b, "#%02X%02X%02X", v(c.c[0]), v(c.c[1]), v(c.c[2]));
    return b;
}

} // namespace

std::vector<std::string> Trace(const std::vector<fxr::Img>& pictures, double w, double h, double scale, bool sharp) {
    FZ_TRACE();
    std::vector<std::string> out;
    std::vector<Sample> solid, soft;
    size_t total = 0;
    for (const fxr::Img& i : pictures) total += i.px.size() / 4;
    const size_t step = std::max<size_t>(1, total / 60000);
    size_t at = 0;
    for (const fxr::Img& i : pictures)
        for (size_t k = 0; k + 3 < i.px.size(); k += 4) {
            const float a = i.px[k + 3];
            if (a <= kEmpty || at++ % step) continue;
            const Rgb c{ { std::min(1.f, i.px[k] / a), std::min(1.f, i.px[k + 1] / a), std::min(1.f, i.px[k + 2] / a) } };
            (a >= kOpaque ? solid : soft).push_back({ c, a });
        }
    const std::vector<Rgb> solids = Palette(std::move(solid), kSolids, 0.03), hues = Palette(std::move(soft), kHues, 0.12);

    char head[160];
    std::snprintf(head, sizeof head, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%s\" height=\"%s\" viewBox=\"0 0 %s %s\" preserveAspectRatio=\"none\">",
                  N1(w).c_str(), N1(h).c_str(), N1(w).c_str(), N1(h).c_str());
    for (const fxr::Img& i : pictures) {
        // every pixel: a solid colour (1..), or a hue and how much of it (0 = none)
        const size_t n = (size_t)i.w * i.h;
        std::vector<uint8_t> full(n, 0), hue(n, 0), much(n, 0);
        std::vector<size_t> area(solids.size(), 0);
        for (size_t p = 0; p < n; ++p) {
            const float* q = &i.px[p * 4];
            const float a = q[3];
            if (a <= kEmpty) continue;
            const Rgb c{ { std::min(1.f, q[0] / a), std::min(1.f, q[1] / a), std::min(1.f, q[2] / a) } };
            if (a >= kOpaque && !solids.empty()) { const int s = Nearest(solids, c); full[p] = (uint8_t)(s + 1); ++area[(size_t)s]; }
            else if (!hues.empty()) { hue[p] = (uint8_t)(Nearest(hues, c) + 1); much[p] = (uint8_t)std::clamp((int)std::lround(a * kLevels), 0, kLevels); }
        }
        // soft areas reach a little under the solid ones, so no gap shows where they meet
        std::vector<std::array<int, 3>> under;
        for (int y = 0; y < i.h; ++y)
            for (int x = 0; x < i.w; ++x) {
                const size_t p = (size_t)y * i.w + x;
                if (!full[p]) continue;
                int best = 0, h_ = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int nx = x + dx, ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= i.w || ny >= i.h) continue;
                        const size_t q = (size_t)ny * i.w + nx;
                        if (!full[q] && much[q] > best) { best = much[q]; h_ = hue[q]; }
                    }
                if (best) under.push_back({ (int)p, best, h_ });
            }
        for (const auto& u : under) { much[(size_t)u[0]] = (uint8_t)u[1]; hue[(size_t)u[0]] = (uint8_t)u[2]; }

        // (a next to invisible rectangle: the picture keeps its size however its bounds are worked out)
        std::string svg = std::string(head) + "<rect width=\"" + N1(w) + "\" height=\"" + N1(h) + "\" fill=\"#000000\" fill-opacity=\"0.004\"/>";
        // see-through: one hue at a time, each step laid on the ones below it
        for (size_t g = 0; g < hues.size(); ++g) {
            double below = 0;
            for (int l = 1; l <= kLevels; ++l) {
                bool any = false;
                for (size_t p = 0; p < n && !any; ++p) any = hue[p] == g + 1 && much[p] == l;
                if (!any) continue;   // (this step adds nothing: the next one carries it)
                const std::string d = Outlines(i.w, i.h, scale, sharp, [&](int x, int y) { const size_t p = (size_t)y * i.w + x; return hue[p] == g + 1 && much[p] >= l; });
                const double now = std::min(0.995, (double)l / kLevels), add = (now - below) / (1 - below);
                below = now;
                if (d.empty()) continue;
                char o[40];
                std::snprintf(o, sizeof o, "\" fill-opacity=\"%.3f\"/>", add);
                svg += "<path d=\"" + d + "\" fill=\"" + Hex(hues[g]) + o;
            }
        }
        // solid: the biggest at the bottom, reaching under all the others
        std::vector<int> order;
        for (size_t s = 0; s < solids.size(); ++s) if (area[s]) order.push_back((int)s);
        std::sort(order.begin(), order.end(), [&](int a, int b) { return area[(size_t)a] > area[(size_t)b]; });
        std::vector<uint8_t> rank(solids.size() + 1, 0);
        for (size_t k = 0; k < order.size(); ++k) rank[(size_t)order[k] + 1] = (uint8_t)(k + 1);
        for (size_t k = 0; k < order.size(); ++k) {
            const std::string d = Outlines(i.w, i.h, scale, sharp, [&](int x, int y) { const uint8_t f = full[(size_t)y * i.w + x]; return f && rank[f] >= k + 1; });
            if (!d.empty()) svg += "<path d=\"" + d + "\" fill=\"" + Hex(solids[(size_t)order[k]]) + "\"/>";
        }
        out.push_back(svg + "</svg>");
    }
    return out;
}

} // namespace fz::vectorize
