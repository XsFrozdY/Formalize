// Draw: the After Effects Pen tool, without automatic features (checklist 1.3).
#include "Tools/Tool.h"
#include "Core/Trace.h"
#include "Tools/ToolHelpers.h"
#include "Tools/BarPath.h"
#include "Anim/Keyframes.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Theme.h"
#include "Render/ShapeGeo.h"
#include "Core/Text.h"
#include <algorithm>
#include <cmath>

namespace fz {

namespace {
constexpr double kPointHit = 6;     // screen px
constexpr double kHandleHit = 5;
constexpr double kWobble = 3;       // a click that moves less than this is still a click

Vec2 Snap45(Vec2 v) {
    FZ_TRACE();
    double a = std::atan2(v.y, v.x), l = v.Len();
    a = std::round(a / (kPi / 4)) * (kPi / 4);
    return { std::cos(a) * l, std::sin(a) * l };
}

// Almost level, upright or 45° is made exact (Shift = free angle).
Vec2 Straighten(Vec2 from, Vec2 to, int mods) {
    FZ_TRACE();
    if (HasMod(mods, Mods::Shift)) return to;
    Vec2 d = to - from;
    double l = d.Len();
    if (l < 1e-9) return to;
    double a = std::atan2(d.y, d.x);
    double snapA = std::round(a / (kPi / 4)) * (kPi / 4);
    if (std::fabs(a - snapA) < 4.0 * kPi / 180.0) return from + Vec2{ std::cos(snapA) * l, std::sin(snapA) * l };
    return to;
}

void SplitSegment(Shape& s, int seg, double t) {
    FZ_TRACE();
    Vec2 a, b, c, d;
    SegmentControls(s, seg, a, b, c, d);
    int n = (int)s.points.size();
    PathPoint& p0 = s.points[(size_t)seg];
    PathPoint& p1 = s.points[(size_t)((seg + 1) % n)];
    PathPoint np;
    if (b == a && c == d) {
        np.p = Lerp(a, d, t);
        np.type = PointType::Corner;
    } else {
        Vec2 ab = Lerp(a, b, t), bc = Lerp(b, c, t), cd = Lerp(c, d, t);
        Vec2 abc = Lerp(ab, bc, t), bcd = Lerp(bc, cd, t), abcd = Lerp(abc, bcd, t);
        p0.out = ab - a;
        p1.in = cd - d;
        np.p = abcd;
        np.in = abc - abcd;
        np.out = bcd - abcd;
        np.type = PointType::Smooth;
    }
    s.points.insert(s.points.begin() + seg + 1, np);
}

void ApplyTypeRules(PathPoint& p, bool movedOut) {
    FZ_TRACE();
    // Keep handles in line for smooth / exclusive types after one of them moved.
    switch (p.type) {
    case PointType::Corner: p.in = {}; p.out = {}; break;
    case PointType::OneHandle: p.in = {}; break;
    case PointType::Smooth:
        if (movedOut) p.in = -p.out; else p.out = -p.in;
        break;
    case PointType::ExclusiveCurve:
        if (movedOut) { double l = p.in.Len(); p.in = p.out.Norm() * -(l > 0 ? l : p.out.Len()); }
        else { double l = p.out.Len(); p.out = p.in.Norm() * -(l > 0 ? l : p.in.Len()); }
        break;
    case PointType::NonExclusiveCurve: break;
    }
}

void ConvertType(PathPoint& p, PointType t, const Shape& s, int idx) {
    FZ_TRACE();
    p.type = t;
    if ((t == PointType::Smooth || t == PointType::ExclusiveCurve || t == PointType::NonExclusiveCurve || t == PointType::OneHandle) &&
        p.in.IsZero() && p.out.IsZero()) {
        // Give it handles along the line between its neighbours.
        int n = (int)s.points.size();
        Vec2 prev = s.points[(size_t)((idx - 1 + n) % n)].p, next = s.points[(size_t)((idx + 1) % n)].p;
        Vec2 dir = (next - prev) * 0.2;
        if (dir.IsZero()) dir = { 20, 0 };
        p.out = dir;
        p.in = -dir;
    }
    ApplyTypeRules(p, true);
}
} // namespace

class DrawTool : public Tool {
    enum class Mode { Idle, Placing, DragPoints, DragHandle, AltPull };
    Mode mode_ = Mode::Idle;
    std::string drawingId_;          // the Component being drawn (points still being added)
    bool newComponent_ = false;
    bool newHolder_ = false;   // the Widget was made for this drawing too
    // Takes a cancelled new drawing away again, with the Widget made to hold it.
    void RemoveNew(Node* d) {
        Node* holder = d->parent;
        app().doc.Remove(d);
        if (newHolder_ && holder && holder->children.empty()) app().doc.Remove(holder);
        newHolder_ = false;
    }
    Vec2 downScreen_{}, downWorld_{};
    bool moved_ = false;
    int dragIdx_ = -1;               // point being placed or dragged
    bool dragOut_ = true;            // which handle
    bool spaceMove_ = false;
    Vec2 spaceAnchor_{};
    ShapeSnapshot snap_;
    Shape posed_;                    // the shape as shown when a drag began (its keyframes applied)
    std::map<int, Vec2> offs_;       // point -> how far its keyframes moved it then
    std::wstring label_;
    std::wstring hint_;

