// The Effect "Trail" (effect.kind trail) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Trail() {
    FZ_TRACE();
    const Line l = Outline(outline, box, s, pad);
    const int n = (int)N("fx.count");
    const double tail = N("fx.length") / 100 * l.len, r = N("fx.size") * s / 2, tp = N("fx.taper") / 100, sp = N("fx.speed");
    const Color A = Col("effect.color"), B = Col("fx.colorb");
    const std::string mode = T("fx.blend");
    for (int k = 0; k < n; ++k) {
        const double head = (sp * sec + (double)k / n) * l.len;
        const int seg = std::clamp((int)(tail / std::max(1.0, r)), 2, 160);
        for (int q = seg - 1; q >= 0; --q) {
            const double u0 = (double)q / seg, u1 = (double)(q + 1) / seg, way = sp < 0 ? 1 : -1;
            const double w0 = r * (1 - tp * u0);
            if (w0 <= 0.05) continue;
            const Color c = A.Mix(B, (float)u0);
            Capsule(img, On(l, head + way * u0 * tail), On(l, head + way * u1 * tail), w0, r * (1 - tp * u1), 0.8, c, c, (1 - u0) * (mode == "opaque" ? 1 : 0.6), mode);
        }
    }
}

} // namespace fz::fxr
