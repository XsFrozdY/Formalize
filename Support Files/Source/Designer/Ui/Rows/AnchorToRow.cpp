// A settings row: What it hangs on.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::AnchorToRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    std::string cur = n->Prop("anchor.to");
    Node* target = cur.empty() ? nullptr : app().doc.Find(cur);
    ui.Dropdown(g, r, row.label, target ? Widen(target->name) : L"Screen", [this, n](const Rect& s) {
        std::vector<MenuItem> items;
        MenuItem scr; scr.label = L"Screen"; scr.value = ""; items.push_back(scr);
        app().doc.Walk([&](Node* o) {
            if ((o->level == Level::Window || o->level == Level::Widget) && o != n && !n->IsAncestorOf(o)) {
                MenuItem m; m.label = Widen(app().doc.PathOf(o)); m.value = o->id; m.checked = o->id == n->Prop("anchor.to");
                items.push_back(m);
            }
        });
        std::string pick;
        if (ShowMenu(hwnd(), s, items, pick, s.W())) Commit(n, "anchor.to", pick);
    }, row.tip);
    return 30;
}

} // namespace fz
