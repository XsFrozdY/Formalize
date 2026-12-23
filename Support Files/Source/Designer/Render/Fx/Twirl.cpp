// The Effect "Twirl" (effect.kind twirl) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Twirl() {
    FZ_TRACE();
    const Vec2 c = At("fx.cx", "fx.cy");
    const double turn = N("fx.turn"), r = std::max(1.0, N("fx.radius") / 100 * std::max(W, H));
    const double a = Rad(N("fx.angle")) * (turn > 0 ? std::sin(2 * kPi * sec * turn) : 1);
    Warp(img, [&](double x, double y) {
        const double d = std::hypot(x - c.x, y - c.y);
        return d >= r ? Vec2{ x, y } : Rotate({ x, y }, c, -a * (1 - d / r) * (1 - d / r));
    });
}

} // namespace fz::fxr
