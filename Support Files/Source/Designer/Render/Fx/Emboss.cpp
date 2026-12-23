// The Effect "Emboss" (effect.kind emboss) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Emboss() {
    FZ_TRACE();
    const Img src = img;
    const float mix = Sat(N("fx.mix") / 100);
    const Vec2 d = Dir(N("fx.dir")) * std::max(0.5, N("fx.relief") * s);
    const double con = N("fx.contrast") / 100;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            float* p = img.At(x, y);
            if (p[3] <= 0) continue;
            float o[3];
            const P4 a = Sample(src, x + d.x, y + d.y), b = Sample(src, x - d.x, y - d.y);
            const double v = 0.5 + ((b.r + b.g + b.b + b.a) - (a.r + a.g + a.b + a.a)) / 4 * con;
            o[0] = o[1] = o[2] = Sat(v);
            for (int c = 0; c < 3; ++c) p[c] = p[c] * mix + o[c] * p[3] * (1 - mix);
        }
}

} // namespace fz::fxr
