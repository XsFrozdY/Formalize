// The Effect "Lightning" (effect.kind lightning) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Lightning() {
    FZ_TRACE();
    const Vec2 a = At("fx.sx", "fx.sy"), b = At("fx.ex", "fx.ey");
    const int n = (int)N("fx.segments"), detail = (int)N("fx.detail"), seed = (int)N("fx.seed");
    const int64_t f = (int64_t)std::floor(sec * N("fx.speed"));
    const double amp = N("fx.amp") * s, w = N("fx.width") * s / 2, core = N("fx.core"), br = N("fx.branch");
    const Color out = Col("effect.color"), in = Col("fx.inside");
    const std::string mode = T("fx.blend");
    const Vec2 side = (b - a).Norm().Perp();
    std::vector<std::pair<std::vector<Vec2>, double>> bolts;
    auto bolt = [&](Vec2 p, Vec2 q, int parts, double am, int64_t id) {
        std::vector<Vec2> v;
        for (int k = 0; k <= parts; ++k) {
            const double t = (double)k / parts;
            double o = 0, am2 = am;
            for (int d = 0; d <= detail; ++d) { o += (Noise3(t * parts * std::pow(2.0, d) * 0.5, (double)id, (double)f, seed + d * 7) * 2 - 1) * am2; am2 *= 0.5; }
            v.push_back(Lerp(p, q, t) + side * (o * std::min(1.0, 6 * std::min(t, 1 - t) + (id && t > 0.5 ? 1 : 0))));
        }
        return v;
    };
    bolts.push_back({ bolt(a, b, std::max(2, n * (detail > 2 ? 2 : 1)), amp, 0), 1 });
    for (int k = 1; k < n; ++k)
        if (Rnd(k, f, seed + 91) < br) {
            const Vec2 p = bolts[0].first[std::min(bolts[0].first.size() - 1, (size_t)k * (bolts[0].first.size() - 1) / n)];
            const Vec2 q = p + Rotate((b - a) * (0.12 + 0.2 * Rnd(k, f, seed + 92)), {}, (Rnd(k, f, seed + 93) - 0.5) * 1.8);
            bolts.push_back({ bolt(p, q, std::max(2, n / 4), amp * 0.4, k), 0.5 });
        }
    for (auto& bo : bolts) for (size_t k = 1; k < bo.first.size(); ++k) Capsule(img, bo.first[k - 1], bo.first[k], w * bo.second * 1.6, w * bo.second * 1.6, 1, out, out, mode == "opaque" ? 0.6 : 0.35, mode);
    for (auto& bo : bolts) for (size_t k = 1; k < bo.first.size(); ++k) Capsule(img, bo.first[k - 1], bo.first[k], std::max(0.5, w * core * bo.second), std::max(0.5, w * core * bo.second), 0.3, in, in, 1, "opaque");
}

} // namespace fz::fxr
