// A settings row: an Effect's own settings.
#include "Ui/Rows/Rows.h"
#include "Tools/Modes.h"

namespace fz {

double PropertiesPanel::EffectSettingsRow(Gfx& g, const PropRow&, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    const Theme& th = T();
    double used = 0;
    const std::string id = n->id;
    const double ms = app().PlayMs();
    const bool base = modes::Now() == modes::Mode::Preview;   // (not the moment's animated value)
    for (const fxp::Param& p : fxp::For(n->Prop("effect.kind", "glow"))) {
        if (!fxp::Shown(n, p)) continue;
        const Rect row{ r.l, y + used, r.r, y + used + 28 };
        const std::string key = p.key;
        switch (p.kind) {
        case fxp::Kind::Number: case fxp::Kind::Angle: {
            const std::string ch = anim::ChannelOf(key);
            ChannelField(g, row, p.label, id, ch, base ? std::clamp(n->PropNum(key, p.def), p.lo, p.hi) : fxp::Num(n, key, ms), p.lo, p.hi, p.step, p.unit, [key, ch, base](Node* t2, double v) {
                if (base || anim::Read(t2, ch).empty()) t2->PutProp(key, FormatNumber(v, 3)); else anim::SetKey(t2, ch, app().PlayMs(), v);
            }, L"", p.kind == fxp::Kind::Angle);
            used += 30;
            break;
        }
        case fxp::Kind::Check:
            ui.Checkbox(g, row, p.label, fxp::On(n, key), [this, n, key](bool v) { Commit(n, key, v ? "1" : "0"); });
            used += 28;
            break;
        case fxp::Kind::Choice: {
            const std::string spec = p.choices;
            ui.Dropdown(g, { row.l, row.t, row.r, row.t + 26 }, p.label, ChoiceLabel(spec, fxp::Str(n, key)), [this, n, key, spec](const Rect& s) {
                std::vector<MenuItem> items;
                for (auto& c : ParseChoices(spec)) { MenuItem m; m.label = c.second; m.value = c.first; m.checked = c.first == fxp::Str(n, key); items.push_back(m); }
                std::string pick;
                if (ShowMenu(hwnd(), s, items, pick, s.W())) Commit(n, key, pick);
            });
            used += 30;
            break;
        }
        case fxp::Kind::Color:
            ui.ColorField(g, { row.l, row.t, row.r, row.t + 26 }, p.label, Color::Hex(fxp::Str(n, key), Color::Rgb(0xFFFFFF)), [this, n, key](Color c) { Commit(n, key, c.ToHex(c.a < 1)); });
            used += 30;
            break;
        case fxp::Kind::Component: {
            Node* target = app().doc.Find(fxp::Str(n, key));
            ui.Dropdown(g, { row.l, row.t, row.r, row.t + 26 }, p.label, target ? Widen(target->name) : L"(choose)", [this, n, key](const Rect& s) {
                std::vector<MenuItem> items;
                app().doc.Walk([&](Node* o) {
                    if (o->level != Level::Component || o == n->parent || !o->shape) return;
                    MenuItem m; m.label = Widen(app().doc.PathOf(o)); m.value = o->id; m.checked = o->id == n->Prop(key);
                    items.push_back(m);
                });
                if (items.empty()) items.push_back(MenuItem::Header(L"There is no other Component yet"));
                std::string pick;
                if (ShowMenu(hwnd(), s, items, pick, s.W())) Commit(n, key, pick);
            }, L"Its shape says where this Component shows.");
            used += 30;
            break;
        }
        case fxp::Kind::Support: {   // a Support Effect's shape as the graphic
            Node* target = app().doc.Find(fxp::Str(n, key));
            ui.Dropdown(g, { row.l, row.t, row.r, row.t + 26 }, p.label, target ? Widen(target->name) : L"(none)", [this, n, key](const Rect& s) {
                std::vector<MenuItem> items;
                MenuItem none; none.label = L"(none)"; none.value = "-"; none.checked = n->Prop(key).empty();
                items.push_back(none);
                if (n->parent) for (auto& c : n->parent->children) {
                    if (c->level != Level::Effect || !c->support || !c->shape || c->shape->points.size() < 2) continue;
                    MenuItem m; m.label = Widen(c->name); m.value = c->id; m.checked = c->id == n->Prop(key);
                    items.push_back(m);
                }
                if (items.size() == 1) items.push_back(MenuItem::Header(L"This Component has no Support Effect with a shape yet"));
                std::string pick;
                if (ShowMenu(hwnd(), s, items, pick, s.W())) Commit(n, key, pick == "-" ? "" : pick);
            }, L"The shape of a Support Effect of this Component is used instead, in its own colours.");
            used += 30;
            break;
        }
        case fxp::Kind::Centre: {   // a wave picture: click or drag to put the centre there
            g.Text(p.label, { row.l, row.t, row.r, row.t + 18 }, 12.f, th.text);
            const Rect pic{ row.l, row.t + 20, row.r, row.t + 20 + std::min(110.0, row.W() * 0.5) };
            const double cx = fxp::Num(n, "fx.cx", ms) / 100, cy = fxp::Num(n, "fx.cy", ms) / 100;
            const Vec2 c{ pic.l + pic.W() * cx, pic.t + pic.H() * cy };
            g.FillRect(pic, th.bg);
            g.PushClip(pic);
            const double far_ = std::hypot(pic.W(), pic.H()) * 1.2;
            for (double q = 8; q < far_; q += 10) {
                const float al = (float)(0.75 * std::exp(-q / (pic.W() * 0.55)));
                if (al > 0.03f) g.DrawCircle(c, (float)q, th.accentHot.WithAlpha(al), 1.4f);
            }
            g.Line({ c.x, pic.t }, { c.x, pic.b }, th.muted.WithAlpha(0.5f)); g.Line({ pic.l, c.y }, { pic.r, c.y }, th.muted.WithAlpha(0.5f));
            g.FillCircle(c, 4, th.accentHot); g.DrawCircle(c, 7, th.text, 1.2f);
            g.PopClip();
            g.DrawRect(pic, th.border);
            Hit& h = ui.Add(pic, "centre:" + key);
            h.tipTitle = p.label;
            h.tip = L"Click or drag to place the centre in the Component's box.";
            h.drag = [id, pic, base](Vec2 m, bool done) {
                Node* t2 = app().doc.Find(id);
                if (!t2) return;
                const double v[2] = { std::clamp((m.x - pic.l) / pic.W() * 100, 0.0, 100.0), std::clamp((m.y - pic.t) / pic.H() * 100, 0.0, 100.0) };
                const char* k2[2] = { "fx.cx", "fx.cy" };
                for (int q = 0; q < 2; ++q)
                    if (base || anim::Read(t2, k2[q]).empty()) t2->PutProp(k2[q], FormatNumber(v[q], 1)); else anim::SetKey(t2, k2[q], app().PlayMs(), v[q]);
                if (done) app().Changed("Effect centre"); else app().Refresh();
            };
            used += 20 + pic.H() + 6;
            break;
        }
        }
    }
    return used;
}

} // namespace fz
