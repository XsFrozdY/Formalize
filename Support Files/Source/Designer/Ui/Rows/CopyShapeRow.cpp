// A settings row: Copies the shape to another Component.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::CopyShapeRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    ui.Dropdown(g, r, L"", row.label, [this, n](const Rect& s) {
        std::vector<MenuItem> items;
        const wchar_t* modes[] = { L"Copy shape to", L"Copy mirrored to", L"Copy upside down to", L"Copy turned around to" };
        for (int m = 0; m < 4; ++m) {
            MenuItem top; top.label = modes[m];
            app().doc.Walk([&](Node* o) {
                if (o == n || o->level != Level::Component) return;
                MenuItem it; it.label = Widen(app().doc.PathOf(o)); it.value = std::to_string(m) + ":" + o->id;
                top.sub.push_back(it);
            });
            if (top.sub.empty()) top.enabled = false;
            items.push_back(top);
        }
        std::string pick;
        if (!ShowMenu(hwnd(), s, items, pick, s.W()) || pick.size() < 3) return;
        int mode = pick[0] - '0';
        std::string target = pick.substr(2), src = n->id;
        app().Guard("Copy shape", [&] {
            Node* from = app().doc.Find(src);
            Node* to = app().doc.Find(target);
            if (!from || !to || !from->shape) return;
            if (!to->shape) to->shape = std::make_unique<Shape>();
            shapegen::CopyOutline(*from->shape, *to->shape, (shapegen::CopyMode)mode);
            RebuildBarPath(to);
            app().Changed("Copy shape");
        });
    }, row.tip);
    return 30;
}

} // namespace fz
