// The Effect "Turbulent Displace" (effect.kind displace) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::TurbulentDisplace() {
    FZ_TRACE();
    const std::string pin = T("fx.pin"), type = T("fx.type");
    const double am = N("fx.amount") * s * 0.8, sz = std::max(1.0, N("fx.size") * s), ev = N("fx.evolution") / 360 * 4 + sec * N("fx.speed");
    const int seed = (int)N("fx.seed"), oct = std::min(6, (int)N("fx.complexity"));
    const double base = type == "smoother" ? sz * 1.8 : sz;
    auto noise = [&](double x, double y, int k) {
        double v = 0, a = 1, sum = 0, q = 1 / base;
        for (int o = 0; o < oct; ++o) { v += (Noise3(x * q, y * q, ev + o * 9, seed + k * 131 + o) * 2 - 1) * a; sum += a; a *= 0.5; q *= 2; }
        return v / sum;
    };
    Warp(img, [&](double x, double y) {
        const double f = Free(pin, x, y);
        double dx = 0, dy = 0;
        if (type == "bulge") { const double n = noise(x, y, 0); const Vec2 c{ (std::floor(x / sz) + 0.5) * sz, (std::floor(y / sz) + 0.5) * sz }; dx = (x - c.x) / sz * n * am; dy = (y - c.y) / sz * n * am; }
        else if (type == "twist") { const double n = noise(x, y, 0); const Vec2 q = Rotate({ x, y }, { L + W / 2, Tp + H / 2 }, n * am / std::max(W, H) * 3); dx = q.x - x; dy = q.y - y; }
        else { if (type != "v") dx = noise(x, y, 0) * am; if (type != "h") dy = noise(x, y, 1) * am; }
        return Vec2{ x + dx * f, y + dy * f };
    });
}

} // namespace fz::fxr
