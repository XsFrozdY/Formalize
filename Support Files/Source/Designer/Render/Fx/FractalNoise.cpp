// The Effect "Fractal Noise" (effect.kind fractal) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::FractalNoise() {
    FZ_TRACE();
    const std::string type = T("fx.type"), mode = T("fx.blend");
    const double sz = std::max(1.0, N("fx.scale") * s * 0.6), con = N("fx.contrast") / 100, br = N("fx.brightness") / 100, sub = N("fx.subinf") / 100;
    const double lac = 100 / std::max(10.0, N("fx.subscale")), ev = N("fx.evolution") / 360 * 4 + sec * N("fx.speed"), op = N("fx.opacity") / 100, turn = Rad(N("fx.rotation"));
    const Vec2 off{ N("fx.ox") * s, N("fx.oy") * s };
    const int oct = (int)N("fx.complexity"), seed = (int)N("fx.seed");
    const bool inv = On1("fx.invert"), turb = type.rfind("turb", 0) == 0 || type == "max", str = type == "strings";
    const Color c = Col("effect.color");
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            float* p = img.At(x, y);
            if (p[3] <= 0) continue;
            const Vec2 q = Rotate({ (double)x, (double)y }, { L, Tp }, -turn) - Vec2{ L, Tp } - off;
            double v = 0, a = 1, sum = 0, f = 1 / sz;
            for (int o = 0; o < oct; ++o) {
                double n = Noise3(q.x * f + (type == "dynamic" ? v * 2 : 0), q.y * f * (str ? 0.15 : 1), ev * (type == "cloudy" ? 0.4 : 1) + o * 5, seed + o * 17);
                if (turb) n = std::fabs(2 * n - 1);
                if (type == "turbsharp") n = std::sqrt(n);
                if (type == "turbsmooth") n = n * n * (3 - 2 * n);
                if (type == "max") { v = std::max(v, n * a); sum = 1; } else { v += n * a; sum += a; }
                a *= sub; f *= lac;
            }
            v = std::clamp((v / std::max(1e-6, sum) - 0.5) * con * 1.6 + 0.5 + br, 0.0, 1.0);
            if (inv) v = 1 - v;
            const float k = Sat(op) * p[3], vv = (float)v, keep = p[3];
            if (mode == "opaque") for (int n = 0; n < 3; ++n) { const float cc = n == 0 ? c.r : n == 1 ? c.g : c.b; p[n] += (cc * vv * keep - p[n]) * Sat(op); }
            else Blend(p, { c.r * vv * k, c.g * vv * k, c.b * vv * k, mode == "key" ? vv * k : k }, mode);
            p[3] = keep;
            for (int n = 0; n < 3; ++n) p[n] = std::min(p[n], keep);
        }
}

} // namespace fz::fxr
