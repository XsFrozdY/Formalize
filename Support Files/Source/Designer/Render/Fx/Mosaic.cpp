// The Effect "Mosaic" (effect.kind mosaic) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Mosaic() {
    FZ_TRACE();
    const double bw = std::max(1.0, W / N("fx.nx")), bh = std::max(1.0, H / N("fx.ny"));
    const bool sharp = On1("fx.sharp");
    const Img src = img;
    const int ox = (int)std::ceil(L / bw), oy = (int)std::ceil(Tp / bh);
    for (int by = -oy; by * bh + Tp < img.h; ++by)
        for (int bx = -ox; bx * bw + L < img.w; ++bx) {
            const int x0 = std::max(0, (int)std::lround(L + bx * bw)), x1 = std::min(img.w, (int)std::lround(L + (bx + 1) * bw));
            const int y0 = std::max(0, (int)std::lround(Tp + by * bh)), y1 = std::min(img.h, (int)std::lround(Tp + (by + 1) * bh));
            if (x1 <= x0 || y1 <= y0) continue;
            double sum[4] = {};
            if (sharp) { const P4 p = Get(src, (x0 + x1) / 2, (y0 + y1) / 2, false); sum[0] = p.r; sum[1] = p.g; sum[2] = p.b; sum[3] = p.a; }
            else {
                for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) for (int c = 0; c < 4; ++c) sum[c] += src.At(x, y)[c];
                for (double& v : sum) v /= (double)(x1 - x0) * (y1 - y0);
            }
            for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) for (int c = 0; c < 4; ++c) img.At(x, y)[c] = (float)sum[c];
        }
}

} // namespace fz::fxr
