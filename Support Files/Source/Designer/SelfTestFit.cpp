// The self-test's part for other aspect ratios (FZ_TEST_ONLY=fit): every preset there is, in each of its layouts, on
// every page the Designer offers: nothing leaves the page, nothing meets that stood apart, and 16:9 again is exactly
// what it was. New presets are found by themselves.
#include "SelfTestKit.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/PresetCopies.h"
#include "Export/Export.h"
#include "Tools/FitPage.h"
#include "Tools/Modes.h"
#include "Tools/Layouts.h"
#include "Tools/Transform.h"
#include "Ui/CanvasPanel.h"
#include <cmath>
#include <filesystem>

namespace fz::selftest::kit {

namespace {

struct Spot { std::string name; Rect r; bool shown = true; };

// Where every Widget of the page stands in a layout, with all members of its group.
std::vector<Spot> Spots(const Document& d, Node* ui, const std::string& id, const std::vector<Node*>& which) {
    std::vector<Spot> out;
    (void)d;
    for (Node* w : which) {
        layouts::Place p;
        if (!layouts::PlaceOf(ui, w, id, p)) { out.push_back({ w->name, {}, false }); continue; }
        const Rect b = transform::Box(w);
        const double k = p.scale / std::max(0.01, w->PropNum("xf.scale", 100));
        out.push_back({ w->name, layouts::Whole(w, { p.x, p.y, p.x + b.W() * k, p.y + b.H() * k }, p.scale), p.shown });
    }
    return out;
}
bool Out(const Rect& r, double w, double h) { return r.l < -1 || r.t < -1 || r.r > w + 1 || r.b > h + 1; }

void Page(Document& d, const char* aspect) {
    const double was = d.screen.width;
    d.screen.aspect = aspect;
    d.screen.Recalc();
    fitpage::To(d, was);
}

} // namespace

std::wstring OwnPackage() {
    FZ_TRACE();
    static std::wstring made;
    if (!made.empty() && paths::Exists(paths::Join(made, L"design.fpf"))) return made;
    const std::wstring from = paths::Support(L"Presets\\Store\\Slant Static"), to = paths::Join(S.folder, L"own_package");
    paths::EnsureDir(to);
    std::string b, err;
    for (const wchar_t* f : { L"thumbnail.png", L"info.txt" }) { paths::ReadFile(paths::Join(from, f), b); paths::WriteFileAtomic(paths::Join(to, f), b); }
    Json j;
    Document d;
    paths::ReadFile(paths::Join(from, L"design.fpf"), b);
    Json::Parse(b, j);
    d.FromJson(j, err);
    int i = 0;
    d.Walk([&](Node* n) { if (n->shape) { const Rect r = n->shape->Bounds(); n->shape->Transform(r, { r.l, r.t, r.l + r.W() * (++i % 2 ? 1.31 : 0.77), r.b }); } });
    paths::WriteFileAtomic(paths::Join(to, L"design.fpf"), d.ToJson().Dump());
    return made = to;
}

void AddFitSteps() {
    FZ_TRACE();
    S.steps.push_back([] {
        std::string left, meets, home;
        int presets = 0, pages = 0;
        std::error_code ec;
        for (auto& f : std::filesystem::directory_iterator(std::filesystem::path(Root()) / L"Formalize Designer/Support Files/Source/Designer/Support/Files/Presets/Store", ec)) {
            std::string text, err;
            Json j;
            Document d;
            if (!paths::ReadFile((f.path() / L"design.fpf").wstring(), text) || !Json::Parse(text, j) || !d.FromJson(j, err)) continue;
            Node* ui = d.roots.empty() ? nullptr : d.roots[0].get();
            if (!ui) continue;
            ++presets;
            const std::string name = Narrow(f.path().filename().wstring());
            const std::string aspect = d.screen.aspect;
            const std::vector<Node*> which = layouts::Widgets(d, ui);
            std::vector<std::vector<Spot>> was;
            for (auto& e : layouts::Of(ui)) was.push_back(Spots(d, ui, e.id, which));
            if (aspect != "16:9") home += name + " is made for " + aspect + "; ";
            const double w0 = d.screen.width, h0 = d.screen.height;
            // one after the other, not back in between: what was made for 16:9 stays the measure
            for (const char* a : { "4:3", "5:4", "3:2", "1:1", "16:10", "17:9", "64:27", "43:18", "24:10", "32:10", "32:9", "48:9", "48:10" }) {
                Page(d, a);
                ++pages;
                size_t l = 0;
                for (auto& e : layouts::Of(ui)) {
                    const std::vector<Spot> now = Spots(d, ui, e.id, which);
                    const std::vector<Spot>& old = was[l++];
                    for (size_t i = 0; i < now.size(); ++i) {
                        if (!now[i].shown) continue;
                        if (Out(now[i].r, d.screen.width, d.screen.height) && !Out(old[i].r, w0, h0)) left += name + " " + a + " " + e.name + ": " + now[i].name + "; ";
                        for (size_t k = i + 1; k < now.size(); ++k)
                            if (now[k].shown && now[i].r.Inset(1.5).Intersects(now[k].r.Inset(1.5)) && !old[i].r.Inset(0.5).Intersects(old[k].r.Inset(0.5)))
                                meets += name + " " + a + " " + e.name + ": " + now[i].name + " / " + now[k].name + "; ";
                    }
                }
            }
            Page(d, "16:9");
            size_t l = 0;
            for (auto& e : layouts::Of(ui)) {
                const std::vector<Spot> now = Spots(d, ui, e.id, which);
                for (size_t i = 0; i < now.size(); ++i) {
                    const Rect &p = now[i].r, &q = was[l][i].r;
                    if (now[i].shown != was[l][i].shown || std::fabs(p.l - q.l) + std::fabs(p.t - q.t) + std::fabs(p.r - q.r) + std::fabs(p.b - q.b) > 0.5) home += name + " " + e.name + ": " + now[i].name + "; ";
                }
                ++l;
            }
            d.Walk([&](Node* n) { for (auto& kv : n->props) if (kv.first.rfind("fit.", 0) == 0) { home += name + " keeps " + kv.first + "; "; return; } });
        }
        const std::string all = std::to_string(presets) + " presets, " + std::to_string(pages) + " pages. ";
        Check(presets > 20 && left.empty(), "Aspect ratio: every preset fits every page, in all layouts", all + left.substr(0, 700));
        Check(presets > 20 && meets.empty(), "Aspect ratio: nothing meets that stood apart", all + std::to_string(std::count(meets.begin(), meets.end(), ';')) + " pairs: " + meets.substr(0, 900));
        Check(presets > 20 && home.empty(), "Aspect ratio: 16:9 again is what it was", home.substr(0, 700));
    });
    // The store's other rule about presets: not as they are, not slightly changed, not for an upright window.
    S.steps.push_back([] {
        std::string bad;
        std::error_code ec;
        const std::filesystem::path folder = std::filesystem::path(Root()) / L"Formalize Designer/Support Files/Source/Designer/Support/Files/Presets/Store";
        const std::wstring fresh = paths::Join(S.folder, L"prints.json");
        copies::MakePrints(folder.wstring(), fresh);
        std::string a, b;
        paths::ReadFile(fresh, a);
        paths::ReadFile(paths::Support(L"Data\\preset_prints.json"), b);
        if (a.empty() || a != b) bad += "preset_prints.json is older than the presets (--make-prints); ";
        int least = 100;
        for (auto& f : std::filesystem::directory_iterator(folder, ec)) {
            std::string text, err;
            Json j;
            Document d;
            if (!paths::ReadFile((f.path() / L"design.fpf").wstring(), text) || !Json::Parse(text, j) || !d.FromJson(j, err)) continue;
            const std::string name = Narrow(f.path().filename().wstring());
            if (copies::Refusal(d).empty()) bad += name + " as it is passes; ";
            // slightly: other colours, names, another page, every fifth shape its own
            int i = 0;
            d.Walk([&](Node* n) {
                n->name += " mine";
                if (!n->shape) return;
                n->shape->fill = Color::Rgb(0x123456);
                n->shape->Translate({ 7, 3 });
                if (++i % 5 == 0 && !n->shape->points.empty()) { const Rect r = n->shape->Bounds(); n->shape->Transform(r, { r.l, r.t, r.l + r.W() * 1.7, r.b }); }
            });
            Page(d, "4:3");
            const int p = copies::Nearest(d).Percent();
            least = std::min(least, p);
            if (copies::Refusal(d).empty()) bad += name + " slightly changed passes (" + std::to_string(p) + "%); ";
            // heavily: most shapes are others
            i = 0;
            d.Walk([&](Node* n) { if (n->shape && ++i % 5 != 0) { const Rect r = n->shape->Bounds(); n->shape->Transform(r, { r.l, r.t, r.l + r.W() * 1.31, r.b }); } });
            if (const std::string no = copies::Refusal(d); !no.empty()) bad += name + " heavily changed is refused (" + no + "); ";
        }
        Document own;
        Node* ui = own.Create(Level::UI, nullptr, -1, "Own");
        Node* w = own.Create(Level::Widget, ui, -1, "Player Frame");
        for (int k = 0; k < 6; ++k) {
            Node* c = own.Create(Level::Component, w, -1, "Bar " + std::to_string(k));
            c->shape = std::make_unique<Shape>(*Plate()->shape);
            c->shape->Transform(c->shape->Bounds(), { 100, 100 + k * 40.0, 400 + k * 37.0, 130 + k * 41.0 });
        }
        if (const std::string no = copies::Refusal(own); !no.empty()) bad += "an own design is refused: " + no + "; ";
        own.screen.aspect = "9:16";
        own.screen.Recalc();
        if (copies::Refusal(own).find("upright") == std::string::npos) bad += "an upright window passes; ";
        Check(bad.empty(), "Store: presets as they are or slightly changed and designs for an upright window are refused, heavily changed ones aren't", "slightly: at least " + std::to_string(least) + "% the same. " + bad.substr(0, 900));
    });
    // On the canvas, as a user does it: pictures, one step to undo, a Widget moved by hand, one that spans the page, the export.
    S.steps.push_back([] {
        CanvasPanel& c = S.win->canvas;
        app().EnterMode(modes::Mode::Preview);
        std::string bad;
        const std::string was = app().doc.ToJson().Dump();
        for (const char* a : { "4:3", "1:1", "64:27", "32:9" }) {
            Page(app().doc, a);
            app().Changed("Aspect");
            c.ResetView();
            std::string n = a;
            for (char& ch : n) if (ch == ':') ch = '_';
            Shot("fit_" + n, c.hwnd());
        }
        const std::string lua = exporter::DesignToLua(app().doc, "Fit", true);
        if (lua.find("width=3840") == std::string::npos && lua.find("width = 3840") == std::string::npos) bad += "the export has another page; ";
        for (int i = 0; i < 4; ++i) app().Undo();
        if (app().doc.ToJson().Dump() != was) bad += "undo doesn't bring it back; ";
        Node* ui = app().doc.roots[0].get();
        Node* moved = ByName("Player Frame");
        Node* wide = app().doc.Create(Level::Widget, ui, -1, "Spans");
        Node* part = app().doc.Create(Level::Component, wide, -1, "Panel");
        part->shape = std::make_unique<Shape>(*Plate()->shape);
        part->shape->Transform(part->shape->Bounds(), { 60, 500, 1860, 520 });
        Page(app().doc, "64:27");
        const Rect b = transform::Box(wide);
        if (std::fabs(b.l - 60) > 0.5 || std::fabs(b.r - (app().doc.screen.width - 60)) > 0.5 || std::fabs(b.H() - 20) > 0.5) bad += "what spans the page doesn't get wider with it (" + FormatNumber(b.l, 1) + " to " + FormatNumber(b.r, 1) + "); ";
        for (Node* s : { moved }) transform::Set(s, "x", transform::Get(s, "x", 0) + 50, 0);
        const double put = transform::Box(moved).l;
        Page(app().doc, "16:9");
        Page(app().doc, "64:27");
        if (std::fabs(transform::Box(moved).l - put) > 0.5) bad += "what was moved by hand isn't kept; ";
        Check(bad.empty(), "Aspect ratio: undo, a Widget that spans the page, one moved by hand, the export", bad);
        Json j; std::string err;
        if (Json::Parse(was, j)) app().doc.FromJson(j, err);
        app().SelectNone();
        app().hist.Reset();
        app().EnterMode(modes::Mode::Edit);
        c.ResetView();
    });
}

} // namespace fz::selftest::kit
