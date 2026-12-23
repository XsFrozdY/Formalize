// Turns pictures into vector shapes: areas of (nearly) one colour become outlines, stacked so no
// seams show between them. Used for the steps of an Effect in game (Export/FxBake.cpp): the game
// only draws vector files, and an Effect's look only exists as the picture the Preview makes.
#pragma once
#include "Render/FxRender.h"
#include <string>
#include <vector>

namespace fz::vectorize {

// The pictures of one Effect share their colours, so nothing flickers between them. Every picture
// becomes an SVG document of w x h design px (scale = picture px per design px).
std::vector<std::string> Trace(const std::vector<fxr::Img>& pictures, double w, double h, double scale, bool sharp = false);   // sharp: right-angled outlines, for effects made of squares

} // namespace fz::vectorize
