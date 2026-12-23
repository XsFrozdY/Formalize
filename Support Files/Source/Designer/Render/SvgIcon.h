// Full SVG icons (checklist 1.17): NanoSVG reads groups, transforms and arcs;
// the result is turned into Direct2D geometry and drawn at any size.
#pragma once
#include "Doc/Vec.h"
#include <d2d1_1.h>
#include <string>

namespace fz::svg {

// Icons are looked up by name: Support Files\Icons\<name>.svg first, then the
// copy built into the .exe (so a missing Support Files folder still has icons).
bool Draw(ID2D1RenderTarget* rt, const std::string& name, const Rect& r, float alpha);
bool Has(const std::string& name);
void ClearCache();
void RegisterBuiltIn(const std::string& name, const char* svgText);

} // namespace fz::svg
