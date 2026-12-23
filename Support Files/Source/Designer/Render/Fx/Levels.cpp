// The Effect "Levels" (effect.kind levels) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Levels() {
    FZ_TRACE();
    const double ib = N("fx.inblack") / 255, iw = N("fx.inwhite") / 255, gm = N("fx.gamma"), ob = N("fx.outblack") / 255, ow = N("fx.outwhite") / 255;
    const std::string ch = T("fx.channel");
    auto f = [&](double v) { return ob + (ow - ob) * std::pow(std::clamp((v - ib) / (std::fabs(iw - ib) < 1e-4 ? 1e-4 : iw - ib), 0.0, 1.0), 1 / gm); };
    Colours(img, [&](double* c) {
        if (ch == "rgb" || ch == "r") c[0] = f(c[0]);
        if (ch == "rgb" || ch == "g") c[1] = f(c[1]);
        if (ch == "rgb" || ch == "b") c[2] = f(c[2]);
        if (ch == "a") c[3] = f(c[3]);
    });
}

} // namespace fz::fxr
