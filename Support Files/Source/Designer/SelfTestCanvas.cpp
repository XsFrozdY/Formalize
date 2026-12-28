// Self-test steps (--selftest) for the canvas (checklist 1.2): the resolution and aspect menus,
// resolution scaling the design while the aspect only moves the bounds, drawing only what is
// near the view, path guides (bright when selected, faint otherwise) and the animation preview.
#include "SelfTestKit.h"
#include "Anim/Keyframes.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include "Ui/CanvasPanel.h"
#include "Ui/PopupMenu.h"
#include <cmath>

namespace fz::selftest::kit {

namespace {

// Clicks the hit with exactly this id; false when it isn't drawn.
bool ClickHit(Panel& p, const std::string& id) {
    RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    for (auto& h : p.ui.Hits())
        if (h.id == id) { Click(p, { (h.r.l + h.r.r) / 2, (h.r.t + h.r.b) / 2 }); return true; }
    return false;
}
std::string HitId(Panel& p, const std::string& prefix) {
    RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    for (auto& h : p.ui.Hits()) if (h.id.rfind(prefix, 0) == 0) return h.id;
    return "";
}
std::string Labels() {
    std::string s;
    for (auto& m : g_menuTestSeen) s += Narrow(m.label) + "|";
    return s;
}
Shape Box(double l, double t, double r, double b) {
    Shape s;
    for (Vec2 p : { Vec2{ l, t }, Vec2{ r, t }, Vec2{ r, b }, Vec2{ l, b } }) { PathPoint q; q.p = p; s.points.push_back(q); }
    s.closed = true;
    return s;
}
bool Reddish(COLORREF c) { return GetRValue(c) > 180 && GetGValue(c) < 90 && GetBValue(c) < 90; }

} // namespace

void AddCanvasSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;
    CanvasPanel& c = w.canvas;

    // Resolutions and aspects; resolution scales the design, aspect only moves the bounds.
    st.push_back([&] {
        Document& d = app().doc;
        std::string resId = HitId(c, "dd:4");      // the resolution dropdown has no label
        std::string aspId = HitId(c, "dd:Aspect");
        g_menuTestSeen.clear();
        g_menuTestPick = "1080";
        ClickHit(c, resId);
        std::string res = Labels();
        g_menuTestPick = "16:9";
        ClickHit(c, aspId);
        std::string asp = Labels();
        bool resOk = res == "480p|720p|1080p|2K|4K|8K|16K|";
        bool aspOk = asp == "4:3|5:4|3:2|1:1|16:10|16:9|17:9|21:9 (64:27)|21:9 (43:18)|24:10|32:10|32:9|48:9|48:10|";
        Check(resOk && aspOk, "Resolutions 480p-16K and the 14 aspect ratios, none of them tall", res + " / " + asp);

        Node* hb = ByName("Health Bar");
        const std::string id = hb->id;
        Rect before = hb->shape->Bounds();
        int w0 = d.screen.width, h0 = d.screen.height;
        g_menuTestPick = "2160";
        ClickHit(c, resId);
        Rect after = app().doc.Find(id)->shape->Bounds();
        bool scaled = std::fabs(after.l - before.l * 2) < 0.05 && std::fabs(after.W() - before.W() * 2) < 0.05 && app().doc.screen.height == 2160 &&
                      app().doc.screen.width == w0 * 2;
        app().Undo();
        bool back = std::fabs(app().doc.Find(id)->shape->Bounds().l - before.l) < 0.01 && app().doc.screen.res == 1080;
        const bool fit = app().opt.fitPage;
        app().opt.fitPage = false;   // (with it on the UI follows: SelfTestFit.cpp)
        g_menuTestPick = "21:9 (43:18)";
        ClickHit(c, aspId);
        app().opt.fitPage = fit;
        Rect same = app().doc.Find(id)->shape->Bounds();
        bool widened = app().doc.screen.height == h0 && app().doc.screen.width == 2580 && std::fabs(same.l - before.l) < 0.01 && std::fabs(same.W() - before.W()) < 0.01;
        app().Undo();
        Check(scaled && back, "Changing the resolution scales the whole design (one undo step)",
              FormatNumber(before.l, 2) + " " + FormatNumber(before.W(), 2) + " -> " + FormatNumber(after.l, 2) + " " + FormatNumber(after.W(), 2) + (back ? "" : ", not back"));
        Check(widened && app().doc.screen.width == w0, "Changing the aspect only widens or narrows the bounds while \"Fit the UI to the aspect ratio\" is off",
              std::to_string(app().doc.screen.width) + "x" + std::to_string(app().doc.screen.height));
    });

