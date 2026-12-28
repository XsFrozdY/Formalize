// Formalize: hands the open project to the exporter carried over from sUIte
// (Build, Geometry, Svg, Writer). It plays the part of sUIte's SuiDoc.cpp:
// UIs, Windows and Widgets become (nested) parents, Components become Visual
// or Action layers with their one shape, and a bar's path becomes the open
// Pathing line the exporter cuts the bar along.
#include "LineStretch.h"
#include "Export/Layout/Model.h"
#include "Core/Trace.h"
#include "Doc/LookFx.h"
#include "Render/FxRender.h"
#include "Data/EffectParams.h"
#include "Anim/Hang.h"
#include "Anim/Trigger.h"
#include "Core/Text.h"
#include "Doc/Document.h"
#include "Anim/Keyframes.h"
#include "Export/GameSupport.h"
#include "Tools/Layouts.h"
#include "Tools/Transform.h"
#include "Anim/Pose.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace sx {

// From sUIte's SuiDoc.cpp.
std::wstring TreeItem::Prop(const std::wstring& key, const std::wstring& fallback) const {
    FZ_TRACE();
    for (const auto& p : props) {
        if (p.first == key) return p.second;
    }
    return fallback;
}

bool TreeItem::HasProp(const std::wstring& key) const {
    FZ_TRACE();
    for (const auto& p : props) {
        if (p.first == key) return true;
    }
    return false;
}

