// The Effect "Venetian Blinds" (effect.kind blinds) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::VenetianBlinds() {
    FZ_TRACE();
    const double d = Done(fx, ms), fe = std::max(1.0, N("fx.feather") * s);
    const Vec2 v = Dir(N("fx.dir")).Perp();
    const double w = std::max(1.0, N("fx.width") * s), f = std::min(fe, w), edge = d * (w + f) - f;
    Erase([=](double x, double y) { return 1 - Smooth(edge, edge + f, Fract(Dot({ x - L, y - Tp }, v) / w) * w); });
}

} // namespace fz::fxr
