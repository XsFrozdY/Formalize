// The Effect "Gaussian Blur" (effect.kind blur.gaussian) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::GaussianBlur() {
    FZ_TRACE();
    Gaussian(img, N("fx.blur") * s, T("fx.dims"), false);
}

} // namespace fz::fxr
