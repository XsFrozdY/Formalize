// What "happens" while Preview plays: the game isn't there, so Preview acts out a short fight, round after
// round. It answers the triggers of Effects (Anim/Trigger.h, Anim/Logic.h) and says how full the bars are.
#pragma once
#include "Doc/Node.h"
#include <string>

namespace fz::happening {

enum class Mode {
    Fight,        // a fight of 40 seconds, again and again: every trigger has its moment
    Everything,   // all triggers at the same time
    Quiet         // nothing: only what always plays
};
Mode Now();
void Set(Mode m);
const char* Choices();                 // "fight=...,everything=...,quiet=..."
std::string Id(Mode m);
Mode Of(const std::string& id);

// While one of these is alive, particles are born only when their trigger is true (Render/Fx/Emitter.cpp).
struct Acting {
    explicit Acting(bool on);
    ~Acting();
    Acting(const Acting&) = delete;
    Acting& operator=(const Acting&) = delete;
    static bool On();
private:
    bool was_;
};

constexpr double kRound = 40000;       // ms
bool Is(const std::string& trigger, const std::string& whom, double ms);   // a trigger or event of the lists
// Whether an Effect plays at this moment. unit: the one its Widget shows ("player", "target", ...).
bool Plays(const Node* fx, double ms);
// "health", "power" or "xp" of a unit, 0..1; below 0: nothing changes it now (the design's own Preview value).
double Share(const std::string& what, const std::string& unit, double ms);
// How strong an Effect with "Strength follows" is, 0..1.
double Strength(const Node* fx, double ms);
std::string UnitOf(const Node* n);     // the unit of the Widget it sits in; "player" when it names none

} // namespace fz::happening
