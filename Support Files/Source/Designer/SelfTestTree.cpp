// Self-test steps (--selftest) for the Structure tree (checklist 1.6): the fold arrow and its
// count, wheel and scroll-bar scrolling, selecting on the canvas scrolls the row into view,
// drag and drop (inside, top level, never inside itself, Esc cancels, one undo step, Stack level
// kept), Remove with a confirmation, and the container rules (hiding, opacity, selecting,
// removing a container cover everything inside it).
#include "SelfTestKit.h"
#include "Core/Trace.h"
#include "Core/Text.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Dialogs.h"
#include <cmath>

namespace fz::selftest::kit {

namespace {

COLORREF Pixel(Panel& p, Vec2 dip) {
    RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    RECT r; GetClientRect(p.hwnd(), &r);
    HDC sdc = GetDC(p.hwnd());
    HDC mdc = CreateCompatibleDC(sdc);
    HBITMAP bmp = CreateCompatibleBitmap(sdc, r.right, r.bottom);
    HGDIOBJ old = SelectObject(mdc, bmp);
    PrintWindow(p.hwnd(), mdc, PW_CLIENTONLY | PW_RENDERFULLCONTENT);
    float s = p.Scale();
    COLORREF c = GetPixel(mdc, (int)std::lround(dip.x * s), (int)std::lround(dip.y * s));
    SelectObject(mdc, old); DeleteObject(bmp); DeleteDC(mdc); ReleaseDC(p.hwnd(), sdc);
    return c;
}

// Drags a tree row from its middle to a point (panel DIPs); `cancel` presses Esc before letting go.
void DragRow(StructurePanel& t, const std::string& name, Vec2 to, bool cancel = false) {
    Rect r; int depth = 0;
    if (!SelfTestAccess::RowBox(t, name, r, depth)) return;
    Vec2 from{ r.l + 6 + depth * 16 + 70, (r.t + r.b) / 2 };
    Mouse(t, WM_MOUSEMOVE, from);
    Mouse(t, WM_LBUTTONDOWN, from, MK_LBUTTON);
    for (int i = 1; i <= 10; ++i) Mouse(t, WM_MOUSEMOVE, from + (to - from) * (i / 10.0), MK_LBUTTON);
    if (cancel) Key(t, VK_ESCAPE);
    Mouse(t, WM_LBUTTONUP, to);
}

Vec2 RowPoint(StructurePanel& t, const std::string& name, double frac) {
    Rect r; int depth = 0;
    if (!SelfTestAccess::RowBox(t, name, r, depth)) return { -1, -1 };
    return { r.l + 6 + depth * 16 + 90, r.t + (r.b - r.t) * frac };
}

} // namespace

void AddTreeSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;
    StructurePanel& t = w.tree;
    CanvasPanel& c = w.canvas;

    // Fold arrow with a count; scrolling by wheel and scroll bar; canvas selection scrolls the row into view.
    st.push_back([&] {
        Node* frame = ByName("Health Bar") ? ByName("Health Bar")->parent : nullptr;
        if (!frame) { Check(false, "Structure: Player Unit Frame"); return; }
        const std::string fname = frame->name;
        int inside = frame->CountDescendants();
        size_t rows0 = SelfTestAccess::RowCount(t);
        Rect r; int depth = 0;
        SelfTestAccess::RowBox(t, fname, r, depth);
        Vec2 arrow{ r.l + 6 + depth * 16 + 7, (r.t + r.b) / 2 };
        Click(t, arrow);
        size_t folded = SelfTestAccess::RowCount(t);
        Click(t, arrow);
        size_t open = SelfTestAccess::RowCount(t);
        Check(folded == rows0 - (size_t)inside && open == rows0 && inside > 0, "Structure: the fold arrow folds and unfolds what's inside",
              std::to_string(rows0) + " -> " + std::to_string(folded) + " -> " + std::to_string(open));

        // Enough rows to scroll: 40 extra Components (one undo step).
        int n0 = CountNodes();
        Node* holder = app().doc.Create(Level::Widget, frame->parent, -1, "Scroll Test");
        for (int i = 0; i < 40; ++i) app().doc.Create(Level::Component, holder, -1, "Filler");
        const std::string lastName = holder->children.back()->name;
        app().SelectNone();
        app().Changed("Scroll test");
        RedrawWindow(t.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Rect L = SelfTestAccess::TreeList(t);
        double s0 = SelfTestAccess::TreeScroll(t);
        POINT sp{ (LONG)((L.l + 40) * t.Scale()), (LONG)((L.t + 40) * t.Scale()) };
        ClientToScreen(t.hwnd(), &sp);
        SendMessageW(t.hwnd(), WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)-240), MAKELPARAM(sp.x, sp.y));
        double s1 = SelfTestAccess::TreeScroll(t);
        Drag(t, { L.r - 4, L.t + 30 }, { L.r - 4, L.t + 10 });
        double s2 = SelfTestAccess::TreeScroll(t);
        // Select the last Filler on the canvas side: its row scrolls into view.
        SendMessageW(t.hwnd(), WM_MOUSEWHEEL, MAKEWPARAM(0, 2400), MAKELPARAM(sp.x, sp.y));
        Node* last = nullptr;
        for (auto& ch : app().doc.Find(holder->id)->children) last = ch.get();
        app().Select(last);
        RedrawWindow(t.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Rect lr; int ld = 0;
        bool inView = SelfTestAccess::RowBox(t, last->name, lr, ld) && lr.t >= L.t - 0.5 && lr.b <= L.b + 0.5;
        Check(s1 > s0 && s2 < s1, "Structure: mouse-wheel scrolling and a scroll bar",
              std::to_string((int)s0) + " -> " + std::to_string((int)s1) + " -> " + std::to_string((int)s2));
        Check(inView, "Structure: selecting scrolls the row into view");
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
    });

