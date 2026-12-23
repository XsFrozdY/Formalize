// More self-test steps (--selftest): canvas navigation, snapping, and the Draw tool's
// gestures, each through real mouse and key messages (checklist 1.2 and 1.3).
#include "SelfTestKit.h"
#include "Core/Trace.h"
#include "Core/Text.h"
#include "Ui/CanvasPanel.h"
#include <cmath>

namespace fz::selftest::kit {

namespace {

bool Near(Vec2 a, Vec2 b, double tol = 0.75) { return std::fabs(a.x - b.x) <= tol && std::fabs(a.y - b.y) <= tol; }

// The Component being drawn or the primary selection.
Node* Selected() {
    auto sel = app().Selection();
    return sel.empty() ? nullptr : sel.front();
}

std::string Pts(const Node* n) {
    if (!n || !n->shape) return "no shape";
    std::string s = std::to_string(n->shape->points.size()) + " points:";
    for (auto& p : n->shape->points) s += " (" + std::to_string((int)p.p.x) + "," + std::to_string((int)p.p.y) + ")";
    return s + (n->shape->closed ? " closed" : " open");
}

} // namespace

void AddToolSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;
    CanvasPanel& c = w.canvas;

    // 1.2 Pan and zoom: wheel, middle-mouse drag, Navigate drag, reset (Ctrl+0).
    st.push_back([&] {
        app().SetTool(ToolId::Select);
        c.ResetView();
        double z0 = c.zoom;
        Vec2 at = W(960, 540);
        float s = c.Scale();
        POINT sp{ (LONG)std::lround(at.x * s), (LONG)std::lround(at.y * s) };
        ClientToScreen(c.hwnd(), &sp);
        SendMessageW(c.hwnd(), WM_MOUSEWHEEL, MAKEWPARAM(0, 120), MAKELPARAM(sp.x, sp.y));
        bool zoomed = c.zoom > z0 * 1.1;
        Vec2 a{ 400, 300 }, b{ 460, 340 };
        Vec2 o1 = c.offset;
        Mouse(c, WM_MOUSEMOVE, a);
        Mouse(c, WM_MBUTTONDOWN, a, MK_MBUTTON);
        Mouse(c, WM_MOUSEMOVE, b, MK_MBUTTON);
        Mouse(c, WM_MBUTTONUP, b);
        bool middle = Near(c.offset - o1, b - a, 1.5);
        app().SetTool(ToolId::Navigate);
        Vec2 o2 = c.offset;
        Drag(c, a, b);
        bool nav = Near(c.offset - o2, b - a, 1.5);
        app().SetTool(ToolId::Select);
        WithKeys({ VK_CONTROL }, [&] { Key(c, '0'); });
        bool reset = std::fabs(c.zoom - z0) < 1e-9;
        Check(zoomed && middle && nav && reset, "Canvas: wheel zooms, middle mouse and Navigate pan, Ctrl+0 resets",
              std::string(zoomed ? "" : "no zoom ") + (middle ? "" : "no middle pan ") + (nav ? "" : "no Navigate pan ") + (reset ? "" : "no reset"));
    });

