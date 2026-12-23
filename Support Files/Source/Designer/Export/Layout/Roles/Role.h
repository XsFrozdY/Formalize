// One Component on its way into the export, read by its role. Every role is a file of its own beside this one.
#pragma once
#include "../Parts/Parts.h"

namespace sx {

struct RoleIn {
    Design& d;
    OutParent& p;                     // the frame it sits in
    OutLayer& l;                      // what is being filled in
    const TreeItem& li;               // the Component's settings
    const Catalogue& cat;
    const std::wstring &lname, &label;
    const std::wstring &partUnit;     // the frame's unit
    const std::wstring &guessed;      // an old file: the value its name stands for
    bool hasProps;
    std::wstring& line;               // its line in the summary

    // Reads it by its role; false when it has nothing to show and is left out.
    bool Read();

private:
    bool Bar();
    bool Text();
    bool Portrait();
    bool CastIcon();
    bool Elite();
    bool Map();
    bool ActionBar();
    bool Aura();
    bool Meter();
    bool QuestList();
    bool Button();
    bool Extra();
    bool Cooldowns();
    bool BagTexts();
    bool Custom();
};

}  // namespace sx
