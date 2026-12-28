// Self-test steps (--selftest) for Pathing (checklist 1.3): the tool through real clicks
// on a bar, and the path builder on straight, slanted, zig-zag, curved and round bars.
#include "SelfTestKit.h"
#include "Core/Trace.h"
#include "Tools/BarPath.h"
#include "Tools/ToolHelpers.h"
#include "Ui/CanvasPanel.h"
#include "Export/Layout/Model.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Ui/Presets.h"
#include "Render/ImageOut.h"
#include <d2d1.h>
#include <algorithm>
#include <cmath>

namespace fz::selftest::kit {

namespace {

constexpr double kPi = 3.14159265358979323846;

bool Inside(const std::vector<Vec2>& poly, Vec2 p) {
    bool in = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
        if ((poly[i].y > p.y) != (poly[j].y > p.y) &&
            p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x) in = !in;
    return in;
}

double DistToLine(const std::vector<Vec2>& line, Vec2 p) {
    double best = 1e18;
    for (size_t i = 0; i + 1 < line.size(); ++i) {
        Vec2 a = line[i], b = line[i + 1], ab = b - a;
        double t = std::clamp(((p - a).x * ab.x + (p - a).y * ab.y) / std::max(1e-12, ab.x * ab.x + ab.y * ab.y), 0.0, 1.0);
        best = std::min(best, Dist(p, a + ab * t));
    }
    return best;
}

// A band of the given width around a centre line: top chain forward, bottom chain back.
Shape Band(const std::vector<Vec2>& centre, double width) {
    Shape s;
    s.closed = true;
    std::vector<Vec2> top, bottom;
    for (size_t i = 0; i < centre.size(); ++i) {
        Vec2 d = i + 1 < centre.size() ? centre[i + 1] - centre[i] : centre[i] - centre[i - 1];
        if (i > 0 && i + 1 < centre.size()) d = centre[i + 1] - centre[i - 1];
        double l = std::max(1e-9, d.Len());
        Vec2 nrm{ -d.y / l, d.x / l };
        // Mitre so the band keeps its width at the bends.
        double scale = 1;
        if (i > 0 && i + 1 < centre.size()) {
            Vec2 a = centre[i] - centre[i - 1];
            double la = std::max(1e-9, a.Len());
            Vec2 na{ -a.y / la, a.x / la };
            scale = 1 / std::max(0.3, na.x * nrm.x + na.y * nrm.y);
        }
        top.push_back(centre[i] + nrm * (width / 2 * scale));
        bottom.push_back(centre[i] - nrm * (width / 2 * scale));
    }
    for (auto& p : top) { PathPoint q; q.p = p; s.points.push_back(q); }
    for (auto it = bottom.rbegin(); it != bottom.rend(); ++it) { PathPoint q; q.p = *it; s.points.push_back(q); }
    return s;
}

// A bar along a centre line with rounded ends (Circle Straight's bars). The outline is the top
// side, 7 points round the end, the bottom side back, 7 points round the start; the tip of each
// rounded end is a point of the shape (EndTip / StartTip give its index).
Shape RoundBand(const std::vector<Vec2>& centre, double width) {
    Shape b = Band(centre, width);
    const size_t n = centre.size();
    std::vector<Vec2> top, bottom;
    for (size_t i = 0; i < n; ++i) top.push_back(b.points[i].p);
    for (size_t i = 0; i < n; ++i) bottom.push_back(b.points[2 * n - 1 - i].p);
    auto cap = [&](Vec2 c, Vec2 from, Vec2 to, Vec2 out) {
        std::vector<Vec2> r;
        const double h = width / 2;
        Vec2 a = (from - c) * (1 / std::max(1e-9, (from - c).Len()));
        (void)to;
        for (int k = 1; k <= 7; ++k) {
            const double t = k * kPi / 8;
            r.push_back(c + a * (h * std::cos(t)) + out * (h * std::sin(t)));
        }
        return r;
    };
    auto unit = [](Vec2 v) { return v * (1 / std::max(1e-9, v.Len())); };
    Shape s;
    s.closed = true;
    auto put = [&](Vec2 v) { PathPoint q; q.p = v; s.points.push_back(q); };
    for (auto& v : top) put(v);
    for (auto& v : cap(centre[n - 1], top[n - 1], bottom[n - 1], unit(centre[n - 1] - centre[n - 2]))) put(v);
    for (size_t i = n; i-- > 0;) put(bottom[i]);
    for (auto& v : cap(centre[0], bottom[0], top[0], unit(centre[0] - centre[1]))) put(v);
    return s;
}
int EndTip(size_t n) { return (int)n + 3; }
int StartTip(size_t n) { return (int)(2 * n + 7 + 3); }

// One of Circle Straight's bars: from its start below the portrait's right, round the portrait
// (centre 515,540), an S-bend out of the top, then the long straight to the right.
std::vector<Vec2> CircleStraightLine(double r, double startDeg, double straightY, double endX) {
    std::vector<Vec2> c;
    for (int k = 0; k <= 60; ++k) {
        const double t = (startDeg + (-270.0 - startDeg) * k / 60.0) * kPi / 180;
        c.push_back({ 515 + r * std::cos(t), 540 - r * std::sin(t) });
    }
    const Vec2 top = c.back();
    for (int k = 1; k <= 14; ++k) {
        const double u = k / 14.0;
        c.push_back({ top.x + (860 - top.x) * u, top.y + (straightY - top.y) * (u * u * (3 - 2 * u)) });
    }
    const Vec2 e = c.back();
    for (int k = 1; k <= 12; ++k) c.push_back({ e.x + (endX - e.x) * k / 12.0, e.y });
    return c;
}

struct PathScore { bool inside = true; double offCentre = 0, jump = 0; size_t n = 0; Vec2 worst{}; };

PathScore Score(const std::vector<Vec2>& centre, double width) {
    Shape s = Band(centre, width);
    int n = (int)centre.size();
    OutlinePos a{ 2 * n - 1, 0.5 }, b{ n - 1, 0.5 };   // the two short ends
    auto path = MakeBarPath(s, a, b);
    PathScore r;
    r.n = path.size();
    std::vector<Vec2> poly;
    for (auto& p : s.points) poly.push_back(p.p);
    for (size_t i = 1; i + 1 < path.size(); ++i) {
        if (!Inside(poly, path[i])) r.inside = false;
        double dc = DistToLine(centre, path[i]);
        if (dc > r.offCentre) { r.offCentre = dc; r.worst = path[i]; }
    }
    // Steadiness: nudge one outline point by 1 unit; no part of the path may jump far.
    Shape s2 = s;
    s2.points[(size_t)n / 2].p = s2.points[(size_t)n / 2].p + Vec2{ 1, 1 };
    auto path2 = MakeBarPath(s2, a, b);
    for (size_t i = 0; i < std::min(path.size(), path2.size()); ++i) r.jump = std::max(r.jump, Dist(path[i], path2[i]));
    return r;
}

std::string Fmt(const Rect& r, const std::vector<Vec2>& bp, bool busy) {
    char d[200];
    snprintf(d, sizeof d, "box %.0f,%.0f-%.0f,%.0f; path %zu from %.1f,%.1f to %.1f,%.1f; busy %d", r.l, r.t, r.r, r.b, bp.size(),
             bp.empty() ? 0.0 : bp.front().x, bp.empty() ? 0.0 : bp.front().y, bp.empty() ? 0.0 : bp.back().x, bp.empty() ? 0.0 : bp.back().y, busy ? 1 : 0);
    return d;
}

} // namespace

void AddPathingSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;
    CanvasPanel& c = w.canvas;