namespace {

uint32_t Ref(const fz::Color& c) {   // COLORREF 0x00BBGGRR
    FZ_TRACE();
    auto b = [](float v) { return (uint32_t)std::lround(std::fmax(0.f, std::fmin(1.f, v)) * 255.f); };
    return b(c.r) | (b(c.g) << 8) | (b(c.b) << 16);
}

std::wstring W(const std::string& s) { return fz::Widen(s); }

void FinishBox(Shape& s) {
    FZ_TRACE();
    s.box = Box{};
    for (const Node& n : s.nodes) {
        s.box.Add(n.x, n.y);
        s.box.Add(n.inX, n.inY);
        s.box.Add(n.outX, n.outY);
    }
}

// Formalize's property keys and values where they differ from sUIte's (the exporter
// reads sUIte's). Everything else passes through unchanged.
std::pair<std::wstring, std::wstring> Translate(const fz::Node& n, const std::string& key, const std::string& value) {
    FZ_TRACE();
    static const std::map<std::string, std::string> keys = {
        { "ab.bar", "actionbar.bar" }, { "ab.buttons", "actionbar.buttons" }, { "ab.rows", "actionbar.rows" },
        { "auras.count", "aura.count" }, { "auras.filter", "aura.filter" }, { "auras.look", "aura.style" }, { "auras.back", "aura.back" },
        { "bag.fontsize", "text.size" }, { "bag.color", "text.color" }, { "quests.objcolor", "text.color" },
        { "style.corners", "style.margin" }, { "blizzard.inactivate", "hide.others" }, { "threat.mode", "threatmeter.mode" },
        { "bar.shield", "bar.absorb" }, { "bar.shield.color", "bar.absorb.color" },
        { "button.does", "button.action" }, { "button.opens", "button.open" },
        { "cd.size", "cooldowns.size" }, { "cd.gap", "cooldowns.gap" }, { "custom.code", "code" },
        { "control.setting", "control.bind" }, { "control.list", "control.bind" }, { "control.choices", "control.options" },
        { "control.shownon", "control.page" }, { "pack", "pack.kind" }, { "quests.bars", "quest.bars" },
        { "raid.groups", "group.count" }, { "raid.when", "group.when" }, { "settings.controls", "settings.links" },
        { "shown", "show.when" }, { "window.size", "stretch" }, { "window.skin", "skin.frame" }, { "window.hideart", "skin.strip" },
    };
    static const std::map<std::string, std::map<std::string, std::string>> values = {
        { "auras.filter", { { "auto", "" }, { "buffs", "HELPFUL" }, { "debuffs", "HARMFUL" } } },
        { "button.does", { { "guess", "" }, { "formalize", "settings" }, { "gamemenu", "menu" }, { "groupfinder", "lfg" },
                           { "keybindings", "keybinds" } } },
        { "pack", { { "none", "" }, { "ui", "UI" }, { "uf", "UF Pack" }, { "ab", "Action Bar Pack" }, { "widget", "Widget Pack" },
                    { "window", "Window Pack" }, { "map", "Map Pack" }, { "chat", "Chat Pack" }, { "bag", "Bag Pack" },
                    { "other", "Other" } } },
    };
    std::string k = key, v = value;
    if (key == "role" && (value == "template" || value == "timer" || value == "swing" || value == "profbar")) v = "bar";   // bars with their own default source (below)
    if (key == "unit" && n.level == fz::Level::Component) {   // sUIte names the unit after the role
        std::string role = n.Prop("role");
        if (role == "aura" || role == "portrait" || role == "elite" || role == "casticon") k = role + ".unit";
    }
    if (key == "raid.groups") {   // Formalize: groups of 5 (1-8); the export: members (5-40)
        v = std::to_string(std::max(1, std::min(8, std::atoi(value.c_str()))) * 5);
    }
    // Controls: "Page name" (control.page) is the page a tab or page stands for, which the export calls
    // control.bind; "Shown on page" (control.shownon) is the page it sits on (the export's control.page).
    // Choices are "value=Label" separated by commas in the Designer and by | in the export.
    if (key == "control.page") k = "control.bind";
    if (key == "control.choices") {
        for (char& c : v) if (c == ',') c = '|';
    }
    if (key == "bar.preview") {   // Formalize: percent; sUIte: 0-1
        char b[32];
        std::snprintf(b, sizeof b, "%.4g", std::atof(value.c_str()) / 100.0);
        v = b;
    }
    auto vm = values.find(key);
    if (vm != values.end()) { auto it = vm->second.find(value); if (it != vm->second.end()) v = it->second; }
    auto km = keys.find(key);
    if (km != keys.end()) k = km->second;
    return { W(k), W(v) };
}

Shape FromShape(const fz::Shape& f) {
    FZ_TRACE();
    Shape s;
    bool curved = false;
    for (const fz::PathPoint& p : f.points) {
        Node n;
        n.x = p.p.x; n.y = p.p.y;
        n.inX = p.p.x + p.in.x; n.inY = p.p.y + p.in.y;
        n.outX = p.p.x + p.out.x; n.outY = p.p.y + p.out.y;
        if (!p.in.IsZero() || !p.out.IsZero()) curved = true;
        s.nodes.push_back(n);
    }
    s.type = curved ? 6 : 2;
    s.closed = f.closed;
    s.filled = f.closed && f.fillOn;
    s.visible = true;
    s.fillColor = Ref(f.fill);
    s.strokeColor = Ref(f.stroke);
    s.strokeWidth = f.strokeOn ? f.strokeWidth : 0;
    s.strokeOpacity = f.stroke.a;
    s.lineCap = (uint32_t)f.cap;   // same order: round, flat, square, pointed
    FinishBox(s);
    if (f.gradient.type != fz::GradientType::None && f.gradient.stops.size() >= 2) {
        s.hasFill = true;
        s.fill.style = f.gradient.type == fz::GradientType::Linear ? 1 : 2;
        double w = s.box.W(), h = s.box.H();
        s.fill.x1 = s.box.x0 + f.gradient.from.x * w; s.fill.y1 = s.box.y0 + f.gradient.from.y * h;
        s.fill.x2 = s.box.x0 + f.gradient.to.x * w;   s.fill.y2 = s.box.y0 + f.gradient.to.y * h;
        for (const auto& st : f.gradient.stops) s.fill.stops.push_back({ st.offset, Ref(st.color), st.opacity * st.color.a });
    }
    else if (s.filled && f.fill.a < 0.999f) {   // a see-through colour: a gradient of itself
        s.hasFill = true;
        s.fill.style = 1;
        s.fill.x1 = s.box.x0; s.fill.x2 = s.box.x1; s.fill.y1 = s.fill.y2 = s.box.y0;
        for (double at : { 0.0, 1.0 }) s.fill.stops.push_back({ at, Ref(f.fill), f.fill.a });
    }
    return s;
}

// A Component's outline as it is exported (Screen is made with its colours: Doc/LookFx.h).
Shape Outline(const fz::Node& n, fz::Shape f) {
    if (n.Prop("blend") == "SCREEN") fz::look::ScreenShape(f);
    return FromShape(f);
}

} // namespace