    Node* Target() const {
        Node* n = app().Primary();
        return n && n->level == Level::Component ? n : nullptr;
    }
    Node* Drawing() const { return drawingId_.empty() ? nullptr : app().doc.Find(drawingId_); }

    int PointAt(CanvasPanel& c, const Shape& s, Vec2 screen) const {
        for (size_t i = s.points.size(); i-- > 0;)
            if (Dist(c.ToScreen(s.points[i].p), screen) <= kPointHit) return (int)i;
        return -1;
    }

    bool HandleVisible(const Shape& s, int i) const {
        if (!drawingId_.empty()) return true;
        auto& sp = app().selPoints;
        int n = (int)s.points.size();
        for (int k : sp) if (k == i || (k + 1) % n == i || (k - 1 + n) % n == i) return true;
        return false;
    }

    // Returns point index and sets out=true for the outgoing handle.
    int HandleAt(CanvasPanel& c, const Shape& s, Vec2 screen, bool& out) const {
        for (size_t i = 0; i < s.points.size(); ++i) {
            if (!HandleVisible(s, (int)i)) continue;
            const PathPoint& p = s.points[i];
            if (!p.out.IsZero() && Dist(c.ToScreen(p.p + p.out), screen) <= kHandleHit) { out = true; return (int)i; }
            if (!p.in.IsZero() && Dist(c.ToScreen(p.p + p.in), screen) <= kHandleHit) { out = false; return (int)i; }
        }
        return -1;
    }

    void Finish(bool close) {
        Node* d = Drawing();
        drawingId_.clear();
        mode_ = Mode::Idle;
        if (!d || !d->shape) return;
        Shape& s = *d->shape;
        size_t minPts = close ? 3 : 2;
        if (s.points.size() < minPts) {
            if (newComponent_) { RemoveNew(d); app().SelectNone(); }
            app().Changed("");
            app().status = L"Too few points: a Region needs 3, a line 2.";
            return;
        }
        s.closed = close;
        if (!close) s.fillOn = false;     // an open Stroke is never filled
        RebuildBarPath(d);
        app().Changed(close ? "Draw Region" : "Draw Stroke");
        app().status = close ? L"Closed: Region" : L"Finished: Stroke";
    }

    void UpdateHover(CanvasPanel& c, const ToolInput& in) {
        label_.clear();
        if (Node* d = Drawing()) {
            const Shape& s = *d->shape;
            if (s.points.size() >= 2 && Dist(c.ToScreen(s.points[0].p), in.screen) <= kPointHit) { label_ = L"close: Region"; hint_ = L"Click to close the shape into a filled Region (drag for a round closing corner)."; }
            else { label_ = L"add point"; hint_ = L"Click = corner point, drag = smooth point. Enter, Esc or double-click finishes an open Stroke. Ctrl+Z takes back the last point."; }
            return;
        }
        Node* t = Target();
        if (t && t->shape && !t->shape->points.empty()) {
            const Shape s = c.PosedShape(t);
            bool out;
            int h = HandleAt(c, s, in.screen, out);
            int p = PointAt(c, s, in.screen);
            bool alt = HasMod(in.mods, Mods::Alt), ctrl = HasMod(in.mods, Mods::Ctrl);
            if (h >= 0) { label_ = alt ? L"convert" : L"move"; hint_ = alt ? L"Alt+drag breaks this handle away from the other." : L"Drag the handle to bend the line."; return; }
            if (p >= 0) {
                if (ctrl && alt) { label_ = L"delete"; hint_ = L"Click to delete this point; its neighbours join."; return; }
                if (alt) { label_ = L"convert"; hint_ = L"Alt+click switches corner / smooth. Alt+drag pulls out new handles."; return; }
                if (!s.closed && (p == 0 || p == (int)s.points.size() - 1) && !ctrl) { label_ = L"continue"; hint_ = L"Click to keep drawing from this end. Drag to move it."; return; }
                label_ = L"move"; hint_ = L"Drag to move. Shift+click picks several. Right-click cycles the point type. Delete removes it."; return;
            }
            OutlinePos op;
            if (!ctrl && NearestOnOutline(s, in.raw, op) <= c.PxToWorld(kPointHit)) { label_ = L"add point"; hint_ = L"Click the outline to add a point without changing the shape."; return; }
        }
        hint_ = L"Draw: click for a corner point, drag for a smooth point. Click the first point to close a Region.";
    }

public:
    std::wstring Hint() override { return hint_.empty() ? L"Draw: click for a corner point, drag for a smooth point. Click the first point to close a Region." : hint_; }
    std::wstring PointerLabel() override { return label_; }
    bool Busy() const override { return mode_ != Mode::Idle || !drawingId_.empty(); }

