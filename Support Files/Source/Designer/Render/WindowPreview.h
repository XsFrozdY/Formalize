#pragma once
// Preview mode: what a Blizzard or Formalize window shows inside its Content Inset (a spell book's spells,
// a merchant's wares). Stand-ins only: in game the window's own content is there, in the design's look.
#include "Render/Gfx.h"
#include <string>

namespace fz::windowpreview {

bool Known(const std::string& type);   // a window type of the "Window Widget" list
void Draw(Gfx& g, const std::string& type, const Rect& box, float alpha);

} // namespace fz::windowpreview
