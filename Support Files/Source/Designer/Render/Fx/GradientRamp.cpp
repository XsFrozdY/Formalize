// The Effect "Gradient Ramp" (effect.kind gen.gradient) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::GradientRamp() {
    FZ_TRACE();
    const Vec2 a = At("fx.sx", "fx.sy"), b = At("fx.ex", "fx.ey");
    const Color A = Col("fx.colora"), B = Col("fx.colorb");
    const bool radial = T("fx.type") == "radial";
    const double sc = N("fx.scatter") * s, mix = N("fx.mix") / 100, l2 = std::max(1.0, (b - a).Len2());
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            float* p = img.At(x, y);
            if (p[3] <= 0) continue;
            Vec2 q{ (double)x, (double)y };
            if (sc > 0) q += { (Rnd(x, y) - 0.5) * sc, (Rnd(y, x, 1) - 0.5) * sc };
            const Color c = A.Mix(B, Sat(radial ? Dist(q, a) / std::sqrt(l2) : Dot(q - a, b - a) / l2));
            const float k = (float)(1 - mix);
            p[0] += (c.r * p[3] - p[0]) * k; p[1] += (c.g * p[3] - p[1]) * k; p[2] += (c.b * p[3] - p[2]) * k;
        }
}

} // namespace fz::fxr
