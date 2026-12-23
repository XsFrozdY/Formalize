// When a timeline or an Effect plays: one set of settings for every level.
//   anim.trigger   always, during, event, after, stopon, stopduring, command, toggle, logic
//   anim.logic     the rules of "logic" (Anim/Logic.h)
//   anim.event     which event (all but always, command, toggle); anim.spell only for casts
//   anim.command   the name typed after /flz play or /flz toggle
// Effects made before that keep their "effect.trigger"; it is read as the same thing here.
#pragma once
#include "Doc/Node.h"
#include <string>

namespace fz::anim {

struct Trigger {
    std::string mode = "always", event, spell, command, logic;
    bool NeedsEvent() const { return mode == "during" || mode == "event" || mode == "after" || mode == "stopon" || mode == "stopduring"; }
    bool NeedsCommand() const { return mode == "command" || mode == "toggle"; }
};

const char* TriggerChoices();   // "value=Label,..." for the Properties row
const char* EventChoices();
bool KnownEvent(const std::string& e);   // the addon's Anim.lua watches it
Trigger TriggerOf(const Node* n);
// Moves an older Effect's "effect.trigger" into the settings above (on the first change of either).
void Upgrade(Node* n);
std::wstring Describe(const Trigger& t);  // ", during: In combat"
// A command name as the game can match it: letters, digits and -, lower case, 32 at most.
std::string CleanCommand(const std::string& s);

} // namespace fz::anim
