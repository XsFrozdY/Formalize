// What the Effects share: noise, sampling, blending, blurs, stamps, outlines, colours.
#include "Render/Fx/Fx.h"
#include <map>

namespace fz::fxr {

double Noise3(double x, double y, double z, int seed) {
    const double fx = std::floor(x), fy = std::floor(y), fz_ = std::floor(z);
    const int64_t ix = (int64_t)fx, iy = (int64_t)fy, iz = (int64_t)fz_;
    auto f = [](double t) { return t * t * (3 - 2 * t); };
    const double tx = f(x - fx), ty = f(y - fy), tz = f(z - fz_);
    auto at = [&](int a, int b, int c) { return Rnd((ix + a) * 73856093 + seed, iy + b, iz + c); };
    auto l = [](double a, double b, double t) { return a + (b - a) * t; };
    const double z0 = l(l(at(0, 0, 0), at(1, 0, 0), tx), l(at(0, 1, 0), at(1, 1, 0), tx), ty);
    const double z1 = l(l(at(0, 0, 1), at(1, 0, 1), tx), l(at(0, 1, 1), at(1, 1, 1), tx), ty);
    return l(z0, z1, tz);
}
namespace {
// One way of laying a colour over what is there each; the loops below are made for each of them.
struct Add { void operator()(float* d, const P4& s) const {
    d[0] = std::min(1.f, d[0] + s.r); d[1] = std::min(1.f, d[1] + s.g); d[2] = std::min(1.f, d[2] + s.b);
    d[3] = std::min(1.f, std::max(d[3], std::max(d[0], std::max(d[1], d[2]))));
} };
struct Screen { void operator()(float* d, const P4& s) const {
    d[0] = d[0] + s.r - d[0] * s.r; d[1] = d[1] + s.g - d[1] * s.g; d[2] = d[2] + s.b - d[2] * s.b;
    d[3] = std::max(d[3], std::max(d[0], std::max(d[1], d[2])));
} };
struct Sub { void operator()(float* d, const P4& s) const {
    d[0] = std::max(0.f, d[0] - s.r * d[3]); d[1] = std::max(0.f, d[1] - s.g * d[3]); d[2] = std::max(0.f, d[2] - s.b * d[3]);
} };
struct Mul { void operator()(float* d, const P4& s) const {   // white leaves things as they are; outside the Component it darkens the page
    d[0] *= 1 - s.a + s.r; d[1] *= 1 - s.a + s.g; d[2] *= 1 - s.a + s.b;
    const float dark = s.a - (s.r + s.g + s.b) / 3;
    d[3] = std::min(1.f, d[3] + std::max(0.f, dark) * (1 - d[3]));
} };
struct Over { void operator()(float* d, const P4& s) const {
    const float q = 1 - s.a;
    d[0] = s.r + d[0] * q; d[1] = s.g + d[1] * q; d[2] = s.b + d[2] * q; d[3] = s.a + d[3] * q;
} };
struct Keyed { void operator()(float* d, const P4& s) const { if (s.a < 0.5f) return; const float k = 1 / s.a; Over()(d, { s.r * k, s.g * k, s.b * k, 1 }); } };
template <class F> void With(const std::string& mode, F f) {
    if (mode == "add") f(Add()); else if (mode == "screen") f(Screen()); else if (mode == "sub") f(Sub());
    else if (mode == "mul") f(Mul()); else if (mode == "key") f(Keyed()); else f(Over());
}
} // namespace
void Blend(float* d, P4 s, const std::string& mode) { With(mode, [&](auto lay) { lay(d, s); }); }
void BoxPass(Img& i, double radius, bool horizontal, bool edge) {
    const int n = horizontal ? i.w : i.h, lines = horizontal ? i.h : i.w;
    const double rad = std::min(radius, n * 1.0);
    if (rad < 0.05 || n < 2) return;
    const int r = (int)rad;
    const float frac = (float)(rad - r), norm = 1.f / (float)(2 * rad + 1);
    const size_t step = horizontal ? 4 : (size_t)i.w * 4, next = horizontal ? (size_t)i.w * 4 : 4;
    std::vector<float> line((size_t)n * 4);
    for (int l = 0; l < lines; ++l) {
        float* base = &i.px[(size_t)l * next];
        for (int k = 0; k < n; ++k) for (int c = 0; c < 4; ++c) line[(size_t)k * 4 + c] = base[(size_t)k * step + c];
        for (int c = 0; c < 4; ++c) {
            auto at = [&](int k) -> float {
                if (k < 0 || k >= n) { if (!edge) return 0; k = std::clamp(k, 0, n - 1); }
                return line[(size_t)k * 4 + c];
            };
            double sum = 0;
            for (int k = -r; k <= r; ++k) sum += at(k);
            for (int k = 0; k < n; ++k) {
                base[(size_t)k * step + c] = (float)(sum + (at(k - r - 1) + at(k + r + 1)) * frac) * norm;
                sum += at(k + r + 1) - at(k - r);
            }
        }
    }
}
void Gaussian(Img& i, double radius, const std::string& dims, bool edge) {
    for (int k = 0; k < 3; ++k) {   // three boxes are a bell curve to the eye
        if (dims != "v") BoxPass(i, radius / 2, true, edge);
        if (dims != "h") BoxPass(i, radius / 2, false, edge);
    }
}
int PassesFor(double px) { return std::clamp((int)std::ceil(std::log2(std::max(2.0, px))), 1, 7); }
void Directional(Img& i, double deg, double len) {
    if (len < 0.5) return;
    const Vec2 d = Dir(deg) * len;
    const Img src = i;   // starts half a length back, so the blur lies evenly to both sides
    for (int y = 0; y < i.h; ++y) for (int x = 0; x < i.w; ++x) Put(i.At(x, y), Sample(src, x - d.x / 2, y - d.y / 2));
    Smear(i, PassesFor(len), 'a', [&](int x, int y, double t) { return Vec2{ x + d.x * t, y + d.y * t }; });
}
int ModeNumber(const std::string& m) { return m == "add" ? 1 : m == "screen" ? 2 : m == "sub" ? 3 : m == "mul" ? 4 : m == "key" ? 5 : 0; }
void Capsule(Img& i, Vec2 a, Vec2 b, double r0, double r1, double soft, Color c0, Color c1, double alpha, const std::string& mode) {
    const double big = std::max(r0, r1) + 1;
    if (big <= 1 || alpha <= 0) return;
    if (i.onCard) { i.onCard->all.push_back({ a, b, r0, r1, soft, alpha, c0, c1, Thing::Capsule, ModeNumber(mode) }); return; }
    const int x0 = std::max(0, (int)std::floor(std::min(a.x, b.x) - big)), x1 = std::min(i.w - 1, (int)std::ceil(std::max(a.x, b.x) + big));
    const int y0 = std::max(0, (int)std::floor(std::min(a.y, b.y) - big)), y1 = std::min(i.h - 1, (int)std::ceil(std::max(a.y, b.y) + big));
    const Vec2 ab = b - a;
    if (ab.IsZero()) {   // a dot: the same all round, so each line only goes as far as it reaches
        const double reach2 = (r0 + 0.5) * (r0 + 0.5), edge = std::max(1.0, r0 * soft), most = r0 < 0.5 ? r0 * 2 : 1;
        const Color c = c0.Mix(c1, 0.f);
        With(mode, [&](auto lay) {
            for (int y = y0; y <= y1; ++y) {
                const double dy = y - a.y, left = reach2 - dy * dy;
                if (left <= 0) continue;
                const double half = std::sqrt(left);
                float* d = i.At(0, y);
                for (int x = std::max(x0, (int)std::floor(a.x - half)), e = std::min(x1, (int)std::ceil(a.x + half)); x <= e; ++x) {
                    const double dx = x - a.x, cover = most * std::clamp((r0 + 0.5 - std::sqrt(dx * dx + dy * dy)) / edge, 0.0, 1.0);
                    if (cover <= 0) continue;
                    const float al = Sat(cover * alpha * c.a);
                    lay(d + (size_t)x * 4, P4{ c.r * al, c.g * al, c.b * al, al });
                }
            }
        });
        return;
    }
    const double l2 = std::max(1e-9, ab.Len2());
    With(mode, [&](auto lay) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const Vec2 p{ (double)x, (double)y };
                const double t = std::clamp(Dot(p - a, ab) / l2, 0.0, 1.0);
                const double r = r0 + (r1 - r0) * t, d = Dist(p, a + ab * t);
                if (d > r + 1) continue;
                const double edge = std::max(1.0, r * soft);
                const double cover = (r < 0.5 ? r * 2 : 1) * std::clamp((r + 0.5 - d) / edge, 0.0, 1.0);
                if (cover <= 0) continue;
                const Color c = c0.Mix(c1, (float)t);
                const float al = Sat(cover * alpha * c.a);
                lay(i.At(x, y), P4{ c.r * al, c.g * al, c.b * al, al });
            }
    });
}
bool Paint(Img& out, double s, Vec2 origin, const std::function<void(Gfx&)>& draw);
Vec2 Fx::Moved::To(Vec2 p) const { return on ? mid + by + Rotate((p - mid) * z, {}, turn) : p; }
Vec2 Fx::Moved::From(Vec2 p) const { return on ? mid + Rotate(p - mid - by, {}, -turn) / z : p; }
Fx::Moved Fx::Where() const {
    Moved m;
    m.by = Vec2{ N("fx.movex") * s, N("fx.movey") * s };
    m.mid = Vec2{ L + W / 2, Tp + H / 2 };
    m.z = std::max(0.01, N("fx.movescale") / 100);
    m.turn = Rad(N("fx.moveturn"));
    m.on = std::fabs(m.by.x) + std::fabs(m.by.y) > 1e-6 || std::fabs(m.z - 1) > 1e-6 || std::fabs(m.turn) > 1e-6;
    return m;
}
Shape Tintable(const Shape& s) {
    Shape w = s;
    w.gradient.type = GradientType::None;
    w.fill = Color::Rgb(0xFFFFFF, s.fill.a);
    if (0.3f * s.stroke.r + 0.59f * s.stroke.g + 0.11f * s.stroke.b > 0.25f) w.stroke = Color::Rgb(0xFFFFFF, s.stroke.a);
    return w;
}
Img Graphic(const Node* fx, bool tinted) {
    const std::string id = fxp::Str(fx, "fx.graphic");
    if (id.empty() || !fx->parent) return {};
    for (auto& c : fx->parent->children) {
        if (c->id != id || !c->support || !c->shape || c->shape->points.size() < 2) continue;
        Rect b = c->shape->Bounds();
        const double line = c->shape->strokeOn ? c->shape->strokeWidth / 2 : 0;   // (its outline belongs to it)
        b = { b.l - line, b.t - line, b.r + line, b.b + line };
        const Shape drawn = tinted ? Tintable(*c->shape) : *c->shape;
        const double z = 64 / std::max({ 1.0, b.W(), b.H() });
        // the same shape is the same picture: made once
        std::string key;
        const auto add = [&key](const void* p, size_t n) { key.append((const char*)p, n); };
        for (const PathPoint& q : drawn.points) { const double v[] = { q.p.x, q.p.y, q.in.x, q.in.y, q.out.x, q.out.y }; add(v, sizeof v); }
        for (const GradientStop& q : drawn.gradient.stops) { const double v[] = { q.offset, q.color.r, q.color.g, q.color.b, q.color.a, q.opacity }; add(v, sizeof v); }
        const double rest[] = { (double)drawn.points.size(), (double)drawn.closed, (double)drawn.fillOn, drawn.fill.r, drawn.fill.g, drawn.fill.b, drawn.fill.a, (double)drawn.gradient.type,
                                drawn.gradient.from.x, drawn.gradient.from.y, drawn.gradient.to.x, drawn.gradient.to.y, (double)drawn.strokeOn, drawn.stroke.r, drawn.stroke.g, drawn.stroke.b,
                                drawn.stroke.a, drawn.strokeWidth, (double)drawn.cap };
        add(rest, sizeof rest);
        static std::map<std::string, Img> known;
        if (const auto it = known.find(key); it != known.end()) return it->second;
        Img g(std::max(2, (int)std::ceil(b.W() * z) + 2), std::max(2, (int)std::ceil(b.H() * z) + 2));
        const Shape* s = &drawn;
        if (Paint(g, z, { b.l - 1 / z, b.t - 1 / z }, [s](Gfx& pg) { DrawShape(pg, *s, 1.f); })) {
            if (known.size() > 100) known.clear();
            return known[key] = g;
        }
    }
    return {};
}
void Stamp(Img& i, const Img& g, Vec2 p, double r, double turn, double alpha, const std::string& mode, const Color* tint) {
    const double z = g.w / std::max(0.8, 2 * r), far_ = std::hypot(g.w, g.h) / z / 2 + 1;
    const float a = Sat(alpha);
    if (i.onCard) {
        if (!i.onCard->own.w) i.onCard->own = g;   // (an Effect has one)
        i.onCard->all.push_back({ p, p, r, r, 0, a, tint ? *tint : Color{}, Color{}, Thing::Own, ModeNumber(mode), turn, tint ? 1 : 0 });
        return;
    }
    const double sn = std::sin(-turn), cs = std::cos(-turn);
    With(mode, [&](auto lay) {
        for (int y = std::max(0, (int)(p.y - far_)); y <= std::min(i.h - 1, (int)(p.y + far_)); ++y)
            for (int x = std::max(0, (int)(p.x - far_)); x <= std::min(i.w - 1, (int)(p.x + far_)); ++x) {
                const Vec2 to = Vec2{ (double)x, (double)y } - p;
                const Vec2 q = Vec2{ p.x + to.x * cs - to.y * sn, p.y + to.x * sn + to.y * cs } - p;   // (Rotate, its sine taken once)
                const double gx = q.x * z + g.w / 2.0, gy = q.y * z + g.h / 2.0;
                if (gx < -1 || gy < -1 || gx > g.w || gy > g.h) continue;
                const P4 v = Sample(g, gx, gy);
                if (v.a > 0) lay(i.At(x, y), tint ? P4{ tint->r * v.r * a, tint->g * v.g * a, tint->b * v.b * a, v.a * a } : P4{ v.r * a, v.g * a, v.b * a, v.a * a });
            }
    });
}
void Splat(Img& i, const std::string& kind, Vec2 p, Vec2 dir, double r, double turn, Color c, double alpha, const std::string& mode) {
    if (kind == "soft") { Capsule(i, p, p, r, r, 1, c, c, alpha, mode); return; }
    if (kind == "streak") { Capsule(i, p - dir * (r * 3), p, 0.3, std::max(0.5, r * 0.5), 0.3, c, c, alpha, mode); return; }
    if (kind == "circle") { Capsule(i, p, p, r, r, 0, c, c, alpha, mode); return; }
    if (i.onCard) { i.onCard->all.push_back({ p, p, r, r, 0, alpha, c, c, kind == "square" ? Thing::Square : Thing::Star, ModeNumber(mode), turn }); return; }
    const int x0 = std::max(0, (int)(p.x - r * 1.5)), x1 = std::min(i.w - 1, (int)(p.x + r * 1.5) + 1);
    const int y0 = std::max(0, (int)(p.y - r * 1.5)), y1 = std::min(i.h - 1, (int)(p.y + r * 1.5) + 1);
    const bool square = kind == "square";
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const Vec2 q = Rotate({ (double)x, (double)y }, p, -turn) - p;
            double in;
            if (square) in = r + 0.5 - std::max(std::fabs(q.x), std::fabs(q.y));
            else {   // a five-pointed star
                const double a = Fract((std::atan2(q.x, -q.y) / (2 * kPi)) * 5 + 0.5) - 0.5;
                in = (r * (1 - 1.1 * std::fabs(a)) + 0.5 - q.Len());
            }
            const float al = Sat(std::clamp(in, 0.0, 1.0) * alpha * c.a);
            if (al > 0) Blend(i.At(x, y), { c.r * al, c.g * al, c.b * al, al }, mode);
        }
}
Line Outline(const Shape* s, const Rect& box, double scale, double pad) {
    Line l;
    if (s && s->points.size() >= 2) { l.p = s->Flatten(1.0); l.closed = s->closed; }
    else l.p = { { box.l, box.t }, { box.r, box.t }, { box.r, box.b }, { box.l, box.b } };
    if (l.closed && !l.p.empty()) l.p.push_back(l.p.front());
    for (auto& q : l.p) q = { (q.x - box.l + pad) * scale, (q.y - box.t + pad) * scale };
    for (size_t k = 0; k < l.p.size(); ++k) { if (k) l.len += Dist(l.p[k - 1], l.p[k]); l.at.push_back(l.len); }
    return l;
}
Vec2 On(const Line& l, double d) {
    if (l.p.size() < 2 || l.len <= 0) return l.p.empty() ? Vec2{} : l.p[0];
    d = l.closed ? Fract(d / l.len) * l.len : std::clamp(d, 0.0, l.len);
    size_t k = (size_t)(std::upper_bound(l.at.begin(), l.at.end(), d) - l.at.begin());
    k = std::clamp<size_t>(k, 1, l.p.size() - 1);
    const double seg = l.at[k] - l.at[k - 1];
    return Lerp(l.p[k - 1], l.p[k], seg > 0 ? (d - l.at[k - 1]) / seg : 0);
}
void RgbToHsl(const double c[4], double& h, double& s, double& l) {
    const double mx = std::max({ c[0], c[1], c[2] }), mn = std::min({ c[0], c[1], c[2] }), d = mx - mn;
    l = (mx + mn) / 2;
    s = d < 1e-9 ? 0 : d / (1 - std::fabs(2 * l - 1) + 1e-9);
    h = d < 1e-9 ? 0 : mx == c[0] ? std::fmod((c[1] - c[2]) / d + 6, 6.0) : mx == c[1] ? (c[2] - c[0]) / d + 2 : (c[0] - c[1]) / d + 4;
    h *= 60;
}
void HslToRgb(double h, double s, double l, double c[4]) {
    h = std::fmod(std::fmod(h, 360) + 360, 360) / 60;
    const double q = (1 - std::fabs(2 * l - 1)) * s, x = q * (1 - std::fabs(std::fmod(h, 2) - 1)), m = l - q / 2;
    const double t[6][3] = { { q, x, 0 }, { x, q, 0 }, { 0, q, x }, { 0, x, q }, { x, 0, q }, { q, 0, x } };
    const int k = std::min(5, (int)h);
    for (int n = 0; n < 3; ++n) c[n] = t[k][n] + m;
}
double Done(const Node* fx, double ms) {
    if (!fxp::On(fx, "fx.auto")) return fxp::Num(fx, "fx.done", ms) / 100;
    const double dur = std::max(1.0, fxp::Num(fx, "fx.duration", ms) * 1000), hold = fxp::Num(fx, "fx.hold", ms) * 1000;
    double t = std::fmod(ms, 2 * (dur + hold));
    if (t < hold) return 0;
    if ((t -= hold) < dur) return t / dur;
    if ((t -= dur) < hold) return 1;
    return 1 - (t - hold) / dur;
}
double Wave(const std::string& type, double p) {   // one wave a unit, -1..1
    const double f = Fract(p);
    if (type == "square") return f < 0.5 ? 1 : -1;
    if (type == "triangle") return 1 - 4 * std::fabs(Fract(p + 0.25) - 0.5);
    if (type == "saw") return 2 * f - 1;
    if (type == "circle") { const double u = Fract(p * 2) * 2 - 1; return (f < 0.5 ? 1 : -1) * std::sqrt(std::max(0.0, 1 - u * u)); }
    if (type == "semi") { const double u = f * 2 - 1; return 2 * std::sqrt(std::max(0.0, 1 - u * u)) - 1; }
    if (type == "uncircle") { const double u = Fract(p * 2) * 2 - 1; return (f < 0.5 ? 1 : -1) * (1 - std::sqrt(std::max(0.0, 1 - u * u))); }
    if (type == "noise") return Rnd((int64_t)std::floor(p * 8)) * 2 - 1;
    if (type == "smooth") return Noise3(p * 4, 0, 0, 7) * 2 - 1;
    return std::sin(2 * kPi * p);
}

} // namespace fz::fxr
