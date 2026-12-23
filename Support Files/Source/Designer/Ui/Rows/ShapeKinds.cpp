// The shape list at work: makes a kind, changes one of its settings.
#include "Ui/Rows/Rows.h"

namespace fz {

static shapegen::Params ShapeParams(const Node* n) {
    shapegen::Params p;
    p.radius = n->PropNum("shape.radius", 12); p.points = (int)n->PropNum("shape.points", 5);
    p.inner = n->PropNum("shape.inner", 0.5); p.thickness = n->PropNum("shape.thickness", 0.3);
    p.sweep = n->PropNum("shape.sweep", 270); p.slant = n->PropNum("shape.slant", 0.25);
    p.sides = (int)n->PropNum("shape.sides", 6);
    p.bend = n->PropNum("shape.bend", 30);
    return p;
}

// Makes a kind from the shape list. A line has no height, so the box it was made from is kept
// ("shape.box") for the next shape; a square-ish box becomes a real rectangle, recle or oval.
bool PropertiesPanel::MakeKind(Node* n, const std::string& kind) {
    FZ_TRACE();
    if (!n->shape) n->shape = std::make_unique<Shape>();
    const bool wasLine = shapegen::IsLineKind(n->Prop("shape.kind")), line = shapegen::IsLineKind(kind);
    Rect box = n->shape->points.empty() ? Rect{ 100, 100, 260, 196 } : n->shape->Bounds();
    const auto size = Split(n->Prop("shape.box"), ',');
    if (wasLine && !line && size.size() == 2) {
        const double w = std::max(1.0, ParseNumber(size[0], box.W())), h = std::max(1.0, ParseNumber(size[1], box.H()));
        const Vec2 c = box.Center();
        const double k = w > 1 ? box.W() / w : 1;   // the line may have been made longer since
        box = { c.x - w * k / 2, c.y - h * k / 2, c.x + w * k / 2, c.y + h * k / 2 };
    } else if (line && !wasLine) n->PutProp("shape.box", FormatNumber(box.W(), 2) + "," + FormatNumber(box.H(), 2));
    const bool fill = n->shape->fillOn;
    if (!shapegen::Make(*n->shape, kind, shapegen::PickBox(kind, box), ShapeParams(n))) return false;
    if (line && !wasLine) { n->PutProp("shape.filled", fill ? "1" : "0"); n->shape->fillOn = false; n->shape->strokeOn = true; }
    if (!line && wasLine) { n->shape->fillOn = n->PropBool("shape.filled", true); n->props.erase("shape.box"); n->props.erase("shape.filled"); }
    n->PutProp("shape.kind", kind);
    transform::Fresh(n);
    RebuildBarPath(n);
    return true;
}

void PropertiesPanel::ShapeSetting(Node* n, const std::string& kind, const std::string& key, double value) {
    FZ_TRACE();
    n->PutProp(key, FormatNumber(value, 2));
    if (!n->shape) return;
    shapegen::Make(*n->shape, kind, n->shape->Bounds(), ShapeParams(n));
    n->PutProp("shape.kind", kind);
    RebuildBarPath(n);
}

} // namespace fz
