// The Effect "Wave Warp" (effect.kind wave) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::WaveWarp() {
    FZ_TRACE();
    const std::string pin = T("fx.pin"), type = T("fx.type");
    const double h = N("fx.height") * s, w = std::max(0.5, N("fx.width") * s), ph = N("fx.phase") / 360 + sec * N("fx.speed");
    const Vec2 d = Dir(N("fx.dir")), side = d.Perp();
    Warp(img, [&](double x, double y) {
        const double off = h * Wave(type, Dot({ x - L, y - Tp }, d) / w - ph) * Free(pin, x, y);
        return Vec2{ x + side.x * off, y + side.y * off };
    });
}

} // namespace fz::fxr
