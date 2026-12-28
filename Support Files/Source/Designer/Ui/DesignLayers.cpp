// How the canvas draws a design. In Preview most of it rests from one picture to the next (backgrounds, frames,
// names): those Components are kept, drawn, in layers, and only what changes is drawn again. A Component may join a
// layer below something that changes when the two don't touch, so a page of 1,200 Components needs a handful of layers.
#include "Ui/CanvasPanel.h"
#include "App.h"
#include "Anim/Happening.h"
#include "Anim/Keyframes.h"
#include "Anim/Pose.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/LookFx.h"
#include "Render/FxRender.h"
#include "Render/RolePreview.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <unordered_map>

namespace fz {

namespace {
// How far beside the view a Component without Effects may still show (its line, its glow): design px.
constexpr double kBeside = 200;
constexpr int kRests = 2;           // pictures a Component stays the same before it goes into a layer,
constexpr int kRestsAgain = 40;     // and once it has changed (a bar that stands still for a moment)
constexpr double kMostLayers = 14;  // all layers together: this many times the canvas

// A number for everything it is given: the same for the same, whatever else happens.
struct Print {
    uint64_t h = 0x9E3779B97F4A7C15ull;
    void Word(uint64_t v) { h = (h ^ v) * 0xff51afd7ed558ccdull; h ^= h >> 32; }
    void Bytes(const void* p, size_t n) {
        const char* c = (const char*)p;
        Word(n);
        for (; n >= 8; c += 8, n -= 8) { uint64_t v; std::memcpy(&v, c, 8); Word(v); }
        if (n) { uint64_t v = 0; std::memcpy(&v, c, n); Word(v); }
    }
    void Num(double v) { uint64_t u; std::memcpy(&u, &v, 8); Word(u); }
    void Str(const std::string& s) { Bytes(s.data(), s.size()); }
    void Tint(const Color& c) { Num(c.r); Num(c.g); Num(c.b); Num(c.a); }
    void Place(Vec2 v) { Num(v.x); Num(v.y); }
    void Box(const Rect& r) { Num(r.l); Num(r.t); Num(r.r); Num(r.b); }
    void At(const anim::Pose& p) { for (const double v : { p.a, p.b, p.c, p.d, p.e, p.f, p.opacity }) Num(v); Word(p.moved); }
    void Drawn(const Shape& s) {   // everything of a Shape that is drawn
        Word(s.points.size());
        for (const PathPoint& p : s.points) { Place(p.p); Place(p.in); Place(p.out); }
        Word(s.barPath.size());
        for (const Vec2& p : s.barPath) Place(p);
        Word((uint64_t)s.closed | (uint64_t)s.fillOn << 1 | (uint64_t)s.strokeOn << 2 | (uint64_t)s.cap << 8 | (uint64_t)s.gradient.type << 16);
        Tint(s.fill); Tint(s.stroke); Num(s.strokeWidth);
        Place(s.gradient.from); Place(s.gradient.to);
        for (const GradientStop& q : s.gradient.stops) { Num(q.offset); Tint(q.color); Num(q.opacity); }
    }
    void Settings(const Node* n) {
        for (const auto& kv : n->props) { Str(kv.first); Str(kv.second); }
        Str(n->name); Str(n->frameType);
        Word((uint64_t)n->action | (uint64_t)n->visible << 1 | (uint64_t)n->level << 8);
    }
};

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
    Rect on;                       // where it may draw, on the canvas (layers only)
    uint64_t print = 0;
    bool rests = false;
};

struct CanvasPanel::Layers {
    struct Layer { ID2D1BitmapRenderTarget* rt = nullptr; ID2D1Bitmap* bmp = nullptr; D2D1_RECT_U px{}; unsigned long long used = 0; };
    struct Seen { uint64_t print = 0; int same = 0; bool changed = false; Rect on; unsigned long long used = 0; };
    std::unordered_map<uint64_t, Layer> kept;
    std::unordered_map<const Node*, Seen> seen;
    uint64_t view = 0;
    unsigned long long turn = 0;
    void Clear() {
        for (auto& kv : kept) { SafeRelease(kv.second.bmp); SafeRelease(kv.second.rt); }
        kept.clear();
        seen.clear();
        view = 0;
    }
};

void CanvasPanel::DropLayers() { if (layers_) layers_->Clear(); }
void CanvasPanel::FreeLayers() { DropLayers(); delete layers_; layers_ = nullptr; }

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
    Layers& k = *layers_;
    ++k.turn;
    const Rect c = Content();
    FLOAT dx = 96, dy = 96;
    g.rt()->GetDpi(&dx, &dy);
    Print v;
    v.Bytes(&view, sizeof view);
    v.Box(c); v.Num(dx); v.Num(dy);
    v.Word((uint64_t)outsideOnly_);
    const bool same = v.h == k.view;
    if (!same) k.Clear();   // (while the view moves there is nothing to keep)
    k.view = v.h;

    for (Piece& p : all) {
        Layers::Seen& s = k.seen[p.n];
        p.print = PrintOf(p, ms);
        if (s.used + 1 != k.turn || s.print != p.print || !p.print) {
            s.changed = s.changed || (s.used && s.print != p.print);
            s.print = p.print;
            s.same = 0;
        } else ++s.same;
        p.rests = p.print && s.same >= (s.changed ? kRestsAgain : kRests);
        // Where it may draw; what moves keeps the whole way it has been seen on, so the layers settle.
        if (!s.used || !p.rests || s.same == kRests || s.same == kRestsAgain) {
            const Rect at = Moved(Covers(p, ms), view).Inset(-2);
            s.on = !s.used || p.rests ? at : Join(s.on, at);
        }
        s.used = k.turn;
        p.on = s.on;
    }