    // The path builder on every kind of bar: inside the region, through the middle, steady.
    st.push_back([&] {
        struct Case { const char* name; std::vector<Vec2> centre; };
        std::vector<Case> cases;
        cases.push_back({ "straight", { { 0, 0 }, { 100, 0 }, { 200, 0 }, { 300, 0 } } });
        cases.push_back({ "slanted", { { 0, 0 }, { 100, 40 }, { 200, 80 }, { 300, 120 } } });
        cases.push_back({ "zig-zag", { { 0, 0 }, { 80, 60 }, { 160, 0 }, { 240, 60 }, { 320, 0 } } });
        std::vector<Vec2> curve, round;
        for (int i = 0; i <= 24; ++i) { double a = kPi * i / 24; curve.push_back({ 200 - 150 * std::cos(a), -80 * std::sin(a) }); }
        for (int i = 0; i <= 40; ++i) { double a = kPi * 0.75 + kPi * 1.5 * i / 40; round.push_back({ 150 * std::cos(a), 150 * std::sin(a) }); }
        cases.push_back({ "curved", curve });
        cases.push_back({ "round (RPM meter)", round });
        const double width = 24;
        for (auto& k : cases) {
            PathScore r = Score(k.centre, width);
            char d[160];
            snprintf(d, sizeof d, "%zu samples, off centre %.2f at (%.1f,%.1f), jump %.2f%s", r.n, r.offCentre, r.worst.x, r.worst.y, r.jump, r.inside ? "" : ", LEFT THE REGION");
            Check(r.n > 8 && r.inside && r.offCentre <= width * 0.2,
                  std::string("Bar path, ") + k.name + ": made through the middle, inside the region", d);
            Check(r.jump <= 2.0, std::string("Bar path, ") + k.name + ": steady when the shape changes a little", d);
        }
    });

