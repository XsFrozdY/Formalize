// Self-test steps (--selftest) for the Stretch tool and copy / paste (checklist 1.3):
// resize by a handle, a Window stretching everything in it, per-line stretch modes
// (and the corners they give the game), and Ctrl+C / Ctrl+V with Paste greyed out.
#include "SelfTestKit.h"
#include "Core/Trace.h"
#include "Core/Text.h"
#include "Export/Layout/LineStretch.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Cursors.h"
#include "Ui/PopupMenu.h"
#include <cmath>
#include <set>

namespace fz::selftest::kit {

namespace {

// A Component with a closed shape through the given points (one undo step with the caller's Changed).
Node* MakeShape(Node* holder, const std::string& name, std::initializer_list<Vec2> pts) {
    Node* n = app().doc.Create(Level::Component, holder, -1, name);
    n->shape = std::make_unique<Shape>();
    for (Vec2 p : pts) { PathPoint q; q.p = p; n->shape->points.push_back(q); }
    n->shape->closed = true;
    return n;
}

} // namespace

void AddStretchSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;
    CanvasPanel& c = w.canvas;

    // Resize a shape or bar by a handle; its bar path follows; one undo step.
    st.push_back([&] {
        Node* bar = ByName("Health Bar");
        if (!bar) { Check(false, "Stretch: Health Bar in the test project"); return; }
        const std::string bid = bar->id;
        Options keep = app().opt;
        app().opt.snapOn = false;
        c.ResetView();
        app().selected = { bid };
        app().SetTool(ToolId::Stretch);
        Rect b0 = c.NodeBounds(app().doc.Find(bid));
        double my = (b0.t + b0.b) / 2;
        Vec2 end0 = app().doc.Find(bid)->shape->barPath.back();
        Drag(c, W(b0.r, my), W(b0.r + 100, my));
        Rect b1 = c.NodeBounds(app().doc.Find(bid));
        Vec2 end1 = app().doc.Find(bid)->shape->barPath.back();
        bool wider = std::fabs(b1.W() - (b0.W() + 100)) < 3 && std::fabs(b1.H() - b0.H()) < 0.5;
        // (its end keeps its place in the box, wherever in it the path ends)
        const Vec2 should{ b1.l + (end0.x - b0.l) / b0.W() * b1.W(), b1.t + (end0.y - b0.t) / b0.H() * b1.H() };
        bool pathFollows = Dist(end1, should) < 5;
        app().Undo();
        Rect b2 = c.NodeBounds(app().doc.Find(bid));
        bool undone = std::fabs(b2.W() - b0.W()) < 0.01;
        Check(wider && pathFollows && undone, "Stretch: drag a handle to resize a bar (its path follows), one undo step",
              std::to_string((int)b0.W()) + " -> " + std::to_string((int)b1.W()) + " -> " + std::to_string((int)b2.W()));
        app().opt = keep;
    });

    // A Window selected: a click inside keeps the Window, and a handle stretches all its shapes.
    st.push_back([&] {
        Options keep = app().opt;
        app().opt.snapOn = false;
        int n0 = CountNodes();
        Node* ui = nullptr;
        app().doc.Walk([&](Node* n) { if (!ui && n->level == Level::UI) ui = n; });
        if (!ui) { Check(false, "Stretch: a UI in the test project"); return; }
        Node* win = app().doc.Create(Level::Window, ui, -1, "Stretch Window");
        Node* wid = app().doc.Create(Level::Widget, win, -1, "Stretch Widget");
        Node* a = MakeShape(wid, "Left Part", { { 1300, 300 }, { 1400, 300 }, { 1400, 400 }, { 1300, 400 } });
        Node* b = MakeShape(wid, "Right Part", { { 1450, 300 }, { 1550, 300 }, { 1550, 400 }, { 1450, 400 } });
        const std::string wn = win->id, an = a->id, bn = b->id;
        app().Changed("Test window");
        app().selected = { wn };
        app().SetTool(ToolId::Stretch);
        Click(c, W(1350, 350));                                  // inside: the Window stays selected
        bool keptWindow = app().Primary() && app().Primary()->id == wn;
        Rect wb = c.NodeBounds(app().doc.Find(wn));
        Drag(c, W(wb.r, (wb.t + wb.b) / 2), W(wb.r + 125, (wb.t + wb.b) / 2));
        Rect ra = Bounds(app().doc.Find(an)), rb = Bounds(app().doc.Find(bn));
        bool both = std::fabs(ra.W() - 150) < 3 && std::fabs(rb.W() - 150) < 3 && std::fabs(rb.r - 1675) < 3;
        Check(keptWindow && both, "Stretch: with a Window selected, a click inside keeps it and all its shapes stretch at once",
              std::string(keptWindow ? "" : "selection changed ") + std::to_string((int)ra.W()) + " / " + std::to_string((int)rb.W()));

        // Per-line stretch modes: click a line, pick from the menu at the pointer; Shift = several.
        Node* tab = MakeShape(app().doc.Find(wid->id), "Tab",
                              { { 1300, 500 }, { 1360, 500 }, { 1440, 500 }, { 1500, 500 }, { 1500, 600 }, { 1300, 600 } });
        const std::string tn = tab->id;
        app().Changed("Test tab");
        app().selected = { tn };
        g_menuTestPick = "horizontal";
        Click(c, W(1375, 500));                                  // line 1 (top middle part; not on a handle)
        std::string one = app().doc.Find(tn)->Prop("stretch.lines");
        g_menuTestPick = "both.exclusive";
        Click(c, W(1500, 575));                                  // line 3 (the right side, upright)
        std::string two = app().doc.Find(tn)->Prop("stretch.lines");
        std::wstring m1;
        bool got1 = sx::LineStretchMargins(*app().doc.Find(tn), m1);
        g_menuTestPick = "horizontal";
        WithKeys({ VK_SHIFT }, [&] { Click(c, W(1470, 500)); });  // line 2 with Shift: several at once
        std::wstring m2;
        sx::LineStretchMargins(*app().doc.Find(tn), m2);
        Check(one == "1=horizontal" && two == "1=horizontal;3=both.exclusive",
              "Stretch: click a line and pick its mode from the menu at the pointer", one + " | " + two);
        Check(got1 && m1 == L"60,1,60,1" && m2 == L"60,1,1,1",
              "Stretch: line modes give the game's stretch corners; lines on the same axis adapt together",
              Narrow(m1) + " then " + Narrow(m2));
        g_menuTestPick.clear();
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
        app().opt = keep;
    });

