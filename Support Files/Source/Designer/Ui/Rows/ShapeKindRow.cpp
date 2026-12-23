// A settings row: Make shape, with the shape's own settings.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::ShapeKindRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const std::string key = row.key;
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    std::string cur = n->Prop("shape.kind");
    if (cur == "hexagon") cur = "gon";   // made before *gon
    std::wstring shown = L"(drawn)";
    for (auto& k : shapegen::Kinds()) if (cur == k.id) shown = k.label;
    ui.Dropdown(g, r, row.label, shown, [this, n, cur](const Rect& s) {
        std::vector<MenuItem> items;
        for (auto& k : shapegen::Kinds()) { MenuItem m; m.label = k.label; m.value = k.id; m.checked = cur == k.id; items.push_back(m); }
        std::string pick;
        if (!ShowMenu(hwnd(), s, items, pick, s.W())) return;
        std::string id = n->id;
        app().Guard("Make shape", [&] {
            Node* t2 = app().doc.Find(id);
            if (t2 && MakeKind(t2, pick)) app().Changed("Make shape");
        });
    }, row.tip);
    double used = 30;
    // Parameters of the parametric shape: changing one rebuilds the outline, keeping the box.
    struct P { const char* key; const wchar_t* label; double lo, hi, step, def; const wchar_t* unit; const char* kinds; };
    static const P params[] = {
        { "shape.sides", L"Number of sides", 3, 100, 1, 6, L"", "gon" },
        { "shape.radius", L"Corner radius", 0, 200, 1, 12, L"px", "rounded" },
        { "shape.points", L"Star points", 3, 100, 1, 5, L"", "star" },
        { "shape.inner", L"Inner size", 0.1, 0.95, 0.01, 0.5, L"", "star" },
        { "shape.thickness", L"Thickness", 0.05, 0.95, 0.01, 0.3, L"", "ring,arcband" },
        { "shape.sweep", L"Sweep", 10, 359, 1, 270, L"\u00B0", "ring,arcband" },
        { "shape.slant", L"Slant", 0, 0.9, 0.01, 0.25, L"", "parallelogram,chevron" },
        { "shape.bend", L"Bend", -200, 200, 1, 30, L"%", "curve" },
    };
    for (auto& p : params) {
        bool match = false;
        for (auto& k : Split(p.kinds, ',')) if (k == cur) match = true;
        if (!match) continue;
        Rect sr{ r.l, y + used, r.r, y + used + 32 };
        std::string key = p.key, kind = cur, id = n->id;
        ui.Slider(g, sr, p.label, n->PropNum(p.key, p.def), p.lo, p.hi, p.step, p.unit, [id, key, kind](double v, bool fin) {
            Node* t2 = app().doc.Find(id);
            if (!t2) return;
            ShapeSetting(t2, kind, key, v);
            if (fin) app().Changed("Shape setting"); else app().Refresh();
        });
        used += 36;
    }
    return used;
}

} // namespace fz
