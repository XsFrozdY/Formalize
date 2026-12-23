// The Effect "Glow" (effect.kind glow) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Glow() {
    FZ_TRACE();
    const Img src = img;
    const bool colour = T("fx.basedon") == "color";
    const double th = N("fx.threshold") / 100, inten = N("fx.intensity");
    for (size_t k = 0; k + 3 < img.px.size(); k += 4) {
        float* p = &img.px[k];
        const double v = colour ? std::max({ p[0], p[1], p[2] }) : p[3];
        const float keep = th <= 0 ? 1.f : Sat((v - th) / std::max(0.02, 1 - th));
        for (int c = 0; c < 4; ++c) p[c] *= keep;
    }
    Gaussian(img, N("fx.radius") * s, T("fx.dims"), false);
    const std::string cols = T("fx.colors"), loop = T("fx.looping"), mode = T("fx.blend"), comp = T("fx.composite");
    static const std::pair<const char*, unsigned> kNamed[] = { { "red", 0xFF2A2A }, { "green", 0x34FF5A }, { "blue", 0x2E6BFF }, { "purple", 0xA63CFF },
                                                              { "teal", 0x1FE0D0 }, { "yellow", 0xFFE02E } };
    const Color A = Col("fx.colora"), B = Col("fx.colorb"), C = Col("fx.colorc");
    const double loops = N("fx.loops"), phase = N("fx.phase") / 360, mid = std::clamp(N("fx.mid") / 100, 0.01, 0.99);
    auto bend = [&](double t) { return t < mid ? t / mid * 0.5 : 0.5 + (t - mid) / (1 - mid) * 0.5; };
    auto ramp = [&](double v) {
        const double t = Fract((1 - v) * loops + phase);
        if (loop == "sawab") return A.Mix(B, (float)bend(t));
        if (loop == "sawba") return B.Mix(A, (float)bend(t));
        const Color* o[3] = { &A, &B, &C };
        if (loop == "bcab") { o[0] = &B; o[1] = &C; o[2] = &A; } else if (loop == "cbac") { o[0] = &C; o[1] = &B; o[2] = &A; }
        else if (loop == "acba") { o[0] = &A; o[1] = &C; o[2] = &B; } else if (loop == "bacb") { o[0] = &B; o[1] = &A; o[2] = &C; }
        else if (loop == "cabc") { o[0] = &C; o[1] = &A; o[2] = &B; }
        const double u = t * 3;
        const int k = std::min(2, (int)u);
        return o[k]->Mix(*o[(k + 1) % 3], (float)bend(u - k));
    };
    unsigned named = 0;
    for (auto& kv : kNamed) if (cols == kv.first) named = kv.second;
    for (size_t k = 0; k + 3 < img.px.size(); k += 4) {
        float* p = &img.px[k];
        if (p[3] <= 0) continue;
        const double v = std::clamp((double)p[3], 0.0, 1.0);
        const float a = Sat(v * inten);
        if (named || cols == "ab" || cols == "map") {
            const Color c = named ? Color::Rgb(named) : cols == "map" ? Color::Rgb(0x000000).Mix(Color::Rgb(0xFFFFFF), (float)v) : ramp(v);
            p[0] = c.r * a; p[1] = c.g * a; p[2] = c.b * a;
        } else for (int c = 0; c < 3; ++c) p[c] = Sat(p[c] * inten);
        p[3] = a;
    }
    if (const Moved at = Where(); at.on) Warp(img, [&](double x, double y) { return at.From({ x, y }); });
    const Img glow = img;
    img = comp == "none" ? Img(img.w, img.h) : src;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            const P4 gl = Get(glow, x, y, false);
            float* d = img.At(x, y);
            if (comp == "behind") {   // the original stays in front of its glow
                const P4 o = Get(src, x, y, false);
                Put(d, {});
                Blend(d, gl, mode == "sub" || mode == "mul" ? "opaque" : mode);
                Blend(d, o, "opaque");
            } else Blend(d, gl, comp == "none" ? "opaque" : mode);
        }
}

} // namespace fz::fxr
