// The addon export: what the game can't do to a vector picture by itself, written out as pictures.
//   Turning  a vector object can't turn in game, so a Component that turns is drawn at even steps of its turn
//            (MakeTurns). A shape that looks the same after 1/n of a turn, such as a gear, needs only that part.
//   Soft     the drop shadow and the outer glow, one picture a step, each solid: the addon gives every one its own
//            opacity (MakeSoft), so the edge fades whatever the game makes of an opacity written in a picture.
#include "Model.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sx {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kMostTurns = 72;

Shape Turned(const Shape& s, Pt c, double rad, double dx, double dy) {
    FZ_TRACE();
    Shape o = s;
    const double co = std::cos(rad), si = std::sin(rad);
    auto go = [&](double& x, double& y) {
        const double a = x - c.x, b = y - c.y;
        x = c.x + a * co - b * si + dx;
        y = c.y + a * si + b * co + dy;
    };
    for (Node& n : o.nodes) { go(n.x, n.y); go(n.inX, n.inY); go(n.outX, n.outY); }
    go(o.fill.x1, o.fill.y1);
    go(o.fill.x2, o.fill.y2);
    return o;
}

double ToSegment(Pt p, Pt a, Pt b) {
    const double dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy;
    const double t = l > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l, 0.0, 1.0) : 0;
    return std::hypot(p.x - a.x - dx * t, p.y - a.y - dy * t);
}

// How many times in a full turn about c the shapes look the same (1 = only after all of it).
int Folds(const std::vector<const Shape*>& shapes, Pt c) {
    FZ_TRACE();
    int all = 0;
    for (const Shape* s : shapes) {
        if (s->hasFill && s->fill.stops.size() >= 2 && s->fill.style != 2) return 1;   // a slanting gradient turns with it
        if (s->hasFill && s->fill.style == 2 && std::hypot(s->fill.x1 - c.x, s->fill.y1 - c.y) > 0.5) return 1;
        bool closed = false;
        const Poly p = Flatten(*s, closed);
        if (p.size() < 3) return 1;
        const size_t segs = closed ? p.size() : p.size() - 1;
        const size_t every = std::max<size_t>(1, p.size() / 160);
        int found = 1;
        for (int n = 72; n >= 2 && found == 1; --n) {
            const double co = std::cos(2 * kPi / n), si = std::sin(2 * kPi / n);
            bool same = true;
            for (size_t i = 0; same && i < p.size(); i += every) {
                const double a = p[i].x - c.x, b = p[i].y - c.y;
                const Pt q{ c.x + a * co - b * si, c.y + a * si + b * co };
                double gap = 1e9;
                for (size_t k = 0; k < segs && gap > 0.3; ++k) gap = std::min(gap, ToSegment(q, p[k], p[(k + 1) % p.size()]));
                same = gap <= 0.3;
            }
            if (same) found = n;
        }
        int a = all, b = found;   // several shapes: what they all have in common
        while (b) { const int t = a % b; a = b; b = t; }
        all = a;
        if (all == 1) return 1;
    }
    return std::max(1, all);
}

} // namespace

void MakeTurns(OutLayer& l, const std::wstring& base, std::vector<std::pair<std::wstring, std::wstring>>& files) {
    FZ_TRACE();
    // about the middle of what is drawn (its box is rounded to whole pixels and has room for a shadow)
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9, line = 0;
    std::vector<Poly> flat;
    for (const Shape* s : l.shapes) {
        bool closed = false;
        flat.push_back(Flatten(*s, closed));
        for (const Pt& p : flat.back()) { x0 = std::min(x0, p.x); y0 = std::min(y0, p.y); x1 = std::max(x1, p.x); y1 = std::max(y1, p.y); }
        line = std::max(line, s->strokeWidth / 2);
    }
    if (x1 < x0) return;
    const Pt c{ (x0 + x1) / 2, (y0 + y1) / 2 };
    double reach = 0;
    for (const Poly& f : flat) for (const Pt& p : f) reach = std::max(reach, std::hypot(p.x - c.x, p.y - c.y));
    const int folds = Folds(l.shapes, c);
    // so many that nothing moves more than about 3/4 px from one to the next
    const int n = std::clamp((int)std::ceil(reach * 2 * kPi / folds / 0.75), 4, kMostTurns);
    const int side = 2 * (int)std::ceil(reach + line + 1);
    l.turnRound = 360.0 / folds;
    l.turnSide = side;
    l.turnX = c.x - (l.x0 + l.x1) / 2.0;
    l.turnY = c.y - (l.y0 + l.y1) / 2.0;
    l.turnCount = n;
    l.turnSvg = base + L"-t%02d.svg";
    if (folds < 8) { l.softSvg.clear(); l.softAlpha.clear(); }   // (a shadow stays where it is, which only suits a round shape)
    for (int k = 0; k < n; ++k) {
        std::wstring defs, body;
        int counter = 0;
        for (const Shape* s : l.shapes)
            body += ShapeElements(Turned(*s, c, 2 * kPi / folds * k / n, side / 2.0 - c.x, side / 2.0 - c.y), 0, 0, defs, counter, 0);
        wchar_t num[8];
        std::swprintf(num, 8, L"%02d", k + 1);
        files.push_back({ base + L"-t" + num + L".svg", SvgDocument(side, side, defs, body) });
    }
}

void MakeSoft(OutLayer& l, const std::wstring& base, std::vector<std::pair<std::wstring, std::wstring>>& files) {
    FZ_TRACE();
    const fz::look::Fx fx = LayerLook(l.item);
    l.softSvg.clear();
    l.softAlpha.clear();
    auto pieces = [&](const fz::Color& c, double size, fz::Vec2 o, bool filled) {
        const std::wstring hex = fz::Widen(c.ToHex(false));
        for (int k = fz::look::kSteps; k >= 1; --k) {
            std::wstring body;
            for (const Shape* s : l.shapes) {
                if (s->nodes.size() < 2) continue;
                body += L"  <path d=\"" + PathDataOf(*s, l.x0 - o.x, l.y0 - o.y) + L"\" fill=\"" + (filled && k == 1 && s->closed ? hex : std::wstring(L"none")) +
                        L"\" stroke=\"" + hex + L"\" stroke-width=\"" + Num(fz::look::StepWidth(size, k)) + L"\" stroke-linejoin=\"round\" stroke-linecap=\"round\"/>\n";
            }
            if (body.empty()) continue;
            l.softAlpha.push_back(fz::look::StepAlpha(c.a, k));
            wchar_t num[8];
            std::swprintf(num, 8, L"%02d", (int)l.softAlpha.size());
            files.push_back({ base + L"-g" + num + L".svg", SvgDocument(l.x1 - l.x0, l.y1 - l.y0, L"", body) });
        }
    };
    if (fx.shadow) pieces(fx.shadowColor, fx.shadowSize, fx.ShadowOffset(), true);
    if (fx.outer) pieces(fx.outerColor, fx.outerSize, {}, false);
    if (!l.softAlpha.empty()) l.softSvg = base + L"-g%02d.svg";
}

} // namespace sx
