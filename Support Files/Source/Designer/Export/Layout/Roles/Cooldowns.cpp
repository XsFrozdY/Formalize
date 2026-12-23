// The addon export: the cooldown tracker.
#include "Role.h"

namespace sx {

bool RoleIn::Cooldowns() {  // 2.4.0: optional icon size and gap (else the addon's)
    FZ_TRACE();
    l.size = 0;
    l.meterRows = -1;
    std::wstring sz = Trim(li.Prop(L"cooldowns.size")), gp = Trim(li.Prop(L"cooldowns.gap"));
    if (!sz.empty() && ToNumber(sz, 0) > 0) l.size = std::max(8.0, std::min(128.0, ToNumber(sz, 32)));
    if (!gp.empty()) l.meterRows = std::max(0, std::min(64, static_cast<int>(ToNumber(gp, 2))));
    if (l.size > 0) line += L" (" + Num(l.size) + L" px icons)";
    return true;
}

}  // namespace sx
