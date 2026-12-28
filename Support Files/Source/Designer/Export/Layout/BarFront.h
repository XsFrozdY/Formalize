#pragma once
// The front of a bar's fill: where it stands and which way it looks, worked out once per finished Pathing line.
// The fill, the exported slices and the segment marks are all cut from this one profile, so the same percentage
// always gives the same front, whichever way the bar moves.

#include "Export/Layout/Model.h"

#include <memory>

namespace sx {

struct BarFront {
    // A front the profile is kept at; between two of them place and angle run evenly.
    struct Station {
        double s = 0;                  // how far along the line
        Pt p;                          // the line's point there
        double angle = 0;              // the way the front looks (radians, never jumping by a full turn)
        double lean = 0;               // how much of that is lean from square across
        double left = 0, right = 0;    // how far the bar reaches to either side, up to the next station
    };
    std::vector<Station> stations;
    std::vector<Poly> polys;           // the regions, flattened (an open one stays empty)
    double length = 0, area = 0, half = 0;   // of the line, of the regions, and half the bar's usual width
    double lean0 = 0, lean1 = 0;
    double behind = 0, ahead = 0;      // how far the regions reach out past the first and the last front
    std::wstring note;                 // why there is none
    bool ok = false;

    // The profile of these regions along this line (a finished one is kept and given again).
    static std::shared_ptr<const BarFront> Of(const std::vector<const Shape*>& regions, const Shape& path);

    Station At(double s) const;
    static Pt Ahead(double angle);
    bool Across(double s, Pt& a, Pt& b) const;   // the front there, from edge to edge of the bar (left of the line first)
    // The region between two places on the line; `grow` reaches a little past the second (no seams).
    // From 0 takes everything before the start along, up to the length everything after the end.
    std::vector<std::pair<size_t, Poly>> Cut(double a, double b, double grow, Box& box, double& area) const;

private:
    // What lies between each two neighbouring stations, cut out once: only the piece a fill ends in is ever another one.
    struct Whole { std::vector<std::pair<size_t, Poly>> pieces; };
    std::vector<Whole> whole;
    void Piece(size_t j, double from, double to, double grow, std::vector<std::pair<size_t, Poly>>& pieces) const;
    void Make(const std::vector<const Shape*>& regions, const Shape& path);
};

}  // namespace sx
