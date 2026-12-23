#include "Ui/UiMaker.h"
#include "App.h"
#include "Anim/Keyframes.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/Elements.h"
#include "Tools/BarPath.h"
#include "Tools/Layouts.h"
#include "Tools/ToolHelpers.h"
#include "Tools/Transform.h"
#include "Ui/MainWindow.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <windows.h>

namespace fz::uimaker {

namespace {

struct Maker {
    MainWindow& win;
    std::string& log;
    int clicks = 0, drags = 0, settings = 0, parts = 0, wrong = 0;
    double worst = 0;
    std::vector<std::pair<const Node*, std::string>> arrange;   // plan Widget -> the one made
    std::set<std::string> free;                                 // Widgets meant to lie over others
    std::vector<std::pair<const Node*, std::string>> all;       // every plan item -> the one made (matte links)

    CanvasPanel& canvas() { return win.canvas; }
    void Note(const std::string& s) { ++wrong; if (wrong <= 25) log += "  " + s + "\n"; }

    // ---- the mouse and the keys, as real messages to the canvas
    void Mouse(UINT msg, Vec2 world, WPARAM keys) {
        const double s = canvas().Scale();
        const Vec2 p = canvas().ToScreen(world);
        SendMessageW(canvas().hwnd(), msg, keys, MAKELPARAM((int)std::lround(p.x * s), (int)std::lround(p.y * s)));
    }
    static void Hold(int vk, bool down) {
        const int bit = (int)(vk == VK_SHIFT ? Mods::Shift : Mods::Alt);
        const int was = std::max(0, HeldMods());
        HeldMods() = down ? was | bit : was & ~bit;
    }
    void Click(Vec2 at, bool shift = true) {
        if (shift) Hold(VK_SHIFT, true);   // a free angle, no snapping
        Mouse(WM_MOUSEMOVE, at, 0);
        Mouse(WM_LBUTTONDOWN, at, MK_LBUTTON);
        Mouse(WM_LBUTTONUP, at, 0);
        if (shift) Hold(VK_SHIFT, false);
        ++clicks;
    }
    void Drag(Vec2 from, Vec2 to, bool shiftDown, bool alt) {
        if (shiftDown) Hold(VK_SHIFT, true);
        if (alt && !shiftDown) Hold(VK_MENU, true);
        Mouse(WM_MOUSEMOVE, from, 0);
        Mouse(WM_LBUTTONDOWN, from, MK_LBUTTON);
        if (shiftDown) Hold(VK_SHIFT, false);
        if (alt) Hold(VK_MENU, true);
        for (int i = 1; i <= 3; ++i) Mouse(WM_MOUSEMOVE, from + (to - from) * (i / 3.0), MK_LBUTTON);
        Mouse(WM_LBUTTONUP, to, 0);
        if (alt) Hold(VK_MENU, false);
        ++drags;
    }
    // Zooms in on what is being drawn, close enough that its points don't touch on the screen.
    void Look(const Rect& r) {
        const double size = std::max({ r.W(), r.H(), 1.0 });
        canvas().zoom = std::clamp(14000 / canvas().Scale() / size, 1.0, 48.0);
        canvas().offset = { 300 - r.l * canvas().zoom, 300 - r.t * canvas().zoom };
    }

    // ---- shapes
    static double Off(const Shape& a, const Shape& b) {
        if (a.points.size() != b.points.size() || a.closed != b.closed) return 1e9;
        double d = 0;
        for (size_t i = 0; i < a.points.size(); ++i) {
            const PathPoint &p = a.points[i], &q = b.points[i];
            d = std::max({ d, Dist(p.p, q.p), Dist(p.p + p.in, q.p + q.in), Dist(p.p + p.out, q.p + q.out) });
        }
        return d;
    }

    // Points that lie on each other (a fully round end) are one point to whoever draws them.
    static Shape Merged(const Shape& s) {
        Shape out = s;
        auto& p = out.points;
        for (size_t i = 0; i < p.size() && p.size() > 2;) {
            const size_t k = (i + 1) % p.size();
            if ((k == 0 && !s.closed) || Dist(p[i].p, p[k].p) > 0.02) { ++i; continue; }
            p[i].out = p[k].out;
            p.erase(p.begin() + (long long)k);
        }
        return out;
    }

