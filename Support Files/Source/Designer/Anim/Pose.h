// Animation preview on the canvas (checklist 1.2): where an item is at a moment of its
// timeline. Position, scale and rotation (about the anchor) and opacity, from the item's own
// keyframes and everything that holds it, so a Widget's animation moves its Components.
#pragma once
#include "Doc/Vec.h"
#include "Doc/Node.h"
#include <functional>

namespace fz::anim {

struct Pose {
    // Affine map, applied to a point as  x' = a*x + c*y + e,  y' = b*x + d*y + f  (Direct2D order).
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    double opacity = 1;
    bool moved = false;   // anything other than the identity
    Vec2 Apply(Vec2 p) const { return { a * p.x + c * p.y + e, b * p.x + d * p.y + f }; }
    Pose Then(const Pose& o) const;   // this first, then o
};

// The pose of `n` at `ms` on the timeline. `bounds` gives an item's box (for its anchor).
Pose PoseAt(const Node* n, double ms, const std::function<Rect(const Node*)>& bounds);
// The same for a copy of it that stands `by` further: the members of a group are copies of what `group` holds.
// The part and the group's Widget pose each copy where it stands; what is above them takes all copies along.
Pose CopyPoseAt(const Node* n, const Node* group, Vec2 by, double ms, const std::function<Rect(const Node*)>& bounds);
bool HasKeys(const Node* n);   // any keyframes on the item or what holds it
// The Component's shape with every point where its own keyframes put it at `ms`.
Shape ShapeAt(const Node* n, double ms);

} // namespace fz::anim
