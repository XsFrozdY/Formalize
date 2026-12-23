// The Effect "Beam" (effect.kind beam) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Beam() {
    FZ_TRACE();
    const Vec2 a = At("fx.sx", "fx.sy"), b = At("fx.ex", "fx.ey");
    const double len = N("fx.length") / 100, t = On1("fx.auto") ? Fract(sec * N("fx.speed")) : N("fx.time") / 100;
    const double h = t * (1 + len), t0 = std::clamp(h - len, 0.0, 1.0), t1 = std::clamp(h, 0.0, 1.0);
    if (!On1("fx.over")) std::fill(img.px.begin(), img.px.end(), 0.f);
    if (t1 > t0) {
        const double w0 = N("fx.thick0") * s / 2, w1 = N("fx.thick1") * s / 2;
        auto w = [&](double q) { return w0 + (w1 - w0) * q; };
        const Color out = Col("effect.color"), in = Col("fx.inside");
        const double soft = N("fx.soft") / 100;
        Capsule(img, Lerp(a, b, t0), Lerp(a, b, t1), w(t0) * 1.6, w(t1) * 1.6, 0.3 + soft * 0.7, out, out, 1, "opaque");
        Capsule(img, Lerp(a, b, t0), Lerp(a, b, t1), w(t0) * 0.7, w(t1) * 0.7, soft, in, in, 1, "opaque");
    }
}

} // namespace fz::fxr