    // Complex shapes (not bars): the path from the green point to the red one runs through the
    // middle of the shape, never leaves it, goes round notches; the picture shows each one.
    st.push_back([&] {
        // straight: the straight line from green to red is inside the shape, so the path is that line
        struct Case { const char* name; std::vector<Vec2> pts; OutlinePos a, b; bool straight = false; };
        std::vector<Case> cases;
        {   // the triangle with a curved notch out of its right side (as drawn by hand)
            std::vector<Vec2> t{ { 0, 0 }, { 280, 0 } };
            for (int k = 1; k < 12; ++k) {      // notch: in from the right side and back out
                const double u = k / 12.0;
                Vec2 on = Lerp(Vec2{ 280, 0 }, Vec2{ 190, 210 }, 0.15 + 0.45 * u);
                t.push_back(on + Vec2{ -55 * std::sin(u * kPi), -10 * std::sin(u * kPi) });
            }
            t.push_back({ 190, 210 });
            const int n = (int)t.size();
            cases.push_back({ "notched triangle, side to side", t, { n - 1, 0.45 }, { 6, 0.5 }, true });
            cases.push_back({ "notched triangle, round the notch", t, { n - 1, 0.95 }, { 1, 0.0 }, false });
        }
        cases.push_back({ "diamond", { { 150, 0 }, { 300, 110 }, { 150, 220 }, { 0, 110 } }, { 3, 0.5 }, { 1, 0.5 }, true });
        cases.push_back({ "diamond, corner to corner", { { 150, 0 }, { 300, 110 }, { 150, 220 }, { 0, 110 } }, { 3, 0.0 }, { 1, 0.0 }, true });
        // the walk's region (an uneven diamond) from point 1 to point 3, as the walk clicks it
        cases.push_back({ "uneven diamond, corner to corner", { { 0, 30 }, { 170, 0 }, { 310, 170 }, { 80, 230 } }, { 0, 0.0 }, { 2, 0.0 }, true });
        cases.push_back({ "L", { { 0, 0 }, { 70, 0 }, { 70, 160 }, { 280, 160 }, { 280, 230 }, { 0, 230 } }, { 0, 0.5 }, { 3, 0.5 } });
        {
            std::vector<Vec2> star;
            for (int k = 0; k < 10; ++k) {
                const double r = k % 2 ? 55 : 140, ang = -kPi / 2 + k * kPi / 5;
                star.push_back({ 150 + r * std::cos(ang), 150 + r * std::sin(ang) });
            }
            cases.push_back({ "star, arm to arm", star, { 0, 0.0 }, { 4, 0.0 } });
        }
        cases.push_back({ "arrow", { { 0, 70 }, { 170, 70 }, { 170, 0 }, { 300, 120 }, { 170, 240 }, { 170, 170 }, { 0, 170 } }, { 6, 0.5 }, { 3, 0.0 } });
        std::vector<std::vector<Vec2>> paths;
        std::vector<Shape> shapes;
        for (auto& k : cases) {
            Shape sh; sh.closed = true;
            for (auto& v : k.pts) { PathPoint q; q.p = v; sh.points.push_back(q); }
            auto path = MakeBarPath(sh, k.a, k.b);
            const Vec2 S = sh.SegmentPoint(k.a.segment, k.a.t), E = sh.SegmentPoint(k.b.segment, k.b.t);
            bool inside = path.size() >= 2;
            double clear = 1e300, widest = 0, len = 0;
            for (size_t i = 1; i + 1 < path.size(); ++i) if (!Inside(k.pts, path[i])) inside = false;
            auto edgeDist = [&](Vec2 p) {
                double d = 1e300;
                for (size_t i = 0, j = k.pts.size() - 1; i < k.pts.size(); j = i++) d = std::min(d, DistToLine({ k.pts[j], k.pts[i] }, p));
                return d;
            };
            for (size_t i = path.size() / 8; i + path.size() / 8 < path.size(); ++i) clear = std::min(clear, edgeDist(path[i]));
            for (double y = -20; y < 260; y += 3) for (double x = -20; x < 320; x += 3) if (Inside(k.pts, { x, y })) widest = std::max(widest, edgeDist({ x, y }));
            for (size_t i = 1; i < path.size(); ++i) len += Dist(path[i - 1], path[i]);
            const bool ends = path.size() >= 2 && Dist(path.front(), S) < 1.0 && Dist(path.back(), E) < 1.0;
            // straight cases: every point on the line from green to red; the others keep off the outline
            double bend = 0;
            for (auto& q : path) bend = std::max(bend, DistToLine({ S, E }, q));
            const bool middle = k.straight ? bend < 0.5 : clear >= 8.0;
            const bool direct = len <= Dist(S, E) * 2.5 + 40;
            char d[260];
            snprintf(d, sizeof d, "%zu points, starts %.1f / ends %.1f from green / red, off the straight line %.1f, clear of the outline %.1f (widest %.1f), length %.0f for %.0f straight",
                     path.size(), path.empty() ? -1.0 : Dist(path.front(), S), path.empty() ? -1.0 : Dist(path.back(), E), bend, clear, widest, len, Dist(S, E));
            Check(inside && ends && middle && direct, std::string("Bar path, ") + k.name +
                  (k.straight ? ": a straight line from green to red (it fits inside the shape)" : ": from green to red round the shape's middle, inside it"), d);
            paths.push_back(path);
            shapes.push_back(sh);
        }
        // the picture: each shape with its path, green start and red end
        const int cellW = 340, cellH = 280;
        imageout::SavePng(paths::Join(S.folder, L"pathing_complex.png"), cellW * 3, cellH * 3, [&](ID2D1RenderTarget* rt) {
            rt->Clear(D2D1::ColorF(0x0E1320));
            ID2D1SolidColorBrush* br = nullptr;
            rt->CreateSolidColorBrush(D2D1::ColorF(0x3A86D9), &br);
            ID2D1Factory* f = nullptr; rt->GetFactory(&f);
            for (size_t i = 0; i < cases.size(); ++i) {
                const float ox = (float)(i % 3) * cellW + 20, oy = (float)(i / 3) * cellH + 20;
                auto P = [&](Vec2 v) { return D2D1::Point2F(ox + (float)v.x, oy + (float)v.y); };
                ID2D1PathGeometry* g = nullptr; f->CreatePathGeometry(&g);
                ID2D1GeometrySink* sk = nullptr; g->Open(&sk);
                sk->BeginFigure(P(cases[i].pts[0]), D2D1_FIGURE_BEGIN_FILLED);
                for (size_t k = 1; k < cases[i].pts.size(); ++k) sk->AddLine(P(cases[i].pts[k]));
                sk->EndFigure(D2D1_FIGURE_END_CLOSED); sk->Close(); sk->Release();
                br->SetColor(D2D1::ColorF(0x3A86D9, 0.75f)); rt->FillGeometry(g, br);
                br->SetColor(D2D1::ColorF(0x8FC1FF)); rt->DrawGeometry(g, br, 1.5f);
                g->Release();
                br->SetColor(D2D1::ColorF(0xF2C230));
                for (size_t k = 1; k < paths[i].size(); ++k) rt->DrawLine(P(paths[i][k - 1]), P(paths[i][k]), br, 2.5f);
                const Vec2 S = shapes[i].SegmentPoint(cases[i].a.segment, cases[i].a.t), E = shapes[i].SegmentPoint(cases[i].b.segment, cases[i].b.t);
                br->SetColor(D2D1::ColorF(0x2ECC71)); rt->FillEllipse(D2D1::Ellipse(P(S), 6, 6), br);
                br->SetColor(D2D1::ColorF(0xE74C3C)); rt->FillEllipse(D2D1::Ellipse(P(E), 6, 6), br);
            }
            f->Release(); br->Release();
        });
    });

