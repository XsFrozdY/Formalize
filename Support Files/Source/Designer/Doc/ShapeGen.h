// Parametric shapes, copies and generators (checklist 1.7). Every generator fills
// a box; changing a parameter rebuilds the outline but keeps the box.
#pragma once
#include "Doc/Shape.h"
#include <string>
#include <vector>

namespace fz::shapegen {

struct Params {
    double radius = 12;      // rounded rectangle corner radius (px)
    int points = 5;          // star points, 3-100
    double inner = 0.5;      // star inner size, 0.1-0.95
    double thickness = 0.3;  // ring / arc band, part of the radius
    double sweep = 270;      // ring / arc band, degrees
    double slant = 0.25;     // parallelogram / chevron, part of the width
    int sides = 6;           // *gon: how many sides, 3-100
    double bend = 1e9;       // curved line: its arc's height in % of its width, minus = down (1e9: fills the box)
};

struct Kind { const char* id; const wchar_t* label; };
const std::vector<Kind>& Kinds();

// Replaces the outline of s with the named shape inside box (keeps colours).
bool Make(Shape& s, const std::string& kind, const Rect& box, const Params& p);

// The box a kind picked from the shape list is made in: a square-ish box gets a rectangle's, recle's
// or oval's own wide proportions, square kinds get a square, and a line's flat box gets a height.
Rect PickBox(const std::string& kind, const Rect& box);
// Kinds that are open lines.
bool IsLineKind(const std::string& kind);

// Copies (the target keeps its colour, its Component and its top-left corner).
enum class CopyMode { Plain, Mirrored, UpsideDown, TurnedAround };
void CopyOutline(const Shape& from, Shape& to, CopyMode mode);

// Wave generator and spline through points.
struct Wave { double amplitude = 10, wavelength = 40, spacing = 0, phase = 0, skew = 0; int seed = 0; bool curved = true; };
void MakeWave(Shape& s, const Rect& box, const Wave& w);
void SplineThrough(Shape& s, const std::vector<Vec2>& pts, bool closed);

} // namespace fz::shapegen
