// Themed, vector-drawn popup menus with nested sub-menus. Used for every dropdown,
// the Element menu, Load, New and the tree's New menu. Labels with "/" nest
// ("Bag window/Search box"); " / " with spaces stays part of the text.
#pragma once
#include "Doc/Vec.h"
#include <string>
#include <vector>
#include <windows.h>

namespace fz {

struct MenuItem {
    std::wstring label;
    std::string value;              // returned when picked
    std::wstring hint;              // small grey text on the right
    std::vector<MenuItem> sub;
    bool enabled = true;
    bool checked = false;
    bool separator = false;
    bool header = false;            // a non-clickable title line
    bool own = false;               // (Elements) made by the user, not shipped with Formalize
    static MenuItem Sep() { MenuItem m; m.separator = true; return m; }
    static MenuItem Header(const std::wstring& t) { MenuItem m; m.label = t; m.header = true; m.enabled = false; return m; }
};

// Adds an item under its "/"-path, creating sub-menus as needed.
void AddByPath(std::vector<MenuItem>& into, const std::wstring& path, const std::string& value, bool checked = false);

// Shows the menu at a screen rectangle (below it, or above if there's no room).
// Returns true and sets `picked` when an item was chosen.
bool ShowMenu(HWND owner, const Rect& anchorScreen, const std::vector<MenuItem>& items, std::string& picked,
              double minWidthPx = 0);

// Self-test only: when set, the next ShowMenu picks this value at once (without showing) and clears it.
inline std::string g_menuTestPick;
inline std::vector<MenuItem> g_menuTestSeen;   // the items of the last menu answered that way

} // namespace fz
