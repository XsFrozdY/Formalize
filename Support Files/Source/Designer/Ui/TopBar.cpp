// The top bar (Title + subtitle | Toolbar | Help / Options).
#include "Ui/GameReports.h"
#include "Ui/Bars.h"
#include "Core/Trace.h"
#include "App.h"
#include "Ui/Tutorial.h"
#include "Ui/UpdateWindow.h"
#include "Ui/Theme.h"
#include "Ui/PopupMenu.h"
#include "Ui/Dialogs.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Presets.h"
#include "Tools/Tool.h"
#include "Data/Elements.h"
#include "Data/CheckDesign.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Export/Export.h"
#include "Lua/AddonTester.h"

namespace fz {

TopBarPanel::TopBarPanel() : Panel(L"Top", "top", false) { readable_ = false; showHeader_ = false; }

// Between the buttons is empty: a click there deselects.
void TopBarPanel::MouseDown(Vec2, int b, int) { if (b == 0) app().SelectNone(); }

void TopBarPanel::Paint(Gfx& g, const Rect& c) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(c, t.toolbar);
    g.Line({ c.l, c.b - 0.5 }, { c.r, c.b - 0.5 }, t.border);
    // Title with a subtitle line under it.
    g.Icon("designer_app", { c.l + 10, c.t + 10, c.l + 46, c.t + 46 });
    g.Text(L"Formalize Designer", { c.l + 54, c.t + 8, c.l + 300, c.t + 30 }, 17.f, t.text, Align::Left, true);
    g.Text(L"Universal Interface Designer for WoW Forever", { c.l + 54, c.t + 30, c.l + 340, c.t + 48 }, 11.f, t.muted);
    toolbarL = c.l + 350;
    // Help / Options on the right.
    Rect ub{ c.r - 44, c.t + 10, c.r - 8, c.t + 46 };
    Rect ob{ ub.l - 40, ub.t, ub.l - 4, ub.b };
    ui.Online().IconButton(g, ub, "update", L"Update", [this] { update::Ask(hwnd()); }, false, true,
                  update::Available() ? L"Something new is ready for Formalize: click to see what." : L"Looks for a new version of the Designer, the addon and the store.");
    if (update::Available()) g.FillCircle({ ub.r - 6, ub.t + 6 }, 5, t.danger);
    Rect tb{ ob.l - 40, ob.t, ob.l - 4, ob.b };
    ui.IconButton(g, tb, "tutorial", L"Tutorial", [] { tutorial::Ask(); }, tutorial::Running(), true, L"Takes you through every tool and its settings, step by step.");
    Rect hb{ tb.l - 40, ob.t, tb.l - 4, ob.b };
    ui.IconButton(g, hb, "help", L"Help", [] {
        app().opt.help = !app().opt.help;
        tooltip::SetEnabled(app().opt.help);
        app().opt.Save();
        app().SetStatus(app().opt.help ? L"Help bubbles are on." : L"Help bubbles are off.");
    }, app().opt.help, true, L"Turns the help bubbles on or off. The choice is remembered.");
    Rect sb{ hb.l - 40, ob.t, hb.l - 4, ob.b };
    ui.IconButton(g, sb, "store", L"Store", [this] { if (onStore) onStore(); }, false, true,
                  L"Opens the Formalize store: browse, download and share designs.");
    bool optOn = optionsShown && optionsShown();
    ui.IconButton(g, ob, "options", L"Options", [this] { if (onOptions) onOptions(); }, optOn, true,
                  L"Shows the program options in the right panel.");
    toolbarR = sb.l - 10;
}

} // namespace fz