    void Deactivate() override {
    FZ_TRACE();
        if (Drawing()) Finish(false);
        mode_ = Mode::Idle;
    }

    bool Undo() override {
        Node* d = Drawing();
        if (!d) return false;
        if (d->shape->points.size() <= 1) {
            if (newComponent_) RemoveNew(d);
            else d->shape->points.clear();
            drawingId_.clear();
            app().Changed("");
            app().SelectNone();
            return true;
        }
        d->shape->points.pop_back();
        return true;
    }

    void Down(CanvasPanel& c, const ToolInput& in) override {
        downScreen_ = in.screen;
        downWorld_ = in.world;
        moved_ = false;
        bool alt = HasMod(in.mods, Mods::Alt), ctrl = HasMod(in.mods, Mods::Ctrl), shift = HasMod(in.mods, Mods::Shift);

        // ---- adding points to the shape being drawn
        if (Node* d = Drawing()) {
            if (in.button != 0) return;
            Shape& s = *d->shape;
            if (s.points.size() >= 2 && Dist(c.ToScreen(s.points[0].p), in.screen) <= kPointHit) {
                // Close: drag here for a round closing corner.
                dragIdx_ = 0;
                mode_ = Mode::Placing;
                snap_.Take({ d });
                return;
            }
            PathPoint p;
            p.p = s.points.empty() ? in.world : Straighten(s.points.back().p, in.world, in.mods);
            if (!s.points.empty() && !HasMod(in.mods, Mods::Shift)) p.p = c.Snap(p.p, in.mods);
            s.points.push_back(p);
            s.EnsureIds();   // it is in the timeline from now on
            dragIdx_ = (int)s.points.size() - 1;
            mode_ = Mode::Placing;
            return;
        }

        Node* t = Target();
        // ---- editing the selected Component's shape
        if (t && t->shape && !t->shape->points.empty()) {
            Shape& s = *t->shape;
            posed_ = c.PosedShape(t);
            bool out = true;
            int h = HandleAt(c, posed_, in.screen, out);
            int p = PointAt(c, posed_, in.screen);
            if (in.button == 1) {
                if (p >= 0) {
                    ConvertType(s.points[(size_t)p], NextPointType(s.points[(size_t)p].type), s, p);
                    RebuildBarPath(t);
                    app().Changed("Point type");
                    app().status = L"Point type: " + std::wstring(Widen(PointTypeName(s.points[(size_t)p].type)));
                }
                return;
            }
            if (in.button != 0) return;
            snap_.Take({ t });
            if (h >= 0 || p >= 0) app().ShowSelected();
            if (h >= 0) {
                dragIdx_ = h;
                dragOut_ = out;
                if (alt) { s.points[(size_t)h].type = PointType::NonExclusiveCurve; }   // break the handle
                mode_ = Mode::DragHandle;
                return;
            }
            if (p >= 0) {
                if (ctrl && alt) { DeletePoints(t, { p }); return; }
                if (alt) {
                    dragIdx_ = p;
                    mode_ = Mode::AltPull;        // click = toggle corner/smooth, drag = new handles
                    return;
                }
                if (!s.closed && !ctrl && !shift && (p == 0 || p == (int)s.points.size() - 1) && s.points.size() >= 2) {
                    // Continue an open path from this end (it becomes the last point).
                    if (p == 0) {
                        std::reverse(s.points.begin(), s.points.end());
                        for (auto& q : s.points) std::swap(q.in, q.out);
                    }
                    drawingId_ = t->id;
                    newComponent_ = false;
                    app().selPoints.clear();
                    mode_ = Mode::Idle;
                    app().status = L"Continuing the open path";
                    return;
                }
                auto& sp = app().selPoints;
                if (shift) {
                    auto it = std::find(sp.begin(), sp.end(), p);
                    if (it != sp.end()) sp.erase(it); else sp.push_back(p);
                } else if (std::find(sp.begin(), sp.end(), p) == sp.end()) {
                    sp = { p };
                }
                dragIdx_ = p;
                mode_ = Mode::DragPoints;
                offs_.clear();
                const double at = anim::LocalTime(t, c.ShownMs());
                for (auto& q : s.points)
                    offs_[q.id] = { anim::Evaluate(anim::Read(t, anim::PointChannel(q.id, false)), at, 0), anim::Evaluate(anim::Read(t, anim::PointChannel(q.id, true)), at, 0) };
                app().Refresh();   // the timeline marks its row
                return;
            }
            OutlinePos op;
            if (!ctrl && NearestOnOutline(posed_, in.raw, op) <= c.PxToWorld(kPointHit)) {
                SplitSegment(s, op.segment, op.t);
                s.EnsureIds();
                app().selPoints = { op.segment + 1 };
                RebuildBarPath(t);
                app().Changed("Add point");
                return;
            }
            if (ctrl) return;   // Ctrl = move only: never adds points
            if (c.ShapeContains(t, in.raw, c.PxToWorld(3))) { app().selPoints.clear(); return; }
        }
        if (in.button != 0 || ctrl) return;

        // ---- start a new shape: in the selected Component if it's empty, else a new Visual Component
        Node* holder = nullptr;
        Node* comp = nullptr;
        if (t && (!t->shape || t->shape->points.empty())) comp = t;
        else {
            Node* sel = app().Primary();
            if (sel && sel->level == Level::Component) sel = sel->parent;
            newHolder_ = false;
            holder = sel;
            while (holder && holder->level != Level::Widget) {
                if (holder->level == Level::UI || holder->level == Level::Window) break;
                holder = holder->parent;
            }
            if (!holder || holder->level != Level::Widget) {
                Node* top = holder;
                holder = app().doc.Create(Level::Widget, top, -1, "Widget");
                newHolder_ = true;
            }
            comp = app().doc.Create(Level::Component, holder, -1, "Visual Component");
            newComponent_ = true;
        }
        if (!comp->shape) comp->shape = std::make_unique<Shape>();
        comp->shape->points.clear();
        comp->shape->closed = false;
        PathPoint first;
        first.p = in.world;
        comp->shape->points.push_back(first);
        comp->shape->EnsureIds();
        drawingId_ = comp->id;
        app().selected = { comp->id };
        app().ShowSelected();
        app().selPoints.clear();
        dragIdx_ = 0;
        mode_ = Mode::Placing;
        snap_.shapes.clear();
        app().Refresh();
    }

