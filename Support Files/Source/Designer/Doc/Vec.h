// 2D vector maths used by shapes, tools and the canvas.
#pragma once
#include <cmath>

namespace fz {

struct Vec2 {
    double x = 0, y = 0;
    Vec2() = default;
    Vec2(double x_, double y_) : x(x_), y(y_) {}
    Vec2 operator+(Vec2 o) const { return { x + o.x, y + o.y }; }
    Vec2 operator-(Vec2 o) const { return { x - o.x, y - o.y }; }
    Vec2 operator*(double s) const { return { x * s, y * s }; }
    Vec2 operator/(double s) const { return { x / s, y / s }; }
    Vec2 operator-() const { return { -x, -y }; }
    Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }
    bool operator==(Vec2 o) const { return x == o.x && y == o.y; }
    bool operator!=(Vec2 o) const { return !(*this == o); }
    double Len() const { return std::sqrt(x * x + y * y); }
    double Len2() const { return x * x + y * y; }
    Vec2 Norm() const { double l = Len(); return l > 1e-12 ? Vec2{ x / l, y / l } : Vec2{}; }
    Vec2 Perp() const { return { -y, x }; }
    bool IsZero() const { return x == 0 && y == 0; }
};

inline double Dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline double Cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
inline double Dist(Vec2 a, Vec2 b) { return (a - b).Len(); }
inline Vec2 Lerp(Vec2 a, Vec2 b, double t) { return a + (b - a) * t; }
inline Vec2 Rotate(Vec2 p, Vec2 c, double rad) {
    double s = std::sin(rad), co = std::cos(rad);
    Vec2 d = p - c;
    return { c.x + d.x * co - d.y * s, c.y + d.x * s + d.y * co };
}

struct Rect {
    double l = 0, t = 0, r = 0, b = 0;
    double W() const { return r - l; }
    double H() const { return b - t; }
    Vec2 Center() const { return { (l + r) / 2, (t + b) / 2 }; }
    bool Contains(Vec2 p) const { return p.x >= l && p.x <= r && p.y >= t && p.y <= b; }
    bool Empty() const { return r <= l || b <= t; }
    void Add(Vec2 p) { if (p.x < l) l = p.x; if (p.x > r) r = p.x; if (p.y < t) t = p.y; if (p.y > b) b = p.y; }
    static Rect FromPoint(Vec2 p) { return { p.x, p.y, p.x, p.y }; }
    static Rect FromCorners(Vec2 a, Vec2 b) { return { std::fmin(a.x, b.x), std::fmin(a.y, b.y), std::fmax(a.x, b.x), std::fmax(a.y, b.y) }; }
    Rect Inset(double d) const { return { l + d, t + d, r - d, b - d }; }
    Rect Inset(double dx, double dy) const { return { l + dx, t + dy, r - dx, b - dy }; }
    bool Intersects(const Rect& o) const { return l <= o.r && r >= o.l && t <= o.b && b >= o.t; }
};

constexpr double kPi = 3.14159265358979323846;

} // namespace fz
