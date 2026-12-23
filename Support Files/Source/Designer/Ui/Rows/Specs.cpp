// Reads a row's spec: number ranges, choices.
#include "Ui/Rows/Rows.h"

namespace fz {

Spec ParseNum(const char* s) {
    FZ_TRACE();
    Spec o;
    auto p = Split(s, ';');
    if (p.size() > 0) o.lo = ParseNumber(p[0], 0);
    if (p.size() > 1) o.hi = ParseNumber(p[1], 100);
    if (p.size() > 2) o.step = ParseNumber(p[2], 1);
    if (p.size() > 3) o.def = ParseNumber(p[3], o.lo);
    if (p.size() > 4) o.unit = Widen(p[4]);
    return o;
}
std::vector<std::pair<std::string, std::wstring>> ParseChoices(const std::string& s) {
    FZ_TRACE();
    std::vector<std::pair<std::string, std::wstring>> out;
    for (auto& part : Split(s, ',')) {
        auto eq = part.find('=');
        if (eq == std::string::npos) out.push_back({ part, Widen(part) });
        else out.push_back({ part.substr(0, eq), Widen(part.substr(eq + 1)) });
    }
    return out;
}
std::wstring ChoiceLabel(const std::string& spec, const std::string& v) {
    FZ_TRACE();
    for (auto& c : ParseChoices(spec)) if (c.first == v) return c.second;
    return v.empty() ? L"(none)" : Widen(v);
}

} // namespace fz
