// Upload criteria for Widgets and UIs (Addition.md): what a Widget of each kind must hold before it
// can be uploaded, what a whole UI must hold, and the parts the Designer supplies itself (Action
// Text wording and status icons) so they're never uploaded. The rules are an editable data file,
// Support Files\Data\upload_requirements.json; the Designer checks before an upload starts and the
// store gate checks again with the same file, so a changed Designer can't skip it.
#pragma once
#include "Core/Json.h"
#include <string>
#include <vector>

namespace fz {
class Document;
struct Node;
}

namespace fz::rules {

struct Unmet {
    std::string widget;              // "Player Frame Widget"
    std::string node;                // the design's name for it ("Player Frame")
    std::string nodeId;              // its ID ("" for a UI-wide need)
    std::vector<std::string> missing;// "Player PvP", ...
};

struct Result {
    bool ui = false;                 // a UI upload (the design has a UI)
    bool storeMade = false;          // set by the store gate: every part came from the store
    std::vector<Unmet> unmet;
    bool Ok() const { return unmet.empty(); }
    std::string Text(size_t maxLines = 40) const;   // one line per widget, for messages and logs
};

// The rules: the shipped file (embedded defaults are written back if it's missing).
const Json& Rules();
// Self-test only: rules used instead of the file (nullptr = the file again).
void SetRulesForTest(const Json* rules);
bool ParseRules(const std::string& text, Json& out, std::string& error);

// What the upload of this design still needs. Widgets of a kind the rules don't list need nothing.
Result Check(const Document& doc, const Json& rules);
inline Result Check(const Document& doc) { return Check(doc, Rules()); }

// Parts the Designer supplies (never uploaded): a Text Component showing game data, and a status icon.
bool IsActionText(const Node& n);
bool IsStatusIcon(const Node& n, const Json& rules);

// Before an upload: Action Text loses its wording (its source, font, colour and place stay) and a
// status icon keeps only its place (a plain box); "supplied" = "designer" marks both.
// Returns how many were changed.
int StripSupplied(Document& doc, const Json& rules);
inline int StripSupplied(Document& doc) { return StripSupplied(doc, Rules()); }
// The store gate: true when nothing the Designer supplies is still in the design.
bool IsStripped(const Document& doc, const Json& rules, std::string& first);
// After a download: the Designer fills Action Text back in with its built-in wording.
int RefillSupplied(Document& doc);

// The same for a design file's text (design.fpf); false when it can't be read.
bool StripFile(std::string& fpfText, int* changed = nullptr);
bool RefillFile(std::string& fpfText, int* changed = nullptr);

} // namespace fz::rules
