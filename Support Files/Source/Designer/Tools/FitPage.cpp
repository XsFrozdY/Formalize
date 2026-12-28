#include "Tools/FitPage.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Tools/Layouts.h"
#include "Tools/ToolHelpers.h"
#include "Tools/Transform.h"
#include <algorithm>
#include <cmath>

namespace fz::fitpage {

namespace {

// Kept with each Widget for each layout ("fit.<id>"): the page it was made on, its place there, and where it was put.
struct Kept { double page = 0; layouts::Place made, put; };
std::string Key(const std::string& id) { return "fit." + (id.empty() ? "0" : id); }
bool Near(double a, double b) { return std::fabs(a - b) < 0.05; }

bool Read(const Node* w, const std::string& id, Kept& k) {
    const auto p = Split(w->Prop(Key(id)), ';');
    if (p.size() != 7) return false;
    double v[7];
    for (size_t i = 0; i < 7; ++i) v[i] = ParseNumber(p[i], 0);
    k.page = v[0];
    k.made = { v[1], v[2], v[3], true };
    k.put = { v[4], v[5], v[6], true };
    return k.page > 0 && k.made.scale > 0;
}
void Write(Node* w, const std::string& id, const Kept& k) {
    std::string s = FormatNumber(k.page, 2);
    for (const layouts::Place& p : { k.made, k.put }) for (const double v : { p.x, p.y, p.scale }) s += ";" + FormatNumber(v, 4);
    w->PutProp(Key(id), s);
}

// Everything a Widget holds gets `f` times as wide, from its left side.
void Widen(Node* w, double f) {
    const Rect b = transform::Box(w);
    const Rect from{ b.l, 0, b.l + 1, 1 }, to{ b.l, 0, b.l + f, 1 };
    for (Node* s : ShapeNodes({ w })) { s->shape->Transform(from, to); RebuildBarPath(s); }
}

struct One {
    Node* w = nullptr;
    layouts::Place made;
    double page = 0, k = 1;
    Rect was, now;     // with all members of its group: where it was made, and here
    int side = 1;      // 0: at the left edge, 1: round the middle, 2: at the right edge
    int row = 1;       // the same from the top down
};

void Put(One& o, double w, double h) {
    // (its height was made for the same page height: only a page too narrow leaves room above and below)
    const double high = h * o.k, left = o.was.l * o.k, top = o.was.t * o.k;
    const double x = left + (w - o.page * o.k) * o.side / 2, y = top + (h - high) * o.row / 2;
    o.now = { x, y, x + o.was.W() * o.k, y + o.was.H() * o.k };
}

} // namespace

int To(Document& doc, double was) {
    FZ_TRACE();
    const double w = doc.screen.width, h = doc.screen.height;
    if (was <= 0 || std::fabs(was - w) < 0.01) return 0;
    int changed = 0;
    // (what is on the page is asked of the page as it was)
    std::vector<Node*> uis;
    for (auto& r : doc.roots) if (r->level == Level::UI) uis.push_back(r.get());
    const int width = doc.screen.width;
    for (Node* ui : uis) {
        doc.screen.width = (int)std::lround(was);
        const std::vector<Node*> on = layouts::Widgets(doc, ui);
        doc.screen.width = width;
        // what stands beside the page (windows) keeps its distance from it
        doc.Walk([&](Node* n) {
            if (n->level != Level::Widget || !ui->IsAncestorOf(n) || std::find(on.begin(), on.end(), n) != on.end()) return;
            const Rect b = transform::Box(n);
            if (b.W() > 0 && b.l >= was) for (Node* s : ShapeNodes({ n })) { s->shape->Translate({ w - was, 0 }); RebuildBarPath(s); }
        });
        // what spans the page changes its width with it
        for (Node* n : on) {
            const double had = n->PropNum("fit.wide", 1), one = transform::Box(n).W() / had;
            Kept kept;
            const std::string id = layouts::Active(ui);
            layouts::Place at;
            layouts::PlaceOf(ui, n, id, at);
            const bool ours = Read(n, id, kept) && Near(kept.put.x, at.x) && Near(kept.put.y, at.y) && Near(kept.put.scale, at.scale);
            const double page = ours ? kept.page : was, size = one * (ours ? kept.made.scale / std::max(0.01, at.scale) : 1), k = std::min(1.0, w / page);
            double f = 1;
            if (size > page * 0.55 && !n->props.count("group.count") && !n->props.count("raid.groups")) f = std::max(0.2, (w - (page - size) * k) / (size * k));
            if (!Near(f / had, 1)) Widen(n, f / had);
            if (std::fabs(f - 1) < 1e-6) n->props.erase("fit.wide"); else n->PutProp("fit.wide", FormatNumber(f, 6));
        }
        std::vector<std::string> ids;
        for (auto& e : layouts::Of(ui)) ids.push_back(e.id);
        const std::string active = layouts::Active(ui);
        if (ids.empty()) ids.push_back("");
        for (const std::string& id : ids) {
            std::vector<One> all;
            for (Node* n : on) {
                One o;
                o.w = n;
                if (!layouts::PlaceOf(ui, n, id, o.made)) continue;   // never placed there
                o.page = was;
                Kept kept;
                if (Read(n, id, kept) && Near(kept.put.x, o.made.x) && Near(kept.put.y, o.made.y) && Near(kept.put.scale, o.made.scale)) {
                    const bool shown = o.made.shown;
                    o.made = kept.made;
                    o.made.shown = shown;
                    o.page = kept.page;
                }
                const Rect b = transform::Box(n);
                const double own = o.made.scale / std::max(0.01, n->PropNum("xf.scale", 100)), wide = n->PropNum("fit.wide", 1);
                o.k = std::min(1.0, w / o.page);
                o.was = layouts::Whole(n, { o.made.x, o.made.y, o.made.x + b.W() * own / wide, o.made.y + b.H() * own }, o.made.scale);
                const Vec2 c = o.was.Center();
                // (the lower half belongs together round the middle; up there and at the sides things hang on their edge)
                const double in = c.y < h / 3 ? o.page / 3 : o.page * 0.1875;
                o.side = o.was.W() > o.page * 0.55 ? 1 : c.x < in ? 0 : c.x > o.page - in ? 2 : 1;
                o.row = c.y < h / 3 ? 0 : c.y > h * 2 / 3 ? 2 : 1;
                Put(o, w, h);
                all.push_back(o);
            }
            // Two that stood apart must not meet: the smaller one goes with the larger one.
            for (int round = 0; round < 12; ++round) {
                bool met = false;
                for (size_t i = 0; i < all.size(); ++i) for (size_t j = i + 1; j < all.size(); ++j) {
                    One &a = all[i], &b = all[j];
                    if (!a.made.shown || !b.made.shown || !Near(a.page, b.page)) continue;
                    if (a.was.Inset(0.5).Intersects(b.was.Inset(0.5)) || !a.now.Inset(0.5).Intersects(b.now.Inset(0.5))) continue;
                    One& less = a.was.W() * a.was.H() < b.was.W() * b.was.H() ? a : b;
                    const One& more = &less == &a ? b : a;
                    if (less.side == more.side && less.row == more.row) continue;
                    less.side = more.side;
                    less.row = more.row;
                    Put(less, w, h);
                    met = true;
                }
                if (!met) break;
            }
            for (One& o : all) {
                layouts::Place p = o.made;
                const bool home = Near(o.page, w);
                if (!home) {
                    const double wide = o.w->PropNum("fit.wide", 1), left = wide == 1 ? o.now.l : o.made.x * o.k;
                    p = { left, o.now.t, o.made.scale * o.k, o.made.shown };
                }
                if (id == active) layouts::Move(o.w, p);
                else if (!id.empty()) o.w->PutProp("layout.at." + id, FormatNumber(p.x, 2) + ";" + FormatNumber(p.y, 2) + ";" + FormatNumber(p.scale, 3) + ";" + (p.shown ? "1" : "0"));
                if (home) o.w->props.erase(Key(id)); else Write(o.w, id, { o.page, o.made, p });
                ++changed;
            }
        }
    }
    return changed;
}

} // namespace fz::fitpage
