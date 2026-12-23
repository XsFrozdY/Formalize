// The addon export: a role with settings of its own (<role>.*).
#include "Role.h"

namespace sx {

bool RoleIn::Extra() {  // the role by name, with its own <role>.* settings
    FZ_TRACE();
    l.extraKind = Lower(Trim(li.Prop(L"role")));
    const std::wstring pre = l.extraKind + L".";
    for (const auto& kv : li.props)
        if (kv.first.compare(0, pre.size(), pre) == 0 && !Trim(kv.second).empty())
            l.extraOpts.push_back({ kv.first.substr(pre.size()), Trim(kv.second) });
    if (std::wstring v = Trim(li.Prop(L"text.size")); !v.empty()) l.extraOpts.push_back({ L"size", v });
    if (std::wstring v = Trim(li.Prop(L"text.color")); !v.empty()) l.extraOpts.push_back({ L"color", v });
    line += L" (" + l.extraKind + L")";
    return true;
}

}  // namespace sx
