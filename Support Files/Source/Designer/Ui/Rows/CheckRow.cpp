// A settings row: On or off.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::CheckRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const std::string key = row.key;
    Rect r{ a.l + kPad, y, a.r - kPad, y };
    r.b = r.t + 26;
    std::string v = Get(n, key);
    bool on = v.empty() ? std::string(row.spec) == "1" : (v == "1" || v == "true");
    ui.Checkbox(g, r, row.label, on, [this, n, key](bool nv) { Commit(n, key, nv ? "1" : "0"); }, row.tip);
    return 28;
}

} // namespace fz
