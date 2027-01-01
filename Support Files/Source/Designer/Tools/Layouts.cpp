#include "Tools/Layouts.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Tools/ToolHelpers.h"
#include "Tools/Transform.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace fz::layouts {

namespace {
std::vector<std::string> Cut(const std::string& s, char at) {
    std::vector<std::string> out;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find(at, a);
        if (b == std::string::npos) b = s.size();
        out.push_back(s.substr(a, b - a));
        a = b + 1;
    }
    return out;
}
std::string Clean(const std::string& name) {
    std::string t = Trim(name);
    for (char& c : t) if (c == ';' || c == '=') c = ' ';
    return t.substr(0, 40);
}
void Write(Node* ui, const std::vector<Entry>& list) {
    std::string s;
    for (auto& e : list) s += (s.empty() ? "" : ";") + e.id + "=" + e.name;
    ui->PutProp("layouts", s);
}
std::string Key(const std::string& id) { return "layout.at." + id; }
void Keep(Node* w, const std::string& id, const Place& p) {
    w->PutProp(Key(id), FormatNumber(p.x, 2) + ";" + FormatNumber(p.y, 2) + ";" + FormatNumber(p.scale, 3) + ";" + (p.shown ? "1" : "0"));
}
Place Drawn(const Node* w) {
    const Rect b = transform::Box(w);
    return { b.l, b.t, w->PropNum("xf.scale", 100), w->visible };
}
bool OnPage(const Document& doc, const Node* w) {
    const Rect b = transform::Box(w);
    return b.W() > 0 && b.r > 0 && b.b > 0 && b.l < doc.screen.width && b.t < doc.screen.height;
}
} // namespace

std::vector<Entry> Of(const Node* ui) {
    FZ_TRACE();
    std::vector<Entry> out;
    if (!ui) return out;
    for (auto& one : Cut(ui->Prop("layouts"), ';')) {
        const size_t eq = one.find('=');
        if (eq != std::string::npos && eq > 0) out.push_back({ one.substr(0, eq), one.substr(eq + 1) });
    }
    return out;
}

std::string Active(const Node* ui) {
    const auto list = Of(ui);
    if (list.empty()) return "";
    const std::string a = ui->Prop("layout.active");
    for (auto& e : list) if (e.id == a) return a;
    return list[0].id;
}

std::string NameOf(const Node* ui, const std::string& id) {
    for (auto& e : Of(ui)) if (e.id == id) return e.name;
    return "";
}

Node* UiOf(const Node* n) {
    for (; n; n = n->parent) if (n->level == Level::UI) return const_cast<Node*>(n);
    return nullptr;
}

Node* Current(const Document& doc, const Node* selected) {
    FZ_TRACE();
    if (Node* ui = UiOf(selected); ui && !Of(ui).empty()) return ui;
    for (auto& r : doc.roots) if (r->level == Level::UI && !Of(r.get()).empty()) return r.get();
    return nullptr;
}

std::vector<Node*> Widgets(const Document& doc, Node* ui) {
    FZ_TRACE();
    std::vector<Node*> out;
    doc.Walk([&](Node* n) { if (n->level == Level::Widget && ui && ui->IsAncestorOf(n) && OnPage(doc, n)) out.push_back(n); });
    return out;
}

bool PlaceOf(const Node* ui, const Node* w, const std::string& id, Place& out) {
    FZ_TRACE();
    out = Drawn(w);
    if (id == Active(ui)) return true;
    const auto p = Cut(w->Prop(Key(id)), ';');
    if (p.size() != 4) return false;
    out = { ParseNumber(p[0], out.x), ParseNumber(p[1], out.y), std::clamp(ParseNumber(p[2], 100), 1.0, 10000.0), p[3] != "0" };
    return true;
}

void Move(Node* w, const Place& p) {
    FZ_TRACE();
    const auto shapes = ShapeNodes({ w });
    const double was = w->PropNum("xf.scale", 100), k = p.scale / std::max(0.01, was);
    Rect b = transform::Box(w);
    if (std::fabs(k - 1) > 1e-9) {
        const Rect from{ b.l, b.t, b.l + 1, b.t + 1 }, to{ b.l, b.t, b.l + k, b.t + k };
        for (Node* s : shapes) {
            s->shape->Transform(from, to);
            s->shape->strokeWidth *= k;
            if (s->props.count("text.size")) s->PutProp("text.size", FormatNumber(s->PropNum("text.size", 14) * k, 2));
        }
        if (std::fabs(p.scale - 100) < 1e-6) w->props.erase("xf.scale");
        else w->PutProp("xf.scale", FormatNumber(p.scale, 3));
        b = transform::Box(w);
    }
    const Vec2 d{ p.x - b.l, p.y - b.t };
    for (Node* s : shapes) {
        if (!d.IsZero()) s->shape->Translate(d);
        RebuildBarPath(s);
    }
    w->visible = p.shown;
}

