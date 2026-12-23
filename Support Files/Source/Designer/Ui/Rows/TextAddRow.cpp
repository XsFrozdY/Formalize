// A settings row: Adds a live value to a text.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::TextAddRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    ui.Button(g, r, row.label, [this, n, r] {
        std::string pick;
        if (ShowMenu(hwnd(), ToScreen(r), Catalog::Get("text_sources").Menu(), pick, ToScreen(r).W()) && !pick.empty()) {
            std::string v = n->Prop("text.value");
            if (pick != "text") v += "{" + pick + "}";
            Commit(n, "text.value", v);
        }
    }, false, true, L"Adds a live value as a {token}.");
    return 30;
}

} // namespace fz