Shape ShapeFromDesigner(const fz::Shape& f) { FZ_TRACE(); return FromShape(f); }

Shape PathFromDesigner(const std::vector<fz::Vec2>& barPath) {
    FZ_TRACE();
    Shape line;
    line.type = 2;
    line.closed = false;
    for (fz::Vec2 v : barPath) {
        Node p; p.x = p.inX = p.outX = v.x; p.y = p.inY = p.outY = v.y;
        line.nodes.push_back(p);
    }
    return line;
}

// A Glow or Drop shadow Effect that is always on is drawn with its Component (as its own Glow and
// Shadow settings are), unless the Component has that setting itself.
static void BakeLook(const fz::Node& n, const fz::Node& fx, TreeItem& it) {
    FZ_TRACE();
    const bool shadow = fx.Prop("effect.kind") == "shadow";
    const std::string on = shadow ? "shadow" : "glow.outer";
    if (n.PropBool(on.c_str(), false)) return;
    fz::Color c = n.shape ? n.shape->fill : fz::Color{};
    if (shadow || fz::fxp::Str(&fx, "fx.colors") == "ab") c = fz::Color::Hex(fz::fxp::Str(&fx, shadow ? "effect.color" : "fx.colora"));
    const double op = fx.PropNum("opacity", 100) / 100;
    c.a = (float)std::min(1.0, op * (shadow ? fz::fxp::Num(&fx, "fx.opacity", 0) / 100 : fz::fxp::Num(&fx, "fx.intensity", 0) / 2));
    const double size = shadow ? std::max(fz::fxp::Num(&fx, "fx.size", 0), fz::fxp::Num(&fx, "fx.distance", 0)) : fz::fxp::Num(&fx, "fx.radius", 0) / 2;
    it.props.push_back({ W(on), L"1" });
    it.props.push_back({ W(on + ".color"), W(c.ToHex(true)) });
    it.props.push_back({ W(on + ".size"), W(fz::FormatNumber(std::min(40.0, size), 1)) });
}

// The keyframes of an Effect the addon plays itself: "mode~start~stop|speed~ms~value~interp~...|..."
static std::string LiveKeys(const fz::Node* fx) {
    if (!fz::anim::HasOwnKeys(fx)) return "";
    const fz::anim::Mode m = fz::anim::ItemMode(fx);
    const double end = fx->PropNum("anim.end", 0);
    std::string s = std::string(m == fz::anim::Mode::Loop ? "loop" : m == fz::anim::Mode::Endless ? "endless" : "once") + "~" + fz::FormatNumber(fx->PropNum("anim.start", 0), 0) + "~" +
                    fz::FormatNumber(end > 0 ? end : fz::anim::Length(fx), 0);
    static const char* kKeys[][2] = { { "effect.speed", "speed" }, { "fx.amount", "amount" }, { "fx.low", "low" }, { "opacity", "strength" } };
    for (auto& k : kKeys) {
        const auto keys = fz::anim::Read(fx, fz::anim::ChannelOf(k[0]));
        if (keys.empty()) continue;
        s += std::string("|") + k[1];
        for (const auto& q : keys) s += "~" + fz::FormatNumber(q.ms, 0) + "~" + fz::FormatNumber(q.value / 100, 4) + "~" + std::to_string((int)q.mode);
    }
    return s;
}

