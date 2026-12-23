// Self-test steps (--selftest) for shapes and appearance (checklist 1.7): parametric shapes,
// Copy shape to (plain, mirrored, upside down, turned around), the wave generator and spline,
// fill / gradients / line on the canvas, the right panel's rows (line width buttons, line ends,
// path), Opacity with Limit Break, and drop shadow / glows / blend mode on the canvas.
#include "SelfTestKit.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include "Doc/ShapeGen.h"
#include "Doc/LookFx.h"
#include "Ui/CanvasPanel.h"
#include <cmath>

namespace fz::selftest::kit {

namespace {

bool HitStarts(Panel& p, const std::string& prefix) {
    RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    for (auto& h : p.ui.Hits()) if (h.id.rfind(prefix, 0) == 0) return true;
    return false;
}

int R(COLORREF c) { return GetRValue(c); }
int G(COLORREF c) { return GetGValue(c); }
int B(COLORREF c) { return GetBValue(c); }

Shape Square(double l, double t, double r, double b) {
    Shape s;
    for (Vec2 p : { Vec2{ l, t }, Vec2{ r, t }, Vec2{ r, b }, Vec2{ l, b } }) { PathPoint q; q.p = p; s.points.push_back(q); }
    s.closed = true;
    return s;
}

} // namespace

void AddShapeSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;
    CanvasPanel& c = w.canvas;

    // Parametric shapes: every kind is made inside the box and fills it ("keeps the box").
    st.push_back([&] {
        const Rect box{ 100, 100, 300, 220 };
        std::string ids, bad;
        for (auto& k : shapegen::Kinds()) {
            ids += std::string(k.id) + " ";
            Shape s;
            shapegen::Params p;
            if (!shapegen::Make(s, k.id, box, p) || s.points.size() < 2) { bad += std::string(k.id) + "(none) "; continue; }
            Rect b = s.Bounds();
            bool inside = b.l >= box.l - 0.5 && b.t >= box.t - 0.5 && b.r <= box.r + 0.5 && b.b <= box.b + 0.5;
            // Fills the box along at least one side (a circle or square centres in a wide box; a star's tips
            // or a C shape's gap need not touch every edge).
            bool line = std::string(k.id) == "line" || std::string(k.id) == "curve";
            bool wide = (std::fabs(b.W() - box.W()) < 0.5 || std::fabs(b.H() - box.H()) < 0.5) && (line || (b.W() > box.W() * 0.5 && b.H() > box.H() * 0.5));
            if (!inside || !wide) {
                char d[96];
                snprintf(d, sizeof d, "%s(%.0f,%.0f-%.0f,%.0f) ", k.id, b.l, b.t, b.r, b.b);
                bad += d;
            }
        }
        const char* want[] = { "square", "rectangle", "rounded", "squircle", "recle", "oval", "circle", "star", "cs.dr", "cs.dl",
                               "cs.ul", "cs.ur", "parallelogram", "chevron", "gon", "arcband", "ring", "line", "curve" };
        for (const char* k : want) if (ids.find(std::string(k) + " ") == std::string::npos) bad += std::string("missing:") + k + " ";
        // Star: 3-100 points, inner size 0.1-0.95.
        Shape star;
        shapegen::Params sp; sp.points = 100; sp.inner = 0.1;
        shapegen::Make(star, "star", box, sp);
        Shape star3;
        sp.points = 3; sp.inner = 0.95;
        shapegen::Make(star3, "star", box, sp);
        bool stars = star.points.size() == 200 && star3.points.size() == 6;
        Check(bad.empty() && stars, "Parametric shapes: every kind, made inside its box (the box is kept); star 3-100 points",
              bad + (stars ? "" : "star points " + std::to_string(star.points.size()) + "/" + std::to_string(star3.points.size())));
    });

    // Copy shape to...: the target keeps its colour, its Component and its top-left corner.
    st.push_back([&] {
        Shape from;
        for (Vec2 p : { Vec2{ 0, 0 }, Vec2{ 100, 0 }, Vec2{ 0, 50 } }) { PathPoint q; q.p = p; from.points.push_back(q); }
        from.closed = true;
        auto test = [&](shapegen::CopyMode m, Vec2 wantCorner) {
            Shape to = Square(500, 500, 540, 540);
            to.fill = Color::Rgb(0x123456);
            shapegen::CopyOutline(from, to, m);
            Rect b = to.Bounds();
            bool corner = false;   // where the right angle went (relative to the top-left corner)
            for (auto& p : to.points) if (std::fabs(p.p.x - (500 + wantCorner.x)) < 0.01 && std::fabs(p.p.y - (500 + wantCorner.y)) < 0.01) corner = true;
            return std::fabs(b.l - 500) < 0.01 && std::fabs(b.t - 500) < 0.01 && to.fill.ToHex() == Color::Rgb(0x123456).ToHex() && corner && to.points.size() == 3;
        };
        bool plain = test(shapegen::CopyMode::Plain, { 0, 0 });
        bool mirrored = test(shapegen::CopyMode::Mirrored, { 100, 0 });
        bool upside = test(shapegen::CopyMode::UpsideDown, { 0, 50 });
        bool turned = test(shapegen::CopyMode::TurnedAround, { 100, 50 });
        Check(plain && mirrored && upside && turned, "Copy shape to / mirrored / upside down / turned around: keeps colour and top-left corner",
              std::string(plain ? "" : "plain ") + (mirrored ? "" : "mirrored ") + (upside ? "" : "upside ") + (turned ? "" : "turned"));
    });

