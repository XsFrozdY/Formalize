#include "Data/CheckDesign.h"
#include "Upload/LocalScan.h"
#include "Core/Trace.h"
#include "Data/Catalog.h"
#include "Data/TextTokens.h"
#include "Lua/LuaCheck.h"
#include "Core/Text.h"
#include <map>
#include <functional>
#include <set>

namespace fz {

namespace {
Rect BoundsOf(const Node* n) {
    FZ_TRACE();
    Rect r{ 1e18, 1e18, -1e18, -1e18 };
    std::function<void(const Node*)> add = [&](const Node* q) {
        if (q->shape && !q->shape->points.empty()) {
            Rect b = q->shape->Bounds();
            r.Add({ b.l, b.t });
            r.Add({ b.r, b.b });
        }
        for (auto& c : q->children) add(c.get());
    };
    add(n);
    return r;
}
bool Overlap(const Rect& a, const Rect& b) { return a.l < b.r && a.r > b.l && a.t < b.b && a.b > b.t; }
const char* kProtected[] = { "Action Bars", "Bags", "Bag Bar", "Micro Menu", "Pet Bar", "Stance Bar" };
} // namespace

std::vector<Finding> CheckDesign(const Document& doc) {
    FZ_TRACE();
    std::vector<Finding> out;
    auto add = [&](Finding::Severity s, const std::string& t, const Node* n) { out.push_back({ s, t, n ? n->id : "" }); };
    Rect page{ 0, 0, (double)doc.screen.width, (double)doc.screen.height };
    std::set<std::string> styleParts;
    std::set<std::string> controlKeys;

    doc.Walk([&](Node* n) {
        std::string path = doc.PathOf(n);
        // Names are unique within what holds them.
        std::map<std::string, int> names;
        for (auto& c : n->children) if (++names[c->name] == 2) add(Finding::Problem, "Two items are named \"" + c->name + "\" inside " + path + ".", c.get());

        if (n->level == Level::Component) {
            if (n->action) {
                // Every bar has a region and a path.
                if (!n->shape || !n->shape->closed || n->shape->points.size() < 3)
                    add(Finding::Blocker, path + " is a bar without a closed region.", n);
                else if (!n->shape->pathStart.Valid() || !n->shape->pathEnd.Valid() || n->shape->barPath.size() < 2)
                    add(Finding::Blocker, path + " is a bar without a path. Use Pathing to set its start and end.", n);
                if (n->Prop("bar.source").empty()) add(Finding::Problem, path + " doesn't say what it shows (Bar shows).", n);
            }
            std::string role = n->Prop("role");
            if (n->Blank()) {
                if (!n->shape || n->shape->points.size() < 2) add(Finding::Problem, path + " has no place to click. Draw its shape.", n);
                if (const std::string does = n->Prop("button.does"); does.empty() || does == "guess") add(Finding::Note, path + " doesn't say what a click does (Button does); it goes by its name.", n);
            }
            if (role == "text") {
                // Texts fit their boxes (estimated with the preview text).
                if (n->shape) {
                    Rect b = n->shape->Bounds();
                    double size = n->PropNum("text.size", 14);
                    std::string sample = ExpandText(n->Prop("text.value"), false, n->Prop("text.name", "setting"));
                    double est = sample.size() * size * 0.55;
                    if (size > b.H() + 1 || est > b.W() * 1.15)
                        add(Finding::Problem, path + ": the text may not fit its box.", n);
                }
                for (auto& tk : UnknownTokens(n->Prop("text.value")))
                    add(Finding::Problem, path + ": unknown value {" + tk + "}.", n);
            }
            if (role == "custom") {
                std::string bad = lua::CheckBlocked(n->Prop("custom.code"));
                if (!bad.empty()) add(Finding::Blocker, path + ": " + bad, n);
                std::string syn = lua::CheckSyntax(n->Prop("custom.code"), n->name);
                if (!syn.empty()) add(Finding::Blocker, path + ": " + syn, n);
                // The local scan (checklist 0.10, Layer 3): what the store would refuse, as a warning.
                for (const std::string& why : upload::ScanCode(n->Prop("custom.code")))
                    add(Finding::Problem, path + ": the store would refuse this code: " + why, n);
            }
            if (role == "style") styleParts.insert(n->Prop("style.part"));
            if (role == "control" && !n->Prop("control.setting").empty()) controlKeys.insert(n->Prop("control.setting"));
        }
        if (n->level == Level::UI && n->Prop("pack").empty())
            add(Finding::Note, path + " has no Pack (needed to Share).", n);
    });

    // On-page Widgets don't overlap and stay on the page; Windows lie fully outside it.
    std::vector<std::pair<const Node*, Rect>> widgets;
    doc.Walk([&](Node* n) {
        if (!n->visible) return;
        bool inWindow = false;
        for (Node* p = n->parent; p; p = p->parent) if (p->level == Level::Window) inWindow = true;
        Rect b = BoundsOf(n);
        if (b.l > b.r) return;
        if (n->level == Level::Widget && !inWindow) {
            if (b.l < page.l || b.t < page.t || b.r > page.r || b.b > page.b) add(Finding::Problem, doc.PathOf(n) + " goes off the page.", n);
            widgets.push_back({ n, b });
        }
        if (n->level == Level::Window && Overlap(b, page)) add(Finding::Note, doc.PathOf(n) + " is a Window but lies on the page.", n);
    });
    for (size_t i = 0; i < widgets.size(); ++i)
        for (size_t k = i + 1; k < widgets.size(); ++k)
            if (Overlap(widgets[i].second, widgets[k].second)) {
                const Node* a = widgets[i].first;
                const Node* b = widgets[k].first;
                bool prot = false;
                for (const char* t : kProtected) if (a->frameType == t || b->frameType == t) prot = true;
                add(prot ? Finding::Problem : Finding::Note,
                    (prot ? "Something is drawn over " : "") + a->name + " and " + b->name + " overlap.", b);
            }

    // Every setting key has a control (when the design has a Settings Window).
    bool hasSettings = false;
    doc.Walk([&](Node* n) { if (n->frameType == "Settings Window") hasSettings = true; });
    if (hasSettings) {
        for (auto& e : Catalog::Get("setting_keys").Entries())
            if (!controlKeys.count(e.id)) add(Finding::Note, "No control for the setting \"" + e.Label() + "\".", nullptr);
        static const char* parts[] = { "panel", "inset", "titlebar", "close", "button", "button.hover", "checkbox", "checkbox.tick",
                                       "slider.track", "slider.fill", "slider.knob", "dropdown", "dropdown.arrow", "menu", "menu.highlight",
                                       "tab", "tab.selected", "scrollbar.track", "scrollbar.thumb", "editbox", "slot", "slot.border",
                                       "tooltip", "row", "row.alt" };
        for (const char* p : parts) if (!styleParts.count(p)) add(Finding::Note, std::string("Style part \"") + p + "\" is missing (it will be worked out from the controls).", nullptr);
    }
    return out;
}

} // namespace fz
