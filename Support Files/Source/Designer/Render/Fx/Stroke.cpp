// The Effect "Stroke" (effect.kind gen.stroke) on a picture.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

void Fx::Stroke() {
    FZ_TRACE();
    const Line l = Outline(outline, box, s, pad);
    const double go = N("fx.travel") * sec * l.len, a = N("fx.start") / 100 * l.len + go, b = N("fx.end") / 100 * l.len + go;
    const double r = N("fx.size") * s / 2, soft = 1 - N("fx.hard") / 100, step = std::max(1.0, r * (0.35 + N("fx.spacing") / 100 * 4));
    const Color c = Col("effect.color");
    const std::string style = T("fx.style");
    Img ink = img.onCard ? Img{} : Img(img.w, img.h);
    if (std::fabs(b - a) > 0.01 && r > 0)
        for (double d = std::min(a, b); d <= std::max(a, b); d += step) {
            const Vec2 p = On(l, d), q = N("fx.spacing") > 0 ? p : On(l, std::min(d + step, std::max(a, b)));
            if (img.onCard) { img.onCard->all.push_back({ p, q, r, r, soft, 1, c, c, Thing::Ink }); continue; }
            Img* to = &ink;
            // the strongest cover wins, so overlapping dabs don't pile up
            const int x0 = std::max(0, (int)(std::min(p.x, q.x) - r - 1)), x1 = std::min(img.w - 1, (int)(std::max(p.x, q.x) + r + 2));
            const int y0 = std::max(0, (int)(std::min(p.y, q.y) - r - 1)), y1 = std::min(img.h - 1, (int)(std::max(p.y, q.y) + r + 2));
            const Vec2 pq = q - p;
            for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
                const Vec2 v{ (double)x, (double)y };
                const double t = std::clamp(Dot(v - p, pq) / std::max(1e-9, pq.Len2()), 0.0, 1.0), dd = Dist(v, p + pq * t);
                float& al = to->At(x, y)[3];
                al = std::max(al, Sat((r + 0.5 - dd) / std::max(1.0, r * soft)));
            }
        }
    if (img.onCard) return;   // (FxCard.cpp lays the ink)
    const float op = Sat(N("fx.opacity") / 100);
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            const float al = ink.At(x, y)[3] * op;
            float* d = img.At(x, y);
            if (style == "reveal") { for (int k = 0; k < 4; ++k) d[k] *= al; continue; }
            if (style == "transparent") Put(d, {});
            if (al > 0) Blend(d, { c.r * al, c.g * al, c.b * al, al }, "opaque");
        }
}

} // namespace fz::fxr
