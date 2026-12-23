// A settings row: A number, dragged or typed.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::NumberRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const std::string key = row.key;
    Rect r{ a.l + kPad, y, a.r - kPad, y };
    r.b = r.t + 32;
    Spec s = ParseNum(row.spec);
    double v = ParseNumber(Get(n, key), s.def);
    ui.Slider(g, r, row.label, v, s.lo, s.hi, s.step, s.unit,
              [this, n, key, s](double nv, bool fin) { Commit(n, key, FormatNumber(nv, s.step < 1 ? 2 : 0), fin); }, row.tip);
    return 36;
}

} // namespace fz
