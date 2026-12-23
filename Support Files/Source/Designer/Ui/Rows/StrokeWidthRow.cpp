// A settings row: The line's width, with presets.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::StrokeWidthRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    double w = n->shape ? n->shape->strokeWidth : 2;
    Rect sr{ r.l, y, r.r, y + 32 };
    ui.Slider(g, sr, row.label, w, 0, 40, 0.5, L"px", [this, n](double v, bool fin) { Commit(n, "@stroke.width", FormatNumber(v, 1), fin); });
    const int presets[] = { 1, 2, 3, 5, 8 };
    double bw = (r.W() - 4 * 4) / 5;
    for (int i = 0; i < 5; ++i) {
        Rect b{ r.l + i * (bw + 4), y + 36, r.l + i * (bw + 4) + bw, y + 58 };
        int pv = presets[i];
        ui.Button(g, b, std::to_wstring(pv) + L" px", [this, n, pv] { Commit(n, "@stroke.width", std::to_string(pv)); }, std::fabs(w - pv) < 0.01);
    }
    return 64;
}

} // namespace fz
