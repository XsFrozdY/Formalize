// Plays a Component's Effects on the canvas (Preview and Edit mode): the Component is drawn into a
// picture of its own at the canvas' zoom, every Effect works on that picture in order (the lowest
// Stack level first), and the result is placed on the canvas. Only the Designer's preview does
// this; nothing here is exported.
#pragma once
#include "Anim/Pose.h"
#include "Doc/Node.h"
#include "Render/Gfx.h"
#include <functional>
#include <vector>

namespace fz::fxr {

struct Things;

// A premultiplied RGBA picture, 0..1 per channel.
struct Img {
    int w = 0, h = 0;
    std::vector<float> px;
    Things* onCard = nullptr;   // set: what is stamped on it is only written down, the graphics card lays it (FxCard.cpp)
    Img() = default;
    Img(int w_, int h_) : w(w_), h(h_), px((size_t)w_ * h_ * 4, 0.f) {}
    float* At(int x, int y) { return &px[((size_t)y * w + x) * 4]; }
    const float* At(int x, int y) const { return &px[((size_t)y * w + x) * 4]; }
};

struct Scene {
    double ms = 0;                // the moment to show
    double pxPerUnit = 1;         // canvas zoom x the screen's DPI scale
    float opacity = 1;            // the Component's own (with what holds it)
    Rect bounds;                  // the Component's box (design px)
    // Draws one part in design px: 0 = all of it, 1 = a bar's background, 2 = its fill (and line).
    std::function<void(Gfx&, int part, double ms)> draw;
    std::function<anim::Pose(double ms)> poseAt;              // where it is at a moment (echoes, trails)
    std::function<Node*(const std::string& id)> find;         // Track matte
    std::function<void(Gfx&, const Node*)> drawOther;         // draws another Component (Track matte)
    bool acts = false;                                        // Preview: Effects play when their triggers say so (Anim/Happening.h)
    uint64_t looks = 0;                                       // a number for how the Component (a bar: its background) looks; 0: it isn't known
    std::function<bool(const Node* fx)> only;                 // draws only these Effects (nothing set: all)
};

// The Effects that show on a Component, in the order they work.
std::vector<const Node*> Active(const Node* comp);
// Those of them that play at this moment (Scene::acts and Scene::only).
std::vector<const Node*> Playing(const Node* comp, const Scene& s);
// True when something about them moves by itself (the canvas then keeps repainting).
bool Moves(const Node* comp);
bool MovesByItself(const Node* fx);
// Draws the Component with its Effects. `bar`: it has a background and a fill (effect.on chooses).
void Draw(Gfx& g, const Node* comp, bool bar, const Scene& s);
// The same without a canvas (the export's pictures): scene.draw's part 0 with `list` worked on it, in a
// picture of `box` (design px) at `scale`. An empty list gives the plain part.
bool Compose(Img& out, const Node* comp, const std::vector<const Node*>& list, const Scene& scene, const Rect& box, double scale, double ms);
// The empty room those Effects need round `bounds`.
double PadOf(const Node* comp, const std::vector<const Node*>& list, const Rect& bounds, const std::function<anim::Pose(double)>& poseAt, double ms);
// Unbound Flash / Fade: the colour that lies over the whole screen now (alpha 0 = nothing).
Color ScreenTint(const Node* fx, double ms);

// A graphic that takes a colour: white; a dark outline stays dark (as in the game: colour times picture).
Shape Tintable(const Shape& s);
void FreeSheets();   // the surfaces Effects are drawn on (before Direct2D ends)
// Places spread evenly inside a shape, as shares of `box` (particles are born there; the export sends the same ones).
std::vector<Vec2> InsidePoints(const Shape* s, const Rect& box);

// One Effect on a picture (the self-test runs every kind through this). `pad` = design px of empty
// room round the Component's box in the picture.
void Apply(Img& img, const Node* fx, double ms, double pxPerUnit, double pad, const Rect& box, const Shape* outline);

} // namespace fz::fxr
