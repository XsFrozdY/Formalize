// The Effect "Gradient Map" (effect.kind gradientmap) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::GradientMap() {
    FZ_TRACE();
    const Color A = Col("fx.colora"), B = Col("fx.colorb"), C = Col("fx.colorc");
    const double mid = N("fx.mid") / 100, am = N("fx.amount") / 100;
    Colours(img, [&](double* c) {
        const double v = 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2];
        const Color t = v < mid ? A.Mix(B, (float)(v / mid)) : B.Mix(C, (float)((v - mid) / (1 - mid)));
        c[0] += (t.r - c[0]) * am; c[1] += (t.g - c[1]) * am; c[2] += (t.b - c[2]) * am;
    });
}

} // namespace fz::fxr
