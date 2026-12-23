// A settings row: The one live value a text shows.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::TextShowsRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    std::string v = n->Prop("text.value");
    std::wstring shown = L"(your own text)";
    if (v.size() > 2 && v.front() == '{' && v.back() == '}' && v.find('{', 1) == std::string::npos) shown = Widen(v.substr(1, v.size() - 2));
    if (v.empty()) shown = L"(nothing yet)";
    ui.Dropdown(g, r, row.label, shown, [this, n](const Rect& s) {
        std::string pick;
        if (ShowMenu(hwnd(), s, Catalog::Get("text_sources").Menu(), pick, s.W()) && !pick.empty())
            Commit(n, "text.value", pick == "text" ? std::string() : "{" + pick + "}");
    }, row.tip);
    return 30;
}

} // namespace fz