    // Drag and drop.
    st.push_back([&] {
        int n0 = CountNodes();
        Node* frame = ByName("Health Bar")->parent;
        const std::string frameName = frame->name, homeName = frame->parent->name;   // undo rebuilds the nodes: never read `frame` after one
        // a preset has far more rows than fit: only the player's frame stays unfolded, the target goes to the top
        app().doc.Walk([&](Node* n) { n->folded = !n->children.empty() && n != frame && !n->IsAncestorOf(frame); });
        // (right above the frame, so both show at once)
        int place = 0;
        for (size_t i = 0; i < frame->parent->children.size(); ++i) if (frame->parent->children[i].get() == frame) place = (int)i;
        app().doc.Create(Level::Widget, frame->parent, place, "Drop Target");
        // (its row may be so far down that both don't show at once: to the top of its frame)
        for (size_t i = 0; i < frame->children.size(); ++i)
            if (frame->children[i]->name == "Health Bar") { std::rotate(frame->children.begin(), frame->children.begin() + (ptrdiff_t)i, frame->children.begin() + (ptrdiff_t)i + 1); break; }
        app().Changed("Drop test");
        Node* bar = ByName("Health Bar");
        bar->stack = 2;
        app().Changed("Stack");
        app().Select(ByName("Health Bar"));   // (scrolls to it)
        RedrawWindow(t.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        // Lower part of a row = inside it.
        DragRow(t, "Health Bar", RowPoint(t, "Drop Target", 0.75));
        Node* hb = ByName("Health Bar");
        bool inside = hb && hb->parent && hb->parent->name == "Drop Target";
        bool stackKept = hb && hb->stack == 2;
        const std::string where = hb && hb->parent ? hb->parent->name : "nothing";
        std::string undoLabel = app().hist.UndoLabel();
        app().Undo();
        hb = ByName("Health Bar");
        bool undone = hb && hb->parent && hb->parent->name == frameName;
        std::string afterUndo = hb && hb->parent ? hb->parent->name : "none";
        // Esc while dragging cancels.
        DragRow(t, "Health Bar", RowPoint(t, "Drop Target", 0.75), true);
        hb = ByName("Health Bar");
        bool cancelled = hb && hb->parent && hb->parent->name != "Drop Target";
        // Nothing can go inside itself: a Widget onto its own Component.
        const std::string& fn = frameName;
        DragRow(t, fn, RowPoint(t, "Health Bar", 0.75));
        Node* f2 = ByName(fn);
        bool notInside = f2 && f2->parent && f2->parent->name == homeName;
        // Below the last row = top level (a container).
        app().doc.Walk([&](Node* n) { n->folded = n->level != Level::UI && !n->children.empty(); });
        // (more rows than fit: the target becomes the last of its container, and the list is scrolled to its end)
        if (Node* d = ByName("Drop Target"); d && d->parent)
            for (size_t i = 0; i < d->parent->children.size(); ++i)
                if (d->parent->children[i].get() == d) { std::rotate(d->parent->children.begin() + (ptrdiff_t)i, d->parent->children.begin() + (ptrdiff_t)i + 1, d->parent->children.end()); break; }
        Rect L = SelfTestAccess::TreeList(t);
        RedrawWindow(t.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        POINT sp{ (LONG)((L.l + 40) * t.Scale()), (LONG)((L.t + 40) * t.Scale()) };
        ClientToScreen(t.hwnd(), &sp);
        for (int i = 0; i < 20; ++i) SendMessageW(t.hwnd(), WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)-2400), MAKELPARAM(sp.x, sp.y));
        RedrawWindow(t.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Shot("tree_end");
        L = SelfTestAccess::TreeList(t);
        double below = L.b - 6;
        DragRow(t, "Drop Target", { L.l + 60, below });
        Node* dt = ByName("Drop Target");
        bool top = dt && dt->parent == nullptr;
        Check(inside && undone, "Structure: drag a row onto the lower part of another = inside it; one undo step",
              std::string(inside ? "" : "not inside but in " + where + ", target at " + std::to_string((int)RowPoint(t, "Drop Target", 0.75).y) + ", bar at " + std::to_string((int)RowPoint(t, "Health Bar", 0.5).y) + " ") + (undone ? "" : "not undone") + " [undo: " + undoLabel + ", then in " + afterUndo + "]");
        Check(stackKept, "Structure: moving never changes the Stack level");
        Check(cancelled, "Structure: Esc cancels a drag");
        Check(notInside, "Structure: nothing can go inside itself");
        Check(top, "Structure: dropping below the last row = top level", dt ? (dt->parent ? dt->parent->name : "top") : "gone");
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
        while (app().hist.CanUndo() && ByName("Health Bar") && ByName("Health Bar")->stack == 2) app().Undo();
    });

    // Remove asks first; it deletes the item and everything inside; container rules.
    st.push_back([&] {
        c.ResetView();
        app().SetTool(ToolId::Select);
        int n0 = CountNodes();
        Node* frame = app().doc.Find(S.barId)->parent;
        const std::string fname = frame->name;
        int inside = frame->CountDescendants();

        // Selecting a container covers everything inside it.
        Rect all{};
        bool firstR = true;
        app().doc.Walk([&](Node* n) {
            if (!frame->IsAncestorOf(n) || !n->shape) return;
            Rect b = n->shape->Bounds();
            if (firstR) { all = b; firstR = false; }
            else { all.l = std::min(all.l, b.l); all.t = std::min(all.t, b.t); all.r = std::max(all.r, b.r); all.b = std::max(all.b, b.b); }
        });
        app().SetSelection({ frame });
        Rect sb = c.SelectionBounds();
        bool selCovers = std::fabs(sb.l - all.l) < 0.5 && std::fabs(sb.r - all.r) < 0.5 && std::fabs(sb.t - all.t) < 0.5 && std::fabs(sb.b - all.b) < 0.5;

        // Hiding and opacity cover everything inside: read the Back pixel.
        Node* back = Plate();
        Rect bb = Bounds(back);
        Vec2 at{ bb.l + 4, bb.t + 4 };
        c.CenterOn(bb);   // (close up: from afar the 4 px around every text and bar leave no gap in a full frame)
        c.ZoomAt(c.ToScreen(bb.Center()), 2 / c.zoom);
        at = On(back);   // a spot that nothing covers
        if (const Node* q = c.ComponentAt(at); q != back) Check(false, "the plate spot shows the Back", (q ? q->name : "nothing") + " at zoom " + std::to_string(c.zoom) + ", " + back->name + " " + FormatNumber(bb.W(), 1) + "x" + FormatNumber(bb.H(), 1) + ", spot " + FormatNumber(at.x - bb.l, 1) + "," + FormatNumber(at.y - bb.t, 1) +
            (back->visible ? "" : ", hidden"));
        app().SelectNone();
        COLORREF full = Pixel(c, W(at.x, at.y));
        frame->PutProp("opacity", "40");
        app().Changed("Opacity");
        COLORREF faint = Pixel(c, W(at.x, at.y));
        app().Undo();
        ByName(fname)->visible = false;
        app().Changed("Hide");
        COLORREF gone = Pixel(c, W(at.x, at.y));
        app().Undo();
        bool hides = gone != full, fades = faint != full && faint != gone;
        Check(selCovers && hides && fades, "Structure: hiding, opacity and selecting a container cover everything inside it",
              std::string(selCovers ? "" : "select ") + (hides ? "" : "hide ") + (fades ? "" : "opacity "));

        // Remove: No keeps it; Yes removes it and everything inside; the question says how many.
        app().SetSelection({ ByName(fname) });
        dialogs::g_testConfirm = 0;
        Rect rb{};
        for (auto& h : t.ui.Hits()) if (h.tipTitle == L"Remove" || h.tip.find(L"Removes the selected item") == 0) rb = h.r;
        RedrawWindow(t.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        for (auto& h : t.ui.Hits()) if (h.tip.find(L"Removes the selected item") == 0) rb = h.r;
        Click(t, { (rb.l + rb.r) / 2, (rb.t + rb.b) / 2 });
        bool kept = CountNodes() == n0;
        std::wstring q = dialogs::g_testLastQuestion;
        app().SetSelection({ ByName(fname) });
        dialogs::g_testConfirm = 1;
        Click(t, { (rb.l + rb.r) / 2, (rb.t + rb.b) / 2 });
        bool removed = CountNodes() == n0 - inside - 1 && !app().doc.Find(S.barId);
        app().Undo();
        bool back2 = CountNodes() == n0;
        Check(kept && removed && back2 && q.find(std::to_wstring(inside)) != std::wstring::npos,
              "Structure: Remove deletes the item and everything inside it, after asking", Narrow(q));
    });
}

} // namespace fz::selftest::kit