    void Move(CanvasPanel& c, const ToolInput& in) override {
        if (mode_ == Mode::Idle) { UpdateHover(c, in); c.Invalidate(); return; }
        if (!moved_ && Dist(in.screen, downScreen_) < kWobble) return;
        moved_ = true;
        bool alt = HasMod(in.mods, Mods::Alt), shift = HasMod(in.mods, Mods::Shift);
        bool space = HeldMods() < 0 && (GetKeyState(VK_SPACE) & 0x8000) != 0;   // (the UI maker holds its own keys)
        if (mode_ == Mode::Placing) {
            Node* d = Drawing();
            if (!d) return;
            PathPoint& p = d->shape->points[(size_t)dragIdx_];
            if (space) {
                // Space = move the point itself while placing.
                if (!spaceMove_) { spaceMove_ = true; spaceAnchor_ = in.raw - p.p; }
                p.p = in.raw - spaceAnchor_;
            } else {
                spaceMove_ = false;
                Vec2 h = in.raw - p.p;
                if (shift) h = Snap45(h);
                p.out = h;
                if (alt) { p.type = PointType::NonExclusiveCurve; }       // break: only the next part bends
                else { p.in = -h; p.type = PointType::Smooth; }
                if (dragIdx_ == 0 && d->shape->points.size() >= 3) {
                    // Round closing corner: the handle drags toward the last segment.
                    p.in = -h;
                    if (!alt) p.out = h;
                }
            }
        } else if (mode_ == Mode::DragPoints) {
            Node* t = Target();
            if (!t) return;
            const Shape* base = snap_.Of(t);
            if (!base) return;
            Vec2 from = posed_.points[(size_t)dragIdx_].p;
            Vec2 to = c.Snap(from + (in.raw - downWorld_), in.mods);
            const Vec2 delta = c.Unpose(t, to - from);
            for (int i : app().selPoints) {
                if (i < 0 || i >= (int)t->shape->points.size()) continue;
                const int id = t->shape->points[(size_t)i].id;
                const std::string chx = anim::PointChannel(id, false), chy = anim::PointChannel(id, true);
                if (anim::Read(t, chx).empty() && anim::Read(t, chy).empty()) { t->shape->points[(size_t)i].p = base->points[(size_t)i].p + delta; continue; }
                // An animated point: a keyframe at the playhead.
                anim::SetKey(t, chx, c.ShownMs(), offs_[id].x + delta.x);
                anim::SetKey(t, chy, c.ShownMs(), offs_[id].y + delta.y);
            }
            RebuildBarPath(t);
        } else if (mode_ == Mode::DragHandle || mode_ == Mode::AltPull) {
            Node* t = Target();
            if (!t) return;
            PathPoint& p = t->shape->points[(size_t)dragIdx_];
            Vec2 h = c.Unpose(t, in.raw - (dragIdx_ < (int)posed_.points.size() ? posed_.points[(size_t)dragIdx_].p : p.p));
            if (shift) h = Snap45(h);
            if (mode_ == Mode::AltPull) {
                p.type = PointType::Smooth;
                p.out = h; p.in = -h;
            } else {
                if (dragOut_) p.out = h; else p.in = h;
                if (alt) p.type = PointType::NonExclusiveCurve;
                if (p.type == PointType::Corner) p.type = PointType::Smooth;
                ApplyTypeRules(p, dragOut_);
            }
            RebuildBarPath(t);
        }
        c.Invalidate();
    }