std::string Add(const Document& doc, Node* ui, const std::string& name) {
    FZ_TRACE();
    auto list = Of(ui);
    int top = 0;
    for (auto& e : list) top = std::max(top, std::atoi(e.id.c_str()));
    const std::string id = std::to_string(top + 1);
    std::string n = Clean(name);
    if (n.empty()) n = "Layout " + id;
    if (!list.empty()) for (Node* w : Widgets(doc, ui)) Keep(w, Active(ui), Drawn(w));
    list.push_back({ id, n });
    Write(ui, list);
    ui->PutProp("layout.active", id);
    return id;
}

void Rename(Node* ui, const std::string& id, const std::string& name) {
    FZ_TRACE();
    auto list = Of(ui);
    const std::string n = Clean(name);
    if (n.empty()) return;
    for (auto& e : list) if (e.id == id) e.name = n;
    Write(ui, list);
}

bool Remove(const Document& doc, Node* ui, const std::string& id) {
    FZ_TRACE();
    auto list = Of(ui);
    if (list.size() < 2) return false;
    if (Active(ui) == id) Switch(doc, ui, list[0].id == id ? list[1].id : list[0].id);
    list.erase(std::remove_if(list.begin(), list.end(), [&](const Entry& e) { return e.id == id; }), list.end());
    Write(ui, list);
    doc.Walk([&](Node* n) { if (ui->IsAncestorOf(n)) n->props.erase(Key(id)); });
    return true;
}

void Switch(const Document& doc, Node* ui, const std::string& id) {
    FZ_TRACE();
    const std::string from = Active(ui);
    if (from == id || NameOf(ui, id).empty()) return;
    for (Node* w : Widgets(doc, ui)) {
        Place to;
        const bool has = PlaceOf(ui, w, id, to);
        Keep(w, from, Drawn(w));
        if (has) Move(w, to);
        w->props.erase(Key(id));   // it is what is drawn now
    }
    ui->PutProp("layout.active", id);
}

