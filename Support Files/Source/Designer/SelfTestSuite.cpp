// The animation suite (--selftest; by itself: Build/suite.sh): every tool and everything that can be animated, on
// the heaviest preset there is, with all of that preset around it, in Edit, Preview and Live.
#include "SelfTestKit.h"
#include "Anim/Keyframes.h"
#include "Anim/Trigger.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/EffectParams.h"
#include "Data/Elements.h"
#include "Lua/LiveGame.h"
#include "Tools/Layouts.h"
#include "Tools/Modes.h"
#include "Ui/CanvasPanel.h"
#include "Ui/PopupMenu.h"
#include "Ui/TimelinePanel.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>

namespace fz::selftest::kit {

namespace {

std::string g_was;                       // the preset as it was opened
std::string g_shape, g_line, g_text;     // what the suite draws into it (ids)
Vec2 g_at;                               // where: a free place of the page, its top left

Node* Find(const std::string& id) { return id.empty() ? nullptr : app().doc.Find(id); }
void Draw(Panel& p) { RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); }
bool Pick(const char* icon, ToolId id) { return ClickButton(S.win->toolbar, icon) && app().tool == id; }

// What the canvas shows of a part of the page.
std::vector<COLORREF> Grab(const Rect& world) {
    CanvasPanel& c = S.win->canvas;
    Draw(c);
    RECT r; GetClientRect(c.hwnd(), &r);
    HDC sdc = GetDC(c.hwnd()), mdc = CreateCompatibleDC(sdc);
    BITMAPINFO bi{};
    bi.bmiHeader = { sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(mdc, bmp);
    PrintWindow(c.hwnd(), mdc, PW_CLIENTONLY | PW_RENDERFULLCONTENT);
    GdiFlush();
    const float s = c.Scale();
    const Vec2 a = c.ToScreen({ world.l, world.t }), b = c.ToScreen({ world.r, world.b });
    std::vector<COLORREF> out;
    for (int y = std::max(0, (int)(a.y * s)); y < std::min<int>(r.bottom, (int)(b.y * s)); ++y)
        for (int x = std::max(0, (int)(a.x * s)); x < std::min<int>(r.right, (int)(b.x * s)); ++x)
            out.push_back(((const COLORREF*)bits)[(size_t)y * r.right + x] & 0xFFFFFF);
    SelectObject(mdc, old); DeleteObject(bmp); DeleteDC(mdc); ReleaseDC(c.hwnd(), sdc);
    return out;
}
size_t Differ(const std::vector<COLORREF>& a, const std::vector<COLORREF>& b) {
    size_t n = a.size() == b.size() ? 0 : 1000000;
    for (size_t k = 0; k < std::min(a.size(), b.size()); ++k)
        n += std::abs((int)GetRValue(a[k]) - GetRValue(b[k])) + std::abs((int)GetGValue(a[k]) - GetGValue(b[k])) + std::abs((int)GetBValue(a[k]) - GetBValue(b[k])) > 12 ? 1 : 0;
    return n;
}
Rect Room() { return { g_at.x, g_at.y, g_at.x + 340, g_at.y + 200 }; }
// The canvas close up on the suite's items.
void CloseUp() {
    CanvasPanel& c = S.win->canvas;
    c.ResetView();
    const Rect r = Room();
    c.CenterOn(r);
    const Rect v = c.Client();
    c.ZoomAt(c.ToScreen(r.Center()), std::min(v.W() / (r.W() * 1.3), (v.H() - 60) / (r.H() * 1.3)) / c.zoom);
}
void At(double ms) { S.win->timeline.playing = false; S.win->timeline.playhead = ms; }

} // namespace

void AddSuiteSteps() {
    FZ_TRACE();
    auto& st = S.steps;
    MainWindow& w = *S.win;
    CanvasPanel& c = w.canvas;

    // Every tool of the toolbar, by its button, in the preset.
    st.push_back([&] {
        g_was = app().doc.ToJson().Dump();
        app().EnterMode(modes::Mode::Edit);
        app().SelectNone();
        c.ResetView();
        const Options keep = app().opt;
        app().opt.snapOn = false;
        std::string bad;
        if (!Free(340, 200, g_at)) { Check(false, "Suite: room for its items in the preset"); return; }
        const Vec2 o = g_at;
        CloseUp();
        const auto at = [&](double x, double y) { return W(o.x + x, o.y + y); };
        // Navigate
        const Vec2 view = c.offset;
        if (!Pick("navigate", ToolId::Navigate)) bad += "Navigate; ";
        Drag(c, { 300, 300 }, { 360, 330 });
        if (std::fabs(c.offset.x - view.x - 60) > 2) bad += "Navigate doesn't pan; ";
        Drag(c, { 360, 330 }, { 300, 300 });
        // Draw: a Region with a curve, and an open line
        if (!Pick("draw", ToolId::Draw)) bad += "Draw; ";
        Click(c, at(40, 60)); Drag(c, at(130, 40), at(160, 45)); Click(c, at(200, 80)); Click(c, at(60, 110)); Click(c, at(40, 60));
        if (Node* n = app().Primary(); n && n->shape && n->shape->closed) { g_shape = n->id; n->name = "Suite Shape"; } else bad += "Draw made no Region; ";
        app().SelectNone();
        Click(c, at(40, 150)); Drag(c, at(120, 130), at(150, 130)); Click(c, at(220, 160)); Key(c, VK_RETURN);
        if (Node* n = app().Primary(); n && n->shape && !n->shape->closed) { g_line = n->id; n->name = "Suite Line"; } else bad += "Draw made no line; ";
        Node* shape = Find(g_shape);
        if (!shape || !Find(g_line)) { app().opt = keep; Check(false, "Suite: every tool works in the preset", bad); return; }
        shape->action = true;
        shape->PutProp("role", "bar"); shape->PutProp("bar.source", "uf.player.health"); shape->PutProp("bar.color", "static");
        shape->shape->fillOn = true; shape->shape->fill = Color::Rgb(0xD04848);
        app().Changed("Suite bar");
        // Pathing
        app().Select(Find(g_shape));
        if (!Pick("pathing", ToolId::Pathing)) bad += "Pathing; ";
        { const auto& p = Find(g_shape)->shape->points; const Vec2 a = p[0].p, b = p[2].p; Click(c, W(a.x, a.y)); Click(c, W(b.x, b.y)); }
        if (!Find(g_shape)->shape->pathEnd.Valid() || Find(g_shape)->shape->barPath.size() < 2) bad += "Pathing made no path; ";
        // Stretch
        app().Select(Find(g_shape));
        if (!Pick("stretch", ToolId::Stretch)) bad += "Stretch; ";
        app().Select(Find(g_shape));
        const Rect b0 = Bounds(Find(g_shape));
        Drag(c, W(b0.r, b0.Center().y), W(b0.r + 30, b0.Center().y));
        if (std::fabs(Bounds(Find(g_shape)).W() - b0.W() - 30) > 3) bad += "Stretch; ";
        // Select
        if (!Pick("select", ToolId::Select)) bad += "Select; ";
        app().SelectNone();
        const Vec2 on = On(Find(g_shape));
        const Rect b1 = Bounds(Find(g_shape));
        Drag(c, W(on.x, on.y), W(on.x + 10, on.y + 6));
        if (!app().Primary() || app().Primary()->id != g_shape || std::fabs(Bounds(Find(g_shape)).l - b1.l - 10) > 2) bad += "Select doesn't move; ";
        // Text
        app().SelectNone();
        if (!Pick("text", ToolId::Text)) bad += "Text; ";
        Click(c, at(250, 60));
        if (c.Editing()) c.EndEdit(true);
        if (Node* n = app().Primary(); n && n->Prop("role") == "text") { g_text = n->id; n->PutProp("text.value", "Suite"); n->name = "Suite Text"; app().Changed("Text"); } else bad += "Text; ";
        app().SetTool(ToolId::Select);
        // Element and VFX, from their menus
        std::wstring file;
        std::error_code ec;
        for (auto& f : std::filesystem::recursive_directory_iterator(paths::Support(L"Presets\\Elements"), ec))
            if (file.empty() && f.path().extension() == L".fpf") file = f.path().wstring();
        const int n0 = CountNodes();
        app().SelectNone();
        g_menuTestPick = Narrow(file);
        ClickButton(w.toolbar, "element");
        if (CountNodes() <= n0) bad += "Element adds nothing; ";
        else app().Undo();
        app().Select(Find(g_shape));
        g_menuTestPick = "glow";
        ClickButton(w.toolbar, "vfx");
        if (Node* n = app().Primary(); !n || n->level != Level::Effect || n->parent != Find(g_shape)) bad += "VFX adds nothing; ";
        else app().Undo();
        g_menuTestPick.clear();
        app().opt = keep;
        Shot("suite_tools", c.hwnd());
        Check(bad.empty(), "Suite: every tool works in the preset (Navigate, Draw, Pathing, Stretch, Select, Text, Element, VFX)", bad);
    });

    // Every channel of a shape, and each of its points, moves the picture in Preview.
    st.push_back([&] {
        Node* n = Find(g_shape);
        if (!n) { Check(false, "Suite: keyframes (no shape)"); return; }
        app().EnterMode(modes::Mode::Preview);
        app().SelectNone();
        CloseUp();
        std::string bad;
        std::vector<std::string> channels;
        for (const auto& ch : anim::Channels(n)) channels.push_back(ch.id);
        for (const PathPoint& p : n->shape->points) for (bool y : { false, true }) channels.push_back(anim::PointChannel(p.id, y));
        int done = 0;
        for (const std::string& id : channels) {
            const auto ch = anim::ChannelNamed(n, id);
            const std::string prop = "anim." + id, was = n->Prop(prop);
            const double by = id == "opacity" ? -70 : id.find("scale") != std::string::npos ? 40 : 25;
            const auto mode = (anim::Interp)(done % (int)anim::Interp::Hold);
            const bool anchor = id.rfind("anchor", 0) == 0;   // (it is what the shape turns about)
            if (anchor) n->PutProp("anim.rotation", "0:40:0");
            anim::Write(n, id, { { 0, ch.def, mode }, { 1000, ch.def + by, mode }, { 2000, ch.def, mode } });
            At(1); const auto a = Grab(Room());
            At(1000); const auto b = Grab(Room());
            if (Differ(a, b) < 20) bad += id + "; ";
            n->PutProp(prop, was);
            if (anchor) n->PutProp("anim.rotation", "");
            ++done;
        }
        At(0);
        Check(bad.empty() && done > 8, "Suite: every channel and every point of a shape plays in Preview (" + std::to_string(done) + ")", "nothing moves: " + bad);
    });

    // Every Effect of the library shows in Preview.
    st.push_back([&] {
        Node* n = Find(g_shape);
        if (!n) { Check(false, "Suite: Effects (no shape)"); return; }
        const std::string kept = n->Prop("anim.x");
        n->PutProp("anim.x", "0:0:0;500:30:0;1000:0:0");   // (Echo and its like need something that moves)
        n->PutProp("anim.mode", "loop"); n->PutProp("anim.start", "0"); n->PutProp("anim.end", "1000");
        const double times[] = { 240, 730, 1390 };
        std::vector<std::vector<COLORREF>> plain;
        for (double t : times) { At(t); plain.push_back(Grab(Room())); }
        std::string bad;
        int kinds = 0;
        for (const std::string& entry : Split(fxp::Library(), ',')) {
            const std::string kind = entry.substr(entry.find('|') + 1);
            app().SetSelection({ Find(g_shape) });
            Node* fx = elements::AddEffect(kind);
            if (!fx) { bad += kind + " (not added); "; continue; }
            if (kind == "matte") fx->PutProp("fx.layer", g_line);
            const std::string id = fx->id;
            app().SelectNone();
            size_t most = 0;
            for (size_t k = 0; k < 3 && most < 20; ++k) { At(times[k]); most = std::max(most, Differ(plain[k], Grab(Room()))); }
            if (most < 20) bad += kind + "; ";
            app().doc.Remove(app().doc.Find(id));
            ++kinds;
        }
        n = Find(g_shape);
        n->PutProp("anim.x", kept);
        for (const char* k : { "anim.mode", "anim.start", "anim.end" }) n->PutProp(k, "");
        At(0);
        Check(bad.empty() && kinds > 20, "Suite: every Effect of the library shows in Preview (" + std::to_string(kinds) + ")", "not seen: " + bad);
    });

    // The timeline: scrub, play and pause, drag a keyframe, change its mode, move a segment, the graph.
    st.push_back([&] {
        Node* n = Find(g_shape);
        if (!n) { Check(false, "Suite: timeline (no shape)"); return; }
        app().EnterMode(modes::Mode::Edit);
        app().Select(n);
        anim::Write(n, "x", { { 0, 0 }, { 1000, 50 } });
        app().Changed("Suite keys");
        TimelinePanel& t = w.timeline;
        Draw(t);
        std::string bad;
        const Vec2 k0 = t.KeyPoint(0, 0), k1 = t.KeyPoint(0, 1000);
        const double px = (k1.x - k0.x) / 1000;
        const auto keys = [&] { return anim::Read(Find(g_shape), "x"); };
        Drag(t, k1, { k1.x + 500 * px, k1.y });
        if (keys().size() != 2 || std::fabs(keys()[1].ms - 1500) > 30) bad += "a keyframe can't be dragged; ";
        Draw(t);
        const Vec2 k2 = t.KeyPoint(0, 0);
        const auto m0 = keys()[0].mode;
        Mouse(t, WM_RBUTTONDOWN, k2, MK_RBUTTON); Mouse(t, WM_RBUTTONUP, k2);
        if (keys()[0].mode == m0) bad += "its mode doesn't change; ";
        const Rect body = t.Client();
        Drag(t, { k0.x + 300 * px, body.t + t.HeaderHeight() + 6 }, { k0.x + 700 * px, body.t + t.HeaderHeight() + 6 });
        if (std::fabs(t.playhead - 700) > 40) bad += "the ruler doesn't scrub (" + std::to_string(t.playhead) + "); ";
        t.playhead = 0;
        ClickButton(t, "play");
        Sleep(60); t.Tick(); Sleep(60); t.Tick();
        if (!t.playing || t.playhead < 30) bad += "Play; ";
        ClickButton(t, "pause");
        if (t.playing) bad += "Pause; ";
        if (!ClickButton(t, "graph") || !t.GraphShown()) bad += "graph; ";
        Shot("suite_graph", t.hwnd());
        ClickButton(t, "graph");
        At(0);
        Check(bad.empty(), "Suite: the timeline drags keyframes, changes modes, scrubs, plays, pauses and shows the graph", bad);
    });

    // All three layouts, drawn in Preview.
    st.push_back([&] {
        Node* ui = nullptr;
        app().doc.Walk([&](Node* n) { if (!ui && n->level == Level::UI) ui = n; });
        std::string bad;
        const auto all = ui ? layouts::Of(ui) : std::vector<layouts::Entry>{};
        const std::string was = ui ? layouts::Active(ui) : "";
        app().EnterMode(modes::Mode::Preview);
        app().SelectNone();
        c.ResetView();
        const auto& s = app().doc.screen;
        std::vector<std::vector<COLORREF>> seen;
        for (const auto& e : all) {
            layouts::Switch(app().doc, ui, e.id);
            At(500);
            seen.push_back(Grab({ 0, 0, (double)s.width, (double)s.height }));
            Shot("suite_layout_" + e.name, c.hwnd());
            for (size_t k = 0; k + 1 < seen.size(); ++k) if (Differ(seen[k], seen.back()) < 500) bad += e.name + " looks like " + all[k].name + "; ";
        }
        if (ui) layouts::Switch(app().doc, ui, was);
        At(0);
        Check(all.size() >= 3 && bad.empty(), "Suite: the preset's layouts switch in Preview, each its own", std::to_string(all.size()) + " layouts; " + bad);
    });

    // Live: the preset with all of that in it, and one moving text for every trigger, 60 seconds of the fight.
    st.push_back([&] {
        Node* text = Find(g_text);
        Node* shape = Find(g_shape);
        if (!text || !text->parent || !shape) { Check(false, "Suite: Live (no items)"); return; }
        const int inside = CountNodes();
        std::vector<std::string> modesOf;
        for (const std::string& m : Split(anim::TriggerChoices(), ',')) modesOf.push_back(m.substr(0, m.find('=')));
        for (size_t k = 0; k < modesOf.size(); ++k) {
            Node* t = app().doc.Create(Level::Component, text->parent, -1, "Suite " + modesOf[k]);
            t->props = text->props;
            t->shape = std::make_unique<Shape>(*text->shape);
            t->shape->Translate({ 0, 8.0 * (double)k });
            t->PutProp("text.value", "zz" + modesOf[k]);
            t->PutProp("anim.x", "0:0:0;500:30:0;1000:0:0");
            t->PutProp("anim.mode", "loop"); t->PutProp("anim.start", "0"); t->PutProp("anim.end", "1000");
            t->PutProp("anim.trigger", modesOf[k]);
            if (modesOf[k] == "during" || modesOf[k] == "event" || modesOf[k] == "after" || modesOf[k] == "stopon" || modesOf[k] == "stopduring") t->PutProp("anim.event", "casting");
            if (modesOf[k] == "command" || modesOf[k] == "toggle") t->PutProp("anim.command", "suite");
        }
        for (const char* kind : { "glow", "pulse", "sparkle" }) { app().SetSelection({ Find(g_shape) }); elements::AddEffect(kind); }
        app().SelectNone();
        app().Changed("Suite triggers");
        live::SetManual(true);
        c.SetLive(true);
        const ULONGLONG t0 = GetTickCount64();
        const auto step = [&] {
            const auto before = live::Latest();
            live::Step();
            while (live::Latest() == before && live::Now() != live::State::Failed && GetTickCount64() - t0 < 80000) Sleep(0);
            return live::Latest();
        };
        std::map<std::string, std::pair<float, float>> reach;
        std::string bad;
        bool combat = false, cast = false;
        double low = 1;
        size_t most = 0;
        for (int k = 0; k < 1500 && live::Now() != live::State::Failed && GetTickCount64() - t0 < 80000; ++k) {
            const auto s = step();
            if (!s) break;
            combat |= s->combat; cast |= s->casting; low = std::min(low, s->health); most = std::max(most, s->items.size());
            for (const auto& i : s->items) if (i.kind == live::Item::Text && i.what.rfind("zz", 0) == 0) {
                auto r = reach.emplace(i.what.substr(2), std::make_pair(i.l, i.l)).first;
                r->second = { std::min(r->second.first, i.l), std::max(r->second.second, i.l) };
            }
            if (k % 500 == 100) { for (int q = 0; q < 40; ++q) Draw(c); Shot("suite_live_" + std::to_string(k), c.hwnd()); }
        }
        if (live::Now() != live::State::Running) bad += "not running: " + Narrow(live::Say()) + "; ";
        if (!live::Errors().empty()) bad += "errors: " + live::Errors().substr(0, 600) + "; ";
        if (!combat || !cast || low > 0.9) bad += "no fight; ";
        for (const std::string& m : modesOf) {
            const auto r = reach.find(m);
            if (r == reach.end()) { bad += m + " isn't there; "; continue; }
            const bool moved = r->second.second - r->second.first > 5;
            if (m != "logic" && moved == (m == "command" || m == "toggle")) bad += m + (moved ? " plays without its command; " : " never plays; ");
        }
        c.SetLive(false);
        live::SetManual(false);
        Check(bad.empty() && inside > S.items, "Suite: Live plays the preset with everything in it: every trigger at its time, no errors", std::to_string(most) + " things; " + bad);
    });

    st.push_back([&] {
        app().EnterMode(modes::Mode::Edit);
        At(0);
        Json j;
        std::string err;
        const bool read = Json::Parse(g_was, j) && app().doc.FromJson(j, err);
        app().SelectNone();
        app().hist.Reset();
        app().SetTool(ToolId::Select);
        c.ResetView();
        Check(read && app().doc.ToJson().Dump() == g_was, "Suite: the preset is as it was", err + " " + std::to_string(CountNodes()) + " of " + std::to_string(S.items));
        g_was.clear();
    });
}

} // namespace fz::selftest::kit
