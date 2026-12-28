// The self-test's part for anchored and repeated parts (FZ_TEST_ONLY=anchors): what turns, scales, moves or fades
// does so alone. The members of a group (party, raid, boss, arena) are copies of the first: each has its own pose,
// never swung round the first one's. A Widget that hangs on another follows its place and nothing else.
#include "SelfTestKit.h"
#include "Anim/Keyframes.h"
#include "Anim/Pose.h"
#include "Core/Json.h"
#include "Core/Trace.h"
#include "Doc/ShapeGen.h"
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
        Json j; std::string err;
        if (Json::Parse(g_was, j)) app().doc.FromJson(j, err);
        app().SelectNone();
        app().hist.Reset();
        c.ResetView();
        g_was.clear();
    });
}

} // namespace fz::selftest::kit
