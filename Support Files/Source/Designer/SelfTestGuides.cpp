// The self-test's part for the recommended sizes (FZ_TEST_ONLY=guides): every type of Widget has one, none covers
// another or the page, Tall / Wide works and is kept with the project, and nothing of them is in the design.
#include "SelfTestKit.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/Catalog.h"
#include "Data/UploadRules.h"
#include "Export/Export.h"
#include "Tools/Modes.h"
#include "Ui/CanvasPanel.h"
#include "Ui/SizeGuides.h"
#include <set>

namespace fz::selftest::kit {

namespace {

const guides::Guide* Of(const std::string& type) {
    FZ_TRACE();
    for (const guides::Guide& q : guides::All(app().doc)) if (q.type == type) return &q;
    return nullptr;
}
bool Button(const std::string& id, Rect& r) {
    FZ_TRACE();
    RedrawWindow(S.win->canvas.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    for (const Hit& h : S.win->canvas.ui.Hits()) if (h.id == id) { r = h.r; return true; }
    return false;
}
std::string Overlaps() {
    FZ_TRACE();
    const auto& all = guides::All(app().doc);
    std::string bad;
    for (size_t i = 0; i < all.size(); ++i) {
        const Rect a = all[i].cell.Inset(0.01);
        if (a.r > -1 || all[i].at.r > all[i].cell.r + 0.01 || all[i].at.b > all[i].cell.b + 0.01 || all[i].at.W() < 1 || all[i].at.H() < 1) bad += " " + all[i].type + " (place)";
        for (size_t k = i + 1; k < all.size(); ++k) if (a.Intersects(all[k].cell.Inset(0.01))) bad += " " + all[i].type + "/" + all[k].type;
    }
    return bad;
}
std::string g_lua, g_doc;
Vec2 g_offset;
double g_zoom = 1;

} // namespace

void AddGuideSteps() {
    FZ_TRACE();
    S.steps.push_back([] {
        app().EnterMode(modes::Mode::Edit);
        app().opt.guides = true;
        g_offset = S.win->canvas.offset;
        g_zoom = S.win->canvas.zoom;
        g_lua = exporter::DesignToLua(app().doc, "Guides", true);
        g_doc = app().doc.ToJson().Dump();
        std::string missing;
        std::set<std::string> have;
        for (const guides::Guide& q : guides::All(app().doc)) have.insert(q.type);
        for (const CatalogEntry& e : Catalog::Get("frame_types").Entries()) if (e.id != "UI" && !have.count(e.id)) missing += " " + e.id;   // (UI: the page itself)
        std::string shown;
        guides::SetAll(app().doc, true);
        for (const guides::Guide& q : guides::All(app().doc)) if ((q.group == L"Unit Frames") != q.wide || q.choice != q.wide) shown += " " + q.type;
        guides::SetAll(app().doc, false);
        Rect none;
        S.win->canvas.zoom = 1;
        S.win->canvas.CenterOn(Of("Quest Tracker")->at);
        if (Button("guide:Quest Tracker", none)) shown += " (a button at the Quest Tracker)";
        Check(shown.empty(), "Recommended sizes: only the unit frames have a Tall and a Wide form", shown);
        Check(missing.empty() && have.size() > 100, "Recommended sizes: every type of Widget has one", std::to_string(have.size()) + missing);
        const std::string tall = Overlaps();
        guides::SetAll(app().doc, true);
        const std::string wide = Overlaps();
        guides::SetWide(app().doc, "Party Frames", false);
        guides::SetWide(app().doc, "Raid Frames", false);
        const std::string mixed = Overlaps();
        const int res = app().doc.screen.res;
        app().doc.screen.res = 1440;
        app().doc.screen.Recalc();
        const std::string large = Overlaps();
        app().doc.screen.res = res;
        app().doc.screen.Recalc();
        guides::SetAll(app().doc, false);
        Check(tall.empty() && wide.empty() && mixed.empty() && large.empty(), "Recommended sizes: left of the page, none covers another (tall, wide, mixed, 1440p)", (tall + wide + mixed + large).substr(0, 300));
    });
    S.steps.push_back([] {
        CanvasPanel& c = S.win->canvas;
        const guides::Guide* q = Of("Party Frames");
        c.zoom = 1;
        c.CenterOn(q->at);
        const int w = q->w, h = q->h;
        Rect r;
        const bool there = Button("guide:Party Frames", r);
        Shot("Recommended size tall");
        if (there) Click(c, r.Center());
        q = Of("Party Frames");
        const bool wide = q->wide && q->w > w && q->h < h && !Of("Player Frame")->wide;
        c.CenterOn(q->at);
        Button("guide:Party Frames", r);
        Shot("Recommended size wide");
        Check(there && wide && app().hist.Dirty(), "Recommended sizes: a click on its button makes one Wide, the others stay Tall", std::to_string(w) + "x" + std::to_string(h) + " -> " + std::to_string(q->w) + "x" + std::to_string(q->h));
        // kept with the project
        Document back;
        std::string err;
        Json j;
        const bool read = Json::Parse(app().doc.ToJson().Dump(), j) && back.FromJson(j, err);
        std::string shared = app().doc.ToJson().Dump();
        rules::StripFile(shared, nullptr);
        Check(read && guides::Wide(back, "Party Frames") && !guides::Wide(back, "Player Frame"), "Recommended sizes: Tall / Wide is saved with the project", err);
        Check(shared.find("guides.") == std::string::npos, "Recommended sizes: a design that is shared doesn't carry them", "");
        Check(exporter::DesignToLua(app().doc, "Guides", true) == g_lua, "Recommended sizes: the export is the same", "");
        app().Undo();
        const bool undone = !guides::Wide(app().doc, "Party Frames");
        Check(undone, "Recommended sizes: undo takes the choice back", "");
    });
    S.steps.push_back([] {
        // Selecting over them picks nothing: a click on an outline, and a box dragged round several.
        CanvasPanel& c = S.win->canvas;
        app().SetTool(ToolId::Select);
        app().Select({});
        const guides::Guide* q = Of("Boss Frames");
        c.zoom = 0.7;
        c.CenterOn(q->at);
        RedrawWindow(c.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        const std::string before = app().doc.ToJson().Dump();
        Click(c, c.ToScreen({ q->at.l, q->at.Center().y }));
        Click(c, c.ToScreen(q->at.Center()));
        const bool click = app().selected.empty();
        Drag(c, c.ToScreen({ q->at.l + 20, q->at.t + 20 }), c.ToScreen({ q->at.r - 20, q->at.b - 20 }));
        Check(click && app().selected.empty() && app().doc.ToJson().Dump() == before, "Recommended sizes: clicks and boxes over them pick and change nothing", "");
        // Not in Preview; hidden by the button, back by the option.
        app().EnterMode(modes::Mode::Preview);
        Rect r;
        const bool preview = Button("guide:Boss Frames", r);
        app().EnterMode(modes::Mode::Edit);
        const bool edit = Button("guide:Boss Frames", r);
        const Rect all = guides::Bounds(app().doc);
        c.CenterOn({ all.r - 300, all.t, all.r, all.t + 100 });
        Rect hide;
        const bool can = Button("guides.hide", hide);
        Shot("Recommended sizes heading");
        if (can) Click(c, hide.Center());
        c.CenterOn(q->at);
        const bool hidden = !app().opt.guides && !Button("guide:Boss Frames", r);
        app().opt.guides = true;
        const bool again = Button("guide:Boss Frames", r);
        Check(!preview && edit && can && hidden && again, "Recommended sizes: only in Edit, and they can be hidden", "");
        for (const double away : { 0.09, 0.35 }) {
            c.zoom = away;
            c.offset = {};
            const Vec2 at = c.ToScreen({ all.r, all.t });
            c.offset = Vec2{ c.Content().r - 30, c.Content().t + 30 } - at;
            c.Invalidate();
            Shot("Recommended sizes from afar");
        }
        LARGE_INTEGER f, a, b;
        QueryPerformanceFrequency(&f);
        auto paint = [&] {
            QueryPerformanceCounter(&a);
            for (int i = 0; i < 10; ++i) RedrawWindow(c.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            QueryPerformanceCounter(&b);
            return (double)(b.QuadPart - a.QuadPart) * 100 / (double)f.QuadPart;
        };
        c.ResetView();
        app().opt.guides = false;
        const double without = paint();
        app().opt.guides = true;
        const double with = paint();
        Check(with < without * 1.25 + 2, "Recommended sizes: no cost where they aren't in view", FormatNumber(without, 1) + " / " + FormatNumber(with, 1) + " ms");
        guides::SetAll(app().doc, false);
        c.offset = g_offset;
        c.zoom = g_zoom;
        c.Invalidate();
    });
}

} // namespace fz::selftest::kit
