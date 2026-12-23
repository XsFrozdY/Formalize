// A drawn shape: one per Component (checklist 0.8). Points with handles, open
// (Stroke) or closed (Region), fill / gradient / stroke, and a bar path.
#pragma once
#include "Core/Json.h"
#include "Doc/Color.h"
#include "Doc/Vec.h"
#include <vector>

namespace fz {

// Point types, cycled with a right-click (checklist 1.3):
//  Corner            no handles
//  Smooth            handles in line and of equal length
//  OneHandle         only the outgoing handle
//  ExclusiveCurve    handles in line, lengths free
//  NonExclusiveCurve handles fully independent (broken)
enum class PointType { Corner = 0, Smooth, OneHandle, ExclusiveCurve, NonExclusiveCurve };
const char* PointTypeName(PointType t);
PointType NextPointType(PointType t);

struct PathPoint {
    Vec2 p;
    Vec2 in;    // offset of the incoming handle from p (0,0 = none)
    Vec2 out;   // offset of the outgoing handle from p (0,0 = none)
    PointType type = PointType::Corner;
    int id = 0;   // this point's own number in its shape (never reused while it exists): its keyframes are kept under it
};

enum class LineCap { Rounded = 0, Flat, Squared, Pointed };
enum class GradientType { None = 0, Linear, Radial };

struct GradientStop {
    double offset = 0;   // 0-1
    Color color;
    double opacity = 1;  // 0-1
};

struct Gradient {
    GradientType type = GradientType::None;
    std::vector<GradientStop> stops;
    Vec2 from{ 0, 0.5 };  // in the shape's box, 0-1
    Vec2 to{ 1, 0.5 };
};

// Where along the outline a bar path starts and ends: segment index + t.
struct OutlinePos {
    int segment = -1;
    double t = 0;
    bool Valid() const { return segment >= 0; }
};

struct Shape {
    std::vector<PathPoint> points;
    bool closed = false;
    bool fillOn = true;
    Color fill = Color::Rgb(0x3A6EA5);
    Gradient gradient;
    bool strokeOn = true;
    Color stroke = Color::Rgb(0xDDE6EE);
    double strokeWidth = 2;
    LineCap cap = LineCap::Rounded;

    OutlinePos pathStart, pathEnd;   // Pathing tool (Action Components)
    std::vector<Vec2> barPath;       // made automatically from the two ends

    // Every point gets a number of its own (new and copied points the next free one).
    void EnsureIds();
    int IndexOf(int pointId) const;  // -1: no such point
    Rect Bounds() const;             // includes handles' curve extent (sampled)
    Vec2 SegmentPoint(int seg, double t) const;  // on the outline
    int SegmentCount() const;
    // Samples the outline into a polyline (curves flattened).
    std::vector<Vec2> Flatten(double tolerance = 0.5) const;
    void Translate(Vec2 d);
    void Transform(const Rect& from, const Rect& to);   // scale from one box to another
    void RotateAround(Vec2 c, double rad);

    Json ToJson() const;
    static Shape FromJson(const Json& j);
};

// Cubic segment helpers.
Vec2 CubicAt(Vec2 a, Vec2 b, Vec2 c, Vec2 d, double t);
void SegmentControls(const Shape& s, int seg, Vec2& a, Vec2& b, Vec2& c, Vec2& d);

} // namespace fz
