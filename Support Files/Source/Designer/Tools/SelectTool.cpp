// Select: click to pick, drag empty space for a box, drag to move, 8 handles to
// resize, drag just outside a corner handle to rotate (checklist 1.3).
#include "Tools/Tool.h"
#include "Core/Trace.h"
#include "Tools/ToolHelpers.h"
#include "Tools/Modes.h"
#include "Tools/Transform.h"
#include "Anim/Hang.h"
#include "Anim/Keyframes.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Theme.h"
#include "Core/Text.h"
#include <map>
#include <algorithm>
#include <cmath>

namespace fz {

class SelectTool : public Tool {
    enum class Mode { None, Box, Move, Resize, Rotate };
    Mode mode_ = Mode::None;
    Vec2 start_{}, cur_{};
    Rect startBox_{};
    int handle_ = -1;           // 0..7: TL, T, TR, R, BR, B, BL, L
    ShapeSnapshot snap_;
    std::vector<Node*> moving_;
    bool movedEnough_ = false;
    Vec2 turnAt_{};             // what it is turned about, where it is drawn
    double k_ = 1;              // Preview: how far it was scaled
    std::map<std::string, double> sizes_;   // the texts' sizes at the start

    // Preview moves, turns and scales (in proportion); stretching is for Edit. It changes the item itself,
    // never the keyframes at the moment that happens to show.
    static bool InPreview() { return modes::Now() == modes::Mode::Preview; }

    // What is picked and what hangs on it and takes this over.
    static std::vector<Node*> With(anim::What what) {
        std::vector<Node*> all = app().Selection();
        const std::vector<Node*> more = anim::Following(all, what);
        all.insert(all.end(), more.begin(), more.end());
        return all;
    }

    // From the start's shapes: everything picked, moved by d as it is seen (a holder's animation may have turned it).
    void MoveBy(CanvasPanel& c, Vec2 d) {
        for (Node* top : With(anim::What::Move)) {
            const Vec2 own = top->parent ? c.Unpose(top->parent, d) : d;
            for (Node* n : ShapeNodes({ top })) if (auto s = snap_.Of(n)) { *n->shape = *s; n->shape->Translate(own); }
        }
    }

    void ScaleBy(double k) {
        const Vec2 o = HandlePos(startBox_, (handle_ + 4) % 8);
        const Rect from{ o.x, o.y, o.x + 1, o.y + 1 }, to{ o.x, o.y, o.x + k, o.y + k };
        for (Node* n : moving_) if (auto s = snap_.Of(n)) {
            *n->shape = *s;
            n->shape->Transform(from, to);
            n->shape->strokeWidth *= k;
            if (auto t = sizes_.find(n->id); t != sizes_.end()) n->PutProp("text.size", FormatNumber(t->second * k, 2));
            RebuildBarPath(n);
        }
        k_ = k;
    }

    void Remember() {
        sizes_.clear();
        k_ = 1;
        for (Node* n : moving_) if (n->props.count("text.size")) sizes_[n->id] = n->PropNum("text.size", 14);
    }

    static Vec2 HandlePos(const Rect& b, int i) {
        switch (i) {
        case 0: return { b.l, b.t }; case 1: return { (b.l + b.r) / 2, b.t }; case 2: return { b.r, b.t };
        case 3: return { b.r, (b.t + b.b) / 2 }; case 4: return { b.r, b.b }; case 5: return { (b.l + b.r) / 2, b.b };
        case 6: return { b.l, b.b }; default: return { b.l, (b.t + b.b) / 2 };
        }
    }

    // The selection's box where it is drawn now (its keyframes may have moved it).
    static Rect Shown(CanvasPanel& c) {
        Rect b = c.SelectionBounds();
        const Vec2 s = c.PoseShift(app().Primary());
        return { b.l + s.x, b.t + s.y, b.r + s.x, b.b + s.y };
    }

