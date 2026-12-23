// "Check design" (checklist 1.15): the layout checks
// ran, as one command. Export uses the same list (problems and blockers).
#pragma once
#include "Doc/Document.h"
#include <string>
#include <vector>

namespace fz {

struct Finding {
    enum Severity { Note, Problem, Blocker } severity = Problem;
    std::string text;
    std::string id;     // element, when there is one
};

std::vector<Finding> CheckDesign(const Document& doc);

} // namespace fz
