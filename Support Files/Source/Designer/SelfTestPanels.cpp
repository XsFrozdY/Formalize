// Self-test steps (--selftest) for floating panels (checklist 1.1/1.2): the dock icon, real OS
// windows (resizable, Windows snapping), dragging back onto the edge to dock, remembered place
// and size, a missing monitor docking the panel back, docking restoring the default size, and
// the canvas growing into the space an undocked panel leaves.
#include "SelfTestKit.h"
#include "Core/Settings.h"
#include "Core/Trace.h"

namespace fz::selftest::kit {


namespace {

int Width(RECT r) { return r.right - r.left; }
// The same {x, y, w, h} form the main window keeps floating places in.
Json RectJson(const RECT& r) {
    Json j = Json::Object();
    j.Set("x", (int)r.left); j.Set("y", (int)r.top); j.Set("w", (int)(r.right - r.left)); j.Set("h", (int)(r.bottom - r.top));
    return j;
}
bool JsonRect(const Json& j, RECT& r) {
    if (!j.IsObject()) return false;
    r.left = j.Get("x").AsInt(); r.top = j.Get("y").AsInt();
    r.right = r.left + j.Get("w").AsInt(); r.bottom = r.top + j.Get("h").AsInt();
    return true;
}

} // namespace

void AddPanelSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;

    // The dock icon floats Structure; it is a real, resizable top-level window that Windows snaps.
    st.push_back([&] {
        int canvasDocked = Width(SelfTestAccess::CanvasR(w));
        bool clicked = ClickButton(w.tree, "undock");
        HWND h = w.tree.hwnd();
        LONG style = GetWindowLongW(h, GWL_STYLE);
        bool real = w.tree.floating && GetParent(h) == nullptr && IsWindowVisible(h);
        bool resizable = (style & WS_THICKFRAME) && (style & WS_MAXIMIZEBOX) && (style & WS_CAPTION);   // edges, Aero Snap, Win+arrow
        int canvasFloat = Width(SelfTestAccess::CanvasR(w));
        Check(clicked && real && resizable, "Floating panels: dock icon; a real OS window, resizable, Windows snapping",
              std::string(clicked ? "" : "no undock icon ") + (real ? "" : "not a window ") + (resizable ? "" : "style"));
        Check(canvasFloat > canvasDocked, "The canvas grows into the space an undocked section leaves",
              std::to_string(canvasDocked) + " -> " + std::to_string(canvasFloat));

        // Move and resize it (as Windows would), then let go: its place is remembered.
        RECT mr; GetWindowRect(w.hwnd(), &mr);
        RECT want{ mr.left + 300, mr.top + 200, mr.left + 300 + 420, mr.top + 200 + 360 };
        SetWindowPos(h, nullptr, want.left, want.top, Width(want), want.bottom - want.top, SWP_NOZORDER);
        SelfTestAccess::PanelMoved(w, &w.tree, { want.left + 50, want.top + 10 });   // let go in the middle: stays floating
        RECT saved{};
        bool stored = JsonRect(settings::Root().Get("float." + w.tree.Section()), saved) && saved.left == want.left && saved.top == want.top &&
                      Width(saved) == Width(want) && settings::Bool("float." + w.tree.Section() + ".on", false);
        Check(stored && w.tree.floating, "Each floating panel remembers its monitor, position and size (Support Files\\Settings)");

        // Dragged back onto the left edge (where Structure lives): it docks, with its default size.
        SelfTestAccess::LeftW(w) = 450;
        SelfTestAccess::PanelMoved(w, &w.tree, { mr.left + 20, (mr.top + mr.bottom) / 2 });
        bool docked = !w.tree.floating && GetParent(h) == w.hwnd();
        bool defaultSize = SelfTestAccess::LeftW(w) == 280;
        int canvasBack = Width(SelfTestAccess::CanvasR(w));
        RECT kept{};
        bool setAside = JsonRect(settings::Root().Get("float." + w.tree.Section()), kept) && kept.left == want.left;
        Check(docked, "A floating panel docks back by dragging it to its edge or clicking its dock icon");
        Check(defaultSize && setAside, "Docking restores the panel's default; its floating place is set aside");
        Check(canvasBack == canvasDocked, "...and the canvas shrinks back when it is docked again",
              std::to_string(canvasBack) + " vs " + std::to_string(canvasDocked));

        // Undock again: it comes back where it was left.
        SelfTestAccess::Float(w, &w.tree);
        RECT again; GetWindowRect(h, &again);
        bool samePlace = again.left == want.left && again.top == want.top && Width(again) == Width(want);
        ClickButton(w.tree, "dock");
        Check(samePlace && !w.tree.floating, "Undocking again uses the remembered floating place; the dock icon docks it",
              std::to_string(again.left) + "," + std::to_string(again.top));

        // A remembered monitor that is gone at startup: the panel stays docked in the main window.
        settings::Root().Set("float." + w.tree.Section(), RectJson(RECT{ -40000, -40000, -39600, -39600 }));
        settings::Set("float." + w.tree.Section() + ".on", true);
        SelfTestAccess::RestoreFloating(w);
        bool stayed = !w.tree.floating && GetParent(h) == w.hwnd();
        settings::Set("float." + w.tree.Section() + ".on", false);
        settings::Root().Erase("float." + w.tree.Section());
        settings::Save();
        Check(stayed, "If a remembered monitor is gone at startup, the panel docks back instead of floating off-screen");
    });
}

} // namespace fz::selftest::kit