    // Moving an item whose position is animated sets a keyframe at the playhead instead of moving how it is drawn.
    static bool PositionKeyed(const Node* n) { return !n->Prop("anim.x").empty() || !n->Prop("anim.y").empty(); }

    // Which handle (0-7) is under the pointer, or rotate zone (8+corner), or -1.
    int HandleAt(CanvasPanel& c, Vec2 screen) const {
        Rect b = Shown(c);
        if (app().Selection().empty() || (b.W() <= 0 && b.H() <= 0)) return -1;
        // The nearest handle wins (on a small or thin box they sit close together).
        int best = -1; double bestD = 6.0001;
        for (int i = 0; i < 8; i += InPreview() ? 2 : 1) {
            double d = Dist(c.ToScreen(HandlePos(b, i)), screen);
            if (d < bestD) { bestD = d; best = i; }
        }
        if (best >= 0) return best;
        for (int i = 0; i < 8; i += 2) {
            double d = Dist(c.ToScreen(HandlePos(b, i)), screen);
            if (d > 6 && d <= 20) {
                // Only outside the box.
                Vec2 a = c.ToScreen({ b.l, b.t }), z = c.ToScreen({ b.r, b.b });
                if (!Rect{ a.x, a.y, z.x, z.y }.Contains(screen)) return 8 + i;
            }
        }
        return -1;
    }

public:
    std::wstring Hint() override {
    FZ_TRACE();
        return L"Select: click a shape, drag empty space for a box, drag to move, drag a handle to resize (in Preview a corner, in proportion), drag just outside a corner to rotate. Shift adds to the selection.";
    }

    bool Busy() const override { return mode_ != Mode::None; }

    void Down(CanvasPanel& c, const ToolInput& in) override {
        if (in.button != 0) return;
        start_ = cur_ = in.raw;
        movedEnough_ = false;
        int h = HandleAt(c, in.screen);
        if (h >= 0) {
            moving_ = ShapeNodes(h >= 8 ? With(anim::What::Turn) : InPreview() ? With(anim::What::Scale) : app().Selection());
            snap_.Take(moving_);
            startBox_ = c.SelectionBounds();
            turnAt_ = Shown(c).Center();
            handle_ = h % 8;
            Remember();
            mode_ = h >= 8 ? Mode::Rotate : Mode::Resize;
            return;
        }
        Node* hit = c.ComponentAt(in.raw);
        if (hit) {
            app().ShowSelected();
            if (HasMod(in.mods, Mods::Shift)) {
                if (app().IsSelected(hit)) {
                    auto sel = app().Selection();
                    sel.erase(std::remove(sel.begin(), sel.end(), hit), sel.end());
                    app().SetSelection(sel);
                    return;
                }
                app().Select(hit, true);
            } else if (!app().IsSelected(hit)) {
                // A Component inside a selected holder keeps the holder selected (moves it all).
                bool insideSelected = false;
                for (Node* s : app().Selection()) if (s->IsAncestorOf(hit)) insideSelected = true;
                if (!insideSelected) app().Select(hit);
            }
            moving_ = ShapeNodes(With(anim::What::Move));
            snap_.Take(moving_);
            startBox_ = c.SelectionBounds();
            mode_ = Mode::Move;
            return;
        }
        if (!HasMod(in.mods, Mods::Shift)) app().SelectNone();
        mode_ = Mode::Box;
    }

