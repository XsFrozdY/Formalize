// Transitions: takes away what is gone.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Erase(const std::function<double(double, double)>& gone) {
    FZ_TRACE();
    for (int y = 0; y < img.h; ++y) for (int x = 0; x < img.w; ++x) { const float k = 1 - Sat(gone(x, y)); float* p = img.At(x, y); for (int c = 0; c < 4; ++c) p[c] *= k; }
}

} // namespace fz::fxr
