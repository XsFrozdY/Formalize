// The Effects on the graphics card (Render/Shaders/Effects.hlsl). Each gives the picture the processor's own gives
// (Render/Fx); what can't be done here says so, and the processor does it.
#pragma once
#include "Render/FxRender.h"

namespace fz::fxr::oncard {

// Draws a Component with its Effects where the picture already lies on the card. False: nothing was drawn.
struct Pass { int part; const std::vector<const Node*>* fx; };
bool Draw(Gfx& g, const Node* comp, const std::vector<Pass>& passes, const std::vector<const Node*>& whole, const Scene& s, double ms, double scale, Vec2 origin, double pad, int w, int h);
void FrameDone();     // a window's picture is finished: what was shown in it may be drawn on again
void Free();
struct Uses { unsigned long long pictures = 0, steps = 0; };   // Components and steps done on the card since the start
Uses Used();

// For the self-test: `img` taken to the card, `list` worked on it, and brought back.
bool Work(Img& img, const Node* comp, const std::vector<const Node*>& list, const Scene& s, double ms, double scale, Vec2 origin, double pad);

} // namespace fz::fxr::oncard