    // The Pathing tool through clicks: snaps to points or line middles, Esc keeps the old
    // path, one undo step, and the path follows the bar when it's moved, stretched or turned.
    st.push_back([&] {
        Node* bar = nullptr;
        app().doc.Walk([&](Node* n) { if (!bar && n->level == Level::Component && n->action && n->shape && n->shape->closed) bar = n; });
        if (!bar) { Check(false, "Pathing: a bar in the test project"); return; }
        const std::string bid = bar->id;
        auto B = [&]() { return app().doc.Find(bid); };
        Options keep = app().opt;
        app().opt.snapOn = false;
        app().selected = { bid };
        c.ResetView();
        app().SetTool(ToolId::Pathing);
        Rect r = Bounds(B());
        double my = (r.t + r.b) / 2, px = 1 / c.zoom;
        // The preset's Health Bar: its ends are the tips of its rounded ends.
        const Vec2 lm = B()->shape->SegmentPoint(B()->shape->pathStart.segment, B()->shape->pathStart.t);
        const Vec2 rm = B()->shape->SegmentPoint(B()->shape->pathEnd.segment, B()->shape->pathEnd.t);
        const std::vector<Vec2> fileLine = B()->shape->barPath;   // the true centre line (from the project)
        const Shape original = *B()->shape;
        std::vector<Vec2> old = B()->shape->barPath;
        Click(c, W(lm.x + 0.5 * px, lm.y + 0.5 * px));   // on the start tip
        bool busy = app().ActiveTool()->Busy();
        Click(c, W(rm.x - 0.5 * px, rm.y - 0.5 * px));   // on the end tip
        auto& bp = B()->shape->barPath;
        bool snapped = !bp.empty() && Dist(bp.front(), lm) < 1.0 && Dist(bp.back(), rm) < 1.0;
        // round the ring, through the S-bend and along the straight: inside, on the centre line
        std::vector<Vec2> outl;
        for (const Vec2& q : B()->shape->Flatten(0.1)) outl.push_back(q);
        bool level = bp.size() > 10;
        double off = 0;
        Vec2 offAt{};
        for (size_t k = 1; k + 1 < bp.size(); ++k) {
            if (!Inside(outl, bp[k])) level = false;
            const double dk = DistToLine(fileLine, bp[k]);
            if (dk > off) { off = dk; offAt = bp[k]; }
        }
        level = level && off < 2.5;
        {
            std::string dump;
            for (auto& q : bp) dump += std::to_string(q.x) + " " + std::to_string(q.y) + "\n";
            dump += "#\n";
            for (auto& q : fileLine) dump += std::to_string(q.x) + " " + std::to_string(q.y) + "\n";
            paths::WriteFileAtomic(paths::Join(S.folder, L"health_path.txt"), dump);
        }
        Check(busy && snapped && level, "Pathing: click 1 = start, click 2 = end on the preset's Health Bar; the path runs along its centre line",
              Fmt(r, bp, busy) + " off centre " + std::to_string(off) + " at " + std::to_string(offAt.x) + "," + std::to_string(offAt.y) + (snapped ? "" : ", not on the tips") + (level ? "" : ", leaves the bar"));
        (void)my;

        std::vector<Vec2> made;
        // An end goes on a point of the shape, or else on the middle of the line between two
        // points, never in between (user, 2026-12-22): a click a quarter along the longest line
        // lands on its middle, a click near a corner lands on the corner.
        {
            const auto& P = B()->shape->points;
            size_t k = 0;
            for (size_t i = 0; i < P.size(); ++i) if (Dist(P[i].p, P[(i + 1) % P.size()].p) > Dist(P[k].p, P[(k + 1) % P.size()].p)) k = i;
            const Vec2 a1 = P[(k + 1) % P.size()].p;
            const Vec2 quarter = B()->shape->SegmentPoint((int)k, 0.25), mid = B()->shape->SegmentPoint((int)k, 0.5);   // (it may be a curve)
            // zoomed in on that line, so a quarter along it is well away from its two points
            c.ZoomAt(c.ToScreen(mid), 4.0);
            const double zpx = 1 / c.zoom;
            Click(c, W(lm.x, lm.y));
            Click(c, W(quarter.x, quarter.y));
            const bool onMiddle = !B()->shape->barPath.empty() && Dist(B()->shape->barPath.back(), mid) < 1.0;
            made = B()->shape->barPath;   // (the undo below goes back to this one)
            Click(c, W(lm.x, lm.y));
            Click(c, W(a1.x + 2 * zpx, a1.y + 2 * zpx));
            const bool onPoint = !B()->shape->barPath.empty() && Dist(B()->shape->barPath.back(), a1) < 1.0;
            Check(onMiddle && onPoint, "Pathing: an end goes on a point of the shape, or else exactly on the middle of the line between two points",
                  std::string(onMiddle ? "" : "not on the line's middle ") + (onPoint ? "" : "not on the point ") + Fmt(r, B()->shape->barPath, false));
        }
        c.ResetView();

        std::vector<Vec2> before = B()->shape->barPath;
        Click(c, W(lm.x, lm.y));
        Key(c, VK_ESCAPE);
        bool kept = B()->shape->barPath == before && !app().ActiveTool()->Busy();
        app().Undo();
        bool undone = B()->shape->barPath.size() == made.size();   // undo reloads: compare with a tolerance
        for (size_t i = 0; undone && i < made.size(); ++i) undone = Dist(B()->shape->barPath[i], made[i]) < 0.01;
        Check(kept && undone, "Pathing: clicking again starts over, Esc keeps the old path, one undo step", std::string(kept ? "" : "not kept ") + (undone ? "" : "not undone"));

        // The path follows the shape: move, stretch (scale) and turn.
        auto follows = [&](const char* what, const std::function<void(Shape&)>& change) {
            Node* n = B();
            Shape s = *n->shape;
            change(*n->shape);
            RebuildBarPath(n);
            Shape expect = s;
            change(expect);
            auto want = MakeBarPath(expect, expect.pathStart, expect.pathEnd);
            bool same = want.size() == n->shape->barPath.size();
            for (size_t i = 0; same && i < want.size(); ++i) same = Dist(want[i], n->shape->barPath[i]) < 1e-6;
            *n->shape = s;
            RebuildBarPath(n);
            return same ? std::string() : std::string(what) + " ";
        };
        std::string bad;
        bad += follows("move", [](Shape& s) { s.Translate({ 50, 20 }); });
        bad += follows("scale", [&](Shape& s) { s.Transform(r, Rect{ r.l, r.t, r.r + 80, r.b + 10 }); });
        bad += follows("rotate", [&](Shape& s) { s.RotateAround({ (r.l + r.r) / 2, my }, 0.4); });
        // And through the Select tool: drag the bar; its path moves with it.
        app().SetTool(ToolId::Select);
        app().SelectNone();   // (its handles may lie on that spot)
        Vec2 f0 = B()->shape->barPath.front();
        // (what else is in its frame may cover all of it: out of the way until the undo below)
        for (auto& q : B()->parent->children) if (q.get() != B()) q->visible = false;
        const Vec2 on = On(B());   // where nothing lies over it
        Drag(c, W(on.x, on.y), W(on.x + 60, on.y + 30));
        Vec2 f1 = B()->shape->barPath.front();
        bool dragged = Dist(f1 - f0, { 60, 30 }) < 2.5;
        const std::string moved = app().Primary() && app().Primary() != B() ? app().Primary()->name : "";
        app().Undo();
        Check(bad.empty() && dragged, "Pathing: the path follows the shape after move, scale, rotate and a drag",
              bad + (dragged ? "" : "drag " + std::to_string(f1.x - f0.x) + "," + std::to_string(f1.y - f0.y) + " from " + std::to_string(on.x) + "," + std::to_string(on.y) + (moved.empty() ? "" : ", moved " + moved)));
        *B()->shape = original;   // the project's own path back for the next steps
        app().opt = keep;
    });

