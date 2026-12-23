// The Effect "Hue Saturation" (effect.kind huesat) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::HueSaturation() {
    FZ_TRACE();
    const double hue = N("fx.hue") + N("fx.cycle") * 360 * sec, sat = N("fx.sat") / 100, li = N("fx.light") / 100;
    const bool one = On1("fx.colorize");
    Colours(img, [&](double* c) {
        double h, sa, l;
        RgbToHsl(c, h, sa, l);
        if (one) { h = hue; sa = std::clamp(0.5 + sat / 2, 0.0, 1.0); } else { h += hue; sa = std::clamp(sat < 0 ? sa * (1 + sat) : sa + (1 - sa) * sat * (sa > 0.01), 0.0, 1.0); }
        l = li < 0 ? l * (1 + li) : l + (1 - l) * li;
        HslToRgb(h, sa, l, c);
    });
}

} // namespace fz::fxr
