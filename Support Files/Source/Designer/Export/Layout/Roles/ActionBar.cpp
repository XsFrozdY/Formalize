// The addon export: action buttons.
#include "Role.h"

namespace sx {

bool RoleIn::ActionBar() {
    FZ_TRACE();
    // bar: 1-8, pet or stance; an empty one gets its number after all layers are read
    std::wstring bar = Lower(Trim(li.Prop(L"actionbar.bar")));
    if (bar == L"pet" || bar == L"stance") {
        l.bar = bar;
    } else if (!bar.empty()) {
        int n = static_cast<int>(ToNumber(bar, 0));
        if (n >= 1 && n <= 8) l.bar = std::to_wstring(n);
        else d.warnings.push_back(label + L" uses action bar '" + bar + L"', which does not exist (1-8, pet or stance); it gets the next free bar.");
    }
    l.buttons = std::max(1, std::min(12, static_cast<int>(ToNumber(li.Prop(L"actionbar.buttons"), p.actionbarButtons))));
    l.rows = std::max(1, std::min(l.buttons, static_cast<int>(ToNumber(li.Prop(L"actionbar.rows"), 1))));
    return true;
}

}  // namespace sx
