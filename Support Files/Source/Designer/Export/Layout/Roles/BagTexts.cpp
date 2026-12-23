// The addon export: the bag window's texts: money, currencies, search, tools.
#include "Role.h"

namespace sx {

bool RoleIn::BagTexts() {  // the toolbar area: its search, money and currencies
    FZ_TRACE();
    // optional text look (text.size / text.color), else the addon's (the style kit's font and text colour)
    std::wstring col = li.Prop(L"text.color");
    if (li.HasProp(L"text.size") || IsColor(col)) {
        l.hasTextStyle = true;
        l.size = std::max(6.0, std::min(72.0, ToNumber(li.Prop(L"text.size"), 12)));
        l.color = IsColor(col) ? col : L"#E6EDF3";
    }
    return true;
}

}  // namespace sx
