// One Effect at work on a picture: what every Effect uses, and the helpers they share. Each Effect is a file
// of its own beside this one (Glow.cpp, Ripple.cpp, ...); a new one is that file, its line below and in Table.cpp.
#pragma once
#include "Render/FxRender.h"
#include "Render/ShapeGeo.h"
#include "Anim/Keyframes.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/EffectParams.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace fz::fxr {

inline float Sat(double v) { return (float)std::clamp(v, 0.0, 1.0); }
inline double Smooth(double e0, double e1, double x) {
    if (e1 <= e0) return x < e0 ? 0 : 1;
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}
inline double Rad(double deg) { return deg * 3.14159265358979323846 / 180; }
// After Effects' angles: 0 is up, clockwise.
inline Vec2 Dir(double deg) { return { std::sin(Rad(deg)), -std::cos(Rad(deg)) }; }
inline double Fract(double v) { return v - std::floor(v); }
inline uint32_t Mix(uint32_t h) { h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16; return h; }
// Always the same 0..1 for the same numbers (so an effect looks the same at the same moment).
inline double Rnd(int64_t a, int64_t b = 0, int64_t c = 0) {
    uint32_t h = Mix((uint32_t)a * 0x9E3779B1u + 0x1234567u);
    h = Mix(h ^ ((uint32_t)b * 0x85EBCA77u + 0x89ABCDEu));
    h = Mix(h ^ ((uint32_t)c * 0xC2B2AE3Du + 0x3C6EF37u));
    return h / 4294967296.0;
}
double Noise3(double x, double y, double z, int seed);
struct P4 { float r = 0, g = 0, b = 0, a = 0; };
inline P4 Get(const Img& i, int x, int y, bool edge) {
    if (x < 0 || y < 0 || x >= i.w || y >= i.h) {
        if (!edge) return {};
        x = std::clamp(x, 0, i.w - 1); y = std::clamp(y, 0, i.h - 1);
    }
    const float* p = i.At(x, y);
    return { p[0], p[1], p[2], p[3] };
}
inline P4 Sample(const Img& i, double x, double y, bool edge = false) {
    const double fx = std::floor(x), fy = std::floor(y);
    const int x0 = (int)std::clamp(fx, -4.0, i.w + 4.0), y0 = (int)std::clamp(fy, -4.0, i.h + 4.0);
    const float tx = (float)(x - fx), ty = (float)(y - fy);
    const P4 a = Get(i, x0, y0, edge), b = Get(i, x0 + 1, y0, edge), c = Get(i, x0, y0 + 1, edge), d = Get(i, x0 + 1, y0 + 1, edge);
    auto m = [&](float p, float q, float r, float s) { return (p * (1 - tx) + q * tx) * (1 - ty) + (r * (1 - tx) + s * tx) * ty; };
    return { m(a.r, b.r, c.r, d.r), m(a.g, b.g, c.g, d.g), m(a.b, b.b, c.b, d.b), m(a.a, b.a, c.a, d.a) };
}
inline void Put(float* p, const P4& v) { p[0] = v.r; p[1] = v.g; p[2] = v.b; p[3] = v.a; }
inline double Lum(const float* p) { return p[3] > 1e-5f ? (0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]) / p[3] : 0; }
// Source `s` (premultiplied) over what is in `d`, by blend mode. The picture is laid over the page
// afterwards, so Add and Screen also work where the Component itself is empty.
void Blend(float* d, P4 s, const std::string& mode);
// Changes every pixel's plain (not premultiplied) colour.
template <class F> void Colours(Img& i, F f) {
    for (size_t k = 0; k + 3 < i.px.size(); k += 4) {
        float* p = &i.px[k];
        if (p[3] <= 1e-5f) continue;
        double c[4] = { p[0] / p[3], p[1] / p[3], p[2] / p[3], p[3] };
        f(c);
        const float a = Sat(c[3]);
        p[0] = Sat(c[0]) * a; p[1] = Sat(c[1]) * a; p[2] = Sat(c[2]) * a; p[3] = a;
    }
}
// One box pass along rows or columns, any radius in the same time.
void BoxPass(Img& i, double radius, bool horizontal, bool edge);
void Gaussian(Img& i, double radius, const std::string& dims, bool edge);
// Averages (or keeps the brightest / darkest of) 2^passes copies moved evenly from `from` to `to`:
// at(x, y, t) says where a pixel is read for t = 0..1.
template <class F> void Smear(Img& i, int passes, char keep, F at) {
    const int copies = 1 << passes;
    for (int p = 0; p < passes; ++p) {
        const double t = (double)(1 << p) / copies;
        const Img src = i;
        for (int y = 0; y < i.h; ++y)
            for (int x = 0; x < i.w; ++x) {
                const Vec2 o = at(x, y, t);
                const P4 b = Sample(src, o.x, o.y);
                float* d = i.At(x, y);
                if (keep == 'a') { d[0] = (d[0] + b.r) / 2; d[1] = (d[1] + b.g) / 2; d[2] = (d[2] + b.b) / 2; d[3] = (d[3] + b.a) / 2; }
                else {
                    const float lb = b.r + b.g + b.b, ld = d[0] + d[1] + d[2];
                    if (keep == 'b' ? lb > ld : lb < ld || (lb == ld && b.a < d[3])) Put(d, b);
                }
            }
    }
}
int PassesFor(double px);
void Directional(Img& i, double deg, double len);
// Moves every pixel: to(x, y) says where it comes from.
template <class F> void Warp(Img& i, F from, bool edge = false) {
    const Img src = i;
    for (int y = 0; y < i.h; ++y)
        for (int x = 0; x < i.w; ++x) {
            const Vec2 o = from((double)x, (double)y);
            Put(i.At(x, y), Sample(src, o.x, o.y, edge));
        }
}
// A round-ended line from a to b, its radius and colour changing along it; one point = a dot.
void Capsule(Img& i, Vec2 a, Vec2 b, double r0, double r1, double soft, Color c0, Color c1, double alpha, const std::string& mode);
bool Paint(Img& out, double s, Vec2 origin, const std::function<void(Gfx&)>& draw);
// A Support Effect's own shape as a picture, for the Effects that can use it (fx.graphic).
// tinted: white, ready to take a colour; a dark outline stays dark (as in the game: colour times picture)
Img Graphic(const Node* fx, bool tinted = false);
// It keeps its own colours, or takes `tint`. r = half its width.
void Stamp(Img& i, const Img& g, Vec2 p, double r, double turn, double alpha, const std::string& mode, const Color* tint = nullptr);
void Splat(Img& i, const std::string& kind, Vec2 p, Vec2 dir, double r, double turn, Color c, double alpha, const std::string& mode);
// One small thing laid on a picture (Capsule, Stamp, Splat, a stroke's ink), for the graphics card.
struct Thing {
    enum Kind { Capsule, Square, Star, Own, Ink };
    Vec2 p, q;
    double r0 = 0, r1 = 0, soft = 0, alpha = 1;
    Color c0, c1;
    int kind = Capsule, mode = 0;   // (the shader's number of the blend mode)
    double turn = 0;
    int tint = 0;
};
struct Things { std::vector<Thing> all; Img own; };
int ModeNumber(const std::string& mode);
struct Line { std::vector<Vec2> p; std::vector<double> at; double len = 0; bool closed = true; };
Line Outline(const Shape* s, const Rect& box, double scale, double pad);
Vec2 On(const Line& l, double d);
void RgbToHsl(const double c[4], double& h, double& s, double& l);
void HslToRgb(double h, double s, double l, double c[4]);
// How far a transition is, 0..1: played there and back by itself, or as set.
double Done(const Node* fx, double ms);
double Wave(const std::string& type, double p);

