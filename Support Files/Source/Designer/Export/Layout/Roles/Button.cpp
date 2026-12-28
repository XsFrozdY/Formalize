// The addon export: a button and what it does.
#include "Role.h"

namespace sx {

bool RoleIn::Button() {
    FZ_TRACE();
    std::wstring a = Trim(li.Prop(L"button.action"));
    std::wstring low = Lower(a);
    if (low == L"open") {
        a = L"open:" + Trim(li.Prop(L"button.open"));   // picked in the "Opens" dropdown
        low = Lower(a);
    }
    if (low == L"profile") {   // 2.3.0: "Load a profile" + the Profile name field
        a = L"profile:" + Trim(li.Prop(L"button.profile"));
        low = Lower(a);
    }
    if (low.compare(0, 8, L"profile:") == 0) {
        std::wstring profile = Trim(a.substr(8));
        if (profile.empty()) {
            d.warnings.push_back(label + L" loads a profile but names none (button.profile); it loads \"Default\".");
            profile = L"Default";
        }
        l.action = L"profile:" + profile;
    } else if (low.compare(0, 5, L"open:") == 0) {
        l.action = L"open:" + Trim(a.substr(5));   // the parent is looked up after every parent is read
    } else if (low.empty()) {
        l.action = ButtonActionFromName(lname);
    } else if (ButtonActions().count(low)) {
        l.action = low;
    } else {
        d.warnings.push_back(label + L" does '" + a + L"', which is not a known button action; it opens the Formalize settings instead.");
        l.action = L"settings";
    }
    line += L" (" + l.action + L")";
    if (l.blank) line += L", nothing to see";
    if (l.clickLine > 0) {
        l.clickTiles = ClickTiles(l.shapes, l.clickLine, l.clickCap, l.x0, l.y0);
        line += L", clicked along its line";
    }
    return true;
}

}  // namespace sx