    // 1.2 Snapping: always onto the nearest step, each direction on its own; visible marks pull within the tolerance;
    // Shift = free, separate width/height with link, 0 = off, on/off. Then with a real drag.
    st.push_back([&] {
        Options& o = app().opt;
        Options keep = o;
        o.snapOn = true; o.snapW = 100; o.snapH = 100; o.snapLink = true; o.snapTolerance = 3;   // marks far apart at any zoom
        double px = 1.0 / c.zoom;                       // one screen pixel in world units
        bool closeBy = Near(c.Snap({ 100 + 2 * px, 200 - 2 * px }, 0), { 100, 200 }, 1e-6);
        bool farAway = Near(c.Snap({ 140, 260 }, 0), { 100, 300 }, 1e-6) && Near(c.Snap({ 100 + 20 * px, 249 }, 0), { 100, 200 }, 1e-6);
        bool shift = Near(c.Snap({ 100 + 2 * px, 200 }, (int)Mods::Shift), { 100 + 2 * px, 200 }, 1e-6);
        o.snapLink = false; o.snapH = 250;
        bool sepY = Near(c.Snap({ 100, 250 + 2 * px }, 0), { 100, 250 }, 1e-6);
        bool notOnY = std::fabs(c.Snap({ 100, 200 }, 0).y - 250) < 1e-6;   // (the height's own steps)
        o.snapW = 0;
        bool zeroOff = std::fabs(c.Snap({ 100 + 2 * px, 250 }, 0).x - (100 + 2 * px)) < 1e-6;
        o.snapW = 100; o.snapOn = false;
        bool off = Near(c.Snap({ 100 + 2 * px, 200 }, 0), { 100 + 2 * px, 200 }, 1e-6);
        o = keep;
        // with the real mouse: what is drawn and what is dragged lands on the grid, wherever the pointer was
        o.snapOn = true; o.snapW = 30; o.snapLink = true;
        app().SelectNone();
        app().SetTool(ToolId::Draw);
        Click(c, W(1507, 893)); Click(c, W(1571, 931));
        app().ActiveTool()->Key(c, VK_RETURN, 0, true);
        Node* line = app().Primary();
        const auto on = [&](Vec2 p) { return Near({ std::round(p.x / 30) * 30, std::round(p.y / 30) * 30 }, p, 1e-6); };
        const bool drawn = line && line->shape && line->shape->points.size() == 2 && on(line->shape->points[0].p) && on(line->shape->points[1].p);
        bool dragged = false;
        if (drawn) {
            app().SetTool(ToolId::Select);
            const Vec2 m = (line->shape->points[0].p + line->shape->points[1].p) * 0.5, was = line->shape->points[0].p;
            Drag(c, W(m.x, m.y), W(m.x + 47, m.y - 38));
            line = app().Primary();
            dragged = line && line->shape && on(line->shape->points[0].p) && Dist(line->shape->points[0].p, was) > 20;
        }
        if (line) app().DeleteSelection();
        o = keep;
        Check(drawn && dragged, "Snap: what is drawn or dragged with the mouse lands on the grid", std::string(drawn ? "" : "drawn ") + (dragged ? "" : "dragged"));
        Check(closeBy && farAway && shift, "Snap: from anywhere to the nearest step, Shift turns it off",
              std::string(closeBy ? "" : "near ") + (farAway ? "" : "far ") + (shift ? "" : "shift"));
        Check(sepY && notOnY && zeroOff && off, "Snap: separate width and height, 0 = off, Grid Snap off",
              std::string(sepY ? "" : "sepY ") + (notOnY ? "" : "notOnY ") + (zeroOff ? "" : "zeroOff ") + (off ? "" : "off"));
    });

    // 1.3 Draw: drag = smooth point with matching handles, near-level is made level, Ctrl+Z
    // takes back the last point, double-click ends an open Stroke, the gesture is one undo step.
    st.push_back([&] {
        c.ResetView();
        app().SelectNone();
        app().SetTool(ToolId::Draw);
        int n0 = CountNodes();
        Drag(c, W(1300, 200), W(1340, 200));            // smooth first point, handle 40 to the right
        Click(c, W(1400, 203));                         // 3 px off level over 100: made level
        Click(c, W(1450, 300));
        Node* d = Selected();
        size_t three = d && d->shape ? d->shape->points.size() : 0;
        WithKeys({ VK_CONTROL }, [&] { Key(c, 'Z'); });
        size_t two = d && d->shape ? d->shape->points.size() : 0;
        Click(c, W(1450, 300));
        Mouse(c, WM_LBUTTONDBLCLK, W(1450, 300), MK_LBUTTON);
        Mouse(c, WM_LBUTTONUP, W(1450, 300));
        d = ByName(d ? d->name : "");
        bool smooth = false, level = false, open = false;
        std::string detail = Pts(d);
        if (d && d->shape && d->shape->points.size() == 3) {
            const auto& p = d->shape->points;
            smooth = p[0].type == PointType::Smooth && p[0].out.Len() > 20 && Near(p[0].in, p[0].out * -1.0, 0.01);
            level = std::fabs(p[1].p.y - p[0].p.y) < 1e-6;
            open = !d->shape->closed;
        }
        Check(three == 3 && two == 2, "Draw: Ctrl+Z while drawing takes back the last point",
              std::to_string(three) + " then " + std::to_string(two));
        Check(smooth, "Draw: click-drag makes a smooth point with matching handles", detail);
        Check(level, "Draw: almost level is made exactly level", detail);
        Check(open, "Draw: double-click ends an open Stroke", detail);
        app().Undo();
        Check(CountNodes() == n0, "Draw: the whole drawing is one undo step", std::to_string(CountNodes()) + " vs " + std::to_string(n0));
    });