    void Move(CanvasPanel& c, const ToolInput& in) override {
        if (mode_ == Mode::None) return;
        cur_ = in.raw;
        if (!movedEnough_ && Dist(c.ToScreen(cur_), c.ToScreen(start_)) < 3) return;   // ignore wobble
        movedEnough_ = true;
        if (mode_ == Mode::Move) {
            // Snap the box's top-left corner to the grid.
            Vec2 tl{ startBox_.l, startBox_.t };
            Vec2 target = c.Snap(tl + (cur_ - start_), in.mods);
            Vec2 d = target - tl;
            MoveBy(c, d);
        } else if (mode_ == Mode::Resize && InPreview()) {
            const Vec2 o = HandlePos(startBox_, (handle_ + 4) % 8), was = HandlePos(startBox_, handle_) - o;
            const Vec2 p = c.Snap(cur_, in.mods) - c.PoseShift(app().Primary()) - o;
            const double least = 1 / std::max(1.0, std::max(startBox_.W(), startBox_.H()));
            ScaleBy(std::max(least, (p.x * was.x + p.y * was.y) / std::max(1e-9, was.x * was.x + was.y * was.y)));
        } else if (mode_ == Mode::Resize) {
            Rect to = startBox_;
            Vec2 p = c.Snap(cur_, in.mods) - c.PoseShift(app().Primary());
            switch (handle_) {
            case 0: to.l = p.x; to.t = p.y; break; case 1: to.t = p.y; break; case 2: to.r = p.x; to.t = p.y; break;
            case 3: to.r = p.x; break; case 4: to.r = p.x; to.b = p.y; break; case 5: to.b = p.y; break;
            case 6: to.l = p.x; to.b = p.y; break; case 7: to.l = p.x; break;
            }
            if (to.W() < 1) to.r = to.l + 1;
            if (to.H() < 1) to.b = to.t + 1;
            for (Node* n : moving_) if (auto s = snap_.Of(n)) { *n->shape = *s; n->shape->Transform(startBox_, to); RebuildBarPath(n); }
        } else if (mode_ == Mode::Rotate) {
            Vec2 ctr = startBox_.Center();
            double a0 = std::atan2(start_.y - turnAt_.y, start_.x - turnAt_.x), a1 = std::atan2(cur_.y - turnAt_.y, cur_.x - turnAt_.x);
            double ang = a1 - a0;
            if (HasMod(in.mods, Mods::Shift)) ang = std::round(ang / (kPi / 12)) * (kPi / 12);   // 15° steps
            for (Node* n : moving_) if (auto s = snap_.Of(n)) { *n->shape = *s; n->shape->RotateAround(ctr, ang); RebuildBarPath(n); }
        }
        c.Invalidate();
    }

    void Up(CanvasPanel& c, const ToolInput& in) override {
        Mode m = mode_;
        mode_ = Mode::None;
        if (m == Mode::Box && movedEnough_) {
            Rect r = Rect::FromCorners(start_, in.raw);
            auto found = c.ComponentsIn(r);
            if (HasMod(in.mods, Mods::Shift)) for (Node* n : app().Selection()) found.push_back(n);
            app().SetSelection(found);
        } else if (movedEnough_) {
            if (m == Mode::Resize && InPreview()) for (Node* n : With(anim::What::Scale)) transform::Scaled(n, k_);
            if (m == Mode::Move && !moving_.empty() && !InPreview()) {
                const Shape* was = snap_.Of(moving_[0]);
                const Vec2 d = was && !was->points.empty() ? moving_[0]->shape->points[0].p - was->points[0].p : Vec2{};
                for (Node* n : app().Selection())
                    if (PositionKeyed(n)) {
                        std::vector<Node*> back = anim::Following({ n }, anim::What::Move);   // (they get it from its keyframes)
                        back.push_back(n);
                        for (Node* q : ShapeNodes(back)) if (auto s = snap_.Of(q)) *q->shape = *s;
                        const double ms = c.ShownMs(), t = anim::LocalTime(n, ms);
                        const double x = anim::Evaluate(anim::Read(n, "x"), t, 0), y = anim::Evaluate(anim::Read(n, "y"), t, 0);
                        anim::SetKey(n, "x", ms, x + d.x);
                        anim::SetKey(n, "y", ms, y + d.y);
                    }
            }
            if (m == Mode::Rotate) {   // Properties shows how far it is turned
                const Vec2 ctr = turnAt_;
                double a = std::atan2(cur_.y - ctr.y, cur_.x - ctr.x) - std::atan2(start_.y - ctr.y, start_.x - ctr.x);
                if (HasMod(in.mods, Mods::Shift)) a = std::round(a / (kPi / 12)) * (kPi / 12);
                for (Node* n : With(anim::What::Turn)) transform::Turned(n, a * 180 / kPi);
            }
            for (Node* n : moving_) RebuildBarPath(n);
            app().Changed(m == Mode::Move ? "Move" : m == Mode::Resize ? "Resize" : "Rotate");
        }
        moving_.clear();
        c.Invalidate();
    }

