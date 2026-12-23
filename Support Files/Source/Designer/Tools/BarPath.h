// The bar path (checklist 1.3, Pathing): made automatically through the middle
// of a closed shape, from the green start (0 %) to the red end (100 %).
//
// Method: the outline is split at the two ends into two chains; both are
// resampled by arc length and the path is the midpoint of matching samples.
// This is deterministic (the same shape always gives the same path), follows
// straight, slanted, zig-zag, curved and round bars, and stays inside the
// region for any shape whose two chains face each other.
#pragma once
#include "Doc/Shape.h"

namespace fz {

std::vector<Vec2> MakeBarPath(const Shape& s, OutlinePos start, OutlinePos end, int samples = 64);
// Nearest place on the outline to p; returns the distance.
double NearestOnOutline(const Shape& s, Vec2 p, OutlinePos& out);
// Corners and side middles, for snapping a Pathing click.
std::vector<std::pair<OutlinePos, Vec2>> OutlineSnapPoints(const Shape& s);

} // namespace fz
