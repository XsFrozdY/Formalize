// The addon export: the elite or rare mark.
#include "Role.h"

namespace sx {

bool RoleIn::Elite() {
    FZ_TRACE();
    l.unit = Lower(Trim(li.Prop(L"elite.unit")));
    if (l.unit.empty() || !KnownUnit(l.unit)) l.unit = p.unit.empty() ? L"target" : p.unit;
    line += L" of " + l.unit;
    return true;
}

}  // namespace sx
