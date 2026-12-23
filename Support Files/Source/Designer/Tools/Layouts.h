// Layouts of a UI: the same Widgets, arranged in more than one way ("Blizzard", "Stacked Narrow", ...).
// A layout says where each Widget sits, how big it is and whether it is shown. The canvas always shows
// the active one; the others are kept with the Widgets. In game the player picks one from a drop-down
// on the UI's own tab, and every Widget goes to its place at once.
#pragma once
#include "Doc/Document.h"
#include <string>
#include <vector>

namespace fz::layouts {

struct Entry { std::string id, name; };
struct Place { double x = 0, y = 0, scale = 100; bool shown = true; };   // the box's top left; scale in %

std::vector<Entry> Of(const Node* ui);
std::string Active(const Node* ui);
std::string NameOf(const Node* ui, const std::string& id);
Node* UiOf(const Node* n);                       // the UI that holds it (or itself)
Node* Current(const Document& doc, const Node* selected);   // the selection's UI, else the first with layouts
std::vector<Node*> Widgets(const Document& doc, Node* ui);  // those on the page: windows beside it have no place

// Where a Widget sits in a layout: as drawn for the active one, else as kept (false: it was never placed there).
bool PlaceOf(const Node* ui, const Node* widget, const std::string& id, Place& out);
void Move(Node* widget, const Place& p);         // moves the drawing itself, never a keyframe

// The first one added is the arrangement drawn so far. A new one starts as a copy of the active one,
// which it then replaces on the canvas. Returns its id.
std::string Add(const Document& doc, Node* ui, const std::string& name);
void Rename(Node* ui, const std::string& id, const std::string& name);
bool Remove(const Document& doc, Node* ui, const std::string& id);   // never the last one
void Switch(const Document& doc, Node* ui, const std::string& id);

// Ready-made arrangements: every Widget goes where its frame type (and its bar number) sits in them.
const std::vector<std::string>& Ready();         // Blizzard, Stacked Narrow, Stacked Wide
// Puts the Widgets of `ui` into it (as drawn now). Returns how many it knew a place for.
int Arrange(const Document& doc, Node* ui, const std::string& ready);

// What a Component is to its UI's settings in game ("" = nothing): "ui.part", or by what it is.
std::string PartOf(const Node* component);
// The page got `f` times as big: so do the places kept for the other layouts.
void Rescale(const Document& doc, double f);

// The room a Widget takes with every member of its group (party, raid, boss and arena frames), from its first one.
Rect Whole(const Node* w, const Rect& first, double scale);

} // namespace fz::layouts
