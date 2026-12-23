// Drop shadow, outer and inner glow and blend mode: plain Component settings (checklist 1.7).
// Drawn the same way on the canvas and in the exported SVG, from plain shapes only (no SVG
// filters, so any SVG renderer and the game draw them; 100 % vector):
//   drop shadow  kSteps copies of the shape behind it, moved down-right by half its size, each a
//                little wider (a stroke round it) and faint, so the edge fades out
//   outer glow   kSteps strokes behind the shape, from wide and faint to narrow
//   inner glow   kSteps strokes on top, clipped to the shape, so only the inner half shows
#pragma once
#include "Doc/Color.h"
#include "Doc/Vec.h"
#include <functional>
#include <string>

namespace fz { struct Shape; }

namespace fz::look {

constexpr int kSteps = 4;

// Screen: 1 - (1 - below) * (1 - colour). The game's pictures have no such blend mode, but the same
// result is ordinary blending with a changed colour: as opaque as it is bright (exact for greys and
// pure hues over black, close for the rest). Used by the canvas and the exported SVG alike.
Color ScreenColor(Color c);
void ScreenShape(Shape& s);

struct Fx {
    bool shadow = false, outer = false, inner = false;
    Color shadowColor = Color::Rgb(0x000000, 0.6f), outerColor = Color::Rgb(0xFFE08A), innerColor = Color::Rgb(0xFFFFFF);
    double shadowSize = 4, outerSize = 8, innerSize = 6;
    std::string blend;                  // BLEND (normal), ADD, MOD, SCREEN, ALPHAKEY, DISABLE; "" = normal
    bool Any() const { return shadow || outer || inner; }
    double Pad() const;                 // how far the effects reach outside the shape
    Vec2 ShadowOffset() const { return { shadowSize / 2, shadowSize / 2 }; }
};

// Reads the settings through a "prop by key" function (a Node's or an exported item's).
Fx Read(const std::function<std::string(const std::string&)>& prop);

// One soft step k (1 = narrowest .. kSteps = widest): its stroke width and its opacity.
double StepWidth(double size, int k);
float StepAlpha(float alpha, int k);

} // namespace fz::look
