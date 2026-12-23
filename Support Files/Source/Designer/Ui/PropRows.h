// The property rows of the right panel, as data compiled into the program
// (decision: no runtime interface files). Adding a property = adding a row.
#pragma once
#include <string>
#include <vector>

namespace fz {

enum class RowKind {
    Heading,    // a section title
    Check,      // on / off
    Number,     // spec "min;max;step;default;unit"
    Choice,     // spec "value=Label,value=Label" (first = default)
    Catalog,    // spec = catalogue name in Support Files\Data
    Text,       // one line
    MultiText,  // several lines
    Code,       // Lua, checked for blocked names
    Color,      // "#RRGGBB"
    Channel,    // position, scale, ... (Tools/Transform.h): a number with a keyframe diamond; spec as Number
    Special,    // drawn by the panel itself (spec names it)
};

struct PropRow {
    RowKind kind;
    const char* key;      // node prop key, or "@..." for built-in fields
    const wchar_t* label;
    const char* spec;
    const char* when;     // conditions, all must hold: "level=component;role=bar|role=text;!action"
    const wchar_t* tip;
};

const std::vector<PropRow>& PropertyRows();
const std::vector<PropRow>& OptionRows();

// "This Component is" choices for Visual and Action Components (value=Label list).
const char* VisualRoles();
const char* ActionRoles();

} // namespace fz
