// The Effect "Bulge" (effect.kind bulge) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Bulge() {
    FZ_TRACE();
    const Vec2 c = At("fx.cx", "fx.cy");
    const double rx = std::max(1.0, N("fx.rx") * s), ry = std::max(1.0, N("fx.ry") * s), h = N("fx.height"), tp = N("fx.taper") * s / std::max(rx, ry);
    const bool pinAll = On1("fx.pinall");
    Warp(img, [&](double x, double y) {
        const Vec2 q{ (x - c.x) / rx, (y - c.y) / ry };
        const double d = q.Len();
        if (d >= 1 + tp) return Vec2{ x, y };
        double k = d < 1 ? 1 - d * d : 0;
        if (tp > 0) k *= 1 - Smooth(1 - tp, 1, d);
        if (pinAll) k *= std::clamp(std::min({ x - L, L + W - x, y - Tp, Tp + H - y }) / (0.2 * std::min(W, H)), 0.0, 1.0);
        const double z = h >= 0 ? 1 / (1 + h * k) : 1 - h * k;
        return c + (Vec2{ x, y } - c) * z;
    });
}

} // namespace fz::fxr
