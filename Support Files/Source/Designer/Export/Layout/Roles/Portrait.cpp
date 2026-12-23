// The addon export: a portrait.
#include "Role.h"

namespace sx {

bool RoleIn::Portrait() {
    FZ_TRACE();
    l.unit = Lower(Trim(li.Prop(L"portrait.unit")));
    if (l.unit.empty() || !KnownUnit(l.unit)) l.unit = partUnit;
    // Shape: circle, circle-square, squircle or square (portrait.shape; else guessed from the outline).
    l.mapShape = Lower(Trim(li.Prop(L"portrait.shape")));
    if (l.mapShape != L"circle" && l.mapShape != L"circlesquare" && l.mapShape != L"squircle" && l.mapShape != L"square") {
        l.mapShape = Lower(li.Prop(L"shape.kind"));
        l.mapShape = (l.mapShape == L"circle" || l.mapShape == L"oval") ? L"circle" : L"square";
    }
    if (l.mapShape == L"circlesquare" || l.mapShape == L"squircle") l.maskFile = L"parts/" + lname + L"_mask.tga";
    // Animated 3D or static 2D (portrait.mode; auto = 3D on an animated design, 2D on a static one).
    l.model = Lower(Trim(li.Prop(L"portrait.mode"))) == L"3d";
    line += L" of " + l.unit + L" (" + l.mapShape + (l.model ? L", 3D" : L"") + L")";
    return true;
}

}  // namespace sx
