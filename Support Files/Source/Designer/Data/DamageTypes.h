// The kinds of damage over time, in one place: their colour, the logic trigger that asks for them and what
// the addon calls them (Damage.lua has the same table). The debuff bars use the colour a little darker.
#pragma once
#include <cstdint>

namespace fz::damage {

struct Type { const char* id; const char* trigger; const wchar_t* name; uint32_t rgb; };
constexpr Type kTypes[] = {
    { "disease", "dotdisease", L"Disease", 0xC29A3A },
    { "curse", "dotcurse", L"Bane / Curse", 0xA24BE8 },
    { "poison", "dotpoison", L"Poison", 0x5ED62E },
    { "bleed", "dotbleed", L"Bleed", 0xB80F18 },
    { "spell", "dotspell", L"Spell", 0x6DB9BE },
    { "other", "dotother", L"Can't be dispelled", 0xFF3030 },
};
constexpr int kCount = (int)(sizeof(kTypes) / sizeof(kTypes[0]));
constexpr double kBarShade = 0.62;   // a debuff's bar: its type's colour, this bright

} // namespace fz::damage