    // The fill along the centre line (user, 2026-12-22): the line stays straight (no curl at the
    // ends of a slanted, stepped bar like Shaped skew's), the front turns with the line and leans
    // from the start edge's angle into the end edge's, never flipping side, and a Circle Straight
    // XP bar (arc, S-bend, straight) fills evenly along its whole length.
    st.push_back([] {
        auto poly = [](std::initializer_list<Vec2> pts) {
            Shape s;
            s.closed = true;
            for (Vec2 p : pts) { PathPoint q; q.p = p; s.points.push_back(q); }
            return s;
        };
        auto front = [](const Shape& sh, const std::vector<Vec2>& line, double f, double yTop, double yBottom) {
            // where the fill's front meets the top and the bottom edge: its x there
            sx::Shape region = sx::ShapeFromDesigner(sh), path = sx::PathFromDesigner(line);
            std::vector<sx::Poly> polys;
            sx::FillAlongPath({ &region }, path, f, polys);
            double xt = -1e9, xb = -1e9;
            for (auto& pl : polys) for (auto& q : pl) {
                if (std::fabs(q.y - yTop) < 0.6) xt = std::max(xt, q.x);
                if (std::fabs(q.y - yBottom) < 0.6) xb = std::max(xb, q.x);
            }
            return xt - xb;   // > 0: leaning "/", < 0: leaning "\"
        };
        std::string trail;
        // 1. Shaped skew's stepped bar: both ends lean "/"; the line runs straight along each step.
        Shape skew = poly({ { 645, 430 }, { 850, 428 }, { 856, 406 }, { 1462, 406 }, { 1452, 442 }, { 900, 442 }, { 894, 466 }, { 634, 466 } });
        auto sp = MakeBarPath(skew, { 7, 0.5 }, { 3, 0.5 });
        bool straightEnds = sp.size() > 10;
        double worst = 0;
        for (size_t k = 1; k < sp.size() / 8; ++k) worst = std::max(worst, std::fabs(sp[k].y - sp[1].y));
        for (size_t k = sp.size() - sp.size() / 8; k + 1 < sp.size(); ++k) worst = std::max(worst, std::fabs(sp[k].y - sp[sp.size() - 2].y));
        straightEnds = straightEnds && worst < 2.5;
        sx::Shape skR = sx::ShapeFromDesigner(skew), skP = sx::PathFromDesigner(sp);
        const double l0 = sx::FillLean({ &skR }, skP, false), l1 = sx::FillLean({ &skR }, skP, true);
        const bool sameWay = std::fabs(l0) > 0.15 && std::fabs(l1) > 0.15 && (l0 > 0) == (l1 > 0);
        trail += "skew: ends off " + std::to_string(worst) + " leans " + std::to_string(l0) + "/" + std::to_string(l1) + "; ";
        // 2. Left end "/", right end "\": leaning "/" at first, straight in the middle, "\" at the end.
        Shape trap = poly({ { 100, 100 }, { 400, 100 }, { 410, 130 }, { 90, 130 } });
        auto tp = MakeBarPath(trap, { 3, 0.5 }, { 1, 0.5 });
        const double d1 = front(trap, tp, 0.1, 100, 130), d5 = front(trap, tp, 0.5, 100, 130), d9 = front(trap, tp, 0.9, 100, 130);
        const bool blends = d1 > 3 && std::fabs(d5) < 2 && d9 < -3;
        trail += "lean at 10/50/90%: " + std::to_string(d1) + " " + std::to_string(d5) + " " + std::to_string(d9) + "; ";
        // 3. Circle Straight's pink XP bar: round the portrait, an S-bend, then straight, rounded ends;
        // its ends sit on the tips of the rounded ends (points of the shape).
        std::vector<Vec2> c = CircleStraightLine(295, -4, 370, 1745);
        Shape xp = RoundBand(c, 30);
        const size_t n = c.size();
        auto xpPath = MakeBarPath(xp, { StartTip(n), 0 }, { EndTip(n), 0 });
        std::vector<Vec2> outline;
        for (auto& q : xp.points) outline.push_back(q.p);
        bool inside = xpPath.size() > 10;
        for (size_t k = 1; k + 1 < xpPath.size(); ++k) if (!Inside(outline, xpPath[k])) inside = false;
        double offC = 0;
        for (size_t k = 2; k + 2 < xpPath.size(); ++k) offC = std::max(offC, DistToLine(c, xpPath[k]));
        sx::Shape xR = sx::ShapeFromDesigner(xp), xP = sx::PathFromDesigner(xpPath);
        auto areaAt = [&](double f) {
            std::vector<sx::Poly> polys;
            sx::FillAlongPath({ &xR }, xP, f, polys);
            double a = 0;
            for (auto& pl : polys) a += std::fabs(sx::PolyArea(pl));
            return a;
        };
        const double a25 = areaAt(0.25), a50 = areaAt(0.5), a75 = areaAt(0.75), a100 = areaAt(1.0);
        const bool even = a25 < a50 && a50 < a75 && a75 < a100 && a50 / a100 > 0.4 && a50 / a100 < 0.6;
        trail += "xp: inside=" + std::to_string(inside) + " off centre " + std::to_string(offC) + " fill 25/50/75 = " +
                 std::to_string(a25 / a100) + " " + std::to_string(a50 / a100) + " " + std::to_string(a75 / a100);
        // 4. The user's Path_example sequence: a "/" start, a straight run, an S-bend, a straight run, a
        // "\" end. The front carries the start edge's angle along the first run, stands square to the
        // line through the bend, and takes on the end edge's angle along the last run.
        Shape ex;
        ex.closed = true;
        {
            auto pt = [&](Vec2 v) { PathPoint q; q.p = v; ex.points.push_back(q); };
            auto sstep = [](double u) { return u * u * (3 - 2 * u); };
            pt({ 215, 210 });
            for (int k = 0; k <= 24; ++k) { double u = k / 24.0; pt({ 615 + 650 * u, 210 + 300 * sstep(u) }); }
            pt({ 1630, 510 });
            pt({ 1825, 680 });
            for (int k = 0; k <= 24; ++k) { double u = 1 - k / 24.0; pt({ 530 + 655 * u, 380 + 300 * sstep(u) }); }
            pt({ 80, 380 });
        }
        const int exN = (int)ex.points.size();
        const OutlinePos exL{ exN - 1, 0.5 }, exR{ 26, 0.5 };   // the "/" left end, the "\" right end
        auto exPath = MakeBarPath(ex, exL, exR);
        sx::Shape eR = sx::ShapeFromDesigner(ex), eP = sx::PathFromDesigner(exPath);
        const double e0 = sx::FrontLeanAt({ &eR }, eP, 0.0), eMid = sx::FrontLeanAt({ &eR }, eP, 0.5), e1 = sx::FrontLeanAt({ &eR }, eP, 1.0);
        const double eRun = sx::FrontLeanAt({ &eR }, eP, 0.08), eRunEnd = sx::FrontLeanAt({ &eR }, eP, 0.92);
        const bool exOk = std::fabs(e0) > 0.3 && std::fabs(e1) > 0.3 && (e0 > 0) != (e1 > 0) && std::fabs(eMid) < 0.02 &&
                          std::fabs(eRun) > 0.05 && std::fabs(eRun) < std::fabs(e0) && (eRun > 0) == (e0 > 0) &&
                          std::fabs(eRunEnd) > 0.05 && std::fabs(eRunEnd) < std::fabs(e1) && (eRunEnd > 0) == (e1 > 0);
        trail += "; example leans start/run/bend/run/end = " + std::to_string(e0) + " " + std::to_string(eRun) + " " + std::to_string(eMid) + " " +
                 std::to_string(eRunEnd) + " " + std::to_string(e1);
        // the same six frames as Path_example_00000..5 (the bar empties from the left: it fills from the right end)
        {
            App& ap = app();
            const Json keep = ap.doc.ToJson();
            const int fr[6] = { 95, 72, 45, 28, 18, 8 };
            for (int k = 0; k < 6; ++k) {
                ap.doc = Document();
                Node* w = ap.doc.Create(Level::Widget, nullptr, -1, "Example");
                Node* bar = ap.doc.Create(Level::Component, w, -1, "Bar");
                bar->action = true;
                Shape sh = ex;
                sh.fill = Color::Rgb(0x8A8A8A);
                sh.strokeOn = false;
                sh.pathStart = exR; sh.pathEnd = exL;
                sh.barPath = MakeBarPath(sh, exR, exL);
                bar->shape = std::make_unique<Shape>(sh);
                bar->PutProp("bar.preview", std::to_string(fr[k]));
                presets::WriteThumbnail(paths::Join(S.folder, L"path_example_" + std::to_wstring(k) + L".png"), 1920, 1080);
            }
            std::string why;
            ap.doc.FromJson(keep, why);
        }
        // a picture to look at: the three bars at 30, 60 and 90 % (Build\Test\selftest\bar_fill_*.png)
        {
            App& ap = app();
            const Json keep = ap.doc.ToJson();
            for (int pct : { 30, 60, 90 }) {
                ap.doc = Document();
                Node* w = ap.doc.Create(Level::Widget, nullptr, -1, "Bars");
                auto add = [&](const char* name, Shape sh, OutlinePos a0, OutlinePos b0, uint32_t rgb) {
                    Node* bar = ap.doc.Create(Level::Component, w, -1, name);
                    bar->action = true;
                    sh.fill = Color::Rgb(rgb);
                    sh.strokeOn = false;
                    sh.pathStart = a0; sh.pathEnd = b0;
                    sh.barPath = MakeBarPath(sh, a0, b0);
                    bar->shape = std::make_unique<Shape>(sh);
                    bar->PutProp("bar.preview", std::to_string(pct));
                };
                // Circle Straight's pink, blue and green bars
                const std::vector<Vec2> cb = CircleStraightLine(340, -8, 285, 1825), cg = CircleStraightLine(415, -14, 172, 1805);
                add("XP", xp, { StartTip(n), 0 }, { EndTip(n), 0 }, 0xE04CFF);
                add("Power", RoundBand(cb, 46), { StartTip(cb.size()), 0 }, { EndTip(cb.size()), 0 }, 0x4CBCFF);
                add("Health", RoundBand(cg, 84), { StartTip(cg.size()), 0 }, { EndTip(cg.size()), 0 }, 0x4CFF84);
                presets::WriteThumbnail(paths::Join(S.folder, L"bar_fill_" + std::to_wstring(pct) + L".png"), 1920, 1080);
            }
            std::string why;
            ap.doc.FromJson(keep, why);
        }
        Check(straightEnds && sameWay && blends && inside && offC < 4 && even && exOk,
              "Bar fill: a straight centre line (no curl at a stepped, slanted bar's ends), a front that turns with it and leans from the start edge's angle into the end's, and an XP bar round a circle and an S-bend that fills evenly", trail);
    });
}

} // namespace fz::selftest::kit