    Node* DrawShape(const Shape& want, Node* holder) {
        const size_t n = want.points.size();
        if (n < 2) return nullptr;
        Rect r{ want.points[0].p.x, want.points[0].p.y, want.points[0].p.x, want.points[0].p.y };
        for (auto& p : want.points) for (Vec2 q : { p.p, p.p + p.in, p.p + p.out }) r.Add(q);
        Look(r);
        app().Select(holder);
        app().SetTool(ToolId::Draw);
        const double tiny = 1e-6;
        for (const PathPoint& p : want.points) {
            if (p.out.Len() > tiny) Drag(p.p, p.p + p.out, true, p.in.Len() <= tiny);
            else Click(p.p);
        }
        if (want.closed) Click(want.points[0].p);
        else {
            SendMessageW(canvas().hwnd(), WM_KEYDOWN, VK_RETURN, 0);
            SendMessageW(canvas().hwnd(), WM_KEYUP, VK_RETURN, (LPARAM)0xC0000000);
        }
        Node* made = app().Primary();
        if (!made || made->level != Level::Component || !made->shape || made->shape->points.size() != n) return nullptr;
        // Handles that differ from each other: pulled apart afterwards (Alt breaks them).
        for (size_t i = 0; i < n; ++i) {
            const PathPoint& p = want.points[i];
            const bool in = p.in.Len() > tiny, out = p.out.Len() > tiny;
            if (!in || (out && Dist(p.in, -p.out) < 0.02)) continue;
            const Vec2 at = made->shape->points[i].p;
            app().selPoints.clear();
            if (out) {
                Click(at);   // (shows its handles)
                Drag(at + made->shape->points[i].in, p.p + p.in, false, true);
            } else {
                Drag(at, at - p.in, false, true);                       // new handles, both ways
                app().selPoints = { (int)i };
                Drag(at + made->shape->points[i].out, at, false, true); // the outgoing one back in
            }
        }
        app().selPoints.clear();
        return made;
    }

    // A shape from the Shape list: its box, then its settings, as in Properties.
    Node* ListShape(const Node* plan, Node* holder) {
        const std::string kind = plan->Prop("shape.kind");
        Node* n = app().NewItem(Level::Component, holder);
        app().Select(n);
        if (!PropertiesPanel::MakeKind(n, kind)) return nullptr;
        const Rect b = plan->shape->Bounds();
        transform::Set(n, "w", b.W(), 0); transform::Set(n, "h", b.H(), 0);
        for (const char* k : { "shape.sides", "shape.radius", "shape.points", "shape.inner", "shape.thickness", "shape.sweep", "shape.slant", "shape.bend" })
            if (plan->props.count(k)) { PropertiesPanel::ShapeSetting(n, kind, k, plan->PropNum(k, 0)); ++settings; }
        transform::Set(n, "x", b.l, 0); transform::Set(n, "y", b.t, 0);
        settings += 4;
        app().Changed("Make shape");
        return n;
    }

    Node* PlaceText(const Node* plan, Node* holder) {
        app().Select(holder);
        app().SetTool(ToolId::Text);
        const Rect b = plan->shape->Bounds();
        canvas().zoom = 1;
        canvas().offset = { 6300, 6300 };
        Click({ -6000, -6000 });   // (away from everything: a click on a text picks it up instead)
        app().onEndEdits(false);
        Node* n = app().Primary();
        if (!n || n->Prop("role") != "text") return nullptr;
        transform::Set(n, "w", b.W(), 0); transform::Set(n, "h", b.H(), 0);
        transform::Set(n, "x", b.l, 0); transform::Set(n, "y", b.t, 0);
        settings += 4;
        return n;
    }

