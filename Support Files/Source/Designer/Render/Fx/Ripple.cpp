// The Effect "Ripple" (effect.kind ripple) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Ripple() {
    FZ_TRACE();
    const Vec2 c = At("fx.cx", "fx.cy");
    const double r = std::max(1.0, N("fx.radius") / 100 * std::hypot(W, H) / 2), w = std::max(1.0, N("fx.width") * s), h = N("fx.height") * s;
    const double ph = N("fx.phase") / 360 + sec * N("fx.speed");
    const bool sym = T("fx.type") == "sym";
    Warp(img, [&](double x, double y) {
        const Vec2 p{ x, y };
        const double d = Dist(p, c);
        if (d > r || d < 1e-6) return p;
        const double k = h * std::sin(2 * kPi * (d / w - ph)) * Smooth(0, 0.25, 1 - d / r);
        const Vec2 n = (p - c) / d;
        return sym ? p + n * k : p + n * (k * 0.6) + n.Perp() * (k * 0.8);
    });
}

} // namespace fz::fxr
