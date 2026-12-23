// A settings row: Several lines of text.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::MultiTextRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const std::string key = row.key;
    Rect r{ a.l + kPad, y, a.r - kPad, y };
    r.b = r.t + 84;
    ui.TextField(g, r, row.label, Widen(Get(n, key)), [this, n, key](const std::wstring& v) { Commit(n, key, Narrow(v)); },
                 true, L"(click to type)", row.tip);
    return 88;
}

} // namespace fz
