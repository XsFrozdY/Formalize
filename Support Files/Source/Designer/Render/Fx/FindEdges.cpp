// The Effect "Find Edges" (effect.kind edges) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::FindEdges() {
    FZ_TRACE();
    const Img src = img;
    const float mix = Sat(N("fx.mix") / 100);
    const bool inv = On1("fx.invert");
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            float* p = img.At(x, y);
            if (p[3] <= 0) continue;
            float o[3];
            for (int c = 0; c < 3; ++c) {
                auto v = [&](int dx, int dy) { const P4 q = Get(src, x + dx, y + dy, false); return c == 0 ? q.r : c == 1 ? q.g : q.b; };
                const float gx = v(1, -1) + 2 * v(1, 0) + v(1, 1) - v(-1, -1) - 2 * v(-1, 0) - v(-1, 1), gy = v(-1, 1) + 2 * v(0, 1) + v(1, 1) - v(-1, -1) - 2 * v(0, -1) - v(1, -1);
                const float e = Sat(std::hypot(gx, gy) / 2);
                o[c] = inv ? 1 - e : e;
            }
            for (int c = 0; c < 3; ++c) p[c] = p[c] * mix + o[c] * p[3] * (1 - mix);
        }
}

} // namespace fz::fxr