    // Unlimited canvas: only what is near the view is drawn.
    st.push_back([&] {
        int n0 = CountNodes();
        Node* ui = nullptr;
        app().doc.Walk([&](Node* n) { if (!ui && n->level == Level::UI) ui = n; });
        Node* wid = app().doc.Create(Level::Widget, ui, -1, "Far Away");
        Node* farSq = app().doc.Create(Level::Component, wid, -1, "Far Square");
        farSq->shape = std::make_unique<Shape>(Box(200000, 200000, 200200, 200200));
        farSq->shape->fill = Color::Rgb(0xFF0000);
        app().Changed("Far test");
        app().SelectNone();
        c.ResetView();
        RedrawWindow(c.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        int atHome = c.drawnLastPaint;
        // Go there: only it is drawn now.
        c.offset = { c.Content().l + c.Content().W() / 2 - 200100 * c.zoom, c.Content().t + c.Content().H() / 2 - 200100 * c.zoom };
        RedrawWindow(c.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        int there = c.drawnLastPaint;
        COLORREF px = PixelAt(c, c.ToScreen({ 200100, 200100 }));
        int total = 0, placeless = 0;   // (what has no drawing of its own is never left out)
        app().doc.Walk([&](Node* n) { if (n->level == Level::Component && c.NodeBounds(n).Empty()) ++placeless; });
        app().doc.Walk([&](Node* n) { if (n->level == Level::Component && n->shape) ++total; });
        Check(there <= 1 + placeless && Reddish(px) && atHome - placeless > (there - placeless) * 10 && atHome < total, "Unlimited canvas, only drawing what's near the view",
              "nothing of their own " + std::to_string(placeless) + ", home " + std::to_string(atHome) + " of " + std::to_string(total) + ", far " + std::to_string(there));
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
        c.ResetView();
    });

    // Path guides: bright when selected, faint otherwise.
    st.push_back([&] {
        Node* hb = ByName("Health Bar");
        if (!hb || hb->shape->barPath.size() < 2) { Check(false, "Path guides", "no bar path"); return; }
        Vec2 a = hb->shape->barPath.front(), b = hb->shape->barPath.back();
        // on the line itself, and as far as can be from the handles that show once it is picked
        const Rect box = hb->shape->Bounds();
        Vec2 mid = a;
        double clear = -1;
        for (const Vec2& p : hb->shape->barPath) {
            double d = std::min(Dist(p, a), Dist(p, b));
            for (int i = 0; i < 9; ++i) d = std::min(d, Dist(p, { box.l + box.W() * (i % 3) / 2, box.t + box.H() * (i / 3) / 2 }));
            for (const auto& q : hb->shape->points) d = std::min(d, Dist(p, q.p));
            if (d > clear) { clear = d; mid = p; }
        }
        ToolId keep = app().tool;
        app().tool = ToolId::Select;
        app().SelectNone();
        auto yellowest = [&]() {   // the line is about a pixel wide: the most yellow pixel next to the point
            COLORREF best = PixelAt(c, c.ToScreen(mid));
            auto yl = [](COLORREF k) { return (GetRValue(k) + GetGValue(k)) / 2 - GetBValue(k); };
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                COLORREF k = PixelAt(c, c.ToScreen(mid) + Vec2{ (double)dx, (double)dy });
                if (yl(k) > yl(best)) best = k;
            }
            return best;
        };
        COLORREF faint = yellowest();
        app().SetSelection({ ByName("Health Bar") });
        COLORREF bright = yellowest();
        Shot("path_guide", c.hwnd());
        app().SelectNone();
        app().tool = keep;
        auto yellow = [](COLORREF k) { return (GetRValue(k) + GetGValue(k)) / 2 - GetBValue(k); };
        bool ok = yellow(bright) > 120 && yellow(bright) > yellow(faint) + 30;
        char d[80];
        snprintf(d, sizeof d, "faint %06lX bright %06lX", (unsigned long)faint, (unsigned long)bright);
        Check(ok, "Path guides: a bar's path is bright when selected, faint otherwise", d);
    });

    // Animation preview: keyframes show live at the playhead, and Play advances it.
    st.push_back([&] {
        int n0 = CountNodes();
        Node* ui = nullptr;
        app().doc.Walk([&](Node* n) { if (!ui && n->level == Level::UI) ui = n; });
        Node* wid = app().doc.Create(Level::Widget, ui, -1, "Moving");
        Node* sq = app().doc.Create(Level::Component, wid, -1, "Moving Square");
        sq->shape = std::make_unique<Shape>(Box(1300, 300, 1400, 400));
        sq->shape->fill = Color::Rgb(0xFF0000);
        sq->shape->strokeOn = false;
        anim::Write(app().doc.Find(wid->id), "x", { { 0, 0 }, { 1000, 400 } });   // the Widget moves its Component
        anim::Write(sq, "opacity", { { 0, 100 }, { 1000, 100 } });
        const std::string sid = sq->id;
        app().Changed("Animation test");
        app().SelectNone();
        c.ResetView();
        w.timeline.playing = false;
        w.timeline.playhead = 0;
        bool atStart = Reddish(PixelAt(c, c.ToScreen({ 1350, 350 })));
        w.timeline.playhead = 500;    // scrubbed to the middle: 200 to the right
        bool mid = Reddish(PixelAt(c, c.ToScreen({ 1550, 350 }))) && !Reddish(PixelAt(c, c.ToScreen({ 1310, 350 })));
        Shot("anim_preview");
        w.timeline.playhead = 0;
        ClickButton(w.timeline, "play");
        bool playing = w.timeline.playing;
        Sleep(120);
        w.timeline.Tick();
        Sleep(120);
        w.timeline.Tick();
        double moved = w.timeline.playhead;
        ClickButton(w.timeline, "pause");
        Check(atStart && mid, "Animation preview on the canvas: keyframes show live at the playhead (scrub)");
        Check(playing && moved > 50 && !w.timeline.playing, "Animation preview: play and pause", std::to_string(moved) + " ms");
        w.timeline.playhead = 0;
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
        (void)sid;
    });
}

} // namespace fz::selftest::kit
