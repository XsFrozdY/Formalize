// A settings row: the points picked on the canvas.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::PointsRow(Gfx& g, const PropRow&, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    if (!n->shape || app().selPoints.empty()) return 0;
    const int i = app().selPoints.front();
    if (i < 0 || i >= (int)n->shape->points.size()) return 0;
    const int id = n->shape->points[(size_t)i].id;
    const double ms = app().PlayMs(), t = anim::LocalTime(n, ms);
    double used = 0;
    for (int k = 0; k < 2; ++k) {
        const std::string ch = anim::PointChannel(id, k == 1);
        const Vec2 p = n->shape->points[(size_t)i].p;
        const double v = (k ? p.y : p.x) + anim::Evaluate(anim::Read(n, ch), t, 0);
        const std::wstring label = L"Point " + std::to_wstring(i + 1) + (k ? L" Y" : L" X");
        ChannelField(g, { r.l, y + used, r.r, y + used + 28 }, label, n->id, ch, v, -20000, 20000, 1, L"px", [id, k, ch](Node* t2, double nv) {
            const int at = t2->shape ? t2->shape->IndexOf(id) : -1;
            if (at < 0) return;
            double& own = k ? t2->shape->points[(size_t)at].p.y : t2->shape->points[(size_t)at].p.x;
            if (anim::Read(t2, ch).empty()) { own = nv; RebuildBarPath(t2); }
            else anim::SetKey(t2, ch, app().PlayMs(), nv - own);
        }, L"This point alone. The diamond animates it by itself.");
        used += 30;
    }
    return used;
}

} // namespace fz
