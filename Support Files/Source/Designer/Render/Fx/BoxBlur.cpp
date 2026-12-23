// The Effect "Box Blur" (effect.kind blur.box) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::BoxBlur() {
    FZ_TRACE();
    const std::string dims = T("fx.dims");
    const bool rep = On1("fx.repeat");
    for (int k = 0; k < (int)N("fx.iterations"); ++k) {
        if (dims != "v") BoxPass(img, N("fx.radius") * s, true, rep);
        if (dims != "h") BoxPass(img, N("fx.radius") * s, false, rep);
    }
}

} // namespace fz::fxr
