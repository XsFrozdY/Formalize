// A settings row: Lua code, checked for blocked names.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::CodeRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Theme& t = T();
    const std::string key = row.key;
    Rect r{ a.l + kPad, y, a.r - kPad, y };
    r.b = r.t + 180;
    std::string code = Get(n, key);
    ui.TextField(g, r, row.label, Widen(code), [this, n, key](const std::wstring& v) {
        std::string c = Narrow(v);
        std::string problem = lua::CheckBlocked(c);
        if (!problem.empty()) dialogs::Info(app().mainWnd, L"Custom code", Widen(problem));
        Commit(n, key, c);
    }, true, L"-- Lua code", row.tip);
    std::string problem = lua::CheckBlocked(code);
    if (!problem.empty()) {
        g.Text(Widen(problem), { r.l, r.b + 2, r.r, r.b + 34 }, 11.5f, t.danger, Align::Left, false, false, true);
        return 220;
    }
    return 186;
}

} // namespace fz
