// Distortions: how far a pixel may move near a pinned edge.
#include "Render/Fx/Fx.h"

namespace fz::fxr {

double Fx::Free(const std::string& pin, double x, double y) const {   // (every pixel: no trace)
    if (pin == "none" || pin.empty()) return 1.0;
    const double u = (x - L) / W, v = (y - Tp) / H, e = 0.2;
    if (pin == "centre") return std::clamp(std::hypot(u - 0.5, v - 0.5) * 2, 0.0, 1.0);
    double k = 1;
    if (pin == "left" || pin == "all") k = std::min(k, u / e);
    if (pin == "right" || pin == "all") k = std::min(k, (1 - u) / e);
    if (pin == "top" || pin == "all") k = std::min(k, v / e);
    if (pin == "bottom" || pin == "all") k = std::min(k, (1 - v) / e);
    return std::clamp(k, 0.0, 1.0);
}

} // namespace fz::fxr
