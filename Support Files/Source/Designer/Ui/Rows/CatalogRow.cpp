// A settings row: One from a data catalogue.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::CatalogRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const std::string key = row.key;
    Rect r{ a.l + kPad, y, a.r - kPad, y };
    r.b = r.t + 26;
    std::string v = Get(n, key);
    const Catalog& cat = Catalog::Get(row.spec);
    const CatalogEntry* e = cat.Find(v);
    std::wstring shown = e ? Widen(e->Label()) : v.empty() ? L"(choose)" : Widen(v);
    std::string catName = row.spec;
    ui.Dropdown(g, r, row.label, shown, [this, n, key, catName](const Rect& s) {
        std::string pick;
        const Catalog& c = Catalog::Get(catName);
        if (ShowMenu(hwnd(), s, c.Menu(Get(n, key)), pick, s.W())) Commit(n, key, pick);
    }, row.tip);
    return 30;
}

} // namespace fz
