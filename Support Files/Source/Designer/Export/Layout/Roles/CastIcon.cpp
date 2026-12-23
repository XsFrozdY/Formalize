// The addon export: the icon of the spell being cast.
#include "Role.h"

namespace sx {

bool RoleIn::CastIcon() {
    FZ_TRACE();
    l.unit = Lower(Trim(li.Prop(L"casticon.unit")));
    if (l.unit.empty() || !KnownUnit(l.unit)) l.unit = partUnit;
    l.mapShape = Lower(li.Prop(L"shape.kind"));
    l.mapShape = (l.mapShape == L"circle" || l.mapShape == L"oval") ? L"circle" : L"square";
    line += L" of " + l.unit + L" (" + l.mapShape + L", only while casting)";
    return true;
}

}  // namespace sx
