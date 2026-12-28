// The toolbar (one file: checklist 0.12). Split out of Bars.cpp, which keeps the top and status bars.
#include "Ui/GameReports.h"
#include "Ui/Bars.h"
#include "Core/Trace.h"
#include "App.h"
#include "Ui/Theme.h"
#include "Ui/PopupMenu.h"
#include "Ui/Dialogs.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Presets.h"
#include "Tools/Modes.h"
#include "Tools/Tool.h"
#include "Data/Elements.h"
#include "Data/CheckDesign.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Shortcuts.h"
#include "Core/Text.h"
#include "Export/Export.h"
#include "Lua/AddonTester.h"

namespace fz {

namespace {
const double kBtn = 34, kGap = 4, kDivider = 14;
struct Btn { const char* icon; const wchar_t* name; const wchar_t* tip; };
} // namespace

// ------------------------------------------------------------------ toolbar

ToolbarPanel::ToolbarPanel() : Panel(L"Toolbar", "toolbar", true) { readable_ = false; showHeader_ = false; }

double ToolbarPanel::NeededWidth() const { return 8 * (kBtn + kGap) + 10 * (kBtn + kGap) + 3 * (kBtn + kGap) + 2 * kDivider + 40; }

void ToolbarPanel::ShowLoadMenu(const Rect& anchor) {
    FZ_TRACE();
    std::vector<MenuItem> items;
    MenuItem latest; latest.label = L"Load Latest"; latest.value = "#latest"; latest.hint = L""; items.push_back(latest);
    MenuItem disk; disk.label = L"Load From Disk..."; disk.value = "#disk"; disk.hint = Widen(shortcuts::Key("load")); items.push_back(disk);
    auto recent = settings::RecentFiles();
    if (!recent.empty()) {
        items.push_back(MenuItem::Sep());
        items.push_back(MenuItem::Header(L"Recent saves"));
        for (auto& r : recent) { MenuItem m; m.label = paths::Stem(r); m.hint = paths::Parent(r); m.value = Narrow(r); items.push_back(m); }
    }
    std::string pick;
    if (!ShowMenu(hwnd(), anchor, items, pick)) return;
    if (pick == "#latest") app().LoadLatest();
    else if (pick == "#disk") app().LoadDialog();
    else if (app().ConfirmDiscard()) app().Load(Widen(pick));
}

// Between the buttons is empty: a click there deselects.
void ToolbarPanel::MouseDown(Vec2, int b, int) { if (b == 0) app().SelectNone(); }

void ToolbarPanel::Paint(Gfx& g, const Rect& c) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(c, t.toolbar);
    double x = c.l + 6;
    double y = c.t + (c.H() - kBtn) / 2 - 4;   // (room for the modes' letters below)
    auto button = [&](const char* icon, const wchar_t* name, const std::wstring& tip, std::function<void()> fn, bool active = false, bool enabled = true) {
        Rect r{ x, y, x + kBtn, y + kBtn };
        ui.IconButton(g, r, icon, name, std::move(fn), active, enabled, tip);
        x += kBtn + kGap;
        return r;
    };
    auto divider = [&] {
        x += kDivider / 2 - kGap / 2;
        g.Line({ x, y + 4 }, { x, y + kBtn - 4 }, t.border, 1.f);
        x += kDivider / 2 + kGap / 2;
    };
    App& a = app();
    // In which modes each works (Tools/Modes.h): letters under its icon, and greyed out with the reason where it doesn't.
    const modes::Mode mode = modes::Now();
    auto can = [&](const char* id) { return modes::Allowed(id, mode); };
    auto tipOf = [&](const char* id, const std::wstring& tip) {
        const std::wstring why = modes::Why(id, mode);
        return (why.empty() ? tip : why) + L"\n" + modes::WorksIn(id);
    };
    auto marks = [&](const char* id) {
        const double l = x - kBtn - kGap;
        g.pick = false;
        g.Text(modes::Letters(id), { l - 2, y + kBtn - 1, l + kBtn + 2, y + kBtn + 10 }, 8.5f, can(id) ? t.accentHot : t.muted, Align::Center, true);
        g.pick = true;
    };
    // Tools
    struct T2 { ToolId id; const char* icon; const wchar_t* name; const wchar_t* tip; };
    const T2 tools[] = {
        { ToolId::Navigate, "navigate", L"Navigate", L"Pan and zoom the canvas. Middle mouse or Space pans with any tool." },
        { ToolId::Select, "select", L"Select", L"Select, move, resize and rotate. Drag a box to select several." },
        { ToolId::Draw, "draw", L"Draw", L"Pen: click for corners, drag for curves. Click the first point to close a Region." },
        { ToolId::Text, "text", L"Text", L"Click to place a text and type." },
        { ToolId::Pathing, "pathing", L"Pathing", L"Bars: click where the bar starts (green), then where it ends (red)." },
        { ToolId::Stretch, "stretch", L"Stretch", L"Resize shapes, and choose how each line stretches in game." },
    };
    for (auto& tl : tools) {
        ToolId id = tl.id;
        button(tl.icon, tl.name, tipOf(tl.icon, tl.tip + shortcuts::Hint(tl.icon)), [id] { app().SetTool(id); }, a.tool == id && can(tl.icon), can(tl.icon));
        marks(tl.icon);
    }
    Rect er{ x, y, x + kBtn, y + kBtn };
    button("element", L"Element", tipOf("element", L"Ready-made parts from Support Files\\Presets\\Elements."), [this, er] { elements::ShowElementMenu(hwnd(), ToScreen(er)); }, false, can("element"));
    marks("element");
    Rect vr{ x, y, x + kBtn, y + kBtn };
    button("vfx", L"VFX", tipOf("vfx", L"Adds an effect to the selected Component."), [this, vr] { elements::ShowVfxMenu(hwnd(), ToScreen(vr)); }, false, can("vfx"));
    marks("vfx");
    divider();
    // Project
    button("new", L"New", L"Starts a new project (asks first when there are unsaved changes).", [] { app().New(); });
    button("save", L"Save", L"Saves as .fpf" + shortcuts::Hint("save") + L".", [] { app().Save(); });
    button("save_as", L"Save As", L"Picks a folder and makes it this project's default" + shortcuts::Hint("saveas") + L".", [] { app().SaveAs(); });
    Rect lr{ x, y, x + kBtn, y + kBtn };
    button("load", L"Load", L"Load Latest, Load From Disk, or a recent save" + shortcuts::Hint("load") + L".", [this, lr] { ShowLoadMenu(ToScreen(lr)); });
    {   // greyed out while the design has a problem that stops the export (the tip names it)
        std::wstring blocker;
        for (auto& f : CheckDesign(a.doc)) if (f.severity == Finding::Blocker) { blocker = Widen(f.text); break; }
        button("export", L"Export", blocker.empty() ? std::wstring(L"Exports the design into WoW Forever's AddOns folder.")
                                                    : L"Can't export yet: " + blocker,
               [this] { dialogs::RunExport(hwnd()); }, false, blocker.empty());
    }
    Rect pr{ x, y, x + kBtn, y + kBtn };
    button("presets", L"Presets", L"Downloaded presets and your own shared packages.", [this, pr] { presets::ShowPresetsMenu(hwnd(), ToScreen(pr)); });
    button("share", L"Share", L"Packs the project to share. Every UI needs a Pack first.", [this] { presets::Share(hwnd()); });
    button("undo", L"Undo", L"Undo" + shortcuts::Hint("undo") + L".", [] { app().Undo(); }, false, a.hist.CanUndo() && can("undo"));
    button("redo", L"Redo", L"Redo" + shortcuts::Hint("redo") + L".", [] { app().Redo(); }, false, a.hist.CanRedo() && can("redo"));
    divider();
    // Utilities
    button("copy", L"Copy", L"Copies the selection" + shortcuts::Hint("copy") + L".", [] { app().Copy(); }, false, !a.selected.empty());
    button("paste", L"Paste", L"Pastes below the original; its key" + shortcuts::Hint("paste") + L" pastes at the pointer.", [] { app().Paste(false); }, false, a.CanPaste() && can("paste"));
    button("import_game", L"Import from game", L"Brings the addon's reports from WoW Forever's saved settings and outlines the failing element on the canvas.",
           [this] { gamereports::Run(hwnd()); });
    button("check", L"Check design", L"Runs the layout checks (bars, overlaps, texts, names, style parts, setting keys, packs), then tests the addon as last exported to WoW.", [this] {
        auto f = CheckDesign(app().doc);
        std::wstring text;
        int shown = 0;
        for (auto& x2 : f) {
            if (++shown > 40) { text += L"...\n"; break; }
            text += (x2.severity == Finding::Blocker ? L"\u26D4 " : x2.severity == Finding::Problem ? L"\u26A0 " : L"\u2022 ") + Widen(x2.text) + L"\n";
        }
        // Then the addon itself, as last exported to WoW, in the addon tester (1.15).
        std::wstring wow = Widen(settings::Str("export.wowFolder")), addons;
        if (!wow.empty() && exporter::FindAddOns(wow, addons)) {
            std::wstring addon = addons + L"\\Formalize_Addon";
            std::string out;
            int rc = addontest::Run(addon, L"", out);
            text += std::wstring(L"\nAddon test (the addon as installed in WoW, with stand-in game functions):\n") +
                    (rc == 2 ? L"The tester could not run: " : L"") + Widen(out);
        }
        if (f.empty()) text = L"No layout problems found.\n" + text;
        dialogs::Info(hwnd(), L"Check design", text);
    });
    // Undock / dock icon in the toolbar's own title area (its right end).
    Rect dr{ c.r - 28, c.t + (c.H() - 22) / 2, c.r - 6, c.t + (c.H() + 22) / 2 };
    ui.IconButton(g, dr, floating ? "dock" : "undock", floating ? L"Dock" : L"Undock", [this] { if (onToggleDock) onToggleDock(this); }, false, true,
                  floating ? L"Puts the toolbar back into the main window." : L"Floats the toolbar in its own window.");
}

} // namespace fz
