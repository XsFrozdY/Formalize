// The self-test's part for what is clicked (FZ_TEST_ONLY=actions): Blank Actions (made, named, picked, given an
// action, copied, saved, exported; outlined in Edit and nowhere else), and lines clicked along the line alone.
#include "SelfTestKit.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/ShapeGen.h"
#include "Export/Layout/Parts/Parts.h"
#include "Tools/Modes.h"
#include "Tools/Transform.h"
#include "Ui/CanvasPanel.h"
#include "Ui/PropertiesPanel.h"
#include "Ui/StructurePanel.h"
#include <cmath>
#include <filesystem>

namespace fz::selftest::kit {

namespace {

std::string g_was;

Node* Holder(const char* name) {
    Node* ui = app().doc.Create(Level::UI, nullptr, -1, "Action UI");
    return app().doc.Create(Level::Widget, ui, -1, name);
}

// Every colour of the canvas on a grid over a box: equal lists = it looks the same.
std::vector<COLORREF> Look(CanvasPanel& c, const Rect& box) {
    std::vector<COLORREF> v;
    for (double y = box.t - 6; y <= box.b + 6; y += box.H() / 6 + 1) for (double x = box.l - 6; x <= box.r + 6; x += box.W() / 6 + 1) v.push_back(PixelAt(c, c.ToScreen({ x, y })));
    for (double x = box.l; x <= box.r; x += 5) v.push_back(PixelAt(c, c.ToScreen({ x, box.t })));   // (its upper edge)
    return v;
}

sx::Design Exported(std::string* lua = nullptr, int* pictures = nullptr) {
    std::wstring err, rep;
    sx::Design des;
    static std::vector<std::unique_ptr<sx::Doc>> keep;   // (a design points into the document it was built from)
    keep.push_back(std::make_unique<sx::Doc>());
    if (!sx::FromDocument(app().doc, *keep.back(), err)) return des;
    des = sx::BuildDesign(*keep.back(), L"Actions");
    if (lua) {
        namespace fsys = std::filesystem;
        std::error_code ec;
        const std::wstring addon = paths::Join(S.folder, L"ActionAddon");
        fsys::remove_all(addon, ec);
        paths::EnsureDir(addon);
        sx::WriteDesign(des, addon, rep);
        for (auto& e : fsys::recursive_directory_iterator(addon, ec))
            if (e.path().extension() == ".lua") { std::string t; paths::ReadFile(e.path().wstring(), t); *lua += t; }
        fsys::remove_all(addon, ec);
    }
    if (pictures) for (auto& p : des.parents) for (auto& l : p.layers) if (!l.svg.empty()) ++*pictures;
    return des;
}

const sx::OutLayer* Layer(const sx::Design& d, const std::string& name) {
    for (auto& p : d.parents) for (auto& l : p.layers) if (l.name == Widen(name)) return &l;
    return nullptr;
}

bool Hit(const sx::OutLayer& l, double x, double y) {
    if (l.clickLine <= 0) return x >= l.x0 && x < l.x1 && y >= l.y0 && y < l.y1;
    for (auto& t : l.clickTiles) if (x >= l.x0 + t.x && x < l.x0 + t.x + t.w && y >= l.y0 + t.y && y < l.y0 + t.y + t.h) return true;
    return false;
}

Shape Line(const std::vector<Vec2>& pts, bool closed, double width) {
    Shape s;
    s.closed = closed;
    s.fillOn = false;
    s.strokeOn = true;
    s.strokeWidth = width;
    for (Vec2 p : pts) { PathPoint q; q.p = p; s.points.push_back(q); }
    s.EnsureIds();
    return s;
}

// How far the points where the game and the drawn line disagree lie from the line's edge at most (px).
double Worst(const sx::OutLayer& l, const Node* n) {
    const std::vector<Vec2> f = n->shape->Flatten(0.1);
    sx::Poly line;
    for (Vec2 v : f) line.push_back({ v.x, v.y });
    const double w = n->ClickWidth();
    const auto on = [&](double x, double y) { return sx::OnLine(line, n->shape->closed, w, (uint32_t)n->shape->cap, { x, y }); };
    const auto edgeWithin = [&](double x, double y, double d, bool in) {   // the line's edge lies that near
        for (int k = 0; k < 24; ++k) if (on(x + d * std::cos(k * 0.2618), y + d * std::sin(k * 0.2618)) != in) return true;
        return false;
    };
    double worst = 0;
    const Rect b = n->shape->Bounds();
    for (double y = b.t - w; y <= b.b + w; y += 1.7) for (double x = b.l - w; x <= b.r + w; x += 1.7) {
        const bool in = on(x, y);
        if (Hit(l, x, y) == in) continue;
        double d = 0.5;
        while (d < 40 && !edgeWithin(x, y, d, in)) d += 0.5;
        worst = std::max(worst, d);
    }
    return worst;
}

} // namespace

void AddActionSteps() {
    FZ_TRACE();
    S.steps.push_back([] {
        CanvasPanel& c = S.win->canvas;
        g_was = app().doc.ToJson().Dump();
        app().EnterMode(modes::Mode::Edit);
        app().SelectNone();
        app().doc.Clear();
        Node* w = Holder("Buttons");
        app().Changed("Holder");
        app().Select(w);
        S.win->tree.MakeNew("component.blank");
        Node* n = app().Primary();
        if (!Check2(n && n->Blank() && n->shape && n->shape->points.size() == 4, "Blank Action: New > Blank Action makes one with a place to click")) return;
        PropertiesPanel::Set(n, "@name", "Open Bags");
        PropertiesPanel::Set(n, "button.does", "bags");
        app().Changed("Blank");
        Check(n->name == "Open Bags" && n->KindLabel() == "Blank Action" && PropertiesPanel::Get(n, "@action") == "2" && PropertiesPanel::When(n, "role=button|role=blank"),
              "Blank Action: made from the New menu, named, and given an action like any button", n->KindLabel());

        // Picked from the Structure list, and on the canvas by a click inside it.
        const std::string id = n->id;
        const Rect box = n->shape->Bounds();
        c.ResetView();
        app().SelectNone();
        RedrawWindow(S.win->tree.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Rect row; int depth = 0;
        if (SelfTestAccess::RowBox(S.win->tree, "Open Bags", row, depth)) Click(S.win->tree, { row.r - 20, row.Center().y });
        const bool picked = app().Primary() && app().Primary()->id == id;
        app().SelectNone();
        const bool byClick = c.ComponentAt(box.Center(), false) == app().doc.Find(id);
        Check(picked && byClick, "Blank Action: picked from the layer list and on the canvas", std::string(picked ? "" : "not in the list ") + (byClick ? "" : "not on the canvas"));

        // Something to see under it still gets the click inside; its outline is its own.
        Node* under = app().doc.Create(Level::Component, w, 0, "Under");
        under->shape = std::make_unique<Shape>();
        shapegen::Make(*under->shape, "rectangle", { box.l + 20, box.t + 5, box.r - 20, box.b - 5 }, {});
        under->shape->fillOn = true;
        under->stack = 0;
        n = app().doc.Find(id);
        n->stack = 5;
        app().Changed("Under");
        const bool passes = c.ComponentAt(box.Center(), false) == under && c.ComponentAt({ box.l, box.Center().y }, false) == n;
        Check(passes, "Blank Action: doesn't stand in the way of what can be seen under it");

        // Edit outlines it, Preview and Live show nothing of it.
        app().SelectNone();
        const auto looks = [&](modes::Mode m) {
            app().EnterMode(m);
            n->visible = true; app().Changed("Shown");
            const auto a = Look(c, box);
            if (m == modes::Mode::Edit) Shot("blank_action_edit", c.hwnd());
            n->visible = false; app().Changed("Hidden");
            const auto b = Look(c, box);
            n->visible = true; app().Changed("Shown");
            return a != b;
        };
        const bool edit = looks(modes::Mode::Edit), preview = looks(modes::Mode::Preview);
        const bool caught = c.ComponentAt({ box.l, box.Center().y }, false) == n;
        app().EnterMode(modes::Mode::Edit);
        Check(edit && !preview && !caught, "Blank Action: a faint outline in Edit, nothing in Preview", std::string(edit ? "" : "no outline ") + (preview ? "seen in Preview " : "") + (caught ? "picked in Preview" : ""));

        // Copied, saved and read back.
        app().Select(n);
        app().Copy();
        app().Paste(false);
        Node* copy = app().Primary();
        const bool dup = copy && copy != n && copy->Blank() && copy->Prop("button.does") == "bags" && copy->shape && copy->shape->points.size() == 4;
        const std::string copyName = copy ? copy->name : "";
        Json j; std::string err;
        Document back;
        const bool read = Json::Parse(app().doc.ToJson().Dump(), j) && back.FromJson(j, err);
        const Node* again = read ? back.Find(id) : nullptr;
        Check(dup && again && again->Blank() && again->name == "Open Bags" && again->Prop("button.does") == "bags", "Blank Action: copied, saved and read back as it was",
              std::string(dup ? "" : "copy ") + (again ? "" : "file ") + err);

        // Exported: a button with its action and no picture at all, exactly as large as it was drawn.
        std::string lua;
        const sx::Design d = Exported(&lua);
        const sx::OutLayer* l = Layer(d, "Open Bags");
        const bool same = l && l->blank && l->svg.empty() && l->action == L"bags" && std::fabs(l->x0 - box.l) <= 1 && std::fabs(l->y1 - box.b) <= 1 && l->clickLine == 0;
        const size_t at = lua.find("name = \"Open Bags\"");
        const std::string text = at == std::string::npos ? lua.substr(0, 300) : lua.substr(at, 220);
        const bool written = text.find("blank = true") != std::string::npos && text.find("action = \"bags\"") != std::string::npos && text.substr(0, text.find("},")).find("svg") == std::string::npos;
        Check(same && written && Layer(d, copyName), "Blank Action: exported as a button without a picture", (same ? "" : "layer ") + text);
    });
    // Lines.
    S.steps.push_back([] {
        app().doc.Clear();
        Node* w = Holder("Lines");
        std::vector<Node*> all;
        const auto make = [&](const char* name, Shape s, bool blank) {
            Node* n = app().doc.Create(Level::Component, w, -1, name);
            n->shape = std::make_unique<Shape>(std::move(s));
            if (blank) PropertiesPanel::Set(n, "@action", "2"); else PropertiesPanel::Set(n, "role", "button");
            n->PutProp("button.does", "character");
            all.push_back(n);
            return n;
        };
        std::vector<Vec2> arc;
        for (int k = 0; k <= 40; ++k) { const double t = (200 + 220.0 * k / 40) * 3.14159265 / 180; arc.push_back({ 400 + 150 * std::cos(t), 300 + 150 * std::sin(t) }); }
        Node* bow = make("Bow", Line(arc, false, 14), false);
        Shape ring;
        shapegen::Make(ring, "circle", { 700, 150, 1000, 450 }, {});
        ring.fillOn = false; ring.strokeOn = true; ring.strokeWidth = 20;
        Node* circle = make("Ring", ring, false);
        make("Corner", Line({ { 100, 600 }, { 300, 600 }, { 300, 850 }, { 420, 960 } }, false, 12), true);
        Node* thin = make("Thin", Line({ { 600, 600 }, { 1000, 760 } }, false, 1), true);
        make("Thin level", Line({ { 600, 900 }, { 1000, 900 } }, false, 1), true);
        Shape curve = Line({ { 1200, 200 }, { 1500, 500 } }, false, 16);   // with handles, as the Draw tool makes it
        curve.points[0].out = { 260, 0 }; curve.points[1].in = { 0, -260 };
        Node* bent = make("Bent", curve, false);
        for (int cap = 1; cap < 4; ++cap) { Shape s = Line({ { 1200.0 + cap * 90, 700 }, { 1230.0 + cap * 90, 900 } }, false, 24); s.cap = (LineCap)cap; make(("Ends " + std::to_string(cap)).c_str(), s, false); }
        app().Changed("Lines");
        std::string bad, sizes;
        const auto measure = [&](const char* when) {
            const sx::Design d = Exported();
            for (Node* n : all) {
                const sx::OutLayer* l = Layer(d, n->name);
                if (!l || !n->ClicksLine() || l->clickTiles.empty()) { bad += n->name + " isn't clicked along its line; "; continue; }
                const double off = Worst(*l, n);
                sizes += n->name + " " + std::to_string(l->clickTiles.size()) + "/" + FormatNumber(off, 1) + " ";
                if (off > 2.01 || l->clickTiles.size() > sx::kMostClickTiles) bad += std::string(when) + n->name + ": " + FormatNumber(off, 1) + " px off in " + std::to_string(l->clickTiles.size()) + " pieces; ";
            }
            return d;
        };
        {
            const sx::Design d = measure("");
            const sx::OutLayer *b = Layer(d, "Bow"), *r = Layer(d, "Ring"), *t = Layer(d, "Thin");
            const Vec2 mid = circle->shape->Bounds().Center();
            Check(b && r && Hit(*b, 400, 150) && !Hit(*b, 400, 300) && Hit(*r, mid.x, mid.y - 150) && Hit(*r, mid.x + 150, mid.y) && !Hit(*r, mid.x, mid.y) && !Hit(*r, 710, 160),
                  "Lines: a click on a curved or closed line acts, one inside it but off the line doesn't");
            Check(t && Hit(*t, 800, 683) && Hit(*t, 800, 677) && !Hit(*t, 800, 690), "Lines: a thin line is 8 px wide to click");
        }
        // Turned, scaled, moved and a point dragged: the place follows.
        transform::Set(bow, "rotation", 37, 0);
        transform::Set(circle, "scale", 60, 0);
        transform::Set(thin, "x", 640, 0);
        bent->shape->points[1].p = { 1440, 420 };
        app().Changed("Edited");
        measure("edited ");
        Check(bad.empty(), "Lines: where they are clicked is the line as drawn, through curves, corners, ends, turns and edits (within 2 px)", bad + sizes);

        // What was a button before there was a choice, and what is filled, is clicked all over.
        bad.clear();
        Node* old = app().doc.Create(Level::Component, w, -1, "Old Cross");
        old->shape = std::make_unique<Shape>(Line({ { 100, 100 }, { 130, 130 } }, false, 4));
        old->PutProp("role", "button"); old->PutProp("button.does", "close");
        Shape fill; shapegen::Make(fill, "circle", { 40, 200, 90, 250 }, {}); fill.fillOn = true;
        Node* full = app().doc.Create(Level::Component, w, -1, "Filled");
        full->shape = std::make_unique<Shape>(fill);
        PropertiesPanel::Set(full, "role", "button");
        app().Changed("Buttons");
        std::string lua;
        const sx::Design d = Exported(&lua);
        for (const char* name : { "Old Cross", "Filled" }) {
            const sx::OutLayer* l = Layer(d, name);
            if (!l || l->clickLine > 0 || !l->clickTiles.empty() || !Hit(*l, (l->x0 + l->x1) / 2.0, l->y0 + 2)) bad += std::string(name) + "; ";
        }
        Check(bad.empty() && lua.find("clicks = {") != std::string::npos, "Lines: buttons from before, and filled ones, are clicked all over as they were", bad);
        paths::WriteFileAtomic(paths::Join(S.folder, L"actions.lua"), lua);
        Shot("click_lines", S.win->canvas.hwnd());
        Json j; std::string err;
        if (Json::Parse(g_was, j)) app().doc.FromJson(j, err);
        app().SelectNone();
        app().hist.Reset();
        S.win->canvas.ResetView();
        g_was.clear();
    });
}

} // namespace fz::selftest::kit