namespace {
// Boxes on a 1920 x 1080 page. fit: the Widget is scaled into the box; else it keeps its size and only
// its corner counts. ax, ay: the side of the box it sits against (0 left / top, 1 right / bottom).
struct Slot { const char* type; const char* bar; double x, y, w, h; double ax, ay; bool fit; bool shown; };

const std::vector<Slot>& Table(const std::string& name) {
    static const std::vector<Slot> narrow = {
        { "Player Frame", "", 400, 730, 300, 119, 0, 1, true, true }, { "Target Frame", "", 1220, 730, 300, 100, 1, 1, true, true },
        { "Target of Target Frame", "", 1330, 682, 190, 44, 1, 1, true, true }, { "Pet Frame", "", 400, 682, 190, 44, 0, 1, true, true },
        { "Focus Frame", "", 130, 690, 230, 66, 0, 0, true, true }, { "Focus Target Frame", "", 130, 764, 170, 44, 0, 0, true, true },
        { "Party Frames", "", 2, 2, 168, 44, 0, 0, true, true }, { "Raid Frames", "", 150, 267, 0, 0, 0, 0, false, true },
        { "Boss Frames", "", 1330, 290, 210, 64, 0, 0, true, true }, { "Arena Frames", "", 1330, 290, 210, 64, 0, 0, true, true },
        { "Threat Meter", "", 1222, 852, 316, 30, 1, 0, true, true },
        { "Action Bars", "1", 710, 1026, 500, 54, 0.5, 1, true, true }, { "Action Bars", "2", 710, 970, 500, 54, 0.5, 1, true, true },
        { "Action Bars", "3", 710, 914, 500, 54, 0.5, 1, true, true }, { "Action Bars", "4", 710, 858, 500, 54, 0.5, 1, true, true },
        { "Action Bars", "5", 1863, 267, 54, 500, 1, 0, true, true }, { "Action Bars", "6", 1807, 267, 54, 500, 1, 0, true, true },
        { "Action Bars", "7", 3, 267, 54, 500, 0, 0, true, true }, { "Action Bars", "8", 59, 267, 54, 500, 0, 0, true, true },
        { "Stance Bar", "", 383, 852, 320, 36, 0, 0, true, true }, { "Pet Bar", "", 383, 890, 320, 36, 0, 0, true, true },
        { "Micro Menu", "", 379, 1026, 327, 54, 1, 1, true, true }, { "Bag Bar", "", 1214, 1026, 328, 54, 0, 1, true, true },
        { "Mini Map", "", 1666, 6, 252, 252, 1, 0, true, true }, { "Buff Bar", "", 1420, 8, 0, 0, 0, 0, false, true },
        { "Debuff Bar", "", 1186, 8, 0, 0, 0, 0, false, true }, { "Quest Tracker", "", 1546, 275, 258, 493, 1, 0, true, true },   // (from the bags' edge to the side bars)
        { "Proc Overlay", "", 1222, 572, 104, 104, 0.5, 0.5, true, true }, { "Chat Widget", "", 2, 852, 374, 228, 0, 1, true, true },
        { "Damage Meter", "", 1546, 852, 374, 228, 1, 1, true, true },
        { "Cast Bar", "", 770, 760, 380, 24, 0.5, 1, true, true }, { "Reputation Bar", "", 756, 832, 408, 18, 0.5, 1, true, true },
        { "FPS / Status", "", 760, 4, 400, 28, 0.5, 0, true, true },
        { "Durability", "", 383, 936, 160, 40, 0, 0, true, true },
        { "Cooldown Tracker", "", 1222, 948, 316, 38, 1, 0, true, true },
        { "Totem Bar", "", 1222, 890, 180, 40, 0, 0, true, true },
        { "Combo Points", "", 860, 790, 200, 20, 0.5, 0, true, true },
        { "Swing Timer", "", 850, 816, 220, 10, 0.5, 0, true, true },
        { "Raid Cooldowns", "", 190, 8, 240, 140, 0, 0, true, true },
        { "Diminishing Returns", "", 1186, 206, 200, 60, 0, 0, true, true },
        { "Raid Tools", "", 440, 8, 300, 32, 0, 0, true, true },
        { "Floating Text", "", 1440, 612, 68, 68, 0.5, 0.5, true, true },
        { "Name Plates", "", 885, 236, 150, 18, 0.5, 0, true, true },
        { "Flight Progress", "", 810, 184, 300, 12, 0.5, 0, true, true },
        { "Crafting Progress", "", 810, 200, 300, 14, 0.5, 0, true, true },
        { "Addon Box", "", 1330, 612, 92, 68, 0, 0, true, true },
        { "Mount and Toy Bar", "", 1330, 572, 168, 36, 0, 0, true, true },
        { "Hearthstone", "", 1504, 572, 36, 36, 0, 0, true, true },
        { "Gold Tracker", "", 547, 936, 156, 40, 0, 0, true, true },
        { "XP per Hour", "", 383, 980, 160, 40, 0, 0, true, true },
        { "Reputation Tracker", "", 547, 980, 156, 40, 0, 0, true, true },
        { "Lockouts", "", 880, 60, 200, 100, 0.5, 0, true, true },
        { "Notes", "", 640, 60, 200, 130, 0, 0, true, true },
    };
    static const std::vector<Slot> wide = [] {
        std::vector<Slot> t = narrow;
        auto put = [&](const char* type, const char* bar, double x, double y, double w, double h) {
            for (Slot& s : t) if (!std::string(s.type).compare(type) && !std::string(s.bar).compare(bar)) { s.x = x; s.y = y; s.w = w; s.h = h; }
        };
        put("Player Frame", "", 434, 757, 300, 119); put("Target Frame", "", 1142, 757, 300, 100);
        put("Pet Frame", "", 434, 709, 190, 44); put("Target of Target Frame", "", 1252, 709, 190, 44);
        put("Threat Meter", "", 1126, 860, 316, 30); put("Reputation Bar", "", 748, 838, 380, 16);
        put("Action Bars", "1", 434, 1026, 500, 54); put("Action Bars", "2", 942, 1026, 500, 54);
        put("Action Bars", "3", 434, 966, 500, 54); put("Action Bars", "4", 942, 966, 500, 54);
        put("Action Bars", "5", 1867, 267, 50, 460); put("Action Bars", "6", 1815, 267, 50, 460);
        put("Action Bars", "7", 3, 267, 50, 460); put("Action Bars", "8", 55, 267, 50, 460);
        put("Quest Tracker", "", 1594, 275, 217, 453);   // (from the bags' edge)
        put("Bag Bar", "", 1594, 734, 326, 54); put("Micro Menu", "", 1594, 794, 326, 54);
        put("Stance Bar", "", 434, 926, 320, 36); put("Pet Bar", "", 434, 888, 320, 36);
        put("Durability", "", 770, 880, 160, 38); put("Gold Tracker", "", 940, 880, 160, 38); put("XP per Hour", "", 770, 922, 160, 38); put("Reputation Tracker", "", 940, 922, 160, 38);
        put("Totem Bar", "", 1112, 926, 180, 36); put("Cooldown Tracker", "", 1126, 893, 316, 30);
        return t;
    }();
    static const std::vector<Slot> blizzard = [] {
        std::vector<Slot> t = narrow;
        auto put = [&](const char* type, const char* bar, double x, double y, double w, double h, double ax, double ay, bool shown = true) {
            for (Slot& s : t) if (!std::string(s.type).compare(type) && !std::string(s.bar).compare(bar)) { s.x = x; s.y = y; s.w = w; s.h = h; s.ax = ax; s.ay = ay; s.shown = shown; }
        };
        put("Player Frame", "", 8, 8, 300, 119, 0, 0); put("Target Frame", "", 330, 8, 300, 100, 0, 0);
        put("Pet Frame", "", 8, 131, 190, 44, 0, 0); put("Target of Target Frame", "", 440, 112, 190, 44, 1, 0);
        put("Threat Meter", "", 330, 160, 300, 30, 0, 0);
        put("Focus Frame", "", 330, 194, 230, 66, 0, 0); put("Focus Target Frame", "", 566, 194, 170, 44, 0, 0);
        put("Party Frames", "", 8, 181, 168, 44, 0, 0); put("Raid Frames", "", 190, 290, 0, 0, 0, 0);
        put("Action Bars", "1", 456, 1026, 500, 54, 0.5, 1); put("Action Bars", "2", 456, 970, 500, 54, 0.5, 1);
        put("Action Bars", "3", 964, 970, 500, 54, 0.5, 1); put("Action Bars", "4", 456, 914, 500, 54, 0.5, 1);
        put("Action Bars", "7", 3, 452, 43, 394, 0, 0, false); put("Action Bars", "8", 48, 452, 43, 394, 0, 0, false);   // off, as in Blizzard's
        put("Micro Menu", "", 964, 1026, 248, 54, 0, 1); put("Bag Bar", "", 1216, 1026, 248, 54, 1, 1);
        put("Stance Bar", "", 964, 930, 320, 36, 0, 1); put("Pet Bar", "", 964, 890, 320, 36, 0, 1);
        put("Cast Bar", "", 770, 850, 380, 24, 0.5, 1); put("Reputation Bar", "", 720, 832, 480, 16, 0.5, 1);
        put("Raid Cooldowns", "", 730, 40, 240, 140, 0, 0); put("Raid Tools", "", 1180, 206, 230, 28, 0, 0); put("Diminishing Returns", "", 980, 40, 200, 60, 0, 0);
        put("Durability", "", 456, 878, 122, 30, 0, 0); put("Totem Bar", "", 1300, 890, 160, 36, 1, 0); put("Cooldown Tracker", "", 1300, 932, 164, 30, 1, 0);
        put("Gold Tracker", "", 582, 878, 122, 30, 0, 0); put("XP per Hour", "", 456, 844, 122, 30, 0, 0); put("Reputation Tracker", "", 582, 844, 122, 30, 0, 0);
        put("Notes", "", 200, 160, 160, 40, 0, 0); put("Lockouts", "", 980, 110, 200, 90, 0, 0);
        return t;
    }();
    static const std::vector<Slot> none;
    return name == "Blizzard" ? blizzard : name == "Stacked Narrow" ? narrow : name == "Stacked Wide" ? wide : none;
}

// The bar a Widget shows ("1" to "8"); "several" when it holds more than one.
std::string BarOf(const Node* w) {
    std::string bar;
    for (Node* s : ShapeNodes({ const_cast<Node*>(w) }))
        if (s->Prop("role") == "actionbar") { if (!bar.empty()) return "several"; bar = s->Prop("ab.bar", "1"); }
    return bar;
}
} // namespace

