// The addon export: buffs or debuffs.
#include "Role.h"

namespace sx {

bool RoleIn::Aura() {
    FZ_TRACE();
    std::wstring f = Lower(Trim(li.Prop(L"aura.filter")));
    if (f == L"harmful" || f == L"debuffs" || f == L"debuff") l.filter = L"HARMFUL";
    else if (f == L"helpful" || f == L"buffs" || f == L"buff") l.filter = L"HELPFUL";
    else l.filter = (Lower(p.type) == L"debuff bar" || Lower(lname).find(L"debuff") != std::wstring::npos) ? L"HARMFUL" : L"HELPFUL";
    l.unit = Lower(Trim(li.Prop(L"aura.unit")));
    if (!l.unit.empty() && !KnownUnit(l.unit)) {
        d.warnings.push_back(label + L" shows the auras of an unknown unit '" + l.unit + L"'; it shows the frame's unit instead.");
        l.unit.clear();
    }
    if (l.unit.empty()) l.unit = p.unit.empty() ? L"player" : p.unit;
    // aura.count, or as many square icons (box height) as fit in the box with a 2 px gap
    const int w = l.x1 - l.x0, h = std::max(1, l.y1 - l.y0);
    const int fits = std::max(1, std::min(40, (w + 2) / (h + 2)));
    l.count = std::max(1, std::min(40, static_cast<int>(ToNumber(li.Prop(L"aura.count"), fits))));
    {
        std::wstring st = Lower(Trim(li.Prop(L"aura.style")));
        if (!st.empty() && st != L"bars" && st != L"icons") {
            d.warnings.push_back(label + L" has the look '" + st + L"' (bars or icons); it shows bars.");
            st.clear();
        }
        l.auraStyle = st.empty() ? L"bars" : st;
        l.auraBack = Lower(Trim(li.Prop(L"aura.back")));
        if (l.auraBack != L"each" && l.auraBack != L"none") l.auraBack = L"grow";
    }
    line += std::wstring(l.filter == L"HARMFUL" ? L" (debuffs" : L" (buffs") + L" of " + l.unit + L", up to " +
            std::to_wstring(l.count) + L", " + l.auraStyle + L")";
    return true;
}

}  // namespace sx