bool FromDocument(const fz::Document& d, Doc& out, std::wstring& error) {
    FZ_TRACE();
    out = Doc{};
    out.version = 8;
    out.pageW = d.screen.width;
    out.pageH = d.screen.height;
    out.docProps = { { L"screen.res", std::to_wstring(d.screen.res) }, { L"screen.aspect", W(d.screen.aspect) },
                     { L"screen.width", std::to_wstring(d.screen.width) }, { L"screen.height", std::to_wstring(d.screen.height) } };
    std::map<const fz::Node*, uint64_t> ids;
    // An animated design (any keyframes or effects) gets animated 3D portraits by default.
    bool animated = false;
    d.Walk([&](const fz::Node* n) {
        if (n->level == fz::Level::Effect) animated = true;
        if (fz::anim::HasOwnKeys(n)) animated = true;
    });
    uint64_t next = 1;
    size_t baked = 0;   // pictures of Effects so far
    // Effects are written by Formalize's own exporter part (animations and VFX); the
    // sUIte exporter only knows parents and layers.
    d.Walk([&](fz::Node* n) {
        if (n->level == fz::Level::Effect) return;
        ids[n] = next++;
    });
    // in drawing order (Stack level, then last used, then tree order: 0.8), as the canvas draws it
    auto emit = [&](fz::Node* n) {
        if (n->level == fz::Level::Effect) return;
        // the nearest parent that isn't an Effect
        uint64_t parent = 0;
        for (fz::Node* p = n->parent; p; p = p->parent)
            if (ids.count(p)) { parent = ids[p]; break; }
        TreeItem it;
        it.id = ids[n];
        it.parent = parent;
        it.visible = n->visible;
        it.name = W(n->name);
        for (const auto& kv : n->props) {
            if (kv.first.rfind("fit.", 0) == 0) continue;   // how it was on another page (Tools/FitPage.h)
            if (kv.first.rfind("layout.at.", 0) == 0) continue;   // written as layout.places below
            if (kv.first == "stretch.lines") continue;   // Designer only: becomes the corners below
            if (kv.first == "anchor.to") {   // a Window exports as a group: hang on its first Widget
                std::string target = kv.second;
                if (fz::Node* t = d.Find(target); t && t->level == fz::Level::Window)
                    for (auto& c : t->children) if (c->level == fz::Level::Widget) { target = c->id; break; }
                if (n->level == fz::Level::Component) continue;   // (stands in its own Widget: only the transforms below)
                if (n->Prop("anchor.take.move") == "0") continue;   // keeps its place
                if (fz::Node* t = d.Find(target); t && t->level == fz::Level::Component && t->parent) {   // (moves with its Widget)
                    const fz::Rect b = fz::transform::Box(t);
                    it.props.push_back({ L"anchor.part", W(fz::FormatNumber(b.l, 2) + ";" + fz::FormatNumber(b.t, 2) + ";" + fz::FormatNumber(b.W(), 2) + ";" + fz::FormatNumber(b.H(), 2)) });
                    target = t->parent->id;
                }
                it.props.push_back({ L"anchor.to", W(target) });
                continue;
            }
            if ((kv.first == "anchor.x" || kv.first == "anchor.y") && n->Prop("anchor.take.move") == "0") continue;   // (counted from what it no longer follows)
            if (kv.first == "portrait.mode") continue;   // resolved below
            it.props.push_back(Translate(*n, kv.first, kv.second));
        }
        if (n->level == fz::Level::UI) it.props.push_back({ L"ui.is", L"1" });
        if (n->level == fz::Level::Widget) {   // its place in every layout of its UI, from where it is drawn now
            const fz::Node* ui = fz::layouts::UiOf(n);
            if (const auto list = fz::layouts::Of(ui); !list.empty()) {
                const fz::Rect box = fz::transform::Box(n);
                const double now = std::max(0.01, n->PropNum("xf.scale", 100));
                std::string places;
                for (const auto& e : list) {
                    fz::layouts::Place at;
                    fz::layouts::PlaceOf(ui, n, e.id, at);
                    places += (places.empty() ? "" : ";") + e.id + ":" + fz::FormatNumber(at.x - box.l, 2) + ":" + fz::FormatNumber(at.y - box.t, 2) + ":" +
                              fz::FormatNumber(at.scale / now, 5) + ":" + (at.shown ? "1" : "0");
                }
                it.props.push_back({ L"layout.places", W(places) });
                it.props.push_back({ L"layout.drawn", W(fz::FormatNumber(box.l, 2) + ":" + fz::FormatNumber(box.t, 2)) });
                it.visible = true;   // shown or not is said per layout
            }
        }
        if (n->level == fz::Level::Component)
            if (const std::string part = fz::layouts::PartOf(n); !part.empty()) it.props.push_back({ L"ui.does", W(part) });
        if (std::wstring m; n->level == fz::Level::Component && LineStretchMargins(*n, m)) it.props.push_back({ L"style.margin", m });
        // Effects that play in game (Export/GameSupport.cpp) become the Component's "fx.list": kind:speed:trigger;...
        if (n->level == fz::Level::Component) {
            std::string fx;
            for (auto& c : n->children)
                if (c->level == fz::Level::Effect && c->visible && fz::gamesupport::ForEffect(c.get()).plays) {
                    const std::string kind = c->Prop("effect.kind", "glow");
                    if (!fz::gamesupport::PlayableKind(kind)) { if (fz::fxbake::WayOf(c.get()) == fz::fxbake::Way::Look) BakeLook(*n, *c, it); continue; }
                    fz::anim::Trigger t = fz::anim::TriggerOf(c.get());
                    for (char& ch : t.spell) if (ch == ':' || ch == ';') ch = ' ';
                    if (t.mode == "logic") { t.spell = t.logic; for (char& ch : t.spell) ch = ch == ';' ? '\x01' : ch == ':' ? ' ' : ch; }   // (the list is split at ; and :)
                    auto num = [&](const char* k) { return fz::FormatNumber(fz::fxp::Num(c.get(), k, 0), 2); };
                    fx += (fx.empty() ? "" : ";") + kind + ":" + num("effect.speed") + ":" + t.mode + ":" + (t.NeedsCommand() ? "/" + t.command : t.event) +
                          ":" + c->Prop("effect.region", "bound") + ":" + c->Prop("effect.color", "#FFFFFF") + ":" + (kind == "pulse" ? num("fx.amount") : "0") + ":" +
                          (kind == "flash" || kind == "fade" ? num("fx.low") : "0") + ":" + (kind == "spin" && fz::fxp::On(c.get(), "fx.back") ? "1" : "0") + ":" +
                          fz::FormatNumber(c->PropNum("opacity", 100), 0) + ":" + t.spell + ":" + LiveKeys(c.get()) + ":" +
                          (fz::fxp::Str(c.get(), "fx.follow") == "none" || kind == "spin" ? "" : fz::fxp::Str(c.get(), "fx.follow")) + ":" + num("fx.fstart") + ":" + num("fx.ffull");
                }
            if (!fx.empty()) it.props.push_back({ L"fx.list", W(fx) });
            // the others as pictures and particles
            const bool look = n->visible && std::any_of(n->children.begin(), n->children.end(), [](const auto& c) {
                const auto w = c->level == fz::Level::Effect && c->visible && !c->support ? fz::fxbake::WayOf(c.get()) : fz::fxbake::Way::None;
                return w == fz::fxbake::Way::Steps || w == fz::fxbake::Way::Particles; });
            if (look) {
                it.fx = fz::fxbake::Bake(d, n, baked < 1200 ? 40 : baked < 2400 ? 20 : 10);   // many Effects: fewer steps each
                for (const auto& s : it.fx.steps) baked += s.svg.size();
                for (auto& p : it.fx.particles) {
                    if (p.graphic && p.tint) {   // white, so the game can colour it
                        it.fxGraphics.push_back(FromShape(fz::fxr::Tintable(*p.graphic->shape)));
                    } else it.fxGraphics.push_back(p.graphic ? FromShape(*p.graphic->shape) : Shape{});
                    p.graphic = nullptr;
                }
            }
        }
        // Animation (checklist 1.11 / 1.13): the length of the item's timeline, for Loop and Endless without an end point.
        if (fz::anim::HasKeys(n)) it.props.push_back({ L"anim.len", W(fz::FormatNumber(fz::anim::Length(n), 0)) });
        // Template bars (cloned per row) and timer bars are bars with their own default source.
        if (std::string r = n->Prop("role"); (r == "template" || r == "timer" || r == "swing" || r == "profbar") && n->Prop("bar.source").empty())
            it.props.push_back({ L"bar.source", r == "timer" ? L"timer.quest" : r == "swing" ? L"swing.melee" : r == "profbar" ? L"prof.skill" : L"quest.progress" });
        // The bar that a list of debuffs repeats takes the colour of each debuff's kind of damage.
        if (n->Prop("bar.source") == "aura.time" && n->parent)
            for (auto& c : n->parent->children) if (c->Prop("role") == "aura" && (c->Prop("auras.filter") == "debuffs" || (c->Prop("auras.filter", "auto") == "auto" && n->parent->frameType == "Debuff Bar"))) it.props.push_back({ L"aura.debuffs", L"1" });
        // Portraits: animated 3D on an animated design, static 2D on a static one, unless chosen.
        if (n->Prop("role") == "portrait") {
            std::string mode = n->Prop("portrait.mode", "auto");
            if (mode != "3d" && mode != "2d") mode = animated ? "3d" : "2d";
            it.props.push_back({ L"portrait.mode", W(mode) });
        }
        // What the Window or the whole UI does moves all of its Widgets together, about its own anchor.
        const auto also = [&it](const fz::Node* q, const fz::anim::Takes* takes) {
                const double set = takes && takes->fade ? q->PropNum("opacity", 100) : 100;
                if (!fz::anim::HasOwnKeys(q) && set >= 100) return;
                TreeItem g;
                if (takes) g.props.push_back({ L"take", std::wstring(takes->move ? L"m" : L"") + (takes->scale ? L"s" : L"") + (takes->turn ? L"t" : L"") + (takes->fade ? L"f" : L"") });
                if (set < 100) g.props.push_back({ L"take.set", W(fz::FormatNumber(set / 100, 3)) });
                for (const auto& kv : q->props) if (kv.first.rfind("anim.", 0) == 0 || kv.first.rfind("xf.", 0) == 0) g.props.push_back({ W(kv.first), W(kv.second) });
                g.props.push_back({ L"anim.len", W(fz::FormatNumber(fz::anim::Length(q), 0)) });
                const fz::Rect b = fz::transform::Box(q);
                g.props.push_back({ L"group.box", W(fz::FormatNumber(b.l, 2) + ";" + fz::FormatNumber(b.t, 2) + ";" + fz::FormatNumber(b.W(), 2) + ";" + fz::FormatNumber(b.H(), 2)) });
                it.groups.push_back(std::move(g));
        };
        if (n->level == fz::Level::Component) for (const fz::anim::Link& l : fz::anim::LinksOf(n)) also(l.of, &l.takes);
        if (n->level == fz::Level::Widget)
            for (const fz::Node* q = n; q; q = q->parent) {
                if (q != n && (q->level == fz::Level::Window || q->level == fz::Level::UI)) also(q, nullptr);
                for (const fz::anim::Link& l : fz::anim::LinksOf(q)) also(l.of, &l.takes);
            }
        bool settingsFromWindow = false;
        // A Window exports as a group, so its own settings go to its Widgets: every one stretches as
        // the Window does; the first skins the Window's Blizzard window (typed, else by its type).
        if (n->level == fz::Level::Widget) {
            for (fz::Node* win = n->parent; win; win = win->parent) {
                if (win->level != fz::Level::Window) continue;
                bool first = false;
                for (auto& c : win->children) if (c->level == fz::Level::Widget) { first = c.get() == n; break; }
                if (n->Prop("window.size").empty() && !win->Prop("window.size").empty()) it.props.push_back({ L"stretch", W(win->Prop("window.size")) });
                if (first && n->Prop("window.skin").empty()) {
                    if (!win->Prop("window.skin").empty()) it.props.push_back({ L"skin.frame", W(win->Prop("window.skin")) });
                    else if (!win->frameType.empty()) it.props.push_back({ L"skin.type", W(win->frameType) });
                }
                if (first && n->Prop("window.hideart").empty() && !win->Prop("window.hideart").empty()) it.props.push_back({ L"skin.strip", W(win->Prop("window.hideart")) });
                if (first && win->frameType == "Settings Window") {   // the Settings Window is drawn by its first Widget
                    settingsFromWindow = true;
                    if (n->Prop("settings.controls").empty() && !win->Prop("settings.controls").empty()) it.props.push_back({ L"settings.links", W(win->Prop("settings.controls")) });
                    if (n->Prop("settings.sections").empty() && !win->Prop("settings.sections").empty()) it.props.push_back({ L"settings.sections", W(win->Prop("settings.sections")) });
                }
                break;
            }
        }
        // Stack level: 0 is the bottom (0.8). sUIte has no 0: unset is the bottom and 1, 2, ... go above it.
        if (n->stack > 0) it.props.push_back({ L"stack.level", std::to_wstring(n->stack) });
        it.props.push_back({ L"fz.id", W(n->id) });   // the permanent ID, carried into the addon (0.7)
        if (n->level == fz::Level::Component) {
            it.kind = n->action ? 4 : 3;
            it.type = n->action ? L"Action Layer" : L"Visual Layer";
            if (n->ClicksLine()) it.props.push_back({ L"click.line", std::to_wstring(n->ClickWidth()) + L";" + std::to_wstring((int)n->shape->cap) });
            if (n->shape && !n->shape->points.empty()) {
                Shape s = Outline(*n, *n->shape);
                s.id = it.id;
                s.parentId = parent;
                s.layerId = it.id;
                s.order = out.objects.size();
                out.objects.push_back(s);
                // Moving points: its outline at even steps of its timeline, played as pictures (Anim.lua).
                if (!n->action && fz::anim::HasPointKeys(n)) {
                    double last = 0;
                    for (const auto& p : n->shape->points)
                        for (bool y : { false, true })
                            for (const auto& k : fz::anim::Read(n, fz::anim::PointChannel(p.id, y))) last = std::max(last, k.ms);
                    it.frameMs = std::max(33.0, last / 39);
                    const int count = std::min(40, (int)std::ceil(last / it.frameMs) + 1);
                    for (int k = 0; k < count; ++k) it.frames.push_back(Outline(*n, fz::anim::ShapeAt(n, std::min(last, k * it.frameMs))));
                }
                if (n->action && n->shape->barPath.size() >= 2) {
                    Shape line;
                    line.id = it.id + 1000000;
                    line.type = 2;
                    line.closed = false;
                    for (fz::Vec2 v : n->shape->barPath) {
                        Node p; p.x = p.inX = p.outX = v.x; p.y = p.inY = p.outY = v.y;
                        line.nodes.push_back(p);
                    }
                    FinishBox(line);
                    line.parentId = parent;
                    line.layerId = it.id;
                    line.order = out.objects.size();
                    out.objects.push_back(line);
                }
            }
        } else {
            it.kind = 1;
            it.type = W(n->frameType.empty() ? std::string(fz::LevelName(n->level)) : n->frameType);
            if (settingsFromWindow) it.type = L"Settings Window";
        }
        out.tree.push_back(std::move(it));
    };
    for (fz::Node* n : d.DrawOrder()) emit(n);
    if (out.tree.empty()) { error = L"There is nothing to export yet."; return false; }
    return true;
}

} // namespace sx