const std::vector<std::string>& Ready() {
    static const std::vector<std::string> names = { "Blizzard", "Stacked Narrow", "Stacked Wide" };
    return names;
}

int Arrange(const Document& doc, Node* ui, const std::string& ready) {
    FZ_TRACE();
    const auto& table = Table(ready);
    int placed = 0;
    // Another page: the same distance from the edge or the middle each Widget is nearest to.
    const double pw = doc.screen.width, ph = doc.screen.height;
    const double k = std::min(pw / 1920, ph / 1080);
    for (Node* w : Widgets(doc, ui)) {
        const std::string bar = w->frameType == "Action Bars" ? BarOf(w) : "";
        for (const Slot& s : table) {
            if (w->frameType != s.type || bar != s.bar) continue;
            const Rect b = transform::Box(w);
            const double now = w->PropNum("xf.scale", 100) / 100, bw = b.W() / now, bh = b.H() / now;   // its own size
            const double sc = (s.fit ? std::clamp(std::min(s.w / bw, s.h / bh), 0.5, 1.5) : 1) * k;
            const double cx = s.x + s.w / 2, cy = s.y + s.h / 2;
            // (the lower half belongs together round the middle; up there and at the sides things hang on their edge)
            const double in = cy < 360 ? 640 : 360;
            const double ex = cx < in && std::string(s.type).rfind("Focus", 0) != 0 ? 0 : cx > 1920 - in ? 1 : 0.5, ey = cy < 360 ? 0 : cy > 720 ? 1 : 0.5;
            const double x = s.x + s.w * s.ax - bw * sc / k * s.ax, y = s.y + s.h * s.ay - bh * sc / k * s.ay;
            Move(w, { ex * pw + (x - ex * 1920) * k, ey * ph + (y - ey * 1080) * k, sc * 100, s.shown });
            ++placed;
            break;
        }
    }
    return placed;
}

