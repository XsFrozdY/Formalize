// The Effect "Radial Blur" (effect.kind blur.radial) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::RadialBlur() {
    FZ_TRACE();
    const Vec2 c = At("fx.cx", "fx.cy");
    const std::string type = T("fx.type"), aa = T("fx.aa");
    const int most = aa == "low" ? 4 : aa == "medium" ? 5 : aa == "high" ? 6 : 7;
    const double am = N("fx.amount"), far_ = std::hypot(W, H) / 2;
    if (type == "spin") {
        const double a = Rad(am);
        const int n = std::min(most, PassesFor(a * far_));
        const Img src = img;
        for (int y = 0; y < img.h; ++y) for (int x = 0; x < img.w; ++x) { const Vec2 o = Rotate({ (double)x, (double)y }, c, -a / 2); Put(img.At(x, y), Sample(src, o.x, o.y)); }
        Smear(img, n, 'a', [&](int x, int y, double t) { return Rotate({ (double)x, (double)y }, c, a * t); });
    } else {
        const double zoom = am / 100, r = std::max(1.0, N("fx.modradius") * s), mi = type == "wave" ? N("fx.modint") / 100 : 0;
        const int seed = (int)N("fx.seed");
        const Vec2 d = Dir(N("fx.moddir"));
        const bool dirOn = On1("fx.moddiron");
        Smear(img, std::min(most, PassesFor(zoom * far_)), 'a', [&](int x, int y, double t) {
            const Vec2 p{ (double)x, (double)y };
            double k = zoom * t;
            if (type == "wave") {
                const double along = dirOn ? Dot(p - c, d) : Dist(p, c);
                k *= 1 + mi * std::sin(2 * kPi * (along / r + Rnd(seed))) + mi * (Noise3(p.x / r, p.y / r, 0, seed) - 0.5);
            }
            return c + (p - c) / std::max(0.05, 1 + k);
        });
    }
}

} // namespace fz::fxr