    // Wave generator and spline through points.
    st.push_back([&] {
        const Rect box{ 0, 0, 400, 100 };
        shapegen::Wave wv;
        Shape a, b, s1, s2, straight;
        shapegen::MakeWave(a, box, wv);
        wv.amplitude = 30;
        shapegen::MakeWave(b, box, wv);
        wv.seed = 7;
        shapegen::MakeWave(s1, box, wv);
        wv.seed = 8;
        shapegen::MakeWave(s2, box, wv);
        wv.seed = 0; wv.curved = false;
        shapegen::MakeWave(straight, box, wv);
        bool spans = a.points.size() > 4 && std::fabs(a.Bounds().l - box.l) < 1 && std::fabs(a.Bounds().r - box.r) < 1;
        bool amp = b.Bounds().H() > a.Bounds().H() + 20;
        bool seeded = s1.points.size() == s2.points.size() && s1.points.size() > 0 && Dist(s1.points[2].p, s2.points[2].p) > 0.01;
        bool curvedHandles = false, straightNone = true;
        for (auto& p : b.points) if (p.out.Len() > 0.01) curvedHandles = true;
        for (auto& p : straight.points) if (p.out.Len() > 0.01 || p.in.Len() > 0.01) straightNone = false;
        std::vector<Vec2> pts{ { 0, 0 }, { 50, 40 }, { 120, 10 }, { 200, 60 } };
        Shape open, closed;
        shapegen::SplineThrough(open, pts, false);
        shapegen::SplineThrough(closed, pts, true);
        bool through = open.points.size() == pts.size() && !open.closed && closed.closed;
        for (size_t i = 0; through && i < pts.size(); ++i) through = Dist(open.points[i].p, pts[i]) < 1e-6;
        bool smooth = open.points.size() > 2 && open.points[1].out.Len() > 0.01;
        Check(spans && amp && seeded && curvedHandles && straightNone, "Wave generator: amplitude, seeded random, curved or straight",
              std::string(spans ? "" : "span ") + (amp ? "" : "amplitude ") + (seeded ? "" : "seed ") + (curvedHandles ? "" : "curved ") + (straightNone ? "" : "straight"));
        Check(through && smooth, "Spline through points (open or closed)");
    });