    void Up(CanvasPanel& c, const ToolInput& in) override {
        Mode m = mode_;
        spaceMove_ = false;
        if (m == Mode::Placing) {
            Node* d = Drawing();
            mode_ = Mode::Idle;
            if (!d) return;
            if (dragIdx_ == 0 && d->shape->points.size() >= 3) { Finish(true); return; }
            if (!moved_) {
                PathPoint& p = d->shape->points[(size_t)dragIdx_];
                p.in = {}; p.out = {}; p.type = PointType::Corner;     // a click = corner point
            }
            c.Invalidate();
            return;
        }
        mode_ = Mode::Idle;
        Node* t = Target();
        if (!t) return;
        if (m == Mode::AltPull && !moved_) {
            PathPoint& p = t->shape->points[(size_t)dragIdx_];
            ConvertType(p, p.type == PointType::Corner ? PointType::Smooth : PointType::Corner, *t->shape, dragIdx_);
            RebuildBarPath(t);
            app().Changed("Point type");
            return;
        }
        if (moved_) app().Changed(m == Mode::DragHandle ? "Move handle" : "Move point");
        (void)in;
    }

    void DoubleClick(CanvasPanel&, const ToolInput&) override {
        if (Node* d = Drawing()) {
            // The double-click's second press added a duplicate point: drop it.
            Shape& s = *d->shape;
            if (s.points.size() >= 2 && Dist(s.points.back().p, s.points[s.points.size() - 2].p) < 1e-6) s.points.pop_back();
            Finish(false);
        }
    }

    void DeletePoints(Node* t, std::vector<int> idx) {
        Shape& s = *t->shape;
        size_t minPts = s.closed ? 3 : 2;
        std::sort(idx.begin(), idx.end());
        idx.erase(std::unique(idx.begin(), idx.end()), idx.end());
        if (s.points.size() - idx.size() < minPts) { app().status = L"A Region keeps at least 3 points, a line 2."; app().Refresh(); return; }
        for (size_t k = idx.size(); k-- > 0;) if (idx[k] >= 0 && idx[k] < (int)s.points.size()) s.points.erase(s.points.begin() + idx[k]);
        app().selPoints.clear();
        if (s.pathStart.Valid()) { s.pathStart = {}; s.pathEnd = {}; s.barPath.clear(); }
        app().Changed("Delete point");
    }