struct Fx {
    Img& img;
    const Node* fx;
    double ms, s, pad;              // the moment, picture pixels per design px, room round the box
    const Rect& box;                // the Component's box (design px)
    const Shape* outline;
    double sec, L, Tp, W, H;        // seconds; the box in the picture

    Fx(Img& i, const Node* f, double ms_, double s_, double pad_, const Rect& b, const Shape* o)
        : img(i), fx(f), ms(ms_), s(s_), pad(pad_), box(b), outline(o), sec(ms_ / 1000), L(pad_ * s_), Tp(pad_ * s_),
          W(std::max(1.0, b.W() * s_)), H(std::max(1.0, b.H() * s_)) {}

    // the Effect's settings
    double N(const char* k) const { return fxp::Num(fx, k, ms); }
    std::string T(const char* k) const { return fxp::Str(fx, k); }
    bool On1(const char* k) const { return fxp::On(fx, k); }
    Color Col(const char* k) const { return Color::Hex(fxp::Str(fx, k), Color::Rgb(0xFFFFFF)); }
    Vec2 At(const char* x, const char* y) const { return Vec2{ L + W * N(x) / 100, Tp + H * N(y) / 100 }; }

    // Where the Effect was moved to, about the middle of the Component (fx.movex, movey, movescale, moveturn)
    struct Moved { Vec2 by, mid; double z = 1, turn = 0; bool on = false; Vec2 To(Vec2 p) const; Vec2 From(Vec2 p) const; };
    Moved Where() const;

