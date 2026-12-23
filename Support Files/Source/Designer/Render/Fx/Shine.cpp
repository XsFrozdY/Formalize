// The Effect "Shine" (effect.kind shine) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Shine() {
    FZ_TRACE();
    const double w = std::max(1.0, N("fx.width") * s), a = Rad(N("fx.angle")), soft = N("fx.soft") / 100, k = N("fx.intensity") / 100;
    const double lean = std::fabs(std::tan(a)) * H, span = W + lean + 2 * w, go = 1.0 / std::max(0.05, N("effect.speed") / 100), all = go + N("fx.pause");
    const double at = std::fmod(sec, all) / go * span - w - lean / 2;
    const Color c = Col("effect.color");
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            float* p = img.At(x, y);
            if (p[3] <= 0) continue;
            const double d = std::fabs(x - L + (y - Tp - H / 2) * std::tan(a) - at) / (w / 2);
            if (d >= 1) continue;
            const float v = Sat((soft > 0 ? Smooth(0, soft, 1 - d) : 1) * k) * p[3];
            p[0] = std::min(p[3], p[0] + c.r * v); p[1] = std::min(p[3], p[1] + c.g * v); p[2] = std::min(p[3], p[2] + c.b * v);
        }
}

} // namespace fz::fxr