    // On the canvas: fill on/off and colour, linear and radial gradients with several stops, the line.
    st.push_back([&] {
        Options keep = app().opt;
        app().opt.solo = false;
        int n0 = CountNodes();
        Node* ui = nullptr;
        app().doc.Walk([&](Node* n) { if (!ui && n->level == Level::UI) ui = n; });
        Node* wid = app().doc.Create(Level::Widget, ui, -1, "Look Test");
        Node* sq = app().doc.Create(Level::Component, wid, -1, "Look Square");
        sq->shape = std::make_unique<Shape>(Square(1300, 300, 1500, 500));
        sq->shape->fill = Color::Rgb(0xFF0000);
        sq->shape->fillOn = true;
        sq->shape->strokeOn = false;
        const std::string id = sq->id;
        app().Changed("Look test");
        app().SelectNone();
        c.ResetView();
        auto S_ = [&]() { return app().doc.Find(id); };
        auto px = [&](double x, double y) { return PixelAt(c, W(x, y)); };
        COLORREF red = px(1400, 400);
        S_()->shape->fillOn = false;
        COLORREF off = px(1400, 400);
        S_()->shape->fillOn = true;
        S_()->shape->gradient.type = GradientType::Linear;
        S_()->shape->gradient.from = { 0, 0.5 }; S_()->shape->gradient.to = { 1, 0.5 };
        S_()->shape->gradient.stops = { { 0, Color::Rgb(0xFF0000), 1 }, { 0.5, Color::Rgb(0x00FF00), 1 }, { 1, Color::Rgb(0x0000FF), 1 } };
        COLORREF gl = px(1305, 400), gm = px(1400, 400), gr = px(1495, 400);
        S_()->shape->gradient.type = GradientType::Radial;
        S_()->shape->gradient.from = { 0.5, 0.5 }; S_()->shape->gradient.to = { 1, 0.5 };
        COLORREF rc = px(1400, 400), re = px(1495, 400);
        S_()->shape->gradient.type = GradientType::None;
        S_()->shape->strokeOn = true; S_()->shape->stroke = Color::Rgb(0x00FF00); S_()->shape->strokeWidth = 8;
        COLORREF line = px(1300, 400);
        bool fillOk = R(red) > 200 && G(red) < 60 && !(R(off) > 200 && G(off) < 60);
        bool linear = R(gl) > 180 && G(gm) > 180 && B(gr) > 180;
        bool radial = R(rc) > 180 && B(re) > 120;
        bool lineOk = G(line) > 180 && R(line) < 80;
        Check(fillOk, "Fill colour; fill on/off");
        Check(linear && radial, "Linear and radial gradients with several stops");
        Check(lineOk, "Line colour and width on the canvas");

        // The right panel: line width buttons 1/2/3/5/8 px, line ends, path (Region / Stroke).
        app().SetSelection({ S_() });
        bool showProps = w.props.showOptions;
        w.props.showOptions = false;
        std::string missing;
        for (const char* b : { "btn:1 px", "btn:2 px", "btn:3 px", "btn:5 px", "btn:8 px", "dd:Line ends", "dd:Path", "dd:Gradient" })
            if (!HitStarts(w.props, b)) missing += std::string(b) + " ";
        Check(missing.empty(), "Right panel: line width 1/2/3/5/8 px buttons, line ends, path, gradient", missing);

        // Opacity multiplied down the chain; Limit Break only shown while what holds it is below 100.
        bool noBreakRow = !HitStarts(w.props, "chk:Limit Break");
        app().doc.Find(wid->id)->PutProp("opacity", "50");
        S_()->PutProp("opacity", "80");
        double chained = EffectiveOpacity(S_());
        bool breakRow = HitStarts(w.props, "chk:Limit Break");
        S_()->PutProp("opacity.break", "1");
        double broken = EffectiveOpacity(S_());
        Check(std::fabs(chained - 0.4) < 1e-9 && std::fabs(broken - 0.8) < 1e-9 && noBreakRow && breakRow,
              "Opacity multiplied down the chain; Limit Break (only shown below 100) ignores what holds it",
              std::to_string(chained) + " / " + std::to_string(broken) + (noBreakRow ? "" : " row-too-early") + (breakRow ? "" : " no-row"));
        S_()->PutProp("opacity.break", "");
        S_()->PutProp("opacity", "");
        app().doc.Find(wid->id)->PutProp("opacity", "");

        // Drop shadow, outer and inner glow and blend mode: rows in the panel, drawn on the canvas.
        S_()->shape->strokeOn = false;
        S_()->shape->fill = Color::Rgb(0x2050A0);
        app().SelectNone();   // no selection handles in the way
        COLORREF outS = px(1400, 507), outG = px(1294, 300 + 60), inG = px(1305, 360), mid = px(1400, 400);
        S_()->PutProp("shadow", "1"); S_()->PutProp("shadow.size", "10"); S_()->PutProp("shadow.color", "#FF0000");
        COLORREF outS2 = px(1400, 507);
        S_()->PutProp("glow.outer", "1"); S_()->PutProp("glow.outer.color", "#FFFF00"); S_()->PutProp("glow.outer.size", "10");
        COLORREF outG2 = px(1294, 300 + 60);
        S_()->PutProp("glow.inner", "1"); S_()->PutProp("glow.inner.color", "#FFFFFF"); S_()->PutProp("glow.inner.size", "8");
        COLORREF inG2 = px(1305, 360), mid2 = px(1400, 400);
        Shot("look_fx");
        app().SetSelection({ S_() });
        look::Fx fxNow = look::Read([&](const std::string& k) { return S_()->Prop(k); });
        S_()->PutProp("blend", "ADD");
        COLORREF added = px(1400, 400);
        std::string rows;
        for (const char* b : { "dd:Blend mode", "chk:Drop shadow", "sld:Shadow size", "chk:Outer glow", "sld:Outer glow size", "chk:Inner glow", "sld:Inner glow size" })
            if (!HitStarts(w.props, b)) rows += std::string(b) + " ";
        bool shadowDrawn = outS2 != outS, outerDrawn = outG2 != outG, innerDrawn = inG2 != inG && mid2 == mid;
        bool blendDrawn = added != mid2;
        char d[160];
        snprintf(d, sizeof d, "fx %d%d%d shadow %06lX->%06lX outer %06lX->%06lX inner %06lX->%06lX mid %06lX/%06lX add %06lX %s",
                 (int)fxNow.shadow, (int)fxNow.outer, (int)fxNow.inner, (unsigned long)outS, (unsigned long)outS2, (unsigned long)outG, (unsigned long)outG2, (unsigned long)inG, (unsigned long)inG2,
                 (unsigned long)mid, (unsigned long)mid2, (unsigned long)added, rows.c_str());
        Check(rows.empty() && shadowDrawn && outerDrawn && innerDrawn && blendDrawn,
              "Blend modes, drop shadow, inner and outer glow: Component settings, drawn on the canvas", d);
        w.props.showOptions = showProps;
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
        app().opt = keep;
    });
}

} // namespace fz::selftest::kit
