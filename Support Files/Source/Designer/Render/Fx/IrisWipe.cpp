// The Effect "Iris Wipe" (effect.kind iris) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::IrisWipe() {
    FZ_TRACE();
    const double d = Done(fx, ms), fe = std::max(1.0, N("fx.feather") * s);
    const Vec2 c = At("fx.cx", "fx.cy");
    const int n = (int)N("fx.points");
    const double in = N("fx.inner") / 100, turn = Rad(N("fx.rotation")), r = d * (std::hypot(W, H) * 0.75 / std::max(0.3, in * std::cos(kPi / n)) + fe) - fe;
    Erase([=](double x, double y) {
        const double a = std::atan2(x - c.x, c.y - y) - turn, k = std::fabs(Fract(a / (2 * kPi) * n + 0.5) - 0.5) * 2;   // 0 at a tip, 1 between two
        const double edge = in >= 0.999 ? std::cos(kPi / n) / std::cos((1 - k) * kPi / n) : 1 + (in - 1) * k;
        return 1 - Smooth(r, r + fe, std::hypot(x - c.x, y - c.y) / edge);
    });
}

} // namespace fz::fxr
