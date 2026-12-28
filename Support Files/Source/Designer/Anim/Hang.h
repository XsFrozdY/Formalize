// What an item takes over from what it hangs on ("Anchor to"): its movement, scale, opacity and rotation, each
// with a checkmark of its own. One place for Edit, Preview, Live and the export.
#pragma once
#include "Doc/Node.h"
#include <vector>

namespace fz::anim {

struct Takes {
    bool move = false, scale = false, turn = false, fade = false;
    bool Any() const { return move || scale || turn || fade; }
    Takes And(const Takes& o) const { return { move && o.move, scale && o.scale, turn && o.turn, fade && o.fade }; }
};
// "anchor.take.move", ".scale", ".turn", ".fade": 1 or 0. Older projects have none of them and take nothing over.
Takes TakenBy(const Node* n);
// What it hangs on (nullptr: the screen, or what holds it).
Node* HangsOn(const Node* n);
// Whose transforms reach `n` through its anchor, nearest first: what it hangs on, what that hangs on or sits in.
// (What holds `n` itself isn't among them: that takes it along anyway.)
struct Link { const Node* of = nullptr; Takes takes; };
std::vector<Link> LinksOf(const Node* n);
// Whether hanging `n` on `on` would go round in a circle.
bool Circle(const Node* n, const Node* on);
// What hangs, directly or through others, on any of `items` and takes that over, without what they hold themselves.
enum class What { Move, Scale, Turn, Fade };
std::vector<Node*> Following(const std::vector<Node*>& items, What what);

} // namespace fz::anim