std::string PartOf(const Node* n) {
    FZ_TRACE();
    const std::string p = n->Prop("ui.part", "auto");
    if (p != "auto") return p == "none" ? "" : p;
    const std::string role = n->Prop("role");
    if (role == "portrait") return "portrait";
    if (role != "text") return "";
    const std::string t = n->Prop("text.value");
    auto has = [&](const char* s) { return t.find(s) != std::string::npos; };
    if (has(".guild}") || has(".zone}") || has(".realm}")) return "details";
    if (has("health.percent}") || has("power.percent}") || has("xp.percent}")) return "percent";
    if (has("health.") || has("power.") || has("xp.")) return "numbers";
    return "";
}

void Rescale(const Document& doc, double f) {
    FZ_TRACE();
    doc.Walk([&](Node* n) {
        if (n->level != Level::Widget) return;
        for (auto& kv : n->props) {
            if (kv.first.rfind("fit.", 0) == 0 && kv.first != "fit.wide") {   // (Tools/FitPage.h: all of it are lengths and scales)
                std::string s;
                for (auto& v : Cut(kv.second, ';')) s += (s.empty() ? "" : ";") + FormatNumber(ParseNumber(v, 0) * f, 4);
                kv.second = s;
                continue;
            }
            if (kv.first.rfind("layout.at.", 0) != 0) continue;
            const auto p = Cut(kv.second, ';');
            if (p.size() == 4) kv.second = FormatNumber(ParseNumber(p[0], 0) * f, 2) + ";" + FormatNumber(ParseNumber(p[1], 0) * f, 2) + ";" + FormatNumber(ParseNumber(p[2], 100) * f, 3) + ";" + p[3];
        }
    });
}

Rect Whole(const Node* w, const Rect& first, double scale) {
    FZ_TRACE();
    const bool raid = w->props.count("raid.groups") > 0;
    if (!raid && !w->props.count("group.count")) return first;
    const int all = std::clamp(raid ? 5 * (int)w->PropNum("raid.groups", 8) : (int)w->PropNum("group.count", 1), 1, 40);
    const int per = raid ? std::clamp((int)w->PropNum("group.column", 5), 1, 40) : all;
    const double gap = 4 * scale / 100;
    return { first.l, first.t, first.l + (first.W() + gap) * ((all + per - 1) / per) - gap, first.t + (first.H() + gap) * std::min(per, all) - gap };
}

} // namespace fz::layouts
