// A settings row: A colour.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::ColorRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const std::string key = row.key;
    Rect r{ a.l + kPad, y, a.r - kPad, y };
    r.b = r.t + 26;
    std::string v = Get(n, key);
    Color c = Color::Hex(v.empty() ? row.spec : v, Color::Rgb(0xFFFFFF));
    ui.ColorField(g, r, row.label, c, [this, n, key](Color nc) { Commit(n, key, nc.ToHex(nc.a < 1)); });
    return 30;
}

} // namespace fz