    // ---- everything else about an item: its settings
    void Settings(const Node* plan, Node* n) {
        auto set = [&](const std::string& k, const std::string& v) { PropertiesPanel::Set(n, k, v); ++settings; };
        set("@name", plan->name);
        if (plan->stack) set("@stack", std::to_string(plan->stack));
        if (!plan->visible) set("@visible", "0");
        if (n->IsContainer() && !plan->frameType.empty()) set("@frameType", plan->frameType);
        for (auto& kv : plan->props) {
            const std::string& k = kv.first;
            if (k.rfind("make.", 0) == 0 || (k.rfind("shape.", 0) == 0) || k == "role" || k == "layouts") continue;
            if (anim::IsKeyProp(k)) {   // keyframes: one by one, as the timeline sets them
                const std::string ch = k.substr(5);
                for (const anim::Key& q : anim::Read(plan, ch)) {
                    anim::SetKey(n, ch, q.ms, q.value);
                    if (q.mode != anim::Interp::Linear) {
                        auto keys = anim::Read(n, ch);
                        for (auto& w : keys) if (std::fabs(w.ms - q.ms) < 0.5) w.mode = q.mode;
                        anim::Write(n, ch, keys);
                    }
                    ++settings;
                }
                continue;
            }
            if (k == "portrait.shape" || k == "map.shape") n->PutProp(k, kv.second);   // (its outline is already drawn)
            else set(k, kv.second);
        }
    }
    void Look(const Node* plan, Node* n) {
        auto set = [&](const std::string& k, const std::string& v) { PropertiesPanel::Set(n, k, v); ++settings; };
        const Shape& s = *plan->shape;
        const Shape fresh = *n->shape;
        if (s.fillOn != fresh.fillOn) set("@fill.on", s.fillOn ? "1" : "0");
        set("@fill", s.fill.ToHex());
        if (s.strokeOn != fresh.strokeOn) set("@stroke.on", s.strokeOn ? "1" : "0");
        set("@stroke", s.stroke.ToHex());
        set("@stroke.width", FormatNumber(s.strokeWidth, 3));
        if (s.cap != fresh.cap) set("@cap", std::to_string((int)s.cap));
        if (s.gradient.type != GradientType::None) {
            set("@grad.type", std::to_string((int)s.gradient.type));
            n->shape->gradient = s.gradient;   // its stops and ends
            settings += (int)s.gradient.stops.size();
        }
    }

    Vec2 PathClick(const Shape& s, const OutlinePos& pos) {
        // The tool puts an end on a point or in the middle of a line: aim at whichever the plan means.
        const double t = pos.t < 0.2 ? 0 : pos.t > 0.8 ? 1 : 0.5;
        return s.SegmentPoint(pos.segment, t);
    }

