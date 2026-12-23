// Per-line stretch modes (checklist 1.3, Stretch tool) for the game. The Stretch tool keeps
// "stretch.lines" = "segment=mode;..." on a Component. When its window or frame changes size in
// game, the picture is stretched nine-slice style (Build.cpp, stretch = fit); the modes pick
// which columns and rows of it stretch:
//   horizontal         the line's left-right span stretches
//   vertical           the line's up-down span stretches
//   both.exclusive     only along the line's own direction (mostly level = left-right)
//   both.nonexclusive  both ways
//   static             nothing (the default for lines without a mode)
// Lines on the same axis adapt together: their spans are joined into one stretching band.
// The result is written as the layer's corners (style.margin "L,T,R,B"); corners the designer
// typed in by hand win.
#include "LineStretch.h"
#include "Core/Trace.h"
#include "Core/Text.h"
#include <algorithm>
#include <cmath>

namespace sx {

bool LineStretchMargins(const fz::Node& n, std::wstring& margin) {
    FZ_TRACE();
    if (!n.shape || n.shape->points.size() < 2 || !n.Prop("style.margin").empty()) return false;
    const std::string spec = n.Prop("stretch.lines");
    if (spec.empty()) return false;
    const fz::Shape& s = *n.shape;
    const int segs = s.SegmentCount();
    double x0 = 1e18, x1 = -1e18, y0 = 1e18, y1 = -1e18;
    bool anyX = false, anyY = false;
    for (const std::string& part : fz::Split(spec, ';')) {
        auto kv = fz::Split(part, '=');
        if (kv.size() != 2) continue;
        int seg = std::atoi(kv[0].c_str());
        const std::string& mode = kv[1];
        if (seg < 0 || seg >= segs || mode == "static") continue;
        double a0 = 1e18, a1 = -1e18, b0 = 1e18, b1 = -1e18;
        for (int k = 0; k <= 16; ++k) {
            fz::Vec2 p = s.SegmentPoint(seg, k / 16.0);
            a0 = std::min(a0, p.x); a1 = std::max(a1, p.x);
            b0 = std::min(b0, p.y); b1 = std::max(b1, p.y);
        }
        bool level = (a1 - a0) >= (b1 - b0);
        bool sx = mode == "horizontal" || mode == "both.nonexclusive" || (mode == "both.exclusive" && level);
        bool sy = mode == "vertical" || mode == "both.nonexclusive" || (mode == "both.exclusive" && !level);
        if (sx) { x0 = std::min(x0, a0); x1 = std::max(x1, a1); anyX = true; }
        if (sy) { y0 = std::min(y0, b0); y1 = std::max(y1, b1); anyY = true; }
    }
    if (!anyX && !anyY) {
        // Every picked line is static: keep the whole picture as it is (only a 1 px middle stretches).
        x0 = x1 = y0 = y1 = 0;
    }
    fz::Rect b = s.Bounds();
    const int w = (int)std::lround(b.W()), h = (int)std::lround(b.H());
    auto fixedSide = [](int side, int& lo, int& hi) { lo = std::max(1, (side - 1) / 2); hi = std::max(1, side - 1 - lo); };
    int l, r, t, bt;
    if (anyX) { l = (int)std::floor(x0 - b.l); r = (int)std::floor(b.r - x1); }
    else fixedSide(w, l, r);
    if (anyY) { t = (int)std::floor(y0 - b.t); bt = (int)std::floor(b.b - y1); }
    else fixedSide(h, t, bt);
    l = std::max(1, l); r = std::max(1, r); t = std::max(1, t); bt = std::max(1, bt);
    margin = std::to_wstring(l) + L"," + std::to_wstring(t) + L"," + std::to_wstring(r) + L"," + std::to_wstring(bt);
    return true;
}

} // namespace sx
