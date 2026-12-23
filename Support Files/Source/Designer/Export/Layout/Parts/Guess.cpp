// The addon export. Old files without properties: what a Component is, by its name.
#include "Parts.h"

namespace sx {

// Old files (no properties): a layer's name often says what it is.
// Returns true and fills role + value: for a bar the stat, for a text the template.
bool GuessFromName(const std::wstring& name, const std::wstring& unit, bool actionLayer, Role& role,
                   std::wstring& value) {
    FZ_TRACE();
    std::wstring n = Lower(name);
    std::vector<std::wstring> words(1);
    for (wchar_t ch : n) {
        if (ch == L' ' || ch == L'-' || ch == L'_' || ch == L'/' || ch == L'(' || ch == L')' || ch == L':' || ch == L'.') {
            if (!words.back().empty()) words.emplace_back();
        } else {
            words.back() += ch;
        }
    }
    auto word = [&](std::initializer_list<const wchar_t*> list) {
        for (const wchar_t* w : list) {
            if (std::find(words.begin(), words.end(), std::wstring(w)) != words.end()) return true;
        }
        return false;
    };
    const std::wstring u = unit.empty() ? L"player" : unit;
    const bool health = Has(n, {L"health", L"hälsa", L"halsa"}) || word({L"hp"});
    const bool power = Has(n, {L"mana", L"power", L"energy", L"rage", L"resource", L"kraft"});
    const bool xp = Has(n, {L"experience", L"erfarenhet"}) || word({L"xp", L"exp"});
    const bool cast = Has(n, {L"cast"});
    const bool percent = Has(n, {L"percent", L"procent", L"%"});
    const bool isText = !actionLayer && (percent || Has(n, {L"text", L"number", L"nummer", L"siffr"}));
    if (isText) {
        role = Role::Text;
        std::wstring fmt = percent ? L".percent" : L"";
        if (health) { value = L"{uf." + u + L".health" + fmt + L"}"; return true; }
        if (power) { value = L"{uf." + u + L".power" + fmt + L"}"; return true; }
        if (xp) { value = L"{uf.player.xp" + fmt + L"}"; return true; }
        if (word({L"name", L"namn"})) { value = L"{uf." + u + L".name}"; return true; }
        if (word({L"level", L"nivå", L"niva", L"lvl"})) { value = L"{uf." + u + L".level}"; return true; }
        return false;
    }
    if (actionLayer) {
        role = Role::Bar;
        if (power) value = L"uf." + u + L".power";
        else if (xp) value = L"uf.player.xp";
        else if (cast) value = L"uf." + u + L".cast";
        else value = L"uf." + u + L".health";
        return true;
    }
    if (n == L"name" || n == L"namn") { role = Role::Text; value = L"{uf." + u + L".name}"; return true; }
    if (n == L"level" || n == L"nivå" || n == L"niva") { role = Role::Text; value = L"{uf." + u + L".level}"; return true; }
    return false;
}

}  // namespace sx