    // 1.3 Draw: Shift keeps the free angle; a line needs 2 points and a Region 3.
    st.push_back([&] {
        app().SelectNone();
        app().SetTool(ToolId::Draw);
        int n0 = CountNodes();
        Click(c, W(1300, 400));
        WithKeys({ VK_SHIFT }, [&] { Click(c, W(1400, 403)); });
        Node* d = Selected();
        bool free = d && d->shape && d->shape->points.size() == 2 && std::fabs(d->shape->points[1].p.y - 403) < 1.5 && d->shape->points[1].p.y > 401.5;
        Click(c, W(1300, 400));                       // the first point again with only 2 points: no Region
        bool notClosed = d && d->shape && !d->shape->closed;
        Key(c, VK_ESCAPE);
        Key(c, VK_ESCAPE);
        int afterLine = CountNodes();
        app().SelectNone();
        Click(c, W(1300, 500));
        Key(c, VK_RETURN);                            // one point: not a line
        int afterOne = CountNodes();
        Check(free, "Draw: Shift keeps a free angle", Pts(d));
        Check(notClosed, "Draw: a Region needs 3 points", Pts(d));
        Check(afterOne == afterLine, "Draw: a line needs 2 points (one point is dropped)",
              std::to_string(afterOne) + " vs " + std::to_string(afterLine));
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
    });

