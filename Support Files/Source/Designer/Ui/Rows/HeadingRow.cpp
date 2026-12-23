// A settings row: A heading with a line above it.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::HeadingRow(Gfx& g, const PropRow& row, Node*, double y, const Rect& a) {
    FZ_TRACE();
    const Theme& t = T();
    Rect r{ a.l + kPad, y, a.r - kPad, y };
    r.t += 8; r.b = r.t + 22;
    g.Line({ r.l, r.t }, { r.r, r.t }, t.border);
    ui.Heading(g, { r.l, r.t + 4, r.r, r.b + 2 }, row.label);
    return 32;
}

} // namespace fz
