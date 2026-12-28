// Position, size, scale, rotation and anchor of any item, as the Properties panel edits them.
// How an item is drawn is its shapes' own geometry: moving, scaling and turning change the points
// (of everything inside it) at once. "xf.scale" and "xf.rotation" remember how far, so a number can be
// typed back. When a channel has keyframes, editing it sets a keyframe at the playhead instead.
#pragma once
#include "Doc/Node.h"
#include "Doc/Vec.h"
#include <string>

namespace fz::transform {

Rect Box(const Node* n);                       // everything it holds
Vec2 AnchorOf(const Node* n);                  // in design px
// channel: x, y, scale, rotation, opacity, anchorx, anchory - and w, h (size; never animated).
// base: the item's own value, whatever its keyframes do with it at the moment (editing in Preview).
double Get(const Node* n, const std::string& channel, double ms, bool base = false);
void Set(Node* n, const std::string& channel, double value, double ms, bool base = false);
// A keyframe at the playhead with the value it has there.
void AddKey(Node* n, const std::string& channel, double ms);
// The same for everything a timeline row shows: also an Effect's settings and a point's "pt.<id>.x".
double Value(const Node* n, const std::string& channel, double ms);
void SetValue(Node* n, const std::string& channel, double value, double ms);
// Turned on the canvas by `deg`: only the remembered number changes.
void Turned(Node* n, double deg);
// The same for scaling it by k.
void Scaled(Node* n, double k);
// Its outline was made anew: it is unturned and unscaled again.
void Fresh(Node* n);

} // namespace fz::transform
