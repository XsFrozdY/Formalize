// Every Effect's own settings, as one table (Effects.md for the blurs, Glow and Drop shadow; the
// rest follow After Effects' settings of the same effect). The right panel's rows, the timeline's
// channels, the preview (Render/FxRender.cpp) and the upload policy all read it from here.
#pragma once
#include "Doc/Node.h"
#include <string>
#include <vector>

namespace fz::fxp {

enum class Kind {
    Number,     // lo..hi
    Angle,      // 0-360 degrees: a number and a knob
    Check,
    Choice,     // "value=Label,value=Label"
    Color,
    Centre,     // fx.cx / fx.cy in % of the Component's box: a picture to click and drag in
    Component,  // the ID of another Component
    Support,    // the ID of a Support Effect of the same Component (its shape is the graphic)
};

struct Param {
    std::string key;           // the Effect's prop
    std::wstring label;
    Kind kind = Kind::Number;
    double lo = 0, hi = 100, step = 1, def = 0;
    std::wstring unit;
    std::string sdef;          // Choice / Color: the default; Check: "1" or ""
    std::string choices;
    std::string when;          // "key=value/value": only shown (and used) then
    bool Animates() const { return kind == Kind::Number || kind == Kind::Angle; }
};

// The settings of a kind of Effect ("blur.box", "glow", ...). Older kinds are read as today's.
const std::vector<Param>& For(const std::string& kind);
// It makes a picture of its own, which can be moved, scaled and turned (fx.movex, movey, movescale, moveturn).
bool Placed(const std::string& kind);
bool Shown(const Node* fx, const Param& p);

// A setting's value at `ms` of the Effect's timeline: its keyframes, else what is set, else the default.
double Num(const Node* fx, const std::string& key, double ms);
std::string Str(const Node* fx, const std::string& key);
bool On(const Node* fx, const std::string& key);

// The effect library, "Group/Label|kind,..." (the VFX menu and the Effect list in Properties).
const char* Library();
std::wstring LabelOf(const std::string& kind);
// Every kind there is a table for (library kinds and older ones).
std::vector<std::string> Kinds();

} // namespace fz::fxp
