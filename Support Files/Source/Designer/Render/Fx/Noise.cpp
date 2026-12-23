// The Effect "Noise" (effect.kind noise) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Noise() {
    FZ_TRACE();
    const double am = N("fx.amount") / 100, g = std::max(1.0, N("fx.size") * s), fps = N("fx.fps");
    const bool col = On1("fx.color"), clip = On1("fx.clip");
    const int64_t f = fps > 0 ? (int64_t)std::floor(sec * fps) : 0;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            float* p = img.At(x, y);
            if (p[3] <= 0) continue;
            for (int c = 0; c < 3; ++c) {
                double v = p[c] / p[3] + (Rnd((int64_t)(x / g), (int64_t)(y / g), f * 3 + (col ? c : 0)) * 2 - 1) * am;
                if (!clip) v = v > 1 ? v - 1 : v < 0 ? v + 1 : v;   // wraps, as After Effects does
                p[c] = Sat(v) * p[3];
            }
        }
}

} // namespace fz::fxr
