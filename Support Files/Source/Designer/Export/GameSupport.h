// Which Designer effects and animations can play in game (checklist 1.13): one table, used by
// the export dialog (the list shown before export) and by the exporter (only what plays is written).
#pragma once
#include "Doc/Document.h"
#include <string>
#include <vector>

namespace fz::gamesupport {

struct Verdict {
    bool plays = false;
    std::wstring how;   // how it plays, or why it doesn't (yet)
};

// One Effect (level effect).
Verdict ForEffect(const Node* fx);

// The effects that play in game write themselves as "kind:speed:trigger" (speed in %).
bool PlayableKind(const std::string& kind);

// Every Effect and every animated item of the design, as lines "✔ ..." / "✘ ...".
std::vector<std::wstring> List(const Document& doc);

// A Widget that only matters sometimes (a flight, a craft, a cooldown): unless its "Shown" setting says
// otherwise, it is shown while it has something to show (the addon's Idle.lua).
bool ComesAndGoes(const std::string& frameType);

} // namespace fz::gamesupport
