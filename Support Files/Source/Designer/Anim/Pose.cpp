#include "Anim/Pose.h"
#include "Anim/Hang.h"
#include "Anim/Keyframes.h"
#include "Core/Trace.h"
#include "Tools/BarPath.h"
#include <algorithm>
#include <cmath>

namespace fz::anim {

Pose Pose::Then(const Pose& o) const {
    Pose r;
    r.a = a * o.a + b * o.c;
    r.b = a * o.b + b * o.d;
    r.c = c * o.a + d * o.c;
    r.d = c * o.b + d * o.d;
    r.e = e * o.a + f * o.c + o.e;
    r.f = e * o.b + f * o.d + o.f;
    r.opacity = opacity * o.opacity;
    r.moved = moved || o.moved;
    return r;
}

namespace {

// One item's own pose: scale and rotation about its anchor, then its offset. takes: only that much of it, for something
// that hangs on it (which also takes over the opacity it is set to, as nothing else hands that on).
Pose OwnPose(const Node* n, double ms, const std::function<Rect(const Node*)>& bounds, const Takes* takes = nullptr) {
    Pose p;
    const double set = takes && takes->fade ? std::clamp(n->PropNum("opacity", 100) / 100, 0.0, 1.0) : 1;
    p.opacity = set;
    if (!HasOwnKeys(n)) return p;
    double t = LocalTime(n, ms);
    auto v = [&](const char* ch, double def) { auto k = Read(n, ch); return k.empty() ? def : Evaluate(k, t, def); };
    double x = v("x", 0), y = v("y", 0), s = v("scale", 100) / 100, rot = v("rotation", 0), op = v("opacity", 100) / 100;
    if (takes) {
        if (!takes->move) x = y = 0;
        if (!takes->scale) s = 1;
        if (!takes->turn) rot = 0;
        if (!takes->fade) op = 1;
    }
    Rect b = bounds(n);
    Vec2 an{ b.l + b.W() * v("anchorx", n->PropNum("xf.anchorx", 50)) / 100, b.t + b.H() * v("anchory", n->PropNum("xf.anchory", 50)) / 100 };
    double rad = rot * 3.14159265358979323846 / 180, cs = std::cos(rad) * s, sn = std::sin(rad) * s;
    // x' = R*S*(p - an) + an + (x, y)
    p.a = cs; p.b = sn; p.c = -sn; p.d = cs;
    p.e = an.x - (cs * an.x - sn * an.y) + x;
    p.f = an.y - (sn * an.x + cs * an.y) + y;
    p.opacity = std::clamp(op, 0.0, 1.0) * set;
    p.moved = std::fabs(x) > 1e-9 || std::fabs(y) > 1e-9 || std::fabs(s - 1) > 1e-9 || std::fabs(rot) > 1e-9 || op < 1;
    return p;
}

// The item's own, then what comes through its anchor.
Pose WithLinks(Pose p, const Node* q, double ms, const std::function<Rect(const Node*)>& bounds) {
    for (const Link& l : LinksOf(q)) p = p.Then(OwnPose(l.of, ms, bounds, &l.takes));
    return p;
}

} // namespace

bool HasKeys(const Node* n) {
    for (const Node* q = n; q; q = q->parent) {
        if (HasOwnKeys(q)) return true;
        for (const Link& l : LinksOf(q)) if (HasOwnKeys(l.of) || (l.takes.fade && l.of->PropNum("opacity", 100) < 100)) return true;
    }
    return false;
}

Shape ShapeAt(const Node* n, double ms) {
    FZ_TRACE();
    Shape s = n->shape ? *n->shape : Shape{};
    if (!HasPointKeys(n)) return s;
    const double t = LocalTime(n, ms);
    for (auto& p : s.points) p.p += { Evaluate(Read(n, PointChannel(p.id, false)), t, 0), Evaluate(Read(n, PointChannel(p.id, true)), t, 0) };
    if (s.pathStart.Valid() && s.pathEnd.Valid()) s.barPath = MakeBarPath(s, s.pathStart, s.pathEnd);
    return s;
}

Pose PoseAt(const Node* n, double ms, const std::function<Rect(const Node*)>& bounds) {
    FZ_TRACE();
    Pose p;
    for (const Node* q = n; q; q = q->parent) p = WithLinks(p.Then(OwnPose(q, ms, bounds)), q, ms, bounds);   // own first, then its anchor's, then each holder's
    return p;
}

Pose CopyPoseAt(const Node* n, const Node* group, Vec2 by, double ms, const std::function<Rect(const Node*)>& bounds) {
    FZ_TRACE();
    Pose p, stand;
    stand.e = by.x; stand.f = by.y;
    stand.moved = true;
    bool stands = false;
    for (const Node* q = n; q; q = q->parent) {
        p = p.Then(OwnPose(q, ms, bounds));
        if (q == group) { p = p.Then(stand); stands = true; }
        p = WithLinks(p, q, ms, bounds);
    }
    return stands ? p : p.Then(stand);
}

} // namespace fz::anim
