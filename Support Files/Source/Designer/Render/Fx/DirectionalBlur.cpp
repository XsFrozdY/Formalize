// The Effect "Directional Blur" (effect.kind blur.directional) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::DirectionalBlur() {
    FZ_TRACE();
    Directional(img, N("fx.dir"), N("fx.length") * s);
}

} // namespace fz::fxr
