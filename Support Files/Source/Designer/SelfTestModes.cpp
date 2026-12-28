// The self-test's part for the three modes (FZ_TEST_ONLY=modes): the Options make room for what is picked;
// Preview edits the project itself, Live edits nothing, and no key or panel goes round that.
#include "SelfTestKit.h"
#include "Anim/Keyframes.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Trace.h"
#include "Lua/LiveGame.h"
#include "Core/Text.h"
#include "Tools/Modes.h"
#include "Tools/Transform.h"
#include "Ui/CanvasPanel.h"
#include <cmath>

namespace fz::selftest::kit {

namespace {

void Draw(Panel& p) { FZ_TRACE(); RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); }
std::string Now() { FZ_TRACE(); return app().doc.ToJson().Dump(); }
std::string g_kept;
Vec2 g_bar;   // on the Health Bar, where nothing covers it

void Back() {   // the sample as it was
    FZ_TRACE();
    app().EnterMode(modes::Mode::Edit);
    Json j;
    std::string err;
    if (Json::Parse(g_kept, j)) app().doc.FromJson(j, err);
    app().SelectNone();
    app().hist.Reset();
    app().SetTool(ToolId::Select);
    g_bar = OnBar();
}

bool Same(double a, double b, double tol = 0.6) { return std::fabs(a - b) <= tol; }
std::string Num(double v) { return std::to_string(v); }

} // namespace

