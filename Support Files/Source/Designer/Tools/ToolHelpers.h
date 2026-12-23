// Shared helpers for tools.
#pragma once
#include "Doc/Node.h"
#include <map>
#include <string>
#include <vector>

namespace fz {

// Every Component with a shape inside (or equal to) the given items.
std::vector<Node*> ShapeNodes(const std::vector<Node*>& items);
// Saves / restores the shapes of nodes, for gestures applied from the start state.
struct ShapeSnapshot {
    std::map<std::string, Shape> shapes;
    void Take(const std::vector<Node*>& nodes);
    const Shape* Of(const Node* n) const;
};
// Re-makes a bar's path after its shape changed (Pathing follows the shape).
void RebuildBarPath(Node* n);

} // namespace fz