    // Copy / paste: Ctrl+C / Ctrl+V, a Widget copies everything inside it; Paste greyed out when empty.
    st.push_back([&] {
        app().SetTool(ToolId::Select);
        auto& clip = SelfTestAccess::Clip(app());
        auto saved = clip;
        clip.clear();
        app().Refresh();
        RedrawWindow(w.toolbar.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        bool greyed = false, found = false;
        for (auto& h : w.toolbar.ui.Hits()) if (h.id == "icon:paste") { found = true; greyed = !h.enabled; }
        int n0 = CountNodes();
        Node* widget = nullptr;
        app().doc.Walk([&](Node* n) { if (!widget && n->level == Level::Widget && !n->children.empty()) widget = n; });
        int inside = 0;
        if (widget) app().doc.Walk([&](Node* n) { if (widget->IsAncestorOf(n)) ++inside; });
        app().selected = { widget ? widget->id : "" };
        Mouse(c, WM_MOUSEMOVE, W(960, 540));
        WithKeys({ VK_CONTROL }, [&] { Key(c, 'C'); });
        RedrawWindow(w.toolbar.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        bool enabledNow = false;
        for (auto& h : w.toolbar.ui.Hits()) if (h.id == "icon:paste") enabledNow = h.enabled;
        WithKeys({ VK_CONTROL }, [&] { Key(c, 'V'); });
        int added = CountNodes() - n0;
        Check(found && greyed && enabledNow, "Paste is greyed out while the Formalize clipboard is empty",
              std::string(found ? "" : "no paste button ") + (greyed ? "" : "not greyed ") + (enabledNow ? "" : "not enabled after copy"));
        Check(widget && added == inside + 1, "Ctrl+C / Ctrl+V: copying a Widget copies everything inside it",
              std::to_string(added) + " added, " + std::to_string(inside + 1) + " expected");
        app().Undo();
        clip = saved;
    });

    // The cursor shows what the next click will do: one drawn cursor per kind, picked by tool and target.
    st.push_back([&] {
        std::set<HCURSOR> seen;
        bool allDrawn = true;
        for (int k = 0; k < (int)CursorKind::Count; ++k) {
            HCURSOR h = cursors::Get((CursorKind)k);
            if (!h) allDrawn = false;
            seen.insert(h);
        }
        Check(allDrawn && (int)seen.size() == (int)CursorKind::Count, "Cursors: a drawn cursor for every interaction",
              std::to_string(seen.size()) + " of " + std::to_string((int)CursorKind::Count));
        Node* bar = ByName("Health Bar");
        if (!bar) return;
        c.ResetView();
        Rect b = c.NodeBounds(bar);
        auto is = [&](Vec2 world, CursorKind k) { return SelfTestAccess::CursorAt(c, W(world.x, world.y)) == cursors::Get(k); };
        std::string bad;
        app().SelectNone();
        app().SetTool(ToolId::Select);
        if (!is({ (b.l + b.r) / 2, (b.t + b.b) / 2 }, CursorKind::Move)) bad += "select-over-bar ";
        Vec2 spot;
        if (!Free(40, 40, spot) || !is(spot + Vec2{ 20, 20 }, CursorKind::Select)) bad += "select-empty ";
        app().selected = { bar->id };
        if (!is({ b.r, (b.t + b.b) / 2 }, CursorKind::ResizeEW)) bad += "resize-handle ";
        app().SetTool(ToolId::Navigate);
        if (!is({ 200, 1000 }, CursorKind::Pan)) bad += "navigate ";
        app().SetTool(ToolId::Pathing);
        if (!is({ b.l, (b.t + b.b) / 2 }, CursorKind::PathStart)) bad += "pathing ";
        app().SetTool(ToolId::Draw);
        Vec2 corner = bar->shape->points[1].p;
        Mouse(c, WM_MOUSEMOVE, W(corner.x, corner.y));
        if (!is(corner, CursorKind::MovePoint)) bad += "draw-point ";
        app().SetTool(ToolId::Stretch);
        if (!is({ b.r, b.b }, CursorKind::ResizeNWSE)) {
            HCURSOR got = SelfTestAccess::CursorAt(c, W(b.r, b.b));
            int kind = -1;
            for (int k = 0; k < (int)CursorKind::Count; ++k) if (cursors::Get((CursorKind)k) == got) kind = k;
            bad += "stretch-corner(got " + std::to_string(kind) + ", primary " + (app().Primary() ? app().Primary()->name : "none") + ") ";
        }
        app().SetTool(ToolId::Select);
        Check(bad.empty(), "Cursors: the cursor shows what the next click will do (tool and what is under the pointer)", bad);
    });
}

} // namespace fz::selftest::kit
