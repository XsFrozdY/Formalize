// How the canvas draws a design. In Preview what rests is kept in layers (Render/StillLayers.h): here is what each
// Component looks like, as a number, and where it may draw.
#include "Ui/CanvasPanel.h"
#include "App.h"
#include "Anim/Happening.h"
#include "Anim/Keyframes.h"
#include "Anim/Pose.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/LookFx.h"
#include "Doc/Print.h"
#include "Render/FxRender.h"
#include "Render/RolePreview.h"
#include "Render/StillLayers.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <unordered_map>

namespace fz {

namespace {
// How far beside the view a Component without Effects may still show (its line, its glow): design px.
constexpr double kBeside = 200;

Rect Join(const Rect& a, const Rect& b) { return { std::min(a.l, b.l), std::min(a.t, b.t), std::max(a.r, b.r), std::max(a.b, b.b) }; }
D2D1::Matrix3x2F Of(const anim::Pose& p) { return D2D1::Matrix3x2F((float)p.a, (float)p.b, (float)p.c, (float)p.d, (float)p.e, (float)p.f); }

// Where a box is once a matrix has moved it.
Rect Moved(const Rect& b, const D2D1_MATRIX_3X2_F& m) {
    Rect r{ 1e300, 1e300, -1e300, -1e300 };
    for (const Vec2 q : { Vec2{ b.l, b.t }, Vec2{ b.r, b.t }, Vec2{ b.l, b.b }, Vec2{ b.r, b.b } }) {
        const double x = q.x * m._11 + q.y * m._21 + m._31, y = q.x * m._12 + q.y * m._22 + m._32;
        r = { std::min(r.l, x), std::min(r.t, y), std::max(r.r, x), std::max(r.b, y) };
    }
    return r;
}

// Party, raid, boss and arena frames are drawn once and shown once per member in game: so does Preview.
struct Members {
    int all = 1, per = 1;
    double x = 0, y = 0;   // from one to the next
    Vec2 By(int i) const { return { (i / per) * x, (i % per) * y }; }
};
bool Grouped(const Node* n) { return n->parent && (n->parent->props.count("group.count") || n->parent->props.count("raid.groups")); }
Members MembersOf(const Node* w, const Rect& cell) {
    Members m;
    const bool raid = w->props.count("raid.groups") > 0;
    m.all = std::clamp(raid ? 5 * (int)w->PropNum("raid.groups", 8) : (int)w->PropNum("group.count", 1), 1, 40);
    m.per = raid ? std::clamp((int)w->PropNum("group.column", 5), 1, 40) : m.all;
    const double gap = 4 * w->PropNum("xf.scale", 100) / 100;
    m.x = cell.W() + gap;
    m.y = cell.H() + gap;
    return m;
}
} // namespace

struct CanvasPanel::Piece {
    const Node* n = nullptr;
    float a = 1;
    anim::Pose pose;
    std::vector<const Node*> fx;   // its Effects
};

struct CanvasPanel::Layers : StillLayers {};
void CanvasPanel::DropLayers() { if (layers_) layers_->Clear(); }
void CanvasPanel::FreeLayers() { delete layers_; layers_ = nullptr; }

void CanvasPanel::DrawDesign(Gfx& g) {
    FZ_TRACE();
    Document& d = app().doc;
    Node* prim = app().Primary();
    Node* soloWidget = nullptr;
    if (app().opt.solo && prim && prim->level == Level::Component) soloWidget = prim->parent;
    D2D1_MATRIX_3X2_F old;
    g.rt()->GetTransform(&old);
    const D2D1_MATRIX_3X2_F view = D2D1::Matrix3x2F::Scale((float)zoom, (float)zoom) * D2D1::Matrix3x2F::Translation((float)offset.x, (float)offset.y) * old;
    // Unlimited canvas: only what is near the view is drawn (the view and one view-size all
    // round it, the "9 grids"), so a huge design stays quick.
    Rect c = Content();
    Vec2 w0 = ToWorld({ c.l, c.t }), w1 = ToWorld({ c.r, c.b });
    double vw = w1.x - w0.x, vh = w1.y - w0.y;
    const Rect nearView{ w0.x - vw, w0.y - vh, w1.x + vw, w1.y + vh };
    const Rect seen{ w0.x - kBeside, w0.y - kBeside, w1.x + kBeside, w1.y + kBeside };
    const double ms = ShownMs();
    auto boundsOf = [this](const Node* q) { return NodeBounds(q); };
    drawnLastPaint = 0;
    const Rect page{ 0, 0, (double)d.screen.width, (double)d.screen.height };
    std::map<const Node*, bool> onPage;   // (Live plays what is on the page itself)
    // Bosses and arena enemies are never there together: where their frames share a place, Preview shows the larger.
    const Node* absent = Previewing() ? Absent() : nullptr;
    const std::vector<Node*> order = d.DrawOrder();
    std::vector<Piece> pieces;
    pieces.reserve(order.size());
    for (Node* n : order) {
        if (n->level != Level::Component || !EffectivelyVisible(n)) continue;
        if (absent && n->parent == absent) continue;
        if (outsideOnly_) {
            const Node* w = n->parent ? n->parent : n;
            auto it = onPage.find(w);
            if (it == onPage.end()) it = onPage.emplace(w, NodeBounds(w).Intersects(page)).first;
            if (it->second) continue;
        }
        if (soloWidget && n->parent == soloWidget && n != prim) continue;   // hide others while editing
        Piece p;
        p.n = n;
        // Animation preview: drawn where its keyframes (and its holders') put it at the playhead.
        if (anim::HasKeys(n)) p.pose = anim::PoseAt(n, ms, boundsOf);
        Rect nb = NodeBounds(n);
        if (p.pose.moved) nb = Moved(nb, Of(p.pose));
        if (!drawEverything && !nb.Empty() && !nb.Intersects(nearView)) continue;
        // In Preview nothing is prepared beside the view: what plays there would be worked out for nobody. An Effect
        // reaches further than its Component; a list's rows and a group's members stand elsewhere than their template.
        if (Previewing() && !drawEverything && !nb.Empty() && !nb.Intersects(seen) && !Grouped(n) && !(n->action && rolepreview::RowsOf(n).count)) {
            const std::vector<const Node*> plays = fxr::Active(n);
            const double reach = plays.empty() ? 0 : fxr::PadOf(n, plays, NodeBounds(n), [n, boundsOf](double at) { return anim::PoseAt(n, at, boundsOf); }, ms) * std::max(1.0, std::hypot(p.pose.a, p.pose.b));
            if (plays.empty() || !nb.Intersects(seen.Inset(-reach))) continue;
        }
        ++drawnLastPaint;
        p.a = (float)EffectiveOpacity(n) * (float)p.pose.opacity;
        if (n->shape && n->shape->points.size() >= 2) p.fx = fxr::Active(n);
        pieces.push_back(std::move(p));
    }
    if (Previewing() && !drawEverything) DrawInLayers(g, pieces, ms, view);
    else for (const Piece& p : pieces) DrawPiece(g, p, ms, view);
    if (outsideOnly_) { g.rt()->SetTransform(old); return; }
    // Unbound Flash and Fade: over the whole screen.
    g.rt()->SetTransform(view);
    for (Node* n : order) {
        if (n->level != Level::Component || n->children.empty() || !EffectivelyVisible(n)) continue;
        for (const Node* e : fxr::Active(n)) {
            const Color tint = fxr::ScreenTint(e, ms);
            if (tint.a > 0) g.FillRect({ 0, 0, (double)d.screen.width, (double)d.screen.height }, tint);
        }
    }
    g.rt()->SetTransform(old);
}

// A number for how a Component looks without its Effects; 0: it can't be told.
uint64_t CanvasPanel::LooksOf(const Node* n, bool bar, double ms) {
    FZ_TRACE();
    // (what stands beside or above it can matter as well: a list of auras, a window's content)
    const std::string role = n->Prop("role");
    if (role == "aura" || role == "matte") return 0;
    Print looks;
    looks.Settings(n);
    looks.Drawn(*n->shape);
    if (n->action && !bar) looks.Num(PreviewShare(n, ms));
    for (const Node* q = n->parent; q; q = q->parent) { looks.Str(q->name); looks.Str(q->frameType); }
    return looks.h ? looks.h : 1;
}

void CanvasPanel::DrawPiece(Gfx& g, const Piece& p, double ms, const D2D1_MATRIX_3X2_F& view) {
    FZ_TRACE();
    const Node* n = p.n;
    const float a = p.a;
    auto boundsOf = [this](const Node* q) { return NodeBounds(q); };
    g.rt()->SetTransform(p.pose.moved ? Of(p.pose) * view : view);
    if (Previewing() && Grouped(n)) {
        const Members m = MembersOf(n->parent, NodeBounds(n->parent));
        D2D1_MATRIX_3X2_F now;
        g.rt()->GetTransform(&now);
        for (int i = 1; i < m.all; ++i) {
            g.rt()->SetTransform(Of(anim::CopyPoseAt(n, n->parent, m.By(i), ms, boundsOf)) * view);
            member_ = i;
            DrawPart(g, n, 0, ms, a);
        }
        member_ = 0;
        g.rt()->SetTransform(now);
    }
    if (p.fx.empty()) { DrawPart(g, n, 0, ms, a); DrawMarks(g, n, ms, a); return; }
    // Its Effects play on it (Render/FxRender.cpp).
    fxr::Scene sc;
    FLOAT dx = 96, dy = 96;
    g.rt()->GetDpi(&dx, &dy);
    sc.ms = ms;
    sc.pxPerUnit = zoom * dx / 96;
    sc.opacity = a;
    sc.bounds = n->shape->Bounds();
    const double line = n->shape->strokeOn ? n->shape->strokeWidth / 2 : 0;
    sc.bounds = { sc.bounds.l - line, sc.bounds.t - line, sc.bounds.r + line, sc.bounds.b + line };
    sc.draw = [this, n](Gfx& pg, int part, double at) { DrawPart(pg, n, part, at, 1.f); };
    sc.poseAt = [n, boundsOf](double at) { return anim::PoseAt(n, at, boundsOf); };
    sc.find = [](const std::string& id) { return app().doc.Find(id); };
    sc.drawOther = [this, ms](Gfx& pg, const Node* o) { DrawPart(pg, o, 0, ms, 1.f); };
    sc.acts = Previewing();
    const bool bar = n->action && n->shape->closed && n->PropBool("bar.bg", true);
    if (Previewing() && !anim::HasPointKeys(n)) sc.looks = LooksOf(n, bar, ms);
    // A list's row template: every row plays what belongs to it (a poison's skulls on the poison's row).
    const rolepreview::Rows rows = Previewing() && n->action ? rolepreview::RowsOf(n) : rolepreview::Rows{};
    if (!rows.count) { fxr::Draw(g, n, bar, sc); DrawMarks(g, n, ms, a); return; }
    D2D1_MATRIX_3X2_F now;
    g.rt()->GetTransform(&now);
    for (int i = 0; i < rows.count; ++i) {
        g.rt()->SetTransform(D2D1::Matrix3x2F::Translation(0.f, (float)(rows.pitch * i)) * now);
        sc.draw = [this, n, i](Gfx& pg, int part, double at) { row_ = i; DrawPart(pg, n, part, at, 1.f); row_ = -1; };
        sc.only = [&](const Node* e) { return rolepreview::RowPlays(rows, i, e); };
        sc.acts = false;
        sc.looks = 0;
        fxr::Draw(g, n, bar, sc);
        rolepreview::RowText(g, rows, i, n->shape->Bounds(), a);
    }
    g.rt()->SetTransform(now);
}

// ---- what rests

Rect CanvasPanel::Covers(const Piece& p, double ms) const {
    FZ_TRACE();
    const Node* n = p.n;
    auto boundsOf = [this](const Node* q) { return NodeBounds(q); };
    Rect b = n->shape ? (anim::HasPointKeys(n) ? anim::ShapeAt(n, ms) : *n->shape).Bounds() : Rect{};
    if (n->shape && anim::HasPointKeys(n)) b = Join(b, n->shape->Bounds());
    const look::Fx fx = look::Read([n](const std::string& k) { return n->Prop(k); });
    // its line (a pointed corner reaches out further than half of it), its glow and shadow, a text's edge, an XP bar's marks
    double pad = 6 + (n->shape && n->shape->strokeOn ? n->shape->strokeWidth * 6 : 0);
    if (fx.Any()) pad += 2 * (fx.outerSize + fx.shadowSize + fx.innerSize);
    if (!p.fx.empty()) {
        const double line = n->shape->strokeOn ? n->shape->strokeWidth / 2 : 0;
        const Rect box = b.Inset(-line);
        pad += line + std::min(700.0, fxr::PadOf(n, p.fx, box, [n, boundsOf](double at) { return anim::PoseAt(n, at, boundsOf); }, ms));
        for (const Node* e : p.fx) {
            const std::string k = e->Prop("effect.kind", "glow");
            if (k == "pulse" || k == "spin") pad += 2 * std::hypot(box.W() / 2 + pad, box.H() / 2 + pad);   // the whole picture grows or turns
        }
    }
    b = b.Inset(-pad);
    if (n->Prop("role") == "nameplate") b = { b.l - 62, b.t - 18, b.r + 62, b.b };   // (its name stands over it)
    if (n->action)
        if (const rolepreview::Rows rows = rolepreview::RowsOf(n); rows.count) {   // the rows, their icons, names and values
            b.b += rows.pitch * rows.count;
            b = Join(b, rows.list);
            b.l -= 160; b.r += 60;
        }
    Rect all = p.pose.moved ? Moved(b, Of(p.pose)) : b;
    if (Grouped(n)) {
        const Members m = MembersOf(n->parent, NodeBounds(n->parent));
        for (int i = 1; i < m.all; ++i) all = Join(all, Moved(b, Of(anim::CopyPoseAt(n, n->parent, m.By(i), ms, boundsOf))));
    }
    return all;
}

// Everything the look of a Component comes from; 0: it moves by itself (or takes the colours below it in).
uint64_t CanvasPanel::PrintOf(const Piece& p, double ms) const {
    FZ_TRACE();
    const Node* n = p.n;
    const std::string blend = n->Prop("blend");
    if (blend == "ADD" || blend == "MOD") return 0;
    auto boundsOf = [this](const Node* q) { return NodeBounds(q); };
    Print f;
    f.Word((uint64_t)(uintptr_t)n);
    f.Num(p.a);
    f.At(p.pose);
    f.Settings(n);
    if (n->shape) { if (anim::HasPointKeys(n)) f.Drawn(anim::ShapeAt(n, ms)); else f.Drawn(*n->shape); }
    if (n->action && n->shape && n->shape->closed) f.Num(PreviewShare(n, ms));
    if (!p.fx.empty()) {
        if (outsideOnly_) f.Num(ms);   // (Live: what is beside the page stands still)
        fxr::Scene sc;
        sc.ms = ms;
        sc.acts = true;
        for (const Node* e : fxr::Playing(n, sc)) {
            if (e->Prop("effect.kind") == "matte" || !e->Prop("fx.layer").empty()) return 0;   // (shaped by another Component)
            if (!outsideOnly_ && (fxr::MovesByItself(e) || anim::HasOwnKeys(e))) return 0;
            f.Settings(e);
            f.Word((uint64_t)(uintptr_t)e);
            f.Num(happening::Strength(e, ms));
            for (const auto& s : e->children) { f.Settings(s.get()); if (s->shape) f.Drawn(*s->shape); }
        }
    }
    // A row template and a list of auras look at what is beside them; a window's content at what holds it.
    const std::string src = n->Prop("bar.source");
    if (n->parent && (n->Prop("role") == "aura" || src == "meter.row" || src == "aura.time" || src == "quest.progress"))
        for (const auto& s : n->parent->children) { f.Settings(s.get()); if (s->shape) f.Drawn(*s->shape); }
    for (const Node* q = n->parent; q; q = q->parent) { f.Str(q->name); f.Str(q->frameType); }
    if (Grouped(n)) {
        const Members m = MembersOf(n->parent, NodeBounds(n->parent));
        f.Word((uint64_t)m.all); f.Word((uint64_t)m.per); f.Num(m.x); f.Num(m.y);
        if (anim::HasKeys(n)) for (int i = 1; i < m.all; ++i) f.At(anim::CopyPoseAt(n, n->parent, m.By(i), ms, boundsOf));
    }
    return f.h ? f.h : 1;
}

void CanvasPanel::DrawInLayers(Gfx& g, std::vector<Piece>& all, double ms, const D2D1_MATRIX_3X2_F& view) {
    FZ_TRACE();
    if (!layers_) layers_ = new Layers;
    const Rect c = Content();
    FLOAT dx = 96, dy = 96;
    g.rt()->GetDpi(&dx, &dy);
    Print v;
    v.Bytes(&view, sizeof view);
    v.Box(c); v.Num(dx); v.Num(dy);
    v.Word((uint64_t)outsideOnly_);
    layers_->Begin(v.h);
    std::vector<StillLayers::Piece> pieces;
    pieces.reserve(all.size());
    for (const Piece& p : all) pieces.push_back(layers_->See((uint64_t)(uintptr_t)p.n, PrintOf(p, ms), [&] { return Moved(Covers(p, ms), view); }));
    layers_->Draw(g, c, pieces, view, [&](Gfx& to, size_t i, const D2D1_MATRIX_3X2_F& at) { DrawPiece(to, all[i], ms, at); return true; },
                  outsideOnly_ ? 0 : GroundPrint(), [&](Gfx& to) { PaintBackground(to, c); });
}

} // namespace fz
