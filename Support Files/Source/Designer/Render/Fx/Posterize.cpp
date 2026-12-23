// The Effect "Posterize" (effect.kind posterize) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Posterize() {
    FZ_TRACE();
    const double n = std::max(1.0, std::floor(N("fx.levels")) - 1);
    Colours(img, [&](double* c) { for (int k = 0; k < 3; ++k) c[k] = std::floor(c[k] * n + 0.5) / n; });
}

} // namespace fz::fxr