    bool Part(const Node* plan, Node* holder) {
        ++parts;
        Node* n = nullptr;
        const bool list = plan->props.count("shape.kind") > 0;
        if (!plan->shape) { n = app().NewItem(Level::Component, holder); }
        else if (plan->Prop("role") == "text" && !list) n = PlaceText(plan, holder);
        else if (list) n = ListShape(plan, holder);
        else n = DrawShape(Merged(*plan->shape), holder);
        if (!n) { Note(plan->name + ": could not be drawn"); return false; }
        const std::string id = n->id;
        if (plan->shape) {
            // (a text's box and a shape from the list may start at another corner than the plan's mirrored one)
            const Rect pb = plan->shape->Bounds(), nb = n->shape->Bounds();
            const double d = list || plan->Prop("role") == "text" ? std::max({ std::fabs(pb.l - nb.l), std::fabs(pb.t - nb.t), std::fabs(pb.r - nb.r), std::fabs(pb.b - nb.b) })
                                                                 : Off(Merged(*plan->shape), *n->shape);
            if (d > 1.0) Note(plan->name + ": drawn " + (d > 1e8 ? std::string("with other points") : FormatNumber(d, 2) + " px off"));
            else worst = std::max(worst, d);
            Look(plan, n);
        }
        if (plan->action) {
            PropertiesPanel::Set(n, "@action", "1");
            app().Changed("This Component is: bar");
            n = app().doc.Find(id);
            app().Select(n);
            app().SetTool(ToolId::Pathing);
            const Shape& s = *n->shape;
            if (plan->shape->pathStart.Valid() && plan->shape->pathEnd.Valid()) {
                Look(s.Bounds());
                const Vec2 a = PathClick(*plan->shape, plan->shape->pathStart), b = PathClick(*plan->shape, plan->shape->pathEnd);
                Click(a, false);
                Click(b, false);
                const Vec2 ga = n->shape->pathStart.Valid() ? n->shape->SegmentPoint(n->shape->pathStart.segment, n->shape->pathStart.t) : Vec2{ 1e6, 1e6 };
                const Vec2 gb = n->shape->pathEnd.Valid() ? n->shape->SegmentPoint(n->shape->pathEnd.segment, n->shape->pathEnd.t) : Vec2{ 1e6, 1e6 };
                if (Dist(a, ga) > 1.5 || Dist(b, gb) > 1.5 || n->shape->barPath.size() < 2) Note(plan->name + ": its path ends elsewhere");
            }
            app().SetTool(ToolId::Select);
        } else if (!plan->Prop("role").empty() && plan->Prop("role") != "text") { PropertiesPanel::Set(n, "role", plan->Prop("role")); ++settings; }
        Settings(plan, n);
        app().Changed("Settings");
        std::map<std::string, std::string> supports;   // the plan's Support Effects -> the ones made
        for (auto& fx : plan->children) {
            app().Select(app().doc.Find(id));
            if (fx->support) {   // a new Effect, made a Support Effect, with its shape
                Node* f = app().NewItem(Level::Effect, app().doc.Find(id));
                if (!f || !fx->shape) { Note(plan->name + ": no Support Effect " + fx->name); continue; }
                PropertiesPanel::Set(f, "@support", "1");
                PropertiesPanel::Set(f, "@name", fx->name);
                f->shape = std::make_unique<Shape>(*fx->shape);
                supports[fx->id] = f->id;
                settings += 3;
                app().Changed("Add support effect");
                continue;
            }
            Node* f = elements::AddEffect(fx->Prop("effect.kind", "glow"));
            if (!f) { Note(plan->name + ": no Effect " + fx->name); continue; }
            Settings(fx.get(), f);
            if (const auto it = supports.find(f->Prop("fx.graphic")); it != supports.end()) f->PutProp("fx.graphic", it->second);
            app().Changed("Add effect");
        }
        all.push_back({ plan, id });
        return true;
    }

    void Holder(const Node* plan, Node* parent) {
        Node* n = app().doc.Create(plan->level, parent, -1, LevelName(plan->level));
        app().Select(n);
        Settings(plan, n);
        app().Changed("New " + std::string(LevelName(plan->level)));
        const std::string id = n->id;
        all.push_back({ plan, id });
        if (plan->PropBool("make.free", false)) free.insert(id);
        if (plan->level == Level::Widget) arrange.push_back({ plan, id });
        for (auto& c : plan->children) {
            Node* me = app().doc.Find(id);
            if (c->level == Level::Component) Part(c.get(), me);
            else Holder(c.get(), me);
        }
    }

