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
    // From the right edge to the left, each with its own bubble; the text on the left gets what is left over.
    double r = c.r - 10;
    const auto part = [&](const char* id, const std::wstring& s, double width, Color col, const std::wstring& title, const std::wstring& tip) {
        const Rect box{ r - width, c.t, r, c.b };
        g.Text(s, box, 11.5f, col, Align::Right);
        Hit& h = ui.Add(box, id);
        h.tipTitle = title;
        h.tip = tip;
        r = box.l - 14;
    };
    const auto wide = [&g](const std::wstring& s) { return std::ceil((double)g.TextWidth(s, 11.5f)) + 2; };
    if (a.hist.Dirty()) {
        const std::wstring s = L"\u25CF Unsaved";
        part("unsaved", s, wide(s), t.muted, L"Unsaved changes", L"Something was changed since you last saved. Ctrl+S saves it.");
    }
    if (a.canvas) {
        const std::wstring s = L"Zoom " + std::to_wstring((int)std::round(a.canvas->zoom * 100)) + L"%";
        part("zoom", s, wide(s), t.muted, s,
             L"How large the canvas shows your design. 100% is its real size: one pixel of the design is one pixel here. "
             L"A higher number means you are closer (200% is twice as large), a lower one that you see more of it at once. "
             L"It only changes your view, never the design or the game, and has nothing to do with speed.");
    }
    const std::wstring tool = L"Tool: " + Widen(ToolName(a.tool));
    part("tool", tool, wide(tool), t.muted, tool, L"The tool the mouse has in hand on the canvas. Pick another one in the toolbar.");
    part("frames", frames_, wide(L"000 FPS"), t.muted, L"Frames per second",
         L"How many times a second the canvas is being redrawn, averaged over the last second. Higher is smoother; "
         L"a low number while something plays means it is heavy to draw.\n"
         L"Idle: nothing on the canvas moves, so nothing has to be redrawn. That is normal, not slow.");
    const double status = std::min(420.0, r - c.l - 10);
    const float w = g.Text(a.status, { c.l + 10, c.t, c.l + 10 + status, c.b }, 12.f, t.text);
    const std::wstring hint = a.ActiveTool() ? a.ActiveTool()->Hint() : L"";
    const double from = c.l + 24 + std::max(120.0, std::min((double)w, status));
    if (r - from > 60) g.Text(hint, { from, c.t, r, c.b }, 11.5f, t.muted);
}

std::wstring StatusPanel::FrameText(double rate) {
    FZ_TRACE();
    return rate < 0 ? L"Idle" : std::to_wstring(std::min(999, std::max(1, (int)std::lround(rate)))) + L" FPS";
}

void StatusPanel::Watch() {
    FZ_TRACE();
    static ULONGLONG last = 0;
    const ULONGLONG tick = GetTickCount64();
    if (tick - last < 250 || !app().canvas) return;
    last = tick;
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    const std::wstring now = FrameText(app().canvas->frames.Rate((double)t.QuadPart * 1000 / (double)f.QuadPart));
    if (now == frames_) return;
    frames_ = now;
    Invalidate();
}

} // namespace fz
