// The addon export: the minimap.
#include "Role.h"

namespace sx {

bool RoleIn::Map() {
    FZ_TRACE();
    std::wstring ms = Lower(Trim(li.Prop(L"map.shape")));
    if (ms.empty()) {
        std::wstring k = Lower(li.Prop(L"shape.kind"));
        ms = (k == L"circle" || k == L"oval") ? L"circle" : L"square";
    }
    l.mapShape = (ms == L"circle") ? L"circle" : (ms == L"rounded" ? L"rounded" : (ms == L"custom" ? L"custom" : L"square"));
    // rounded and custom: the map is masked with a picture of its own outline
    if (l.mapShape == L"rounded" || l.mapShape == L"custom") l.maskFile = L"parts/map_mask.tga";
    line += L" (" + l.mapShape + L")";
    return true;
}

}  // namespace sx