    // The UI's layouts: added, arranged from the ready-made ones, then single Widgets moved on from there.
    void Layouts(const Node* plan, Node* ui) {
        const std::string names = plan->Prop("make.layouts");
        if (names.empty()) return;
        std::string first;
        for (const std::string& one : Split(names, ';')) {   // "Healer Narrow=Stacked Narrow" (its name = the ready-made one it starts from)
            const size_t eq = one.find('=');
            const std::string name = Trim(one.substr(0, eq)), ready = eq == std::string::npos ? name : Trim(one.substr(eq + 1));
            const std::string id = layouts::Add(app().doc, ui, name);
            if (name == plan->Prop("make.show")) first = id;
            layouts::Arrange(app().doc, ui, ready);
            for (auto& [p, wid] : arrange) {
                Node* w = app().doc.Find(wid);
                std::string at = p->Prop("make.at." + name, p->Prop("make.at.*"));
                if (at.empty() || !w || !ui->IsAncestorOf(w)) continue;
                const auto q = Split(at, ';');   // x;y;scale;shown ("" = as arranged)
                layouts::Place now;
                layouts::PlaceOf(ui, w, id, now);
                auto num = [&](size_t i, double d) { return q.size() > i && !Trim(q[i]).empty() ? ParseNumber(q[i], d) : d; };
                layouts::Move(w, { num(0, now.x), num(1, now.y), num(2, now.scale), num(3, now.shown ? 1 : 0) != 0 });
                ++drags;
            }
            app().Changed("Add layout " + name);
        }
        if (!first.empty()) { layouts::Switch(app().doc, ui, first); app().Changed("Switch layout"); }
    }
};

// Widgets of one layout that lie over each other or leave the page.
void CheckLayouts(Maker& m, Node* ui) {
    const auto& doc = app().doc;
    for (auto& e : layouts::Of(ui)) {
        std::vector<std::pair<const Node*, Rect>> boxes;
        for (Node* w : layouts::Widgets(doc, ui)) {
            layouts::Place p, drawn;
            layouts::PlaceOf(ui, w, e.id, p);
            layouts::PlaceOf(ui, w, layouts::Active(ui), drawn);
            if (!p.shown || m.free.count(w->id)) continue;
            const Rect b = transform::Box(w);
            const double k = p.scale / std::max(0.01, drawn.scale);
            const Rect r = layouts::Whole(w, { p.x, p.y, p.x + b.W() * k, p.y + b.H() * k }, p.scale);
            if (r.l < -1 || r.t < -1 || r.r > doc.screen.width + 1 || r.b > doc.screen.height + 1)
                m.Note(e.name + ": " + w->name + " leaves the page (" + FormatNumber(r.l, 0) + ", " + FormatNumber(r.t, 0) + ", " + FormatNumber(r.r, 0) + ", " + FormatNumber(r.b, 0) + ")");
            auto either = [&](const Node* q, const char* a, const char* b) { return (w->frameType == a && q->frameType == b) || (w->frameType == b && q->frameType == a); };
            for (auto& o : boxes)
                if (!either(o.first, "Party Frames", "Raid Frames") && !either(o.first, "Boss Frames", "Arena Frames"))   // (never both at once)
                if (r.l < o.second.r - 1.5 && r.r > o.second.l + 1.5 && r.t < o.second.b - 1.5 && r.b > o.second.t + 1.5)
                    m.Note(e.name + ": " + w->name + " lies over " + o.first->name);
            boxes.push_back({ w, r });
        }
    }
}

} // namespace

int Make(MainWindow& win, const std::wstring& planFile, const std::wstring& out, std::string& log) {
    FZ_TRACE();
    std::string text, err;
    Json j;
    if (!paths::ReadFile(planFile, text) || !Json::Parse(text, j, &err)) { log += "The plan can't be read: " + err + "\n"; return 2; }
    Document plan;
    if (!plan.FromJson(j, err)) { log += "The plan can't be read: " + err + "\n"; return 2; }
    App& a = app();
    a.doc.Clear();
    a.doc.screen = plan.screen;
    a.doc.screen.Recalc();
    a.hist.Reset();
    a.opt.snapOn = false;
    a.hist.hold = true;
    HeldMods() = 0;
    a.SelectNone();
    Maker m{ win, log };
    for (auto& r : plan.roots) {
        m.Holder(r.get(), nullptr);
        Node* ui = a.doc.Find(m.all.empty() ? "" : [&] { for (auto& p : m.all) if (p.first == r.get()) return p.second; return std::string(); }());
        if (ui && ui->level == Level::UI) {
            m.Layouts(r.get(), ui);
            CheckLayouts(m, ui);
        }
    }
    a.SetTool(ToolId::Select);
    a.SelectNone();
    a.hist.hold = false;
    HeldMods() = -1;
    a.Changed("Finished");
    paths::EnsureDir(paths::Parent(out));
    if (!paths::WriteFileAtomic(out, a.doc.ToJson().Dump(false))) { log += "It could not be saved.\n"; return 2; }
    log += "made " + std::to_string(m.parts) + " Components with " + std::to_string(m.clicks) + " clicks, " + std::to_string(m.drags) + " drags and " +
           std::to_string(m.settings) + " settings; furthest from the plan " + FormatNumber(m.worst, 3) + " px" + (m.wrong ? "; " + std::to_string(m.wrong) + " NOT RIGHT" : "") + "\n";
    return m.wrong ? 1 : 0;
}

} // namespace fz::uimaker