    // shared by a family of Effects
    double Free(const std::string& pin, double x, double y) const;      // distortions: 1 = may move, 0 = a pinned edge
    void Emit(bool burst, bool sparks);                                 // particles
    void Erase(const std::function<double(double, double)>& gone);      // transitions: 1 = gone

    // one Effect each, in its own file
    void BoxBlur();
    void GaussianBlur();
    void FastBlur();
    void DirectionalBlur();
    void RadialBlur();
    void RadialFastBlur();
    void Glow();
    void DropShadow();
    void Tint();
    void HueSaturation();
    void Levels();
    void GradientMap();
    void WaveWarp();
    void TurbulentDisplace();
    void Twirl();
    void Bulge();
    void Ripple();
    void GradientRamp();
    void Noise();
    void FractalNoise();
    void Stroke();
    void Trail();
    void Beam();
    void Lightning();
    void Particles();
    void Burst();
    void Sparks();
    void Rain();
    void LinearWipe();
    void BlockDissolve();
    void IrisWipe();
    void VenetianBlinds();
    void Mosaic();
    void Posterize();
    void FindEdges();
    void Emboss();
    void Shine();
};

// ---- what the processor's way and the graphics card's share (FxRender.cpp)
std::string KindOf(const Node* fx);
double Reach(const Node* fx, double ms, const Rect& b);     // how far it may reach outside the box (design px)
anim::Pose Inverse(const anim::Pose& p);
bool TreatsWhatIsUnder(const std::string& kind);            // moved, it works on what lies there (like an adjustment layer)
bool Reshapes(const std::string& kind);                     // it changes the whole picture, not only adds to it
// What an Effect does to the whole: its strength; Pulse, Spin: grown and turned; Flash, Fade: how much is left.
struct Whole { double strength = 1, grow = 1, turn = 0; float fade = 1; anim::Pose move; };
Whole WholeOf(const Node* fx, const std::string& kind, const Scene& sc, double ms, Vec2 mid);
// Echo, trails: where its copies come from and how strong each is; how they are laid ("back": behind it).
std::vector<std::pair<anim::Pose, double>> Echoes(const Node* fx, const std::string& kind, const Scene& sc, double ms, const anim::Pose& back, std::string& mode);
uint64_t LooksKey(uint64_t looks, Vec2 origin, double s, int part, int w, int h);   // the same picture again

// Runs the Effect of that kind; false when there is none.
bool Run(Fx& f, const std::string& kind);

} // namespace fz::fxr
