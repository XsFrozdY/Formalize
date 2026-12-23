// The Effect "Drop Shadow" (effect.kind shadow) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::DropShadow() {
    FZ_TRACE();
    const Vec2 off = Dir(N("fx.angle")) * (N("fx.distance") * s);
    const double size = N("fx.size") * s, spread = N("fx.spread") / 100, noise = N("fx.noise") / 100, op = N("fx.opacity") / 100;
    const Color c = Col("effect.color");
    const std::string mode = T("fx.blend");
    const Moved at = Where();
    Img sh(img.w, img.h);
    for (int y = 0; y < img.h; ++y) for (int x = 0; x < img.w; ++x) { const Vec2 q = at.From({ (double)x, (double)y }) - off; sh.At(x, y)[3] = Sample(img, q.x, q.y).a; }
    if (size > 0.3) Gaussian(sh, size, "both", false);
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            double a = sh.At(x, y)[3];
            if (spread > 0) a = std::clamp(a / std::max(0.02, 1 - spread), 0.0, 1.0);
            if (noise > 0) a *= 1 - noise * Rnd(x, y);
            const float al = Sat(a * op);
            const P4 o = Get(img, x, y, false);
            float* d = img.At(x, y);
            Put(d, {});
            if (mode == "add" || mode == "screen") Blend(d, { c.r * al, c.g * al, c.b * al, 0 }, mode);
            else if (mode == "sub") Put(d, { 0, 0, 0, Sat(al * (c.r + c.g + c.b) / 3) });
            else if (mode == "mul") Put(d, { 0, 0, 0, Sat(al * (1 - (c.r + c.g + c.b) / 3)) });
            else Blend(d, { c.r * al, c.g * al, c.b * al, al }, mode);
            Blend(d, o, "opaque");
        }
}

} // namespace fz::fxr
