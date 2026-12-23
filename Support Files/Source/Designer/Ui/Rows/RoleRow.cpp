// A settings row: What a Component is.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::RoleRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    std::string list = n->action ? ActionRoles() : VisualRoles();
    std::string cur = Role(n);
    ui.Dropdown(g, r, row.label, ChoiceLabel(list, cur), [this, n, list](const Rect& s) {
        std::vector<MenuItem> items;
        for (auto& c : ParseChoices(list)) {
            MenuItem m; m.label = c.second; m.value = c.first; m.checked = c.first == Role(n);
            items.push_back(m);
        }
        std::string pick;
        if (ShowMenu(hwnd(), s, items, pick, s.W())) Commit(n, "role", pick);
    }, row.tip);
    return 30;
}

} // namespace fz
