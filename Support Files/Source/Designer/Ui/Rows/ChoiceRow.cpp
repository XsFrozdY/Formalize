// A settings row: One of a few.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::ChoiceRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const std::string key = row.key;
    Rect r{ a.l + kPad, y, a.r - kPad, y };
    std::string spec = row.spec;
    r.b = r.t + 26;
    std::string v = Get(n, key);
    if (v.empty() && key == "shown" && gamesupport::ComesAndGoes(n->frameType)) v = "content";
    if (v.empty()) { auto c = ParseChoices(spec); if (!c.empty()) v = c[0].first; }
    ui.Dropdown(g, r, row.label, ChoiceLabel(spec, v), [this, n, key, spec](const Rect& s) { ChoiceMenu(n, key, spec, s); }, row.tip);
    return 30;
}

} // namespace fz
