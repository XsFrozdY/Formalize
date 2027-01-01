#include "Render/RolePreview.h"
#include "Anim/Logic.h"
#include "Anim/Trigger.h"
#include "Core/Trace.h"
#include "Data/DamageTypes.h"
#include "Doc/Node.h"
#include "Render/ShapeGeo.h"
#include "Render/WindowPreview.h"
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <tuple>
#include <cmath>

namespace fz::rolepreview {

namespace {
// Icon stand-ins: calm colours, a different one each time.
Color Tint(int i, float a) {
    static const unsigned k[] = { 0x8C4A3A, 0x3A6E8C, 0x5E8C3A, 0x7A4A8C, 0x8C7A3A, 0x3A8C78, 0x8C3A5E, 0x4A5A8C };
    return Color::Rgb((int)k[(unsigned)(i * 5 + i / 8) % 8], a);
}

// Square slots, `cols` by `rows`, centred in the box.
void Slots(Gfx& g, const Rect& b, int cols, int rows, float a, bool icons, bool keys) {
    if (cols < 1 || rows < 1) return;
    const double cell = std::min(b.W() / cols, b.H() / rows), gap = std::clamp(cell * 0.07, 1.0, 4.0);
    const double x0 = b.l + (b.W() - cell * cols) / 2, y0 = b.t + (b.H() - cell * rows) / 2;
    for (int r = 0, i = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c, ++i) {
            const Rect s{ x0 + c * cell + gap / 2, y0 + r * cell + gap / 2, x0 + (c + 1) * cell - gap / 2, y0 + (r + 1) * cell - gap / 2 };
            const bool full = icons && i % 7 != 5;
            g.FillRect(s, full ? Tint(i, a) : Color::Rgb(0x0E0E0E, 0.8f * a));
            if (full) g.FillCircle(s.Center(), (float)(s.W() * 0.24), Color::Rgb(0xFFFFFF, 0.28f * a));
            g.DrawRect(s, Color::Rgb(0x000000, 0.9f * a), 1.f);
            if (keys && s.W() > 18) {
                static const wchar_t* k[] = { L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"0", L"-", L"=" };
                g.Text(k[i % 12], { s.l, s.t, s.r - 2, s.t + 13 }, 10.f, Color::Rgb(0xFFFFFF, 0.9f * a), Align::Right);
            }
        }
}

void Portrait(Gfx& g, const Rect& b, float a) {
    const Vec2 c = b.Center();
    const double m = std::min(b.W(), b.H());
    g.FillRect(b, Color::Rgb(0x2A2A2A, a));
    g.FillCircle({ c.x, b.b + m * 0.18 }, (float)(m * 0.52), Color::Rgb(0x366E91, a));
    g.FillCircle({ c.x, b.t + b.H() * 0.40 }, (float)(m * 0.24), Color::Rgb(0xEBC0C8, a));
}

void Map(Gfx& g, const Rect& b, float a) {
    const double w = b.W(), h = b.H();
    auto at = [&](double x, double y) { return Vec2{ b.l + w * x, b.t + h * y }; };
    g.FillRect(b, Color::Rgb(0x3A5A40, a));
    g.FillCircle(at(0.22, 0.28), (float)(w * 0.22), Color::Rgb(0x486E4C, a));
    g.FillCircle(at(0.80, 0.72), (float)(w * 0.26), Color::Rgb(0x31503A, a));
    g.Line(at(0.60, -0.05), at(0.52, 0.30), Color::Rgb(0x3F7FA8, a), (float)(w * 0.05), Gfx::RoundCaps());
    g.Line(at(0.52, 0.30), at(0.72, 0.62), Color::Rgb(0x3F7FA8, a), (float)(w * 0.05), Gfx::RoundCaps());
    g.Line(at(0.72, 0.62), at(0.66, 1.05), Color::Rgb(0x3F7FA8, a), (float)(w * 0.05), Gfx::RoundCaps());
    g.Line(at(-0.05, 0.70), at(0.45, 0.52), Color::Rgb(0xA08A5C, a), (float)(w * 0.022), Gfx::RoundCaps());
    g.Line(at(0.45, 0.52), at(1.05, 0.40), Color::Rgb(0xA08A5C, a), (float)(w * 0.022), Gfx::RoundCaps());
    const Vec2 p = at(0.5, 0.5);
    const float s = (float)std::clamp(w * 0.03, 3.0, 9.0);
    g.FillCircle(p, s, Color::Rgb(0x000000, 0.7f * a));
    g.FillCircle(p, s * 0.7f, Color::Rgb(0xFFD24A, a));
}

void Lines(Gfx& g, const Rect& b, float a, float size, const std::vector<std::pair<const wchar_t*, unsigned>>& lines, bool fromBottom) {
    const double step = size * 1.45;
    double y = fromBottom ? b.b - step * (double)lines.size() - 2 : b.t + 2;
    for (auto& [s, c] : lines) {
        if (y >= b.t - 1 && y + step <= b.b + 1) g.Text(s, { b.l + 4, y, b.r - 4, y + step }, size, Color::Rgb((int)c, a), Align::Left);
        y += step;
    }
}

// The quest list as the game shows it: how many quests, the category, each quest with its level, and for each thing it
// asks for the name, how many there are, and how far along that is (Kinds/QuestList.lua). The design's own bar stands under
// the first one.
void QuestLines(Gfx& g, const Rect& b, float a, float size) {
    struct Line { const wchar_t* s; unsigned c; int in; double share; };
    static const Line kLines[] = { { L"Quests 12/25", 0xFFFFFF, 0, -1 }, { L"Teldrassil", 0xFFD24A, 0, -1 }, { L"[8] Webwood Venom", 0x40C040, 1, -1 },
        { L"Webwood Spider", 0xE0E0E0, 2, -1 }, { L"6/10 (60%)", 0xE0E0E0, 2, -1 }, { L"", 0, 2, 0 }, { L"[10] The Balance of Nature", 0xFFD24A, 1, -1 },
        { L"Nightsaber", 0xE0E0E0, 2, -1 }, { L"4/7 (57%)", 0xE0E0E0, 2, -1 }, { L"", 0, 2, 0.57 }, { L"Thistle Boar", 0xE0E0E0, 2, -1 }, { L"2/4 (50%)", 0xE0E0E0, 2, -1 }, { L"", 0, 2, 0.5 } };
    const double step = size * 1.45;
    double y = b.t + 2;
    for (const Line& l : kLines) {
        const double left = b.l + 4 + l.in * size * 0.6;
        if (y + step > b.b + 1) break;
        if (*l.s) g.Text(l.s, { left, y, b.r - 4, y + step }, size, Color::Rgb((int)l.c, a), Align::Left);
        else if (l.share > 0) {
            const Rect bar{ left, y + step * 0.15, b.r - 8, y + step * 0.65 };
            g.FillRect(bar, Color::Rgb(0xEDAE2E, 0.3f * a));
            g.FillRect({ bar.l, bar.t, bar.l + bar.W() * l.share, bar.b }, Color::Rgb(0xEDAE2E, a));
        }
        y += step;
    }
}

// The shape the design gives the rows of its lists (its meter's, else its auras'); nullptr: none.
const Node* RowShape(const Node* n) {
    FZ_TRACE();
    while (n->parent) n = n->parent;
    const Node* found = nullptr;
    const std::function<void(const Node*, const char*)> look = [&](const Node* at, const char* source) {
        if (found) return;
        if (at->shape && at->shape->closed && at->Prop("bar.source") == source) { found = at; return; }
        for (auto& c : at->children) look(c.get(), source);
    };
    look(n, "meter.row");
    look(n, "aura.time");
    return found;
}

// A bar of a list, `fill` full, in that shape.
void ListBar(Gfx& g, const Node* look, const Rect& to, double fill, const Color& c) {
    FZ_TRACE();
    Shape s;
    if (look) s = *look->shape;
    else {
        s.closed = true;
        const double k = to.H() * 0.5;
        for (const Vec2 p : { Vec2{ to.l + k, to.t }, Vec2{ to.r, to.t }, Vec2{ to.r - k, to.b }, Vec2{ to.l, to.b } }) { PathPoint q; q.p = p; s.points.push_back(q); }
    }
    s.Transform(s.Bounds(), to);
    ID2D1PathGeometry* geo = BuildGeometry(s);
    if (!geo) return;
    g.FillGeometry(geo, Color::Rgb(0x0E0E0E, 0.75f * c.a));
    g.PushClip({ to.l, to.t, to.l + to.W() * fill, to.b });
    g.FillGeometry(geo, c);
    g.rt()->PopAxisAlignedClip();
    geo->Release();
}

// The game's own icons and the smaller Widgets, as they look with something to show.
void More(Gfx& g, const Node* n, const Rect& b, const std::string& role, float a) {
    FZ_TRACE();
    const Color white = Color::Rgb(0xFFFFFF, a), soft = Color::Rgb(0xB4B4B4, a), gold = Color::Rgb(0xFFD24A, a);
    const double h = b.H(), w = b.W();
    auto text = [&](const wchar_t* s, const Rect& r, const Color& c, Align al = Align::Center, double most = 12) {
        g.Text(s, r, (float)std::clamp(std::min(most, r.H() * 0.72), 6.0, 24.0), c, al);
    };
    auto rows = [&](std::initializer_list<std::tuple<const wchar_t*, const wchar_t*, double, unsigned>> list) {
        // a list of bars: name, bar, value next to each other, no word on a bar
        const double step = std::min(18.0, h / (double)list.size());
        const Node* look = nullptr;
        for (auto& r : list) if (std::get<2>(r) > 0 && !look) look = RowShape(n);
        double y = b.t;
        for (auto& [left, right, fill, color] : list) {
            const double x0 = b.l + 4 + (w - 8) * 0.50, x1 = b.r - 46;
            const bool bars = fill > 0 && x1 - x0 > 8;
            if (bars) ListBar(g, look, { x0, y + 2, x1, y + step - 2 }, fill, Color::Rgb((int)color, 0.95f * a));
            text(left, { b.l + 4, y, bars ? x0 - 4 : b.r - 4, y + step }, white, Align::Left, 11);
            text(right, { b.l + 4, y, b.r - 4, y + step }, white, Align::Right, 11);
            y += step;
        }
    };
    if (role.rfind("settings.", 0) == 0) {   // the settings the addon lists there
        const bool ui = role == "settings.ui", parts = role == "settings.components";
        double l = b.l + 8;
        if (!ui) {
            const double e = b.l + std::min(240.0, w * 0.32);
            g.FillRect({ b.l, b.t, e, b.b }, Color::Rgb(0x1A1A1A, a));
            double y = b.t + 6;
            int i = 0;
            for (const wchar_t* s : { L"Player Frame", L"Target Frame", L"Pet Frame", L"Party Frames", L"Action Bar 1", L"Mini Map", L"Chat" }) {
                if (y + 24 > b.b) break;
                if (i == (parts ? 2 : 0)) g.FillRect({ b.l + 2, y, e - 2, y + 22 }, Color::Rgb(0x3A3F48, a));
                const wchar_t* shown = parts && i > 0 && i < 5 ? (i == 1 ? L"   Portrait" : i == 2 ? L"   Health Bar" : i == 3 ? L"   Resource Bar" : L"   Name Text") : s;
                text(shown, { b.l + 10, y, e - 6, y + 22 }, i == (parts ? 2 : 0) ? white : soft, Align::Left);
                y += 24; ++i;
            }
            l = e + 10;
        }
        struct Row { const wchar_t* label; int kind; const wchar_t* value; double at; };   // 0 heading, 1 slider, 2 list, 3 check
        static const std::vector<Row> kUi = { { L"This UI", 0, L"", 0 }, { L"Layout", 2, L"Stacked Narrow", 0 }, { L"Accent colour", 2, L"The design's own", 0 }, { L"Background opacity", 1, L"100%", 1 },
            { L"Opacity out of combat", 1, L"100%", 1 }, { L"Size of the unit frames", 1, L"100%", 0.45 }, { L"Action bars shown", 1, L"8", 1 }, { L"Portraits", 3, L"", 1 }, { L"Percentages", 3, L"", 1 }, { L"Numbers", 3, L"", 1 } };
        static const std::vector<Row> kWidget = { { L"Player Frame", 0, L"", 0 }, { L"Shown", 3, L"", 1 }, { L"Move right", 1, L"0", 0.5 }, { L"Move down", 1, L"0", 0.5 }, { L"Size", 1, L"100%", 0.4 }, { L"Opacity", 1, L"100%", 1 } };
        static const std::vector<Row> kPart = { { L"Health Bar", 0, L"", 0 }, { L"Shown", 3, L"", 1 }, { L"Colour", 2, L"By class", 0 }, { L"Fills", 2, L"To the right", 0 }, { L"Incoming heals", 3, L"", 1 },
            { L"Absorb shields", 3, L"", 1 }, { L"Low health glow below", 1, L"30%", 0.3 }, { L"Size", 1, L"100%", 0.4 }, { L"Opacity", 1, L"100%", 1 } };
        double y = b.t + 6;
        const double mid = l + (b.r - l) * 0.45, end = b.r - 12;
        for (const Row& r : ui ? kUi : parts ? kPart : kWidget) {
            if (y + 26 > b.b) break;
            const Rect at{ l + 4, y, r.kind ? mid : end, y + 24 };
            text(r.label, at, r.kind ? soft : white, Align::Left, r.kind ? 12 : 14);
            if (r.kind == 1) {
                const double x1 = end - 60, cy = y + 12;
                g.FillRect({ mid, cy - 2, x1, cy + 2 }, Color::Rgb(0x3A3F48, a));
                g.FillRect({ mid, cy - 2, mid + (x1 - mid) * r.at, cy + 2 }, Color::Rgb(0x4ABBFF, a));
                g.FillCircle({ mid + (x1 - mid) * r.at, cy }, 6, white);
                text(r.value, { x1 + 10, y, end, y + 24 }, white, Align::Right);
            } else if (r.kind == 2) {
                g.FillRect({ mid, y + 2, end, y + 22 }, Color::Rgb(0x2C2F36, a));
                text(r.value, { mid + 8, y, end - 20, y + 24 }, white, Align::Left);
                text(L"\u25BE", { end - 22, y, end - 4, y + 24 }, white);
            } else if (r.kind == 3) {
                g.FillRect({ mid, y + 4, mid + 16, y + 20 }, Color::Rgb(0x2C2F36, a));
                if (r.at > 0) g.FillRect({ mid + 4, y + 8, mid + 12, y + 16 }, Color::Rgb(0x4ABBFF, a));
            } else g.FillRect({ l + 4, y + 24, end, y + 25 }, Color::Rgb(0x3A3F48, a));
            y += 28;
        }
    } else if (role == "pvpicon") {   // a round badge with crossed swords
        const Vec2 c = b.Center();
        const double r = std::min(w, h) / 2;
        g.FillCircle(c, (float)(r * 0.96), Color::Rgb(0xC8A24A, a));
        g.FillCircle(c, (float)(r * 0.80), Color::Rgb(0x1F4E9E, a));
        g.Line({ c.x - r * 0.46, c.y - r * 0.46 }, { c.x + r * 0.46, c.y + r * 0.46 }, white, (float)(r * 0.2));
        g.Line({ c.x + r * 0.46, c.y - r * 0.46 }, { c.x - r * 0.46, c.y + r * 0.46 }, white, (float)(r * 0.2));
    } else if (role == "restedicon") {
        text(L"Z", { b.l, b.t + h * 0.30, b.l + w * 0.5, b.b }, gold, Align::Center, 24);
        text(L"z", { b.l + w * 0.36, b.t + h * 0.12, b.l + w * 0.76, b.t + h * 0.72 }, gold, Align::Center, 24);
        text(L"z", { b.l + w * 0.64, b.t, b.r, b.t + h * 0.46 }, gold, Align::Center, 24);
    } else if (role == "fps" || role == "status" || role == "ammo" || role == "bagspace") {
        // a small picture and the number after it, as in the game (the addon's X.Mark, Media\Icons\info_*.svg)
        Rect rest = b;
        if (w >= 44 && h >= 10) {
            const double s = std::min(16.0, h - 4), x = b.l + 4, y = b.t + (h - s) / 2, u = s / 64;
            auto box = [&](double l, double t, double r, double bt, unsigned c) { g.FillRect({ x + l * u, y + t * u, x + r * u, y + bt * u }, Color::Rgb(c, a)); };
            auto line = [&](double x0, double y0, double x1, double y1, unsigned c, double t) { g.Line({ x + x0 * u, y + y0 * u }, { x + x1 * u, y + y1 * u }, Color::Rgb(c, a), (float)(t * u)); };
            if (role == "fps") { box(5, 9, 59, 45, 0xC9D3E2); box(10, 14, 54, 40, 0x1E3A5C); line(14, 34, 30, 26, 0x6BE08A, 5); line(30, 26, 50, 22, 0x6BE08A, 5); box(27, 45, 37, 53, 0x8E9AAD); box(16, 53, 48, 58, 0xC9D3E2); }
            else if (role == "status") { line(9, 8, 48, 47, 0xDCE3EC, 9); line(55, 8, 16, 47, 0xDCE3EC, 9); line(36, 52, 52, 38, 0xE0523F, 7); line(28, 52, 12, 38, 0xE0523F, 7); }
            else if (role == "ammo") { line(10, 54, 46, 18, 0xB98A4A, 7); line(44, 20, 58, 6, 0xDCE3EC, 14); line(6, 47, 20, 45, 0xE0523F, 8); line(17, 58, 19, 45, 0xE0523F, 8); }
            else { box(24, 5, 40, 15, 0xB4793A); box(11, 14, 53, 58, 0xB4793A); box(11, 14, 53, 32, 0xD49A55); box(20, 42, 44, 54, 0x8C5A28); box(28, 30, 36, 40, 0xF2C14E); }
            rest.l = b.l + s + 5; rest.r = b.r - 2;
        }
        if (role == "fps") text(L"60 fps", rest, white);
        else if (role == "status") text(L"Combat", rest, Color::Rgb(0xFF5A4A, a));
        else if (role == "ammo") text(L"200", rest, white);
        else text(L"14/80", rest, white);
    }
    else if (role == "gold" || role == "bagmoney") text(L"128g 45s 12c", b, gold);
    else if (role == "bagcurrency") text(L"Honor 1240   Marks 20", b, soft);
    else if (role == "bagsearch") text(L"Search", { b.l + 6, b.t, b.r, b.b }, soft, Align::Left);
    else if (role == "xphour") text(L"42.1k XP per hour, level in 1h 12m", b, white, Align::Center, 11);
    else if (role == "reptracker") rows({ { L"Argent Dawn", L"Honored 4200 / 12000", 0, 0 } });
    else if (role == "lockouts") rows({ { L"Molten Core", L"3d 4h", 0, 0 }, { L"Onyxia's Lair", L"1d 9h", 0, 0 }, { L"Zul'Gurub", L"9h", 0, 0 } });
    else if (role == "notes") rows({ { L"Bring fire resistance potions", L"", 0, 0 }, { L"Raid on Sunday, 19:30", L"", 0, 0 } });
    else if (role == "threatmeter") rows({ { L"Brakka Stonefist", L"100%", 1.0, 0xFF5A4A }, { L"Aileena Falanaar", L"72%", 0.72, 0xFFA23A }, { L"Thaelis Dawnwhisper", L"55%", 0.55, 0xFFD24A }, { L"Ilyra Moonvale", L"31%", 0.31, 0x4DFF82 } });
    else if (role == "raidcd") rows({ { L"Rebirth (Nightpaw)", L"ready", 1.0, 0x4DFF82 }, { L"Shield Wall (Brakka Stonefist)", L"4:10", 0.7, 0x4ABBFF }, { L"Innervate (Ilyra Moonvale)", L"2:32", 0.5, 0x4ABBFF }, { L"Lay on Hands (Durn Ironbeard)", L"41:05", 0.2, 0x4ABBFF } });
    else if (role == "nameplate") {
        g.FillRect({ b.l + 2, b.t + 2, b.l + 2 + (w - 4) * 0.7, b.b - 2 }, Color::Rgb(0xFF5A4A, 0.9f * a));   // (cut to the plate's shape)
    } else if (role == "durability") {
        // a bar per gear slot; a worn one has its icon beside its bar, never on it (the addon's Durability.lua, D.Arrange)
        const int count = 11;
        const double gap = std::min(2.0, 0.15 * w / count), cw = (w - gap * (count - 1)) / count;
        const double under = std::min({ cw, h * 0.6 - 1, 24.0 }), beside = std::min({ h, cw * 0.6 - 1, 24.0 });
        const bool side = beside > under;
        const double icon = std::max(side ? beside : under, 0.0);
        for (int i = 0; i < count; ++i) {
            const bool worn = i % 3 == 0;
            const double k = worn ? 1 - (i + 1) / 14.0 : 1.0, x = b.l + i * (cw + gap);
            const Rect bar = side ? Rect{ x + cw * 0.6, b.t, x + cw, b.b } : Rect{ x, b.t, x + cw, b.b - icon - 1 };
            g.FillRect(bar, Color::Rgb(0x000000, 0.5f * a));
            g.FillRect({ bar.l, bar.b - (bar.b - bar.t) * k, bar.r, bar.b }, Color::Rgb(k > 0.6 ? 0x4DFF82 : 0xFFD24A, 0.9f * a));
            if (!worn) continue;
            const double il = side ? x + (cw * 0.6 - 1 - icon) / 2 : x + (cw - icon) / 2, ib = side ? b.b - (h - icon) / 2 : b.b;
            g.FillRect({ il, ib - icon, il + icon, ib }, Tint(i, a));
        }
    } else if (role == "combopips") {
        const int count = std::clamp((int)n->PropNum("combopips.count", 5), 1, 10);
        const double r = std::min(h * 0.42, w / count * 0.4);
        for (int i = 0; i < count; ++i) g.FillCircle({ b.l + w * (i + 0.5) / count, b.Center().y }, (float)r, i < 3 ? Color::Rgb(0xFFE14A, a) : Color::Rgb(0x555555, 0.7f * a));
    } else if (role == "mail") {
        const double k = std::min(w, h) * 0.34;
        const Vec2 c = b.Center();
        g.FillRect({ c.x - k, c.y - k * 0.7, c.x + k, c.y + k * 0.7 }, gold);
        g.Line({ c.x - k, c.y - k * 0.7 }, { c.x, c.y + k * 0.15 }, Color::Rgb(0x6A4A10, a), 1.2f);
        g.Line({ c.x + k, c.y - k * 0.7 }, { c.x, c.y + k * 0.15 }, Color::Rgb(0x6A4A10, a), 1.2f);
    } else if (role == "hearth") { g.FillRect(b, Tint(4, a)); g.FillCircle(b.Center(), (float)(std::min(w, h) * 0.26), Color::Rgb(0x8AD0FF, 0.9f * a)); }
    else if (role == "addonbox") Slots(g, b, 4, 3, a, true, false);
    else if (role == "cooldowns") Slots(g, b, std::max(1, (int)(w / std::max(1.0, h))), 1, a, true, false);
    else if (role == "totems") Slots(g, b, 4, 1, a, true, false);
    else if (role == "dr") Slots(g, b, std::max(1, (int)(w / std::max(1.0, h))), 1, a, true, false);
    else if (role == "raidtools") Slots(g, b, 9, 1, a, true, false);
    else if (role == "mounts") Slots(g, b, std::max(1, (int)(w / std::max(1.0, h))), 1, a, true, false);
}
} // namespace

// Roles the game fills with something of its own.
static bool Known(const std::string& role) {
    static const char* kKnown[] = { "portrait", "actionbar", "micromenu", "bags", "bagitems", "bagbar", "minimap", "map", "chat", "chatinput", "questlist", "aura", "casticon",
        "pvpicon", "restedicon", "fps", "status", "mail", "ammo", "bagspace", "gold", "durability", "combopips", "totems", "cooldowns", "raidcd", "dr", "raidtools",
        "mounts", "hearth", "addonbox", "threatmeter", "nameplate", "xphour", "reptracker", "lockouts", "notes", "bagsearch", "bagmoney", "bagcurrency",
        "settings.ui", "settings.widgets", "settings.components" };
    return std::any_of(std::begin(kKnown), std::end(kKnown), [&](const char* k) { return role == k; });
}
bool Filled(const Node* n) { return Known(n->Prop("role")); }
bool Hidden(const Node* n) { return n->Prop("role") == "procoverlay"; }

void Draw(Gfx& g, const Node* n, const Shape& shape, float a) {
    FZ_TRACE();
    std::string role = n->Prop("role");
    if (role == "control" && n->Prop("control.kind") == "list" && n->Prop("control.part") == "box") role = "settings." + n->Prop("control.list");
    // the content of a window (a spell book's spells): its Content Inset, unless the design put something there itself
    const std::string window = role.empty() && (n->Prop("ui.part") == "inset" || n->name == "Content Inset") && n->parent && n->parent->parent ? n->parent->parent->frameType : "";
    if (!Known(role) && !windowpreview::Known(window)) return;
    if (!shape.closed || shape.points.size() < 3) return;
    const Rect b = shape.Bounds();
    if (b.W() < 4 || b.H() < 4) return;
    ID2D1PathGeometry* geo = BuildGeometry(shape);
    ID2D1Layer* layer = nullptr;
    if (!geo || FAILED(g.rt()->CreateLayer(&layer))) { if (geo) geo->Release(); return; }
    g.rt()->PushLayer(D2D1::LayerParameters(gfx::R(b.Inset(-2)), geo), layer);   // (one without an end is as large as the whole canvas)
    if (!window.empty()) windowpreview::Draw(g, window, b, a);
    else if (role == "portrait") Portrait(g, b, a);
    else if (role == "minimap" || role == "map") Map(g, b, a);
    else if (role == "casticon") { g.FillRect(b, Tint(1, a)); g.FillCircle(b.Center(), (float)(std::min(b.W(), b.H()) * 0.25), Color::Rgb(0xFFFFFF, 0.3f * a)); }
    else if (role == "actionbar") {
        const int buttons = std::clamp((int)n->PropNum("ab.buttons", 12), 1, 12), rows = std::clamp((int)n->PropNum("ab.rows", 1), 1, buttons);
        Slots(g, b, (buttons + rows - 1) / rows, rows, a, true, n->Prop("ab.bar") == "1");
    } else if (role == "micromenu") Slots(g, b, 9, 1, a, true, false);
    else if (role == "bags" || role == "bagbar") Slots(g, b, 5, 1, a, true, false);
    else if (role == "bagitems") { const int cols = std::max(1, (int)(b.W() / 44)); Slots(g, b, cols, std::max(1, (int)(b.H() / (b.W() / cols))), a, true, false); }
    else if (role == "chat") Lines(g, b, a, 12.f, { { L"[1. General] Thaelis Dawnwhisper: Anyone for the caves?", 0xFFC0C0 }, { L"[Party] Brakka Stonefist: On my way.", 0xAAAAFF },
        { L"[Guild] Ilyra Moonvale: Welcome back!", 0x40FF40 }, { L"Durn Ironbeard whispers: Need a hand?", 0xFF80FF }, { L"You receive loot: Healing Potion.", 0x00AA00 } }, true);
    else if (role == "chatinput") Lines(g, b, a, 12.f, { { L"Say:", 0xFFFFFF } }, false);
    else if (role == "questlist") QuestLines(g, b, a, (float)n->PropNum("text.size", 12));
    else if (role == "aura" && n->Prop("auras.look") != "bars") {
        const int count = std::clamp((int)n->PropNum("auras.count", 16), 1, 40), cols = std::max(1, std::min(count, (int)std::lround(b.W() / std::max(1.0, b.H()))));
        Slots(g, b, std::max(cols, (int)std::ceil(count / std::max(1.0, std::floor(b.H() * cols / b.W())))), std::max(1, (int)std::floor(b.H() * cols / b.W())), a, true, false);
    }
    else More(g, n, b, role, a);
    g.rt()->PopLayer();
    layer->Release();
    geo->Release();
    // a name plate's name stands over it
    if (role == "nameplate") g.Text(L"Gorthak Bloodfang  70%", { b.l - 60, b.t - 16, b.r + 60, b.t - 1 }, 11.f, Color::Rgb(0xFFFFFF, a), Align::Center);
}

// The debuffs Preview lists: one of each kind of damage, then two that only weaken (a bar, no particles).
struct Debuff { const wchar_t* name; int type; uint32_t rgb; };
static const Debuff kDebuff[] = { { L"Corrupted Blood", 0, 0 }, { L"Bane of Agony", 1, 0 }, { L"Deadly Poison", 2, 0 }, { L"Rend", 3, 0 }, { L"Immolate", 4, 0 }, { L"Burning Ground", 5, 0 },
                                  { L"Sunder Armor", -1, 0x5E6470 }, { L"Curse of Weakness", -1, 0x5A2E80 } };
constexpr int kDebuffs = 8;

uint32_t RowColor(const Rows& r, int i) {
    if (r.kind != 3) return 0;
    const Debuff& d = kDebuff[i % kDebuffs];
    if (d.type < 0) return d.rgb;
    const uint32_t c = damage::kTypes[d.type].rgb;
    const auto part = [&](int shift) { return (uint32_t)(((c >> shift) & 0xFF) * damage::kBarShade) << shift; };
    return part(16) | part(8) | part(0);
}

bool RowPlays(const Rows& r, int i, const Node* fx) {
    FZ_TRACE();
    const anim::Trigger t = anim::TriggerOf(fx);
    if (t.mode != "logic") return true;
    const int type = r.kind == 3 ? kDebuff[i % kDebuffs].type : -1;
    const auto rules = logic::Read(t.logic);
    return logic::Evaluate(rules, [&](int k) {
        const std::string& w = rules[(size_t)k].trigger;
        return w.rfind("dot", 0) == 0 ? type >= 0 && w == damage::kTypes[type].trigger : true;
    }) >= 0;
}

Rows RowsOf(const Node* bar) {
    FZ_TRACE();
    const std::string src = bar->Prop("bar.source");
    const char* role = src == "meter.row" ? "meter" : src == "aura.time" ? "aura" : src == "quest.progress" ? "questlist" : nullptr;
    if (!role || !bar->parent || !bar->shape) return {};
    for (auto& c : bar->parent->children) {
        if (c->Prop("role") != role || !c->shape) continue;
        const Rect list = c->shape->Bounds();
        Rows r;
        r.list = list;
        r.kind = src == "meter.row" ? 0 : src == "aura.time" ? 1 : 2;
        const bool harm = r.kind == 1 && c->Prop("auras.filter") == "debuffs";
        if (r.kind == 0) { r.count = std::clamp((int)c->PropNum("meter.rows", 8), 1, 40); r.pitch = list.H() / r.count; }
        else if (r.kind == 1) { r.count = std::clamp((int)c->PropNum("auras.count", 16), 1, 40); r.pitch = bar->shape->Bounds().H() + 2; }
        else return {};   // the quest list's bar sits under its objective: one is shown
        r.count = std::min(r.count, std::max(1, (int)std::floor((list.b - bar->shape->Bounds().t + 2) / std::max(1.0, r.pitch))));
        if (r.kind == 1) r.count = std::max(1, r.count - (harm ? 1 : 3));   // a few places stay free
        if (harm) { r.kind = 3; r.count = std::min(r.count, kDebuffs); }
        return r;
    }
    return {};
}

bool PushListed(Gfx& g, const Node* list, const Shape& shape) {
    FZ_TRACE();
    if (list->Prop("auras.back") == "none") return false;
    Rect r = shape.Bounds();
    if (list->Prop("auras.look") == "bars" && list->parent)
        for (auto& c : list->parent->children)
            if (c->Prop("bar.source") == "aura.time" && c->shape)
                if (const Rows rows = RowsOf(c.get()); rows.count) r.b = std::min(r.b, c->shape->Bounds().t + rows.pitch * rows.count);
    g.PushClip(r);
    return true;
}

double RowFill(const Rows& r, int i) { return r.kind == 0 ? std::max(0.12, 1.0 - 0.13 * i) : 0.95 - 0.09 * ((i * 4) % 9); }

void RowText(Gfx& g, const Rows& r, int i, const Rect& b, float a) {
    static const wchar_t* who[] = { L"Aileena Falanaar", L"Thaelis Dawnwhisper", L"Brakka Stonefist", L"Ilyra Moonvale", L"Durn Ironbeard", L"Nightpaw", L"Kael Emberfall", L"Mirelle Ashford" };
    static const wchar_t* aura[] = { L"Mark of the Wild", L"Thorns", L"Rejuvenation", L"Arcane Intellect", L"Fortitude", L"Well Fed", L"Blessing", L"Renew", L"Battle Shout" };
    const float size = (float)std::clamp(b.H() * 0.6, 8.0, 12.0);
    const Color c = Color::Rgb(0xFFFFFF, a), k = Color::Rgb(0x000000, 0.8f * a);
    const std::wstring name = r.kind == 0 ? std::to_wstring(i + 1) + L". " + who[i % 8] : r.kind == 3 ? kDebuff[i % kDebuffs].name : aura[i % 9];
    const std::wstring value = r.kind == 0 ? std::to_wstring((int)(1234 * RowFill(r, i))) : std::to_wstring(3 + (i * 11) % 27) + (r.kind == 3 ? L"s" : L"m");
    // the name before the bar, the value after it: no word is ever on a bar (a bar as wide as its list: outside the list)
    const double icon = r.kind == 1 || r.kind == 3 ? b.H() + 2 : 0, right = std::max(r.list.r, b.r + size * 3.2);
    double left = r.list.l + icon + 3;
    if (b.l - icon - r.list.l > size * 3) left = r.list.l + icon + 3; else left = b.l - icon - 4 - size * 8;
    const Rect in{ left, b.t, b.l - 4, b.b }, out{ b.r + 2, b.t, right, b.b };
    for (int d = 0; d < 2; ++d) {
        const double o = d ? 0 : 1;
        g.Text(name, { in.l + o, in.t + o, in.r + o, in.b + o }, size, d ? c : k, Align::Left);
        g.Text(value, { out.l + o, out.t + o, out.r + o, out.b + o }, size, d ? c : k, Align::Right);
    }
    if (icon > 0) {   // the icon at the row's start
        const double x = left - 3 - icon;
        const Rect ic{ x, b.t, x + b.H(), b.b };
        g.FillRect(ic, Tint(i, a));
        g.DrawRect(ic, Color::Rgb(0x000000, 0.9f * a), 1.f);
    }
}

} // namespace fz::rolepreview
