// Effects for the game: what the Preview draws (Render/FxRender.cpp) at even steps of an Effect's
// own round, each step traced into vector shapes (Render/Vectorize.cpp). The addon shows one step
// after the other (FxPlay.lua). A step holds only what the Effect adds, laid over what the game
// draws, or the whole Component where the Effect takes something away or moves its outline.
// Particles aren't baked: the addon moves small pictures by the Effect's own numbers.
#pragma once
#include "Anim/Trigger.h"
#include "Doc/Document.h"
#include <string>
#include <vector>

namespace fz::fxbake {

// How an Effect gets into the game.
enum class Way {
    Live,        // the addon does it by itself (pulse, flash, fade, spin)
    Look,        // drawn with its Component (an always-on Glow or Drop shadow on its own)
    Steps,       // baked pictures
    Particles,   // moved by the addon
    None         // it can't be shown on this Component
};
Way WayOf(const Node* fx, std::wstring* why = nullptr);

struct Steps {
    anim::Trigger trigger;
    bool replace = false;          // instead of the Component's own picture (else over it)
    bool back = false;             // a bar: its background (else its fill)
    bool once = false;             // holds its last picture (keyframes that don't loop)
    bool sync = false;             // follows the Component's own timeline (echoes and trails)
    Rect box;                      // where the pictures lie, design px
    double total = 0;              // one round, ms
    std::vector<std::string> svg;
    std::vector<std::pair<double, int>> at;   // from this ms on: this picture (0..)
    // a bar's fill: how far the pictures show at a value; along x or y, 0..1 of `box`
    bool vertical = false, reverse = false;
    std::vector<std::pair<double, double>> path;
};
struct Particles {
    anim::Trigger trigger;
    std::string kind;              // particles, burst, sparks, rain
    std::string blend;             // ADD or BLEND
    std::string fields;            // "rate=40,life=1.2,..." numbers only
    std::string look;              // soft, circle, star, square, streak, own
    const Node* graphic = nullptr; // a Support Effect's shape
    bool clip = false;             // only inside the Component's box
    bool tint = false;             // the graphic takes the particle's colour
    std::vector<Vec2> inside;      // born at one of these (shares of the box) instead of round the producer
    // clipped to a bar's fill: how far it reaches at a value (as in Steps)
    bool vertical = false, reverse = false;
    std::vector<std::pair<double, double>> path;
};

// Everything one Component's Effects need in game.
struct Baked { std::vector<Steps> steps; std::vector<Particles> particles; };
Baked Bake(const Document& doc, const Node* comp, int mostPictures = 40);

} // namespace fz::fxbake