    bool Key(CanvasPanel& c, UINT vk, int mods, bool down) override {
        if (!down) return false;
        if (Node* d = Drawing()) {
            if (vk == VK_RETURN) { Finish(false); return true; }
            if (vk == VK_ESCAPE) {
                if (d->shape->points.size() <= 1) {
                    if (newComponent_) { RemoveNew(d); app().SelectNone(); }
                    drawingId_.clear();
                    mode_ = Mode::Idle;
                    app().Changed("");
                    app().SelectNone();
                } else Finish(false);
                return true;
            }
            return false;
        }
        Node* t = Target();
        if (!t || !t->shape) return false;
        if (vk == VK_DELETE && !app().selPoints.empty()) { DeletePoints(t, app().selPoints); return true; }
        if (vk == VK_ESCAPE) { app().selPoints.clear(); c.Invalidate(); return true; }
        Vec2 d{};
        double step = HasMod(mods, Mods::Shift) ? 10 : 1;
        if (vk == VK_LEFT) d.x = -step; else if (vk == VK_RIGHT) d.x = step;
        else if (vk == VK_UP) d.y = -step; else if (vk == VK_DOWN) d.y = step;
        else return false;
        if (app().selPoints.empty()) return false;
        for (int i : app().selPoints) if (i >= 0 && i < (int)t->shape->points.size()) t->shape->points[(size_t)i].p += d;
        RebuildBarPath(t);
        app().Changed("Nudge points");
        return true;
    }

    void DrawOverlay(CanvasPanel& c, Gfx& g) override {
        const Theme& th = T();
        Node* n = Drawing();
        if (!n) n = Target();
        if (!n || !n->shape) return;
        const Shape s = Drawing() ? *n->shape : c.PosedShape(n);
        // Outline (also shows the shape while it's still being drawn).
        if (s.points.size() >= 2) {
            Shape v = s;
            for (auto& p : v.points) { p.p = c.ToScreen(p.p); p.in = p.in * c.zoom; p.out = p.out * c.zoom; }
            if (!drawingId_.empty()) v.closed = false;
            if (ID2D1PathGeometry* geo = BuildGeometry(v)) { g.DrawGeometry(geo, th.selection, 1.3f); geo->Release(); }
        }
        // Rubber band to the pointer while drawing.
        if (!drawingId_.empty() && mode_ == Mode::Idle && !s.points.empty())
            g.Line(c.ToScreen(s.points.back().p), c.lastMouse, th.selection.WithAlpha(0.6f), 1.f, Gfx::Dashed());
        for (size_t i = 0; i < s.points.size(); ++i) {
            const PathPoint& p = s.points[i];
            Vec2 sp = c.ToScreen(p.p);
            if (HandleVisible(s, (int)i)) {
                for (Vec2 h : { p.in, p.out }) {
                    if (h.IsZero()) continue;
                    Vec2 hs = c.ToScreen(p.p + h);
                    g.Line(sp, hs, th.handle.WithAlpha(0.6f), 1.f);
                    g.FillCircle(hs, 3.5f, th.panel);
                    g.DrawCircle(hs, 3.5f, th.handle, 1.2f);
                }
            }
            bool sel = std::find(app().selPoints.begin(), app().selPoints.end(), (int)i) != app().selPoints.end();
            Rect r{ sp.x - 4, sp.y - 4, sp.x + 4, sp.y + 4 };
            bool corner = p.type == PointType::Corner;
            if (corner) { g.FillRect(r, sel ? th.selection : th.panel); g.DrawRect(r, th.selection, 1.3f); }
            else { g.FillCircle(sp, 4.5f, sel ? th.selection : th.panel); g.DrawCircle(sp, 4.5f, th.selection, 1.3f); }
            if (i == 0 && !drawingId_.empty() && s.points.size() >= 2) g.DrawCircle(sp, 8.f, th.ok, 1.3f);
        }
    }

    CursorKind Cursor(CanvasPanel& c, const ToolInput& in) override {
        UpdateHover(c, in);
        if (label_ == L"close: Region") return CursorKind::ClosePath;
        if (label_ == L"add point") return CursorKind::AddPoint;
        if (label_ == L"continue") return CursorKind::Continue;
        if (label_ == L"delete") return CursorKind::DeletePoint;
        if (label_ == L"convert") return CursorKind::ConvertPoint;
        if (label_ == L"move") return CursorKind::MovePoint;
        return CursorKind::Draw;
    }
};

std::unique_ptr<Tool> MakeDrawTool() { return std::make_unique<DrawTool>(); }

} // namespace fz
