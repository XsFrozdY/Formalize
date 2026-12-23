// The addon export. Units: which one a frame follows, which exist.
#include "Parts.h"

namespace sx {

// The unit a parent follows by default, from its frame type.
std::wstring UnitForType(const std::wstring& type, std::wstring& group) {
    FZ_TRACE();
    std::wstring t = Lower(type);
    group.clear();
    // Bars and windows follow no unit ("Pet Bar" is the pet's action bar, not the Pet Frame).
    if (Has(t, {L" bar", L"window", L"meter", L"menu"})) return L"";
    if (Has(t, {L"party"})) { group = L"party"; return L"party1"; }
    if (Has(t, {L"raid"})) { group = L"raid"; return L"raid1"; }
    if (Has(t, {L"boss"})) { group = L"boss"; return L"boss1"; }
    if (Has(t, {L"arena"})) { group = L"arena"; return L"arena1"; }
    if (Has(t, {L"target of target", L"targettarget", L"target target"})) return L"targettarget";
    if (Has(t, {L"focus target", L"focustarget"})) return L"focustarget";
    if (Has(t, {L"player"})) return L"player";
    if (Has(t, {L"target"})) return L"target";
    if (Has(t, {L"focus"})) return L"focus";
    if (Has(t, {L"pet"})) return L"pet";
    return L"";
}

bool KnownUnit(const std::wstring& u) {
    FZ_TRACE();
    static const std::set<std::wstring> fixed = {L"player", L"target", L"targettarget", L"focus", L"focustarget", L"pet"};
    if (fixed.count(u)) return true;
    auto numbered = [&](const wchar_t* prefix, int lo, int hi) {
        size_t n = std::wcslen(prefix);
        if (u.compare(0, n, prefix) != 0 || u.size() == n) return false;
        int v = static_cast<int>(ToNumber(u.substr(n), -1));
        return v >= lo && v <= hi && std::to_wstring(v) == u.substr(n);
    };
    return numbered(L"party", 1, 4) || numbered(L"raid", 1, 40) || numbered(L"boss", 1, 8) || numbered(L"arena", 1, 5);
}

}  // namespace sx