    // The order things are drawn in: single Components, and layers of what rests. A Component goes into the lowest layer
    // it can get down to without passing something it touches.
    struct Step { const Piece* one = nullptr; std::vector<const Piece*> layer; Rect on; };
    std::vector<Step> steps;
    for (const Piece& p : all) {
        size_t into = steps.size();
        if (p.rests)
            for (size_t i = steps.size(); i-- > 0;) {
                const Step& s = steps[i];
                if (!s.one) {
                    into = i;
                    if (s.on.Intersects(p.on) && std::any_of(s.layer.begin(), s.layer.end(), [&](const Piece* q) { return q->on.Intersects(p.on); })) break;
                } else if (s.on.Intersects(p.on)) break;
            }
        if (into == steps.size()) { steps.emplace_back(); steps.back().on = p.on; if (!p.rests) steps.back().one = &p; }
        Step& s = steps[into];
        if (p.rests) { s.layer.push_back(&p); s.on = Join(s.on, p.on); }
    }

    const D2D1_SIZE_U whole = g.rt()->GetPixelSize();
    double room = kMostLayers * std::max(1u, whole.width) * std::max(1u, whole.height);
    // The lowest layer is drawn on the background itself (once that rests as well): its colours are laid over each other
    // as they would be without layers, not rounded once more.
    const uint64_t ground = !outsideOnly_ && !steps.empty() && !steps.front().one ? GroundPrint() : 0;
    for (Step& s : steps) {
        if (s.one) { DrawPiece(g, *s.one, ms, view); continue; }
        const bool lowest = ground && &s == &steps.front();
        if (lowest) s.on = c;
        const Rect on{ std::max(s.on.l, c.l), std::max(s.on.t, c.t), std::min(s.on.r, c.r), std::min(s.on.b, c.b) };
        if (on.r <= on.l || on.b <= on.t) continue;
        const D2D1_RECT_U px{ (UINT32)std::floor(on.l * dx / 96), (UINT32)std::floor(on.t * dy / 96),
                              std::min(whole.width, (UINT32)std::ceil(on.r * dx / 96)), std::min(whole.height, (UINT32)std::ceil(on.b * dy / 96)) };
        if (px.right <= px.left || px.bottom <= px.top) continue;
        const D2D1_SIZE_U size{ px.right - px.left, px.bottom - px.top };
        room -= (double)size.width * size.height;
        Print key;
        if (lowest) key.Word(ground);
        for (const Piece* p : s.layer) { key.Word((uint64_t)(uintptr_t)p->n); key.Word(p->print); }
        auto it = k.kept.find(key.h);
        const D2D1_POINT_2F at{ px.left * 96 / dx, px.top * 96 / dy };
        if (it == k.kept.end() && room >= 0) {
            Layers::Layer made;
            made.px = px;
            const D2D1_SIZE_F dips{ size.width * 96 / dx, size.height * 96 / dy };
            if (SUCCEEDED(g.rt()->CreateCompatibleRenderTarget(&dips, &size, nullptr, D2D1_COMPATIBLE_RENDER_TARGET_OPTIONS_NONE, &made.rt)) && made.rt) {
                made.rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
                made.rt->BeginDraw();
                made.rt->Clear(D2D1::ColorF(0, 0, 0, 0));
                {
                    Gfx own(made.rt);
                    if (lowest) {
                        made.rt->SetTransform(D2D1::Matrix3x2F::Translation(-at.x, -at.y));
                        PaintBackground(own, c);
                    }
                    const D2D1_MATRIX_3X2_F there = D2D1::Matrix3x2F(view._11, view._12, view._21, view._22, view._31, view._32) * D2D1::Matrix3x2F::Translation(-at.x, -at.y);
                    for (const Piece* p : s.layer) DrawPiece(own, *p, ms, there);
                }
                if (SUCCEEDED(made.rt->EndDraw()) && SUCCEEDED(made.rt->GetBitmap(&made.bmp))) it = k.kept.emplace(key.h, made).first;
                else SafeRelease(made.rt);
            }
        }
        if (it == k.kept.end()) { for (const Piece* p : s.layer) DrawPiece(g, *p, ms, view); continue; }
        it->second.used = k.turn;
        g.rt()->SetTransform(D2D1::Matrix3x2F::Identity());
        g.rt()->DrawBitmap(it->second.bmp, D2D1::RectF(at.x, at.y, at.x + size.width * 96 / dx, at.y + size.height * 96 / dy), 1.f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    }
    for (auto it = k.kept.begin(); it != k.kept.end();) {
        if (it->second.used == k.turn) { ++it; continue; }
        SafeRelease(it->second.bmp);
        SafeRelease(it->second.rt);
        it = k.kept.erase(it);
    }
    if (k.turn % 300 == 0) for (auto it = k.seen.begin(); it != k.seen.end();) { if (it->second.used == k.turn) ++it; else it = k.seen.erase(it); }
}

} // namespace fz
