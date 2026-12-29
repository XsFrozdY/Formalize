#include "Doc/LookFx.h"
#include "Core/Trace.h"
#include "Doc/Shape.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace fz::look {

Color ScreenColor(Color c) {
    const float m = std::max(c.r, std::max(c.g, c.b));
    if (m <= 0.0001f) return { 0, 0, 0, 0 };   // black screens to nothing
    return { c.r / m, c.g / m, c.b / m, c.a * m };
}

void ScreenShape(Shape& s) {
    FZ_TRACE();
    s.fill = ScreenColor(s.fill);
    s.stroke = ScreenColor(s.stroke);
    for (auto& g : s.gradient.stops) g.color = ScreenColor(g.color);
}

double Fx::Pad() const {
    double p = 0;
    if (shadow) p = std::max(p, shadowSize / 2 + shadowSize);
    if (outer) p = std::max(p, outerSize);
    return p;
}

Fx Read(const std::function<std::string(const std::string&)>& prop) {
    FZ_TRACE();
    Fx f;
    auto on = [&](const char* k) { std::string v = prop(k); return v == "1" || v == "true"; };
    auto num = [&](const char* k, double def, double lo, double hi) {
        std::string v = prop(k);
        return v.empty() ? def : std::clamp(std::atof(v.c_str()), lo, hi);
    };
    auto col = [&](const char* k, Color def) { std::string v = prop(k); return v.empty() ? def : Color::Hex(v, def); };
    f.shadow = on("shadow");
    f.outer = on("glow.outer");
    f.inner = on("glow.inner");
    f.shadowColor = col("shadow.color", f.shadowColor);
    if (prop("shadow.color").size() == 7) f.shadowColor.a = 0.6f;   // "#RRGGBB": a soft shadow by default
    f.outerColor = col("glow.outer.color", f.outerColor);
    f.innerColor = col("glow.inner.color", f.innerColor);
    f.shadowSize = num("shadow.size", 4, 0, 40);
    f.outerSize = num("glow.outer.size", 8, 0, 40);
    f.innerSize = num("glow.inner.size", 6, 0, 40);
    f.blend = prop("blend");
    if (f.blend == "BLEND") f.blend.clear();
    return f;
}

double StepWidth(double size, int k) { return 2 * size * k / kSteps; }
// The steps stack, so each is fainter than the whole: the overlap near the edge adds up to about `alpha`.
// (As four steps of 0.4 x alpha once were, each now in two: the same look, a smoother edge.)
float StepAlpha(float alpha, int) { return 1 - std::sqrt(1 - std::clamp(alpha * 0.4f, 0.f, 1.f)); }

} // namespace fz::look
