// The Effect "Linear Wipe" (effect.kind wipe) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::LinearWipe() {
    FZ_TRACE();
    const double d = Done(fx, ms), fe = std::max(1.0, N("fx.feather") * s);
    const Vec2 v = Dir(N("fx.angle"));
    const double span = std::fabs(v.x) * W + std::fabs(v.y) * H, edge = d * (span + fe) - fe;
    Erase([=](double x, double y) { return 1 - Smooth(edge, edge + fe, Dot({ x - L - W / 2, y - Tp - H / 2 }, v) + span / 2); });
}

} // namespace fz::fxr