    // 1.3 Draw, editing an existing shape: each gesture through real clicks, each one undo step.
    st.push_back([&] {
        Options keep = app().opt;
        app().opt.snapOn = false;                      // exact positions for the checks
        app().SelectNone();
        app().SetTool(ToolId::Draw);
        int n0 = CountNodes();
        Click(c, W(1300, 600)); Click(c, W(1500, 600)); Click(c, W(1500, 760)); Click(c, W(1300, 600));
        Node* d = Selected();
        if (!d || !d->shape || !d->shape->closed || d->shape->points.size() != 3) {
            Check(false, "Draw editing: test Region drawn", Pts(d));
            app().opt = keep;
            return;
        }
        // Undo rebuilds the nodes: always look the Region up again by its ID.
        const std::string rid = d->id;
        auto R = [&]() -> Node* { Node* n = app().doc.Find(rid); return n && n->shape ? n : nullptr; };
        auto N = [&]() { return R() ? R()->shape->points.size() : (size_t)0; };
        auto T = [&](int i) { return R() && i >= 0 && i < (int)N() ? R()->shape->points[(size_t)i].type : PointType::Corner; };
        auto at = [&](double x, double y) {
            for (size_t i = 0; i < N(); ++i) if (Near(R()->shape->points[i].p, { x, y }, 2.5)) return (int)i;
            return -1;
        };

        // Drag a point; undo puts it back in one step.
        Drag(c, W(1500, 600), W(1540, 620));
        bool dragged = at(1540, 620) >= 0;
        app().Undo();
        bool undone = at(1500, 600) >= 0 && N() == 3;
        Check(dragged && undone, "Draw editing: drag a point; one undo step puts it back", Pts(R()));

        // Click the outline: a point is added and the shape keeps its outline.
        Rect b0 = Bounds(R());
        Click(c, W(1400, 600));
        Rect b1 = Bounds(R());
        bool added = N() == 4 && at(1400, 600) >= 0 &&
                     std::fabs(b0.l - b1.l) < 1e-6 && std::fabs(b0.r - b1.r) < 1e-6 &&
                     std::fabs(b0.t - b1.t) < 1e-6 && std::fabs(b0.b - b1.b) < 1e-6;
        Check(added, "Draw editing: clicking the outline adds a point without changing the shape", Pts(R()));

        // Alt+click: corner <-> smooth. Right-click: cycles the point type.
        int corner = at(1500, 760);
        PointType before = corner >= 0 ? T(corner) : PointType::Corner;
        WithKeys({ VK_MENU }, [&] { Click(c, W(1500, 760)); });
        bool altSmooth = corner >= 0 && T(corner) == PointType::Smooth && before == PointType::Corner;
        app().Undo();
        bool altUndo = corner >= 0 && T(corner) == PointType::Corner;
        Mouse(c, WM_MOUSEMOVE, W(1500, 760));
        Mouse(c, WM_RBUTTONDOWN, W(1500, 760), MK_RBUTTON);
        Mouse(c, WM_RBUTTONUP, W(1500, 760));
        bool cycled = corner >= 0 && T(corner) != PointType::Corner;
        app().Undo();
        Check(altSmooth && altUndo, "Draw editing: Alt+click switches corner / smooth");
        Check(cycled, "Draw editing: right-click cycles the point type");

        // Shift+click several points, arrows nudge (Shift = 10), Delete removes them.
        Click(c, W(1300, 600));
        WithKeys({ VK_SHIFT }, [&] { Click(c, W(1500, 760)); });
        size_t picked = app().selPoints.size();
        Key(c, VK_RIGHT);
        WithKeys({ VK_SHIFT }, [&] { Key(c, VK_RIGHT); });
        bool nudged = at(1311, 600) >= 0 && at(1511, 760) >= 0 && at(1500, 600) >= 0;
        Check(picked == 2 && nudged, "Draw editing: Shift+click picks several; arrows nudge, Shift = 10",
              std::to_string(picked) + " picked; " + Pts(R()));
        app().Undo(); app().Undo();
        Key(c, VK_ESCAPE);
        Click(c, W(1400, 600));
        Key(c, VK_DELETE);
        bool deleted = N() == 3 && at(1400, 600) < 0;
        app().Undo();
        WithKeys({ VK_CONTROL, VK_MENU }, [&] { Click(c, W(1400, 600)); });
        bool ctrlAltDeleted = N() == 3 && at(1400, 600) < 0;
        Check(deleted && ctrlAltDeleted, "Draw editing: Delete or Ctrl+Alt+click removes a point", Pts(R()));

        // A click that wobbles a little is still a click (corner, no handles).
        app().SelectNone();
        Mouse(c, WM_MOUSEMOVE, W(1300, 850));
        Mouse(c, WM_LBUTTONDOWN, W(1300, 850), MK_LBUTTON);
        Mouse(c, WM_LBUTTONUP, W(1300, 850));
        Vec2 q = W(1400, 850);
        Mouse(c, WM_MOUSEMOVE, q);
        Mouse(c, WM_LBUTTONDOWN, q, MK_LBUTTON);
        Mouse(c, WM_MOUSEMOVE, q + Vec2{ 2, 1 }, MK_LBUTTON);
        Mouse(c, WM_LBUTTONUP, q + Vec2{ 2, 1 });
        Node* wob = Selected();
        const std::string wid = wob ? wob->id : "";
        bool still = wob && wob->shape && wob->shape->points.size() == 2 &&
                     wob->shape->points[1].type == PointType::Corner && wob->shape->points[1].out.Len() < 1e-9;
        Check(still, "Draw: a small wobble during a click is ignored", Pts(wob));

        // Click an end of an open shape to continue it.
        Key(c, VK_RETURN);
        Click(c, W(1400, 850));
        Click(c, W(1450, 900));
        Key(c, VK_RETURN);
        wob = app().doc.Find(wid);
        Check(wob && wob->shape && wob->shape->points.size() == 3 && !wob->shape->closed,
              "Draw editing: click an end of an open shape to continue it", Pts(wob));

        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
        app().opt = keep;
    });

