// The addon export: custom code.
#include "Role.h"

namespace sx {

bool RoleIn::Custom() {
    FZ_TRACE();
    l.code = li.Prop(L"code");
    std::wstring why = CheckCustomCode(l.code);
    if (!why.empty()) {
        d.errors.push_back(L"Custom code in " + label + L": " + why + L".");
    }
    int codeLines = l.code.empty() ? 0 : 1;
    for (wchar_t c : l.code) codeLines += c == L'\n';
    line += L" (" + std::to_wstring(codeLines) + L" lines)";
    if (l.code.empty()) d.warnings.push_back(label + L" is a Custom Element without code.");
    return true;
}

}  // namespace sx
