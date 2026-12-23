// The Effect "Fast Blur" (effect.kind blur.fast) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::FastBlur() {
    FZ_TRACE();
    const std::string dims = T("fx.dims");
    for (int k = 0; k < 2; ++k) {
        if (dims != "v") BoxPass(img, N("fx.blur") * s * 0.7, true, On1("fx.repeat"));
        if (dims != "h") BoxPass(img, N("fx.blur") * s * 0.7, false, On1("fx.repeat"));
    }
}

} // namespace fz::fxr
