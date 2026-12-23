#include "Tools/ToolHelpers.h"
#include "Core/Trace.h"
#include "Tools/BarPath.h"
#include <algorithm>
#include <functional>

namespace fz {

std::vector<Node*> ShapeNodes(const std::vector<Node*>& items) {
    FZ_TRACE();
    std::vector<Node*> out;
    std::function<void(Node*)> add = [&](Node* n) {
        if (n->shape && std::find(out.begin(), out.end(), n) == out.end()) out.push_back(n);
        for (auto& c : n->children) add(c.get());
    };
    for (Node* n : items) add(n);
    return out;
}

void ShapeSnapshot::Take(const std::vector<Node*>& nodes) {
    FZ_TRACE();
    shapes.clear();
    for (Node* n : nodes) if (n->shape) shapes[n->id] = *n->shape;
}

const Shape* ShapeSnapshot::Of(const Node* n) const {
    FZ_TRACE();
    auto it = shapes.find(n->id);
    return it == shapes.end() ? nullptr : &it->second;
}

void RebuildBarPath(Node* n) {
    FZ_TRACE();
    if (!n || !n->shape || !n->shape->pathStart.Valid() || !n->shape->pathEnd.Valid()) return;
    n->shape->barPath = MakeBarPath(*n->shape, n->shape->pathStart, n->shape->pathEnd);
}

} // namespace fz
