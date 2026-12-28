// Reads and writes a node's settings, and says which rows show.
#include "Ui/Rows/Rows.h"

namespace fz {

std::string PropertiesPanel::Role(const Node* n) {
    FZ_TRACE();
    if (!n || n->level != Level::Component) return "";
    std::string r = n->Prop("role");
    if (r.empty()) r = n->action ? "bar" : "picture";
    return r;
}

std::string PropertiesPanel::Get(const Node* n, const std::string& k) {
    FZ_TRACE();
    if (k == "button.area") return n->ClicksLine() ? "line" : "region";
    if (k.empty() || k[0] != '@') {
        // Effects made before the triggers were one system show what they do today.
        if (n->level == Level::Effect && n->props.count("effect.trigger") && !n->props.count("anim.trigger")) {
            if (k == "anim.trigger") return anim::TriggerOf(n).mode;
            if (k == "anim.event") return anim::TriggerOf(n).event;
        }
        return n->Prop(k);
    }
    if (k == "@name") return n->name;
    if (k == "@visible") return n->visible ? "1" : "0";
    if (k == "@stack") return std::to_string(n->stack);
    if (k == "@frameType") return n->frameType;
    if (k == "@action") return n->action ? "1" : n->Blank() ? "2" : "0";
    if (k == "@support") return n->support ? "1" : "0";
    const Shape* s = n->shape.get();
    if (!s) return "";
    if (k == "@closed") return s->closed ? "1" : "0";
    if (k == "@fill.on") return s->fillOn ? "1" : "0";
    if (k == "@fill") return s->fill.ToHex(s->fill.a < 1);
    if (k == "@stroke.on") return s->strokeOn ? "1" : "0";
    if (k == "@stroke") return s->stroke.ToHex(s->stroke.a < 1);
    if (k == "@stroke.width") return FormatNumber(s->strokeWidth, 1);
    if (k == "@cap") return std::to_string((int)s->cap);
    if (k == "@grad.type") return std::to_string((int)s->gradient.type);
    return "";
}

namespace {
// What becomes something to click acts where it is drawn: a line along the line, anything filled all over.
// (An open path says so by itself on a Blank Action: Node::ClicksLine.)
void LineOrArea(Node* n, bool blank) {
    FZ_TRACE();
    const Shape* s = n->shape.get();
    if (!s || s->points.size() < 2 || !n->Prop("button.area").empty()) return;
    if (s->closed ? !s->fillOn && s->strokeOn : !blank) n->PutProp("button.area", "line");
}

// A new Blank Action covers what its Widget holds already, else it lies in the middle of the screen.
void PlaceBlank(Node* n) {
    FZ_TRACE();
    const ScreenSpec& scr = app().doc.screen;
    Rect box{ scr.width / 2.0 - 80, scr.height / 2.0 - 20, scr.width / 2.0 + 80, scr.height / 2.0 + 20 };
    bool any = false;
    if (n->parent)
        for (auto& c : n->parent->children) {
            if (c.get() == n || !c->shape || c->shape->points.size() < 2) continue;
            const Rect b = c->shape->Bounds();
            if (!any) box = b; else { box.Add({ b.l, b.t }); box.Add({ b.r, b.b }); }
            any = true;
        }
    n->shape = std::make_unique<Shape>();
    shapegen::Make(*n->shape, "rectangle", box, shapegen::Params{});
    n->shape->closed = true;
    n->shape->EnsureIds();
    n->PutProp("shape.kind", "rectangle");
    transform::Fresh(n);
}
} // namespace

void PropertiesPanel::Set(Node* n, const std::string& k, const std::string& v) {
    FZ_TRACE();
    if (k == "portrait.shape" && n->shape) {
        // A portrait's outline follows its shape (it is also the mask in game), keeping the box.
        n->PutProp(k, v);
        const char* kind = v == "circle" ? "oval" : v == "circlesquare" ? "cs.dr" : v == "squircle" ? "squircle" : "rectangle";   // fills the box, as the mask does in game
        Rect box = n->shape->points.empty() ? Rect{ 100, 100, 164, 164 } : n->shape->Bounds();
        if (shapegen::Make(*n->shape, kind, box, shapegen::Params{})) { n->PutProp("shape.kind", kind); transform::Fresh(n); }
        return;
    }
    if (k == "map.shape" && n->shape && (v == "rounded" || v == "circle" || v == "square")) {
        // A map's outline follows its shape (rounded and custom are its mask in game); custom keeps it.
        n->PutProp(k, v);
        Rect box = n->shape->points.empty() ? Rect{ 100, 100, 260, 260 } : n->shape->Bounds();
        shapegen::Params p;
        p.radius = std::min(box.W(), box.H()) * 0.18;
        const char* kind = v == "rounded" ? "rounded" : v == "circle" ? "oval" : "rectangle";
        if (shapegen::Make(*n->shape, kind, box, p)) { n->PutProp("shape.kind", kind); transform::Fresh(n); }
        return;
    }
    if (k == "anim.trigger" || k == "anim.event") anim::Upgrade(n);
    if (k == "role" && v == "button" && Role(n) != "button") LineOrArea(n, false);
    if (k.empty() || k[0] != '@') { n->PutProp(k, v); return; }
    if (k == "@name") { std::string t = Trim(v); if (!t.empty()) n->name = app().doc.UniqueName(n->parent, t, n); return; }
    if (k == "@visible") { n->visible = v == "1"; return; }
    if (k == "@stack") { n->stack = (int)std::clamp(std::atoll(v.c_str()), 0LL, 1000000000LL); return; }
    if (k == "@frameType") { n->frameType = v; return; }
    if (k == "@action") {
        n->action = v == "1";
        if (v == "2") {
            if (n->Blank()) return;
            LineOrArea(n, true);
            n->PutProp("role", "blank");
            if (!n->shape || n->shape->points.size() < 2) PlaceBlank(n);
            return;
        }
        if (n->action && !n->shape) n->shape = std::make_unique<Shape>();
        if (n->action) { n->PutProp("role", "bar"); if (n->shape) RebuildBarPath(n); }
        else if (n->Prop("role") == "bar" || n->Prop("role") == "blank") n->PutProp("role", "picture");
        return;
    }
    if (k == "@support") { n->support = v == "1"; if (n->support && !n->shape) n->shape = std::make_unique<Shape>(); return; }
    Shape* s = n->shape.get();
    if (!s) return;
    if (k == "@closed") s->closed = v == "1";
    else if (k == "@fill.on") s->fillOn = v == "1";
    else if (k == "@fill") s->fill = Color::Hex(v, s->fill);
    else if (k == "@stroke.on") s->strokeOn = v == "1";
    else if (k == "@stroke") s->stroke = Color::Hex(v, s->stroke);
    else if (k == "@stroke.width") s->strokeWidth = std::clamp(ParseNumber(v, 2), 0.0, 200.0);
    else if (k == "@cap") s->cap = (LineCap)std::clamp(std::atoi(v.c_str()), 0, 3);
    else if (k == "@grad.type") {
        s->gradient.type = (GradientType)std::clamp(std::atoi(v.c_str()), 0, 2);
        if (s->gradient.type != GradientType::None && s->gradient.stops.size() < 2) {
            s->gradient.stops = { { 0, s->fill, 1 }, { 1, s->fill.Mix(Color::Rgb(0x000000), 0.5f), 1 } };
        }
    }
}

bool PropertiesPanel::When(const Node* n, const std::string& cond) {
    FZ_TRACE();
    if (cond.empty()) return true;
    for (auto& partRaw : Split(cond, ';')) {
        std::string part = Trim(partRaw);
        if (part.empty()) continue;
        bool neg = part[0] == '!';
        if (neg) part = part.substr(1);
        bool any = false;
        for (auto& alt : Split(part, '|')) {
            bool ok = false;
            auto eq = alt.find('=');
            std::string k = alt.substr(0, eq), v = eq == std::string::npos ? "" : alt.substr(eq + 1);
            if (k == "level") ok = LevelKey(n->level) == v;
            else if (k == "role") ok = Role(n) == v;
            else if (k == "frame") ok = n->frameType == v;
            else if (k == "action") ok = n->level == Level::Component && n->action;
            else if (k == "xpbar") {
                const std::string s = n->Prop("bar.source");
                ok = n->level == Level::Component && n->action && (s == "uf.player.xp" || s == "uf.pet.xp" || s == "pet.xp");
            }
            else if (k == "src") {   // what the bar shows: health, power, cast, threat (settings only where they do something)
                const std::string s = n->Prop("bar.source");
                ok = v == "playerpower" ? s == "uf.player.power" : EndsWith(s, "." + v);
            }
            else if (k == "hasline") ok = n->ClicksLine() || (n->shape && n->shape->strokeOn && !n->Blank());
            else if (k == "hasshape") ok = !ShapeNodes({ const_cast<Node*>(n) }).empty();
            else if (k == "onbar") ok = n->parent && n->parent->action && n->parent->shape && n->parent->shape->closed && n->parent->PropBool("bar.bg", true);
            else if (k == "screenfx") { const std::string e = n->Prop("effect.kind"); ok = e == "flash" || e == "fade"; }
            else if (k == "particlefx") { const std::string e = n->Prop("effect.kind"); ok = e == "particles" || e == "burst" || e == "sparks" || e == "rain"; }
            else if (k == "visual") ok = n->level == Level::Component && !n->action;
            else if (k == "support") ok = n->level == Level::Effect && n->support;
            else if (k == "container") ok = n->IsContainer();
            else if (k.rfind("prop:", 0) == 0) {
                std::string key = k.substr(5);
                if (key == "parentOpacityBelow100") {
                    bool below = false;
                    for (Node* p = n->parent; p; p = p->parent) if (p->PropNum("opacity", 100) < 100) below = true;
                    ok = below == (v == "1");
                } else {
                    std::string cur = Get(n, key);
                    ok = cur == v;
                }
            }
            if (ok) { any = true; break; }
        }
        if (any == neg) return false;
    }
    return true;
}

void PropertiesPanel::Commit(Node* n, const std::string& key, const std::string& value, bool final) {
    FZ_TRACE();
    std::string id = n->id;
    app().Guard("Change setting", [&] {
        Node* t = app().doc.Find(id);
        if (!t) return;
        Set(t, key, value);
        if (final) app().Changed("Change " + key);
        else app().Refresh();
    });
}

void PropertiesPanel::ChoiceMenu(Node* n, const std::string& key, const std::string& spec, const Rect& screen) {
    FZ_TRACE();
    std::vector<MenuItem> items;
    std::string cur = Get(n, key);
    for (auto& c : ParseChoices(spec)) {
        MenuItem m; m.label = c.second; m.value = c.first; m.checked = c.first == cur;
        items.push_back(m);
    }
    std::string pick;
    if (ShowMenu(hwnd(), screen, items, pick, screen.W())) Commit(n, key, pick);
}

} // namespace fz
