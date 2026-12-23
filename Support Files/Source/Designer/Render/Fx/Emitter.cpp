// Particles: born at a point or in a box, moving, fading. Particles, Burst and Sparks are kinds of it.
#include "Render/Fx/Fx.h"
#include "Anim/Happening.h"
#include <map>

namespace fz::fxr {

void Fx::Emit(bool burst, bool sparks) {
    FZ_TRACE();
    const Vec2 c = At("fx.cx", "fx.cy");
    const double life = std::max(0.05, N("fx.life")), vel = N("fx.velocity") * s, grav = N("fx.gravity") * s;
    const double drag = sparks ? 0.1 : N("fx.drag") / 100 * 4, rx = sparks ? 0 : N("fx.rx") * s, ry = sparks ? 0 : N("fx.ry") * s;
    const double dir = burst ? 0 : N("fx.dir"), spread = burst ? 360 : N("fx.spread"), sz0 = sparks ? N("fx.size") * s : N("fx.size0") * s, sz1 = sparks ? sz0 : N("fx.size1") * s;
    const Color A = Col("effect.color"), B = Col("fx.colorb");
    const double op = sparks ? 1 : N("fx.opacity") / 100;
    const std::string pk = sparks ? "" : T("fx.kind"), mode = T("fx.blend");
    const int seed = (int)N("fx.seed");
    const Moved to = Where();
    const anim::Making make = anim::MakingOf(fx);   // only between its start and end
    const double at = make.loop && ms > make.from ? make.from + std::fmod(ms - make.from, make.to - make.from) : ms;
    const double sec = at / 1000;
    const double vary = sparks ? 0 : N("fx.vary") / 100, tilt = sparks ? 0 : Rad(N("fx.tilt")), turning = sparks ? 0 : Rad(N("fx.turnspeed"));
    const double in = sparks ? 0 : N("fx.fadein") / 100, out = sparks ? 0.4 : std::max(0.001, N("fx.fadeout") / 100);
    const double twinkle = sparks ? 0 : N("fx.twinkle") / 100, halo = sparks ? 0 : N("fx.halo") / 100;
    const bool tinted = !sparks && T("fx.graphictint") == "tint";
    const Img own = Graphic(fx, tinted);
    const std::vector<Vec2> inside = !sparks && T("fx.area") == "shape" ? InsidePoints(outline, box) : std::vector<Vec2>{};
    // in Preview only what is born while its trigger is true; what lives then lives on
    std::map<int64_t, bool> plays;
    const auto born = [&](double when) {
        if (!happening::Acting::On()) return true;
        const int64_t k = (int64_t)std::floor(when * 10);
        const auto it = plays.find(k);
        return it != plays.end() ? it->second : plays.emplace(k, happening::Plays(fx, k * 100.0)).first->second;
    };
    auto one = [&](int64_t id, double age) {
        if (age < 0 || age > life) return;
        if (make.to >= 0 && ((sec - age) * 1000 < make.from || (sec - age) * 1000 > make.to)) return;
        if (!born(ms / 1000 - age)) return;
        const double k = age / life, a = dir + (Rnd(id, 1, seed) - 0.5) * spread, v = vel * (0.4 + 0.6 * Rnd(id, 2, seed));
        const Vec2 d = Dir(a), p0 = inside.empty() ? c + Vec2{ (Rnd(id, 3, seed) * 2 - 1) * rx, (Rnd(id, 4, seed) * 2 - 1) * ry }
                                                        : Vec2{ L, Tp } + [&](Vec2 q) { return Vec2{ q.x * W, q.y * H }; }(inside[(size_t)(Rnd(id, 3, seed) * 0.9999 * (double)inside.size())]);
        auto where = [&](double t) { const double go = drag > 1e-6 ? (1 - std::exp(-drag * t)) / drag : t; return p0 + d * (v * go) + Vec2{ 0, grav * t * t / 2 }; };
        const Vec2 p = to.To(where(age));
        const Color col = A.Mix(B, (float)k);
        const double fade = op * std::min(1.0, (1 - k) / out) * std::min(1.0, in > 0 ? k / in : age * 20) *
                            (twinkle > 0 ? 1 - twinkle * (0.5 + 0.5 * std::sin(2 * kPi * (age * (2 + 2 * Rnd(id, 7, seed)) + Rnd(id, 8, seed)))) : 1);
        const double size = (sz0 + (sz1 - sz0) * k) * (1 - vary * Rnd(id, 6, seed)) * to.z, turn = to.turn + (Rnd(id, 5, seed) - (tilt > 6.28 ? 0 : 0.5)) * tilt + age * turning;
        if (halo > 0) Capsule(img, p, p, std::max(1.0, size * 1.1), std::max(1.0, size * 1.1), 1, col, col, fade * halo * 0.6, mode);
        if (own.w) { Stamp(img, own, p, std::max(0.4, size / 2), turn, fade, mode, tinted ? &col : nullptr); return; }
        if (sparks) {
            const Vec2 dirNow = (p - to.To(where(std::max(0.0, age - 0.01)))).Norm();
            Capsule(img, p - dirNow * (N("fx.length") * s * to.z * (1 - k * 0.6)), p, 0.2, std::max(0.4, sz0 * to.z / 2), 0.4, B, col, fade, mode);
        } else Splat(img, pk, p, Rotate(d, {}, to.turn), std::max(0.4, size / (pk == "soft" ? 1.2 : 2)), turn, col, fade, mode);
    };
    if (burst) {
        const double ev = std::max(0.05, N("fx.every"));
        const int n = (int)N("fx.count");
        for (int64_t b = (int64_t)std::floor(sec / ev); b >= 0 && sec - b * ev <= life; --b)
            for (int k = 0; k < n; ++k) one(b * 4099 + k, sec - b * ev);
    } else {
        const double rate = N("fx.rate");
        // as if it had been running before the start, so the first moment isn't empty
        const double now = sec + (make.to >= 0 ? 0 : life);
        if (rate > 0) for (int64_t k = (int64_t)std::floor(now * rate); k >= 0 && now - k / rate <= life; --k) one(k, now - k / rate);
    }
}

} // namespace fz::fxr
