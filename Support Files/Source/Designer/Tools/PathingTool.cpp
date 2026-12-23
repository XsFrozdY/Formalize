// Pathing (Action Components only, checklist 1.3): click 1 on the outline = start
// (green, 0 %), click 2 = end (red, 100 %). Each end goes on a point of the shape (a click
// near one) or else exactly in the middle of the line between two points (user, 2026-12-22):
// never anywhere in between. A ring previews where the click lands.
#include "Tools/Tool.h"
#include "Core/Trace.h"
#include "Tools/BarPath.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Theme.h"

namespace fz {

class PathingTool : public Tool {
    OutlinePos pendingStart_;
    bool haveStart_ = false;
    bool ringOn_ = false;
    Vec2 ring_{};
    std::wstring msg_;

    Node* Bar() const {
        Node* n = app().Primary();
        if (!n || n->level != Level::Component || !n->shape || !n->shape->closed) return nullptr;
        return n;
    }

    // Where along a segment its middle is (by length, so a curved line's middle too).
    static double MiddleT(const Shape& s, int seg) {
        const int N = 64;
        std::vector<double> len(N + 1, 0.0);
        Vec2 prev = s.SegmentPoint(seg, 0);
        for (int k = 1; k <= N; ++k) {
            Vec2 q = s.SegmentPoint(seg, (double)k / N);
            len[(size_t)k] = len[(size_t)k - 1] + Dist(prev, q);
            prev = q;
        }
        const double half = len[N] / 2;
        for (int k = 1; k <= N; ++k)
            if (len[(size_t)k] >= half) {
                const double span = len[(size_t)k] - len[(size_t)k - 1];
                const double f = span > 1e-9 ? (half - len[(size_t)k - 1]) / span : 0;
                return ((k - 1) + f) / N;
            }
        return 0.5;
    }

    bool Locate(CanvasPanel& c, const Shape& s, const ToolInput& in, OutlinePos& pos, Vec2& at) {
        OutlinePos hit;
        double d = NearestOnOutline(s, in.raw, hit);
        if (d > c.PxToWorld(14)) return false;
        const int segs = s.SegmentCount();
        // A point of the shape when the click is near one (within 10 px, the nearer of the line's two)...
        const int ends[2] = { hit.segment, (hit.segment + 1) % segs };
        double best = 10.0001;
        for (int e : ends) {
            Vec2 v = s.SegmentPoint(e, 0);
            double dv = Dist(c.ToScreen(v), in.screen);
            if (dv < best) { best = dv; pos = OutlinePos{ e, 0.0 }; at = v; }
        }
        if (best <= 10.0) return true;
        // ...otherwise the middle of the line between the two points.
        pos = OutlinePos{ hit.segment, MiddleT(s, hit.segment) };
        at = s.SegmentPoint(pos.segment, pos.t);
        return true;
    }

public:
    void Activate() override { haveStart_ = false; }
    void Deactivate() override { haveStart_ = false; ringOn_ = false; }
    bool Busy() const override { return haveStart_; }

    std::wstring Hint() override {
    FZ_TRACE();
        Node* b = Bar();
        if (!b) return L"Pathing: select an Action Component (a bar) with a closed shape first.";
        if (!b->action) return L"Pathing works on Action Components. Set \"This Component is\" to a bar in the right panel.";
        return haveStart_ ? L"Click the line or point where the bar ends (red, 100 %): it goes on the point, or the middle of the line. Esc keeps the old path."
                          : L"Click the line or point where the bar starts (green, 0 %): it goes on the point, or the middle of the line.";
    }

    void Down(CanvasPanel& c, const ToolInput& in) override {
        if (in.button != 0) return;
        Node* b = Bar();
        if (!b || !b->action) { app().SetStatus(Hint()); return; }
        OutlinePos pos; Vec2 at;
        if (!Locate(c, *b->shape, in, pos, at)) return;
        if (!haveStart_) { pendingStart_ = pos; haveStart_ = true; app().SetStatus(L"Start set. Now click where the bar ends."); return; }
        haveStart_ = false;
        b->shape->pathStart = pendingStart_;
        b->shape->pathEnd = pos;
        b->shape->barPath = MakeBarPath(*b->shape, pendingStart_, pos);
        app().Changed("Pathing");
        app().SetStatus(L"Path made: the bar fills from green to red.");
    }

    void Move(CanvasPanel& c, const ToolInput& in) override {
        Node* b = Bar();
        ringOn_ = false;
        if (b && b->action) {
            OutlinePos pos;
            ringOn_ = Locate(c, *b->shape, in, pos, ring_);
        }
        c.Invalidate();
    }

    bool Key(CanvasPanel& c, UINT vk, int, bool down) override {
        if (down && vk == VK_ESCAPE && haveStart_) { haveStart_ = false; c.Invalidate(); return true; }
        return false;
    }

    void DrawOverlay(CanvasPanel& c, Gfx& g) override {
        Node* b = Bar();
        if (!b) return;
        if (haveStart_) {
            Vec2 s = c.ToScreen(b->shape->SegmentPoint(pendingStart_.segment, pendingStart_.t));
            g.FillCircle(s, 5.5f, Color::Rgb(0x3FBF5F));
        }
        if (ringOn_) g.DrawCircle(c.ToScreen(ring_), 7.f, haveStart_ ? Color::Rgb(0xE04848) : Color::Rgb(0x3FBF5F), 2.f);
    }

    CursorKind Cursor(CanvasPanel&, const ToolInput&) override {
        Node* b = Bar();
        if (!b || !b->action) return CursorKind::No;
        return haveStart_ ? CursorKind::PathEnd : CursorKind::PathStart;
    }
};

std::unique_ptr<Tool> MakePathingTool() { return std::make_unique<PathingTool>(); }

} // namespace fz
