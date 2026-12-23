// A settings row: Fills an empty Widget or Window from a template.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::QuickTypeRow(Gfx& g, const PropRow&, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    double w = (r.W() - 6) / 2;
    const wchar_t* labels[] = { L"Player frame", L"Settings window", L"Chat widget", L"Mini map", L"Custom" };
    const char* types[] = { "Player Frame", "Settings Window", "Chat Widget", "Mini Map", "Custom" };
    for (int i = 0; i < 5; ++i) {
        Rect b{ r.l + (i % 2) * (w + 6), y + (i / 2) * 30, r.l + (i % 2) * (w + 6) + w, y + (i / 2) * 30 + 26 };
        std::string type = types[i];
        bool enabled = n->children.empty();
        ui.Button(g, b, labels[i], [n, type] { ApplyQuickType(n->id, type); },
            false, enabled, enabled ? L"Fills this from a template." : L"Only for an empty Widget or Window.");
    }
    return 94;
}

} // namespace fz
