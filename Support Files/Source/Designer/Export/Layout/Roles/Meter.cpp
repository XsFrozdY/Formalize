// The addon export: a damage, healing or threat meter.
#include "Role.h"

namespace sx {

bool RoleIn::Meter() {
    FZ_TRACE();
    std::wstring m = Lower(Trim(li.Prop(L"meter.mode")));
    // 2.3.0: the modes of the meter.mode setting; "threat" is still read from older files
    static const std::set<std::wstring> modes = {L"damage", L"dps", L"taken", L"healing", L"hps", L"mitigation",
                                                 L"utility", L"impaired", L"interrupts", L"control", L"broken", L"deaths",
                                                 L"dispels", L"threat"};
    if (!m.empty() && !modes.count(m)) {
        d.warnings.push_back(label + L" uses an unknown meter mode '" + m + L"'; it shows damage.");
        m.clear();
    }
    if (m.empty()) {
        std::wstring t = Lower(p.type);
        m = t == L"healing meter" ? L"healing" : t == L"threat meter" ? L"threat" : L"damage";
    }
    l.mode = m;
    l.meterRows = std::max(1, std::min(40, static_cast<int>(ToNumber(li.Prop(L"meter.rows"), 8))));
    line += L" (" + l.mode + L", " + std::to_wstring(l.meterRows) + L" rows)";
    return true;
}

}  // namespace sx
