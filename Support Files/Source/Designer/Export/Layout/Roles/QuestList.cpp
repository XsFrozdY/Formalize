// The addon export: the quest list.
#include "Role.h"

namespace sx {

bool RoleIn::QuestList() {
    FZ_TRACE();
    l.size = std::max(6.0, std::min(72.0, ToNumber(li.Prop(L"text.size"), 12)));
    std::wstring col = li.Prop(L"text.color");
    l.color = IsColor(col) ? col : L"#E6EDF3";
    l.questBars = Trim(li.Prop(L"quest.bars", L"1")) != L"0";
    line += L" (" + Num(l.size) + L" px" + (l.questBars ? L", progress bars)" : L")");
    return true;
}

}  // namespace sx