    // 1.3 Draw: Alt+drag, Ctrl = move only, Delete with several points, keys while placing,
    // and where a new shape goes.
    st.push_back([&] {
        Options keep = app().opt;
        app().opt.snapOn = false;
        app().SelectNone();
        app().SetTool(ToolId::Draw);
        int n0 = CountNodes();
        Click(c, W(1300, 600)); Click(c, W(1500, 600)); Click(c, W(1500, 760)); Click(c, W(1300, 760)); Click(c, W(1300, 600));
        Node* d0 = Selected();
        const std::string rid = d0 ? d0->id : "";
        auto R = [&]() -> Node* { Node* n = app().doc.Find(rid); return n && n->shape ? n : nullptr; };
        auto N = [&]() { return R() ? R()->shape->points.size() : (size_t)0; };
        auto at = [&](double x, double y) {
            for (size_t i = 0; i < N(); ++i) if (Near(R()->shape->points[i].p, { x, y }, 2.5)) return (int)i;
            return -1;
        };
        auto Pt = [&](int i) { return R()->shape->points[(size_t)i]; };
        if (N() != 4) { Check(false, "Draw editing 2: test Region drawn", Pts(R())); app().opt = keep; return; }

        int k = at(1500, 760);
        WithKeys({ VK_MENU }, [&] { Drag(c, W(1500, 760), W(1540, 760)); });
        PathPoint a = Pt(k);
        bool pulled = a.type == PointType::Smooth && a.out.Len() > 30 && Near(a.in, a.out * -1.0, 0.01);
        Click(c, W(1500, 760));                              // handles show on the selected point
        WithKeys({ VK_MENU }, [&] { Drag(c, W(1540, 760), W(1540, 800)); });
        PathPoint bkn = Pt(k);
        bool broken = bkn.type == PointType::NonExclusiveCurve && !Near(bkn.in, bkn.out * -1.0, 1.0);
        Check(pulled && broken, "Draw editing: Alt+drag a point pulls out handles; Alt+drag a handle breaks it",
              std::string(pulled ? "" : "no handles ") + (broken ? "" : "not broken"));

        WithKeys({ VK_CONTROL }, [&] { Click(c, W(1400, 600)); });
        bool noAdd = N() == 4;
        WithKeys({ VK_CONTROL }, [&] { Drag(c, W(1300, 600), W(1320, 610)); });
        bool ctrlMoved = at(1320, 610) >= 0;
        Check(noAdd && ctrlMoved, "Draw editing: Ctrl = move only (no new points)", Pts(R()));

        Click(c, W(1400, 600));                                   // a 5th point on the top line
        Key(c, VK_ESCAPE);
        Click(c, W(1400, 600));
        WithKeys({ VK_SHIFT }, [&] { Click(c, W(1300, 760)); });
        Key(c, VK_DELETE);
        Check(N() == 3 && at(1400, 600) < 0 && at(1300, 760) < 0, "Draw editing: Delete removes all picked points", Pts(R()));
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();

        // While placing a point: Shift = 45° handle steps, Alt = break the handle, Space = move the point.
        auto place = [&](std::initializer_list<int> keys, Vec2 to) {
            app().SelectNone();
            Mouse(c, WM_MOUSEMOVE, W(1300, 850));
            Mouse(c, WM_LBUTTONDOWN, W(1300, 850), MK_LBUTTON);
            WithKeys(keys, [&] {
                for (int i = 1; i <= 8; ++i) Mouse(c, WM_MOUSEMOVE, W(1300, 850) + (W(to.x, to.y) - W(1300, 850)) * (i / 8.0), MK_LBUTTON);
                Mouse(c, WM_LBUTTONUP, W(to.x, to.y));
            });
            Node* n = Selected();
            PathPoint p = n && n->shape && !n->shape->points.empty() ? n->shape->points[0] : PathPoint{};
            Key(c, VK_ESCAPE); Key(c, VK_ESCAPE);
            return p;
        };
        PathPoint s45 = place({ VK_SHIFT }, { 1340, 863 });
        double ang = std::atan2(s45.out.y, s45.out.x) * 180 / 3.14159265358979;
        bool step45 = s45.out.Len() > 20 && std::fabs(ang / 45 - std::round(ang / 45)) < 0.01;
        PathPoint sAlt = place({ VK_MENU }, { 1340, 850 });
        bool altBreak = sAlt.type == PointType::NonExclusiveCurve && sAlt.out.Len() > 20 && sAlt.in.Len() < 1e-9;
        PathPoint sSp = place({ VK_SPACE }, { 1340, 870 });
        bool spaceMove = (sSp.p - Vec2{ 1300, 850 }).Len() > 25 && sSp.out.Len() < 1e-9;   // the point moved, no handle pulled   // from where Space took over
        Check(step45 && altBreak && spaceMove, "Draw: while dragging, Shift = 45° steps, Alt = break the handle, Space = move the point",
              std::string(step45 ? "" : "shift ") + (altBreak ? "" : "alt ") + (spaceMove ? "" : "space at " + std::to_string((int)sSp.p.x) + "," + std::to_string((int)sSp.p.y) + " type " + std::to_string((int)sSp.type)));
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();

        // A Widget selected: the new shape is a new Visual Component in it. A Component selected and
        // drawing outside its shape: a new Visual Component next to it.
        Node* widget = nullptr;
        app().doc.Walk([&](Node* n) { if (!widget && n->level == Level::Widget) widget = n; });
        bool inWidget = false, beside = false;
        if (widget) {
            const std::string wid = widget->id;
            app().selected = { wid };
            Click(c, W(1600, 950)); Click(c, W(1700, 950)); Key(c, VK_RETURN);
            Node* made = Selected();
            inWidget = made && made->level == Level::Component && made->parent && made->parent->id == wid && made->name == "Visual Component";
            const std::string mid = made ? made->id : "";
            Click(c, W(1600, 1000)); Click(c, W(1700, 1000)); Key(c, VK_RETURN);
            Node* next = Selected();
            beside = next && next->id != mid && next->parent && next->parent->id == wid && next->level == Level::Component;
        }
        Check(inWidget && beside, "Draw: a Widget selected or outside the selected Component makes a new Visual Component",
              std::string(widget ? "" : "no widget ") + (inWidget ? "" : "not in widget ") + (beside ? "" : "not beside"));
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();

        // A UI or Window selected: a new Widget inside it holds the new Visual Component.
        for (Level lv : { Level::UI, Level::Window }) {
            Node* holder = nullptr;
            app().doc.Walk([&](Node* n) { if (!holder && n->level == lv) holder = n; });
            if (!holder && lv == Level::Window) {          // the sample has none: make one (one undo step)
                Node* ui = nullptr;
                app().doc.Walk([&](Node* n) { if (!ui && n->level == Level::UI) ui = n; });
                if (ui) { holder = app().doc.Create(Level::Window, ui, -1, "Test Window"); app().Changed("Add Window"); }
            }
            if (!holder) { Check(false, std::string("Draw: test ") + (lv == Level::UI ? "UI" : "Window") + " found"); continue; }
            const std::string hid = holder->id;
            app().selected = { hid };
            Click(c, W(1600, 950)); Click(c, W(1700, 950)); Key(c, VK_RETURN);
            Node* made = Selected();
            bool ok = made && made->level == Level::Component && made->parent && made->parent->level == Level::Widget &&
                      made->parent->parent && made->parent->parent->id == hid;
            Check(ok, std::string("Draw: with a ") + (lv == Level::UI ? "UI" : "Window") + " selected, a new Widget in it holds the new Component");
            while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
        }

        // Hover label next to the pointer, and the status bar hint, for each kind of target.
        app().SelectNone();
        Click(c, W(1300, 600)); Click(c, W(1500, 600)); Click(c, W(1500, 760)); Click(c, W(1300, 600));
        Node* hr = Selected();
        Tool* tool = app().ActiveTool();
        auto label = [&](Vec2 wpos, std::initializer_list<int> keys) {
            std::wstring l;
            WithKeys(keys, [&] { Mouse(c, WM_MOUSEMOVE, W(wpos.x, wpos.y)); l = tool->PointerLabel(); });
            return Narrow(l);
        };
        std::string onPoint = label({ 1500, 760 }, {}), onLine = label({ 1400, 600 }, {});
        std::string conv = label({ 1500, 760 }, { VK_MENU }), del = label({ 1500, 760 }, { VK_CONTROL, VK_MENU });
        app().SelectNone();
        std::string empty = label({ 1300, 900 }, {});
        Click(c, W(1300, 900)); Click(c, W(1400, 900));
        std::string closing = label({ 1300, 900 }, {});      // drawing: over the first point
        Key(c, VK_RETURN);
        std::string cont = label({ 1400, 900 }, {});         // an open end of the finished Stroke
        bool hint = !tool->Hint().empty();
        Check(hr && onPoint == "move" && onLine == "add point" && conv == "convert" && del == "delete" && empty.empty() && closing == "close: Region" && cont == "continue" && hint,
              "Draw: hover label next to the pointer, plus a status bar hint",
              onPoint + " / " + onLine + " / " + conv + " / " + del + " / " + closing + " / " + cont);
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
        app().opt = keep;
    });
}

} // namespace fz::selftest::kit
