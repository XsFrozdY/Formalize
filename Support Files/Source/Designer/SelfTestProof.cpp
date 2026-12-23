// Self-test steps (--selftest) for things that had no step of their own: "Check design" finds every
// fault it should (checklist 1.15), icons may use groups, transforms and arcs and every icon exists
// (1.17), the plugin manager (1.14), and the data catalogues in Support Files\Data (1.16).
#include "SelfTestKit.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/Catalog.h"
#include "Data/CheckDesign.h"
#include "Doc/ShapeGen.h"
#include "Plugins/PluginHost.h"
#include "Render/ImageOut.h"
#include "Render/SvgIcon.h"
#include <algorithm>

namespace fz::selftest::kit {

namespace {

Node* Part(Document& d, Node* in, const char* name, Rect r, bool action = false) {
    Node* c = d.Create(Level::Component, in, -1, name);
    c->action = action;
    Shape s;
    shapegen::Make(s, "rectangle", r, {});
    s.fillOn = true;
    c->shape = std::make_unique<Shape>(s);
    return c;
}

bool Says(const std::vector<Finding>& f, const char* text) {
    return std::any_of(f.begin(), f.end(), [&](const Finding& x) { return x.text.find(text) != std::string::npos; });
}

} // namespace

void AddProofSteps() {
    FZ_TRACE();
    auto& st = S.steps;

    st.push_back([] {
        Document d;
        Node* ui = d.Create(Level::UI, nullptr, -1, "Faulty");
        auto widget = [&](const char* name, const char* type) { Node* w = d.Create(Level::Widget, ui, -1, name); w->frameType = type; return w; };
        Node* a = widget("Bars", "Action Bars");
        Part(d, a, "Plate", { 100, 100, 300, 160 });
        Node* b = widget("Cover", "Player Unit Frame");
        Part(d, b, "Over", { 150, 110, 260, 150 });                               // over the action bars
        Node* off = widget("Off", "Target Unit Frame");
        Part(d, off, "Half", { -80, 400, 60, 440 });                              // off the page
        Node* bar = Part(d, off, "Health", { 0, 400, 50, 420 }, true);            // a bar without a path or a source
        bar->PutProp("role", "bar");
        Node* text = Part(d, off, "Label", { 0, 440, 20, 450 });                  // a text far too long for its box
        text->PutProp("role", "text"); text->PutProp("text.value", "A very long line of text {no.such.value}"); text->PutProp("text.size", "14");
        Node* twin = Part(d, off, "Twin", { 0, 460, 10, 470 });
        Part(d, off, "Twin 2", { 0, 480, 10, 490 })->name = twin->name;           // the same name twice
        Node* win = d.Create(Level::Window, ui, -1, "Window");
        Node* in = d.Create(Level::Widget, win, -1, "Inside"); in->frameType = "Settings Window";
        Part(d, in, "Back", { 600, 300, 900, 600 });                              // a Window on the page, no controls, no style parts
        const auto f = CheckDesign(d);
        std::string miss;
        const std::pair<const char*, const char*> want[] = {
            { "without a path", "bar path" }, { "goes off the page", "off the page" }, { "Something is drawn over", "over the action bars" },
            { "may not fit its box", "text fits" }, { "unknown value {no.such.value}", "unknown value" }, { "are named \"Twin\"", "names" },
            { "is a Window but lies on the page", "Window place" }, { "Style part \"panel\"", "style parts" }, { "No control for the setting", "setting keys" },
            { "has no Pack", "pack" }, { "doesn't say what it shows", "bar source" } };
        for (auto& w : want) if (!Says(f, w.first)) miss += std::string(w.second) + "; ";
        Check(miss.empty(), "Check design: finds bars without a path, overlaps, things off the page or over the action bars, texts too long, double names, missing style parts, controls and packs", miss);
        Document clean;
        Node* cu = clean.Create(Level::UI, nullptr, -1, "Clean"); cu->PutProp("pack", "ui");
        Node* cw = clean.Create(Level::Widget, cu, -1, "One"); cw->frameType = "Player Unit Frame";
        Part(clean, cw, "Plate", { 100, 100, 300, 160 });
        const auto none = CheckDesign(clean);
        Check(none.empty(), "Check design: a clean design has nothing to report", none.empty() ? "" : none[0].text);
    });

    st.push_back([] {
        // a square drawn only through nested groups, transforms and arcs: scaled, moved and turned a quarter
        svg::RegisterBuiltIn("fz_selftest_icon", "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 32 32\"><g transform=\"translate(16 16)\"><g transform=\"rotate(90) scale(2)\">"
                             "<path d=\"M-6,-2 A2,2 0 0 1 -2,-2 V2 A2,2 0 0 1 -6,2 Z\" fill=\"#FF0000\"/></g></g></svg>");
        std::vector<BYTE> px;
        const bool drew = imageout::Render(64, 64, [](ID2D1RenderTarget* rt) { svg::Draw(rt, "fz_selftest_icon", { 0, 0, 64, 64 }, 1); }, px);
        auto red = [&](int x, int y) { const BYTE* p = px.data() + ((size_t)y * 64 + x) * 4; return p[2] > 200 && p[3] > 200; };
        // its middle lies at (0, -4) x 2 turned a quarter = straight above the icon's centre
        const bool ok = drew && red(32, 16) && red(26, 14) && !red(32, 48) && !red(10, 16) && !red(54, 16);
        Check(ok, "Icons: SVG groups, transforms (nested) and arcs are drawn");
        std::string miss;
        for (const char* n : { "copy", "draw", "element", "export", "eye", "eye_off", "help", "load", "navigate", "new", "options", "paste", "presets", "pathing", "save", "save_as",
                               "select", "share", "stretch", "vfx", "timeline", "keyframe", "graph", "trigger", "play", "pause", "stack", "check", "undock", "dock", "text",
                               "designer_app", "addon_app", "file_fpf", "file_fbf", "file_faf", "file_fdpi", "file_fbpi", "file_fapi" })
            if (!svg::Has(n) || !paths::Exists(paths::Support(L"Icons\\" + Widen(n) + L".svg"))) miss += std::string(n) + " ";
        Check(miss.empty(), "Icons: every toolbar, panel, app and file icon is there, as SVG in Support Files\\Icons", miss);
        std::vector<std::vector<BYTE>> seen;
        bool apart = true;
        for (const char* n : { "designer_app", "addon_app", "file_fpf", "file_fbf", "file_faf", "file_fdpi", "file_fbpi", "file_fapi" }) {
            std::vector<BYTE> p;
            imageout::Render(48, 48, [n](ID2D1RenderTarget* rt) { svg::Draw(rt, n, { 0, 0, 48, 48 }, 1); }, p);
            if (std::find(seen.begin(), seen.end(), p) != seen.end()) apart = false;
            seen.push_back(p);
        }
        Check(apart, "Icons: the Designer, the addon and each kind of Formalize file have an icon of their own");
    });

    st.push_back([] {
        MainWindow& w = *S.win;
        plugins::Info good, bad;
        good.file = L"Z:\\selftest\\good.fdpi"; good.name = L"Selftest Good";
        bad.file = L"Z:\\selftest\\bad.fdpi"; bad.name = L"Selftest Bad"; bad.error = L"crashed"; bad.enabled = false;
        const auto keep = plugins::List();
        plugins::List() = { good, bad };
        const bool was = w.props.showOptions;
        w.props.showOptions = true;
        const double scroll = SelfTestAccess::PropsScroll(w.props);
        bool sawGood = false, sawBad = false;
        for (double at = 0; at < 1600 && !(sawGood && sawBad); at += 200) {
            SelfTestAccess::PropsScroll(w.props) = at;
            app().Refresh();
            RedrawWindow(w.props.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            for (auto& h : w.props.ui.Hits()) {
                if (h.id.find("Selftest Good") != std::string::npos) sawGood = true;
                if (h.id.find("Selftest Bad") != std::string::npos && h.id.find("crashed") != std::string::npos) sawBad = true;
            }
        }
        SelfTestAccess::PropsScroll(w.props) = scroll;
        plugins::List() = keep;
        w.props.showOptions = was;
        app().Refresh();
        Check(sawGood && sawBad, "Options: the plugin manager lists each plugin with its switch, and says why one was switched off");
    });

    st.push_back([] {
        std::string miss;
        for (const char* n : { "bar_sources", "text_sources", "frame_types", "setting_keys", "settings_sections" })
            if (Catalog::Get(n).Entries().empty() || !paths::Exists(paths::Support(L"Data\\" + Widen(n) + L".txt"))) miss += std::string(n) + " ";
        std::string api, comps, ref;
        Json j;
        paths::ReadFile(paths::Support(L"Data\\api.json"), api);
        paths::ReadFile(paths::Support(L"Data\\wow_components.txt"), comps);
        paths::ReadFile(paths::Support(L"Data\\wow_reference.txt"), ref);
        if (!Json::Parse(api, j, nullptr) || api.find("\"UnitHealth\"") == std::string::npos) miss += "api ";
        if (std::count(comps.begin(), comps.end(), '\n') < 500) miss += "components ";
        if (ref.size() < 5000) miss += "reference ";
        // every kind of source the checklist names
        auto has = [&](const char* list, const std::string& id) { if (!Catalog::Get(list).Find(id)) miss += id + " "; };
        std::vector<std::string> units = { "player", "target", "targettarget", "focus", "focustarget", "pet", "raid" };
        for (int k = 1; k <= 5; ++k) { units.push_back("boss" + std::to_string(k)); units.push_back("arena" + std::to_string(k)); if (k < 5) units.push_back("party" + std::to_string(k)); }
        for (auto& u : units) for (const char* s : { "health", "power", "cast", "threat" }) has("bar_sources", "uf." + u + "." + s);
        for (const char* s : { "uf.player.xp", "uf.player.xp.rested", "uf.player.reputation", "mirror.breath", "mirror.fatigue", "meter.row", "threat.percent", "quest.progress", "aura.time" }) has("bar_sources", s);
        for (const char* s : { "value", "row.label", "bags.money", "bags.free", "chat.last", "chat.channel", "chat.tab", "quest.count", "quest.title", "quest.objective", "map.zone", "map.subzone", "map.coords",
                               "minimap.zone", "clock.time", "clock.date", "meter.title", "meter.top", "meter.dps", "threat.tank", "threat.percent", "system.fps", "system.latency", "setting:general.scale" }) has("text_sources", s);
        Check(miss.empty(), "Data: every catalogue is in Support Files\\Data, with every bar, text and settings source", miss);
        std::string group;
        for (const char* g : { "Unit Frames/", "Bars/", "Maps/", "Widgets/", "Windows/", "General/" }) {
            bool any = false;
            for (auto& e : Catalog::Get("settings_sections").Entries()) if (e.path.rfind(g, 0) == 0) any = true;
            if (!any) group += std::string(g) + " ";
        }
        Check(group.empty(), "Data: settings sections for unit frames, bars, maps, widgets, window skins and general settings", group);
    });
}

} // namespace fz::selftest::kit