void AddModeSteps() {
    FZ_TRACE();
    auto& st = S.steps;
    st.push_back([] {
        MainWindow& w = *S.win;
        g_kept = Now();
        Back();
        w.canvas.ResetView();
        std::string bad;
        auto open = [&] { w.props.showOptions = true; Draw(w.props); };
        open(); Click(w.canvas, W(g_bar.x, g_bar.y));
        if (w.props.showOptions || !app().Primary()) bad += "canvas; ";
        open(); Click(w.canvas, W(g_bar.x, g_bar.y));
        if (w.props.showOptions) bad += "canvas, picked already; ";
        app().SelectNone(); Draw(w.tree);
        Vec2 mid, eye;
        open();
        if (!SelfTestAccess::Row(w.tree, "Health Bar", mid, eye)) bad += "no row; ";
        else { Click(w.tree, mid); if (w.props.showOptions) bad += "Structure; "; open(); Click(w.tree, mid); if (w.props.showOptions) bad += "Structure, picked already; "; }
        // what is being typed in the Options is kept
        app().SelectNone();
        open();
        std::wstring got; bool kept = false;
        w.props.BeginEdit({ 20, 60, 160, 84 }, L"25", [&](const std::wstring& v, bool ok) { got = v; kept = ok; });
        app().Select(ByName("Health Bar"));
        if (!kept || got != L"25" || w.props.Editing() || w.props.showOptions) bad += "typed text lost; ";
        open(); app().SelectNone();
        if (!w.props.showOptions) bad += "closed though nothing was picked; ";
        w.props.showOptions = false;
        Check(bad.empty(), "Options: they make room as soon as something is picked (canvas, Structure, also picked already), and keep what was typed", bad);
    });
    st.push_back([] {
        MainWindow& w = *S.win;
        CanvasPanel& c = w.canvas;
        Back();
        std::string bad;
        app().SetTool(ToolId::Draw);
        app().EnterMode(modes::Mode::Preview);
        if (app().tool != ToolId::Select) bad += "Draw stayed picked; ";
        for (UINT k : { 'P', 'B', 'S' }) { Key(c, k); if (app().tool != ToolId::Select || app().opt.codeMode) bad += std::string("key ") + (char)k + "; "; }
        Key(c, 'T'); if (app().tool != ToolId::Text) bad += "Text refused; ";
        Key(c, 'V');
        Draw(w.toolbar);
        for (auto& h : w.toolbar.ui.Hits()) {
            if (h.id == "icon:draw" && (h.enabled || h.tip.find(L"Works in Edit.") == std::wstring::npos)) bad += "draw icon (" + std::string(h.enabled ? "on, " : "") + Narrow(h.tip) + "); ";
            if (h.id == "icon:text" && (!h.enabled || h.tip.find(L"Works in Edit and Preview.") == std::wstring::npos)) bad += "text icon; ";
            if (h.id == "icon:navigate" && h.tip.find(L"Works in Edit, Preview and Live.") == std::wstring::npos) bad += "navigate icon; ";
        }
        Shot("toolbar_preview", w.toolbar.hwnd());
        Check(bad.empty(), "Modes: Draw, Pathing and Stretch are refused in Preview (icon, key, already picked), the others work, icons say where", bad);
    });
    // Preview moves the item itself, under its keyframes, and the change is there in Edit, on disk and for Undo.
    st.push_back([] {
        CanvasPanel& c = S.win->canvas;
        Back();
        std::string bad;
        const bool snap = app().opt.snapOn;
        app().opt.snapOn = false;
        Node* bar = ByName("Health Bar");
        anim::SetKey(bar, "x", 0, 30); anim::SetKey(bar, "x", 100000, 30);
        app().Changed("Keys");
        const std::string keys = bar->Prop("anim.x");
        const Rect was = Bounds(bar);
        app().EnterMode(modes::Mode::Preview);
        Draw(c);
        c.CenterOn(was);   // (close up: a whole pixel must not decide between it and its neighbour)
        c.ZoomAt(c.ToScreen(was.Center()), 3 / c.zoom);
        Draw(c);
        const Vec2 spot = On(bar);   // (where it is drawn now, 30 px on, and nothing lies over it)
        Click(c, W(spot.x, spot.y));
        if (app().Primary() != bar) bad += "not picked where it is drawn but " + (app().Primary() ? app().Primary()->name : "nothing") + "; ";
        app().Select(bar);
        Drag(c, W(spot.x, spot.y), W(spot.x + 60, spot.y - 40));
        const Rect now = Bounds(bar);
        const double px = 1.5 / c.zoom;
        if (!Same(now.l, was.l + 60, px) || !Same(now.t, was.t - 40, px)) bad += "moved " + Num(now.l - was.l) + "," + Num(now.t - was.t) + "; ";
        if (bar->Prop("anim.x") != keys) bad += "its keyframes changed; ";
        if (!Same(transform::Get(bar, "x", 500, true), now.l) || !Same(transform::Get(bar, "x", 500), now.l + 30)) bad += "base value; ";
        transform::Set(bar, "x", now.l + 10, 500, true);
        if (!Same(Bounds(bar).l, now.l + 10) || bar->Prop("anim.x") != keys) bad += "Properties; ";
        app().Changed("Set x");
        const std::string moved = Now();
        app().EnterMode(modes::Mode::Edit);
        if (Now() != moved) bad += "lost in Edit; ";
        Document d; Json j; std::string err;
        if (!Json::Parse(moved, j) || !d.FromJson(j, err) || !d.Find(bar->id) || !Same(d.Find(bar->id)->shape->Bounds().l, now.l + 10)) bad += "lost when saved; ";
        app().Undo(); app().Undo();
        if (!Same(Bounds(ByName("Health Bar")).l, was.l)) bad += "Undo in Edit; ";
        app().EnterMode(modes::Mode::Preview);
        app().Redo();
        if (!Same(Bounds(ByName("Health Bar")).l, now.l)) bad += "Redo in Preview; ";
        app().opt.snapOn = snap;
        Check(bad.empty(), "Preview: moving changes the item itself, not its keyframes; Edit, saving and Undo know it", bad);
    });
    // A corner scales in proportion, a side does nothing, outside a corner turns; a text can be added.
    st.push_back([] {
        CanvasPanel& c = S.win->canvas;
        Back();
        std::string bad;
        const bool snap = app().opt.snapOn;
        app().opt.snapOn = false;
        app().EnterMode(modes::Mode::Preview);
        Node* bar = ByName("Health Bar");
        app().Select(bar);
        Draw(c);
        const Rect b = c.SelectionBounds();
        const double line = bar->shape->strokeWidth;
        Drag(c, W(b.r, b.b), W(b.r + b.W() * 0.2, b.b + b.H() * 0.2));
        const Rect a = Bounds(bar);
        const double kx = a.W() / b.W(), ky = a.H() / b.H();
        if (!Same(kx, ky, 0.002) || !Same(kx, 1.2, 0.03)) bad += "scaled " + Num(kx) + " x " + Num(ky) + "; ";
        if (!Same(bar->shape->strokeWidth, line * kx, 0.01) || !Same(bar->PropNum("xf.scale", 100), kx * 100, 0.1)) bad += "line or number; ";
        Shot("preview_selected", c.hwnd());
        app().Undo();
        app().Select(ByName("Health Bar"));
        Drag(c, W(b.r, b.Center().y), W(b.r + 80, b.Center().y));
        const Rect s = Bounds(ByName("Health Bar"));
        if (!Same(s.W(), b.W(), 0.01)) bad += "a side stretched it; ";
        Back();
        app().EnterMode(modes::Mode::Preview);
        app().Select(ByName("Health Bar"));
        const Vec2 tr = W(b.r, b.t);
        Drag(c, tr + Vec2{ 10, -10 }, tr + Vec2{ 10, 60 });
        if (std::fabs(ByName("Health Bar")->PropNum("xf.rotation", 0)) < 1) bad += "didn't turn; ";
        Back();
        app().EnterMode(modes::Mode::Preview);
        app().SetTool(ToolId::Text);
        const int n = CountNodes();
        Click(c, W(300, 200));
        if (c.Editing()) c.EndEdit(true);
        if (CountNodes() <= n || app().opt.codeMode) bad += "no text; ";
        app().opt.snapOn = snap;
        Check(bad.empty(), "Preview: a corner scales in proportion, sides don't stretch, outside a corner turns, texts can be added", bad);
    });
    st.push_back([] {
        MainWindow& w = *S.win;
        CanvasPanel& c = w.canvas;
        Back();
        std::string bad;
        app().Select(ByName("Health Bar"));
        app().Copy();
        for (Node* n : app().Selection()) n->shape->Translate({ 5, 0 });
        app().Changed("Nudge");
        c.SetLive(true);
        const std::string was = Now();
        auto same = [&](const char* what) { if (Now() != was || !live::On()) bad += std::string(what) + "; "; };
        Drag(c, W(g_bar.x, g_bar.y), W(g_bar.x + 60, g_bar.y)); same("dragging");
        c.ResetView();
        for (UINT k : { (UINT)VK_DELETE, (UINT)VK_LEFT, (UINT)'P', (UINT)'T' }) { Key(c, k); same("a key"); }
        if (app().tool != ToolId::Select) bad += "a tool was picked; ";
        app().Undo(); same("Undo");
        app().Paste(false); same("Paste");
        app().DeleteSelection(); same("Remove");
        app().SelectNone();
        Vec2 mid, eye;
        Draw(w.tree);
        if (SelfTestAccess::Row(w.tree, "Health Bar", mid, eye)) { Click(w.tree, eye); same("the eye"); Click(w.tree, mid); if (!app().selected.empty()) bad += "Structure selects; "; }
        ByName("Health Bar")->PutProp("opacity", "10");   // (whatever else gets that far)
        app().Changed("Opacity"); same("a change");
        Back();
        Check(bad.empty(), "Live: nothing can be edited (mouse, keys, Undo, Paste, Structure)", bad);
        g_kept.clear();
    });
}

} // namespace fz::selftest::kit