    bool Key(CanvasPanel& c, UINT vk, int mods, bool down) override {
        if (!down) return false;
        if (vk == VK_DELETE) { app().DeleteSelection(); return true; }
        if (vk == VK_ESCAPE) {
            if (mode_ != Mode::None) {
                for (Node* n : moving_) if (auto s = snap_.Of(n)) *n->shape = *s;
                if (k_ != 1) for (Node* n : moving_) if (auto t = sizes_.find(n->id); t != sizes_.end()) n->PutProp("text.size", FormatNumber(t->second, 2));
                mode_ = Mode::None;
                moving_.clear();
            } else app().SelectNone();
            c.Invalidate();
            return true;
        }
        Vec2 d{};
        double step = HasMod(mods, Mods::Shift) ? 10 : 1;
        if (vk == VK_LEFT) d.x = -step; else if (vk == VK_RIGHT) d.x = step;
        else if (vk == VK_UP) d.y = -step; else if (vk == VK_DOWN) d.y = step;
        else return false;
        for (Node* n : ShapeNodes(With(anim::What::Move))) n->shape->Translate(d);
        app().Changed("Nudge");
        return true;
    }

    void DrawOverlay(CanvasPanel& c, Gfx& g) override {
        const Theme& t = T();
        if (mode_ == Mode::Box && movedEnough_) {
            Vec2 a = c.ToScreen(start_), b = c.ToScreen(cur_);
            Rect r = Rect::FromCorners(a, b);
            g.FillRect(r, t.selection.WithAlpha(0.08f));
            g.DrawRect(r, t.selection, 1.f);
            return;
        }
        if (app().Selection().empty()) return;
        Rect b = Shown(c);
        if (b.W() <= 0 && b.H() <= 0) return;
        Vec2 a = c.ToScreen({ b.l, b.t }), z = c.ToScreen({ b.r, b.b });
        g.rt()->DrawRectangle(gfx::R({ a.x, a.y, z.x, z.y }), g.Brush(t.selection.WithAlpha(0.7f)), 1.f, Gfx::Dashed());
        for (int i = 0; i < 8; i += InPreview() ? 2 : 1) {
            Vec2 p = c.ToScreen(HandlePos(b, i));
            Rect hr{ p.x - 4, p.y - 4, p.x + 4, p.y + 4 };
            g.FillRect(hr, t.panel);
            g.DrawRect(hr, t.selection, 1.2f);
        }
    }

    CursorKind Cursor(CanvasPanel& c, const ToolInput& in) override {
        if (mode_ == Mode::Move) return CursorKind::Move;
        if (mode_ == Mode::Rotate) return CursorKind::Rotate;
        int h = mode_ == Mode::Resize ? handle_ : HandleAt(c, in.screen);
        if (h >= 8) return CursorKind::Rotate;
        switch (h) {
        case 0: case 4: return CursorKind::ResizeNWSE;
        case 2: case 6: return CursorKind::ResizeNESW;
        case 1: case 5: return CursorKind::ResizeNS;
        case 3: case 7: return CursorKind::ResizeEW;
        }
        if (c.ComponentAt(in.raw)) return CursorKind::Move;
        return CursorKind::Select;
    }
};

std::unique_ptr<Tool> MakeSelectTool() { return std::make_unique<SelectTool>(); }

} // namespace fz
