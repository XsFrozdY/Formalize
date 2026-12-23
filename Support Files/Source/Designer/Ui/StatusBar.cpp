// The status bar: what happened last, the active tool's hint, tool, zoom and unsaved changes.
#include "Ui/Bars.h"
#include "App.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Tools/Tool.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Theme.h"

namespace fz {

StatusPanel::StatusPanel() : Panel(L"Status", "status", false) { showHeader_ = false; }

void StatusPanel::Paint(Gfx& g, const Rect& c) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(c, t.status);
    g.Line({ c.l, c.t + 0.5 }, { c.r, c.t + 0.5 }, t.border);
    App& a = app();
    float w = g.Text(a.status, { c.l + 10, c.t, c.l + 420, c.b }, 12.f, t.text);
    std::wstring hint = a.ActiveTool() ? a.ActiveTool()->Hint() : L"";
    g.Text(hint, { c.l + 24 + std::max(120.f, w), c.t, c.r - 240, c.b }, 11.5f, t.muted);
    std::wstring right = Widen(ToolName(a.tool));
    if (a.canvas) right += L"   " + std::to_wstring((int)std::round(a.canvas->zoom * 100)) + L"%";
    if (a.hist.Dirty()) right += L"   \u25CF unsaved";
    g.Text(right, { c.r - 230, c.t, c.r - 10, c.b }, 11.5f, t.muted, Align::Right);
}

} // namespace fz
