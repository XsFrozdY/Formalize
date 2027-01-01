// The self-test's part for anchored and repeated parts (FZ_TEST_ONLY=anchors): what turns, scales, moves or fades
// does so alone. The members of a group (party, raid, boss, arena) are copies of the first: each has its own pose,
// never swung round the first one's. A Widget that hangs on another follows its place and nothing else.
#include "SelfTestKit.h"
#include "Anim/Hang.h"
#include "Anim/Keyframes.h"
#include "Anim/Pose.h"
#include "Core/Json.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/ShapeGen.h"
#include "Core/Paths.h"
#include "Lua/LiveGame.h"
#include "Tools/Modes.h"
#include "Tools/Transform.h"
#include "Ui/CanvasPanel.h"
#include <cmath>

namespace fz::selftest::kit {

namespace {

struct Picture {   // the canvas as it is drawn now
    int w = 0, h = 0;
    std::vector<COLORREF> px;
    COLORREF At(double x, double y) const { const int a = (int)std::lround(x), b = (int)std::lround(y); return a < 0 || b < 0 || a >= w || b >= h ? 0 : px[(size_t)b * (size_t)w + (size_t)a]; }
};

Picture Take(Panel& p) {
    FZ_TRACE();
    RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    RECT r; GetClientRect(p.hwnd(), &r);
    Picture out;
    out.w = r.right; out.h = r.bottom;
    out.px.resize((size_t)out.w * (size_t)out.h);
    HDC s = GetDC(p.hwnd()), m = CreateCompatibleDC(s);
    BITMAPINFO bi{};
    bi.bmiHeader = { sizeof(BITMAPINFOHEADER), out.w, -out.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    void* bits = nullptr;
    HBITMAP b = CreateDIBSection(s, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(m, b);
    PrintWindow(p.hwnd(), m, PW_CLIENTONLY | PW_RENDERFULLCONTENT);
    GdiFlush();
    if (bits) std::copy_n((const COLORREF*)bits, out.px.size(), out.px.begin());
    SelectObject(m, old); DeleteObject(b); DeleteDC(m); ReleaseDC(p.hwnd(), s);
    return out;
}

int Off(COLORREF a, COLORREF b) { return std::abs(GetRValue(a) - GetRValue(b)) + std::abs(GetGValue(a) - GetGValue(b)) + std::abs(GetBValue(a) - GetBValue(b)); }

// How many of the first one's points look otherwise on the copy `by` px further (design px).
int Different(CanvasPanel& c, const Picture& p, const Rect& box, Vec2 by) {
    const double s = c.Scale();
    int n = 0;
    for (double y = box.t; y <= box.b; y += 4) for (double x = box.l; x <= box.r; x += 4) {
        const Vec2 a = c.ToScreen({ x, y }), b = c.ToScreen({ x + by.x, y + by.y });
        if (Off(p.At(a.x * s, a.y * s), p.At(b.x * s, b.y * s)) > 120) ++n;
    }
    return n;
}

Node* Part(Node* w, const char* name, const char* kind, const Rect& box, bool seen) {
    Node* n = app().doc.Create(Level::Component, w, -1, name);
    n->shape = std::make_unique<Shape>();
    if (std::string(kind) == "star") shapegen::Make(*n->shape, kind, box, {});
    else shapegen::Make(*n->shape, "recle", box, {});
    n->shape->closed = true;
    n->shape->fillOn = seen;
    n->shape->fill = Color::Rgb(0xFFC93C);
    n->shape->strokeOn = false;
    n->shape->EnsureIds();
    return n;
}

const std::pair<const char*, double> kAll[] = { { "rotation", 28 }, { "scale", 60 }, { "x", 22 }, { "y", 14 }, { "opacity", 45 } };

void Hold(Node* n, const char* ch, double v) { n->PutProp(std::string("anim.") + ch, "0:" + std::to_string(v) + ":0;100000:" + std::to_string(v) + ":0"); }
void Free(Node* n) { for (auto& a : kAll) n->props.erase(std::string("anim.") + a.first); }

std::string g_was;

// How far what Live shows is turned (degrees, clockwise), and how exactly that can be told: a Component that turns is a
// picture for each step of its turn (Export/Layout/TurnSvg.cpp), so the one that is shown says it; else its own turn.
double Turned(const live::Item& it, const std::string& exported, double& step, double& round) {
    step = 0; round = 360;
    // ("parts/<name>-t07.svg"] = "Slots/s0012.svg": what is shown is the file, the turn stands in the part's name)
    const size_t slash = it.what.find_last_of("/\\"), slot = exported.find("\"Slots/" + it.what.substr(slash == std::string::npos ? 0 : slash + 1) + "\"");
    const size_t from = slot == std::string::npos ? slot : exported.rfind("[\"", slot), dash = from == std::string::npos ? from : exported.rfind("-t", slot);
    if (dash != std::string::npos && dash > from && exported.compare(dash + 4, 4, ".svg") == 0) {
        const size_t at = exported.find("turns = { svg = \"" + exported.substr(from + 2, dash - from - 2) + "-t%02d.svg\"");
        const size_t n = at == std::string::npos ? at : exported.find("n = ", at), all = n == std::string::npos ? n : exported.find("round = ", n);
        if (all != std::string::npos) {
            round = std::atof(exported.c_str() + all + 8);
            step = round / std::max(1, std::atoi(exported.c_str() + n + 4));
            return (std::atoi(exported.c_str() + dash + 2) - 1) * step;
        }
    }
    return -it.turn * 180 / 3.14159265358979;
}

} // namespace

void AddAnchorSteps() {
    FZ_TRACE();
    S.steps.push_back([] {
        CanvasPanel& c = S.win->canvas;
        g_was = app().doc.ToJson().Dump();
        app().EnterMode(modes::Mode::Edit);
        app().SelectNone();
        app().doc.Clear();
        Node* ui = app().doc.Create(Level::UI, nullptr, -1, "Group UI");
        Node* w = app().doc.Create(Level::Widget, ui, -1, "Arena Frames");
        w->frameType = "Arena Frames";
        w->PutProp("group.count", "3");
        const Rect cell{ 800, 200, 1100, 340 }, box{ 890, 215, 1010, 325 };
        Part(w, "Cell", "recle", cell, false);
        Node* star = Part(w, "Star", "star", box, true);
        app().Changed("Group");
        c.ResetView();
        c.zoom = 0.5; c.offset = { std::round(c.offset.x), std::round(c.offset.y) };   // (whole pixels: every copy is drawn alike)
        app().EnterMode(modes::Mode::Preview);
        std::string bad;
        const double step = cell.H() + 4;
        const auto look = [&](const std::string& what) {
            const Picture p = Take(c);
            for (int i = 1; i < 3; ++i) if (const int d = Different(c, p, cell, { 0, i * step }); d > 6) bad += what + ": member " + std::to_string(i + 1) + " differs in " + std::to_string(d) + " places; ";
        };
        look("at rest");
        for (auto& [ch, v] : kAll) {
            Hold(star, ch, v);
            look(std::string("its ") + ch);
            if (std::string(ch) == "rotation") Shot("group_star_turned", c.hwnd());
            Free(star);
            Hold(w, ch, std::string(ch) == "rotation" ? 9 : v);
            look(std::string("the Widget's ") + ch);
            Free(w);
        }
        Check(bad.empty(), "Groups: turning, scaling, moving or fading a part leaves the other members where they are (each turns alone)", bad);

        // What holds the whole group turns it as one: the members go round the UI's own middle.
        Hold(ui, "rotation", 90);
        const Picture p = Take(c);
        const Vec2 mid = c.NodeBounds(ui).Center();
        bad.clear();
        for (int i = 0; i < 3; ++i) {
            const Vec2 at = c.ToScreen({ mid.x - (box.Center().y + i * step - mid.y), mid.y + (box.Center().x - mid.x) });
            const double s = c.Scale();
            if (Off(p.At(at.x * s, at.y * s), RGB(0xFF, 0xC9, 0x3C)) > 120 && Off(p.At(at.x * s, at.y * s), RGB(0x3C, 0xC9, 0xFF)) > 120) bad += "member " + std::to_string(i + 1) + "; ";
        }
        Check(bad.empty(), "Groups: an animation of the whole UI takes all members with it", bad);
    });
    // Widgets that hang on one another, each with a part: nothing but the place is passed on.
    S.steps.push_back([] {
        CanvasPanel& c = S.win->canvas;
        app().EnterMode(modes::Mode::Edit);
        app().doc.Clear();
        Node* ui = app().doc.Create(Level::UI, nullptr, -1, "Anchor UI");
        Node *w[3]{}, *part[3]{};
        for (int i = 0; i < 3; ++i) {
            w[i] = app().doc.Create(Level::Widget, ui, -1, "Widget " + std::to_string(i));
            part[i] = Part(w[i], "Star", "star", { 300.0 + i * 220, 400, 420.0 + i * 220, 520 }, true);
            if (i) { w[i]->PutProp("anchor.to", w[i - 1]->id); w[i]->PutProp("anchor.point", "TOPLEFT"); }
        }
        app().Changed("Anchors");
        std::string bad;
        const auto boundsOf = [&c](const Node* q) { return c.NodeBounds(q); };
        const Rect b1 = Bounds(part[1]), b2 = Bounds(part[2]);
        const auto still = [&](const std::string& what) {
            for (int i = 1; i < 3; ++i) {
                const anim::Pose p = anim::PoseAt(part[i], 0, boundsOf);
                const Rect b = Bounds(part[i]), was = i == 1 ? b1 : b2;
                if (p.moved || p.opacity != 1 || std::fabs(b.l - was.l) + std::fabs(b.t - was.t) + std::fabs(b.r - was.r) + std::fabs(b.b - was.b) > 0.001) bad += what + " reaches Widget " + std::to_string(i) + "; ";
            }
        };
        for (auto& [ch, v] : kAll) {
            Hold(w[0], ch, v); still(std::string("animated ") + ch); Free(w[0]);
            transform::Set(w[0], ch, std::string(ch) == "x" || std::string(ch) == "y" ? transform::Get(w[0], ch, 0) + v : v, 0);
            still(std::string("set ") + ch);
        }
        Check(bad.empty(), "Anchors: turning, scaling, moving or fading a Widget leaves what hangs on it alone, also two deep", bad);

        // Each checkmark alone: that transform is taken over, two deep as well, and nothing else is.
        bad.clear();
        w[0]->props.erase("opacity");
        const std::pair<const char*, const char*> marks[] = { { "x", "move" }, { "y", "move" }, { "scale", "scale" }, { "rotation", "turn" }, { "opacity", "fade" } };
        for (const char* mark : { "move", "scale", "turn", "fade" }) {
            for (int i = 1; i < 3; ++i) for (const char* m : { "move", "scale", "turn", "fade" }) w[i]->PutProp(std::string("anchor.take.") + m, std::string(m) == mark ? "1" : "0");
            for (auto& [ch, takes] : marks) {
                double v = 0;
                for (auto& [c0, v0] : kAll) if (std::string(c0) == ch) v = v0;
                Hold(w[0], ch, v);
                const anim::Pose lead = anim::PoseAt(part[0], 0, boundsOf);
                for (int i = 1; i < 3; ++i) {
                    const anim::Pose p = anim::PoseAt(part[i], 0, boundsOf);
                    const bool same = std::fabs(p.a - lead.a) + std::fabs(p.b - lead.b) + std::fabs(p.e - lead.e) + std::fabs(p.f - lead.f) + std::fabs(p.opacity - lead.opacity) < 1e-6;
                    const bool none = !p.moved && p.opacity == 1;
                    if (std::string(takes) == mark ? !same : !none) bad += std::string(mark) + " on, animated " + ch + ": Widget " + std::to_string(i) + (same ? " takes it over; " : none ? " doesn't; " : " takes something else over; ");
                }
                Free(w[0]);
            }
        }
        // Editing takes along what the checkmarks say, and nothing else.
        for (const char* m : { "move", "scale", "turn", "fade" }) w[1]->PutProp(std::string("anchor.take.") + m, std::string(m) == "turn" ? "0" : "1");
        w[2]->PutProp("anchor.to", part[1]->id);
        {   // the row with its checkmarks, to look at
            app().Select(w[1]);
            RedrawWindow(S.win->props.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            S.win->props.Reveal("anchor.to");
            for (int k = 0; k < 2; ++k) RedrawWindow(S.win->props.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            Shot("anchor_checkmarks", S.win->props.hwnd());
            app().Select({});
        }
        for (const char* m : { "move", "scale", "turn", "fade" }) w[2]->PutProp(std::string("anchor.take.") + m, "1");
        const auto l1 = Bounds(part[1]).l, l2 = Bounds(part[2]).l;
        transform::Set(w[0], "x", transform::Get(w[0], "x", 0) + 40, 0);
        if (std::fabs(Bounds(part[1]).l - l1 - 40) > 0.01 || std::fabs(Bounds(part[2]).l - l2 - 40) > 0.01) bad += "editing the position isn't followed; ";
        const Rect r1 = Bounds(part[1]);
        transform::Set(w[0], "rotation", transform::Get(w[0], "rotation", 0) + 30, 0);
        if (std::fabs(Bounds(part[1]).l - r1.l) + std::fabs(Bounds(part[1]).t - r1.t) > 0.01) bad += "editing the rotation turns what hangs on it with the checkmark off; ";
        if (!anim::Circle(w[0], w[2]) || anim::Circle(w[2], w[0])) bad += "circles aren't seen; ";
        // The addon does the same: every transform at once, on the first, where Live shows the other two (the last hangs on a part).
        w[1]->PutProp("anchor.take.turn", "1");
        for (auto& [ch, v] : kAll) Hold(w[0], ch, v);
        app().Changed("All");
        live::Start(app().doc);
        for (const ULONGLONG t0 = GetTickCount64(); live::Now() != live::State::Running && live::Now() != live::State::Failed && GetTickCount64() - t0 < 60000;) Sleep(15);
        const unsigned first = live::Count();
        for (const ULONGLONG t0 = GetTickCount64(); live::Count() < first + 5 && GetTickCount64() - t0 < 10000;) Sleep(15);
        std::string exported;
        paths::ReadFile(paths::Support(L"Live\\Interface\\AddOns\\Formalize_Addon\\Export.lua"), exported);
        if (const auto screen = live::Latest(); !screen) bad += "Live shows nothing (" + Narrow(live::Say()) + "); ";
        else for (int i = 0; i < 3; ++i) {
            const Vec2 at = anim::PoseAt(part[i], 0, boundsOf).Apply(Bounds(part[i]).Center());
            double nearest = 1e9, a = 0, turn = 0, step = 0, round = 360;
            for (const live::Item& it : screen->items) {
                if (it.kind != live::Item::Picture) continue;
                if (const double d = Dist(at, { it.l + it.w / 2.0, it.t + it.h / 2.0 }); d < nearest) { nearest = d; a = it.a; turn = Turned(it, exported, step, round); }
            }
            if (nearest > 2 || std::fabs(a - 0.45) > 0.02 || std::fabs(std::remainder(turn - 28, round)) > step / 2 + 0.5)
                bad += "Live: Widget " + std::to_string(i) + " is " + std::to_string(nearest) + " px off, opacity " + std::to_string(a) + ", turned " + std::to_string(turn) + "; ";
        }
        if (!live::Errors().empty()) bad += "addon errors: " + live::Errors();
        live::Stop();
        Free(w[0]);
        Check(bad.empty(), "Anchors: each checkmark takes over its own transform and no other, two deep, on a Widget or a part, animated and edited", bad);
        Json j; std::string err;
        if (Json::Parse(g_was, j)) app().doc.FromJson(j, err);
        app().SelectNone();
        app().hist.Reset();
        c.ResetView();
        g_was.clear();
    });
}

} // namespace fz::selftest::kit
