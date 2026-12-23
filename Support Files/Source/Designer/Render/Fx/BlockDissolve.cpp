// The Effect "Block Dissolve" (effect.kind dissolve) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::BlockDissolve() {
    FZ_TRACE();
    const double d = Done(fx, ms);
    const double bw = std::max(1.0, N("fx.bw") * s), bh = std::max(1.0, N("fx.bh") * s), soft = std::min(1.0, N("fx.feather") / 50);
    const int seed = (int)N("fx.seed");
    Erase([=](double x, double y) { const double r = Rnd((int64_t)(x / bw), (int64_t)(y / bh), seed); return Smooth(r * (1 + soft) - soft - 1e-6, r * (1 + soft) + 1e-6, d * (1 + soft) - 1e-4); });
}

} // namespace fz::fxr
