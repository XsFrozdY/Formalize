// The Effect "Radial Fast Blur" (effect.kind blur.radialfast) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::RadialFastBlur() {
    FZ_TRACE();
    const Vec2 c = At("fx.cx", "fx.cy");
    const double z = N("fx.amount") / 100;
    const std::string how = T("fx.zoom"), mode = T("fx.blend");
    const Img src = img;
    Smear(img, PassesFor(z * std::hypot(W, H) / 2), how == "bright" ? 'b' : how == "dark" ? 'd' : 'a',
          [&](int x, int y, double t) { return c + (Vec2{ (double)x, (double)y } - c) / (1 + z * t); });
    if (mode != "opaque") {
        Img out = src;
        for (int y = 0; y < img.h; ++y) for (int x = 0; x < img.w; ++x) Blend(out.At(x, y), Get(img, x, y, false), mode);
        img = std::move(out);
    }
}

} // namespace fz::fxr
