// Turns a Shape into Direct2D geometry, and draws Components on the canvas.
#pragma once
#include "Doc/Shape.h"
#include "Render/Gfx.h"
#include "Doc/LookFx.h"

namespace fz {

ID2D1PathGeometry* BuildGeometry(const Shape& s);
// The colour ramps of what is drawn into this target are kept from picture to picture, until it is given up (before
// it is released). Targets that never asked for it make theirs each time.
void KeepRamps(ID2D1RenderTarget* rt);
void DropRamps(ID2D1RenderTarget* rt);
ID2D1PathGeometry* BuildPolyline(const std::vector<Vec2>& pts, bool closed);

// Fill (solid or gradient) and stroke, with the Component's effective opacity.
void DrawShape(Gfx& g, const Shape& s, float opacity);
// Pointed line ends are drawn as a flat end plus a triangle (as SVG export does).
void DrawPointedEnds(Gfx& g, const Shape& s, float opacity);
// DrawShape with the Component's drop shadow, outer and inner glow (Doc/LookFx.h) round it.
void DrawShapeWithLook(Gfx& g, const Shape& s, float opacity, const look::Fx& fx);

} // namespace fz
