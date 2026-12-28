// Drawing without Direct2D (Windows XP, Vista without its update): how much of every pixel a shape covers.
#pragma once
#include <functional>
#include <vector>

namespace fz::old {

struct Pt { double x = 0, y = 0; };
struct Matrix {
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    Pt Of(Pt p) const { return { p.x * a + p.y * c + e, p.x * b + p.y * d + f }; }
    Matrix Then(const Matrix& m) const { return { a * m.a + b * m.c, a * m.b + b * m.d, c * m.a + d * m.c, c * m.b + d * m.d, e * m.a + f * m.c + m.e, e * m.b + f * m.d + m.f }; }
    bool Back(Matrix& out) const;   // false: it folds everything flat
    double Scale() const;           // how much longer things get, about
};

struct Line { std::vector<Pt> p; bool closed = true, filled = true; };
using Lines = std::vector<Line>;

// A curve as short straight pieces, none further than `off` from it (the first point is there already).
void Curve(std::vector<Pt>& out, Pt a, Pt b, Pt c, Pt d, double off);

struct Pen {
    double width = 1, miter = 10, dashFrom = 0;
    int start = 0, end = 0, dash = 0;   // caps: 0 flat, 1 square, 2 round, 3 pointed
    int join = 0;                       // 0 miter, 1 bevel, 2 round
    std::vector<double> dashes;         // in widths
};
// The outline a pen leaves: pieces that lie over one another, all turning the same way.
Lines Stroke(const Lines& of, const Pen& pen, double off);

struct Box { int l = 0, t = 0, r = 0, b = 0; };
// Tells row(y, from, to, cover) for every row it touches inside `in`: cover[x - from] = 0..1.
void Fill(const Lines& shape, bool evenOdd, const Box& in, const std::function<void(int, int, int, const float*)>& row);
bool Inside(const Lines& shape, bool evenOdd, Pt p);

} // namespace fz::old
