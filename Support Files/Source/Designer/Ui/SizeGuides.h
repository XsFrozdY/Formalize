// The recommended sizes left of the page: an outline for every type of Widget, as large as it usually is.
// They are drawn only (CanvasPanel, in Edit): not part of the design, so never picked, exported or uploaded.
// The sizes are one table, Data\recommended_sizes.txt. Tall or Wide is kept in the project
// (guides.* in its properties) and left out of a design that is shared (Data/UploadRules.cpp).
#pragma once
#include "Doc/Document.h"
#include <string>
#include <vector>

namespace fz::guides {

struct Guide {
    std::string type;            // the frame type ("Party Frames")
    std::wstring label;
    std::wstring group;          // "Unit Frames"
    bool choice = false;         // has a Tall and a Wide form: only the unit frames
    bool wide = false;
    int w = 0, h = 0;            // as the table has it, at 1080p
    Rect cell;                   // design px: all of it, its label included
    Rect at;                     // the outline
};

bool Wide(const Document& d, const std::string& type);
void SetWide(Document& d, const std::string& type, bool wide);
void SetAll(Document& d, bool wide);
// Every guide where it is drawn, for the project's Tall / Wide choices and screen height.
const std::vector<Guide>& All(const Document& d);
Rect Bounds(const Document& d);
double Unit(const Document& d);   // design px of one px of the table

} // namespace fz::guides
