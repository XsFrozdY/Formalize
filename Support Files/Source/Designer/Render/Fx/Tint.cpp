// The Effect "Tint" (effect.kind tint) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Tint() {
    FZ_TRACE();
    const Color b = Col("fx.black"), w = Col("fx.white");
    const double am = N("fx.amount") / 100;
    Colours(img, [&](double* c) {
        const Color t = b.Mix(w, (float)(0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]));
        c[0] += (t.r - c[0]) * am; c[1] += (t.g - c[1]) * am; c[2] += (t.b - c[2]) * am;
    });
}

} // namespace fz::fxr
