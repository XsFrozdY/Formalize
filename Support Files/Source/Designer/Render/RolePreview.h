#pragma once
// Preview mode shows what the game puts into a Component with a role: a portrait's face, the buttons of an
// action bar, chat lines, buffs, the meter's rows. Stand-ins only: the game fills in the real ones.
#include "Doc/Shape.h"
#include "Render/Gfx.h"

namespace fz {
struct Node;

namespace rolepreview {

// The contents of a Component that is no text and no bar, clipped to its shape.
void Draw(Gfx& g, const Node* n, const Shape& shape, float alpha);

// Only there to be filled by the game: drawn as nothing in Preview (a proc overlay without a proc).
bool Filled(const Node* n);   // the game puts something of its own there (a face, a map, icons)
bool Hidden(const Node* n);

// A row template (bar.source meter.row, aura.time or quest.progress): how often the list beside it repeats it,
// how far apart, and what its rows say. count 0: no template.
struct Rows { int count = 0; double pitch = 0; int kind = 0; Rect list; };   // kind 0 meter, 1 buffs, 2 quests, 3 debuffs
Rows RowsOf(const Node* bar);
double RowFill(const Rows& r, int i);
uint32_t RowColor(const Rows& r, int i);                    // a debuff's colour (0: the bar's own)
bool RowPlays(const Rows& r, int i, const Node* fx);        // whether an Effect belongs on that row
void RowText(Gfx& g, const Rows& r, int i, const Rect& bar, float alpha);
// The background of a list of auras (auras.back): clips to where something is listed. false: it has none.
bool PushListed(Gfx& g, const Node* list, const Shape& shape);

} // namespace rolepreview
} // namespace fz
