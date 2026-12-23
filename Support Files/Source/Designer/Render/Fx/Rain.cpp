// The Effect "Rain" (effect.kind rain) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Rain() {
    FZ_TRACE();
    const bool snow = T("fx.type") == "snow";
    const int n = (int)N("fx.amount"), seed = (int)N("fx.seed");
    const double sp = N("fx.speed") * s * (snow ? 0.2 : 1), sz = N("fx.size") * s, len = N("fx.length") * s, depth = N("fx.depth") / 100, wind = N("fx.wind") * s, op = N("fx.opacity") / 100;
    const double tan_ = std::tan(Rad(N("fx.angle")));
    const Color c = Col("effect.color");
    const Img own = Graphic(fx);
    const anim::Making make = anim::MakingOf(fx);
    const double at = make.loop && ms > make.from ? make.from + std::fmod(ms - make.from, make.to - make.from) : ms;
    const bool falls = make.to < 0 || (at >= make.from && at <= make.to);
    for (int k = 0; falls && k < n; ++k) {
        const double z = 1 - depth * Rnd(k, 1, seed), span = H + len + sz * 2;
        const double y = Fract(Rnd(k, 2, seed) + sec * sp * z / span) * span - len, x0 = Rnd(k, 3, seed) * (W + std::fabs(tan_) * H) - (tan_ > 0 ? tan_ * H : 0);
        const Vec2 p{ L + x0 + tan_ * y + (snow ? std::sin(sec * 2 * z + k) * wind : 0), Tp + y };
        if (own.w) { Stamp(img, own, p, std::max(0.4, sz * z), 0, op * z, "opaque"); continue; }
        const Vec2 q = snow ? p : p + Vec2{ tan_, 1 }.Norm() * (len * z);
        Capsule(img, p, q, snow ? sz * z : sz * z * 0.3, std::max(0.4, sz * z * (snow ? 1 : 0.6)), snow ? 0.8 : 0.2, c, c, op * z, "opaque");
    }
}

} // namespace fz::fxr
