// What the store doesn't take besides unfinished designs: Formalize's own presets, as they are or only slightly
// changed, and designs made for an upright window. The Designer says so before an upload starts, the store checks
// again. Every preset's drawn parts are known by a print each (Support Files\Data\preset_prints.json, written by
// --make-prints): what it is, its outline and its proportions. Colours, names, places, sizes and Effects aren't in
// it, so changing only those doesn't make a preset something new.
#pragma once
#include "Core/Json.h"
#include <string>
#include <vector>

namespace fz {
class Document;
}

namespace fz::copies {

constexpr int kMost = 60;   // % of the drawn parts that may at most come from one preset

struct Likeness { std::string preset; int same = 0, all = 0; int Percent() const { return all ? same * 100 / all : 0; } };
std::vector<std::string> Prints(const Document& doc);   // one for each drawn part
Likeness Nearest(const Document& doc);
// Why the store refuses it, in words; empty when it doesn't.
std::string Refusal(const Document& doc);
// The file: every preset in the folder.
int MakePrints(const std::wstring& presetsFolder, const std::wstring& out);

} // namespace fz::copies
