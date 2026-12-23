// The addon export: a text and its live values.
#include "Role.h"

namespace sx {

bool RoleIn::Text() {
    FZ_TRACE();
    l.text = li.Prop(L"text.value");
    if (l.text.empty() && li.HasProp(L"text.source") && li.Prop(L"text.source") != L"text") {
        l.text = L"{" + li.Prop(L"text.source") + L"}";
    }
    if (l.text.empty()) l.text = guessed;
    l.size = std::max(6.0, std::min(200.0, ToNumber(li.Prop(L"text.size"), 0)));
    if (!li.HasProp(L"text.size")) {
        l.size = hasProps ? 14 : std::max(8.0, std::min(64.0, std::round((l.y1 - l.y0) * 0.6)));
    }
    std::wstring al = li.Prop(L"text.align", L"CENTER");
    for (wchar_t& c : al) c = static_cast<wchar_t>(std::towupper(c));
    l.justify = (al == L"LEFT" || al == L"RIGHT") ? al : L"CENTER";
    if (!hasProps && l.text.find(L".name}") != std::wstring::npos) l.justify = L"LEFT";
    std::wstring col = li.Prop(L"text.color");
    if (IsColor(col)) l.color = col;
    l.cutText = li.Prop(L"text.fit", L"1") == L"0";
    std::wstring ol = li.Prop(L"text.outline", L"OUTLINE");
    for (wchar_t& c : ol) c = static_cast<wchar_t>(std::towupper(c));
    l.outline = (ol == L"NONE" || ol == L"THICKOUTLINE") ? ol : L"OUTLINE";
    std::vector<std::wstring> unknown;
    l.preview_text = PreviewText(l.text, unknown);
    for (const std::wstring& u : unknown) {
        d.warnings.push_back(label + L" shows {" + u + L"}, which is not in text_sources.txt; it stays empty in game.");
    }
    if (l.text.empty()) {
        d.warnings.push_back(label + L" is a text with nothing to show, so it was left out.");
        line += L" (empty, left out)";
        return false;
    }
    {
        std::wstring nf = Lower(Trim(li.Prop(L"text.name")));
        if (nf == L"full" || nf == L"first" || nf == L"last") l.nameFormat = nf;
        else if (!nf.empty() && nf != L"setting") d.warnings.push_back(label + L" shows names as '" + nf + L"' (full, first, last or setting); it follows the setting.");
    }
    line += L" \"" + l.text + L"\"";
    if (!l.nameFormat.empty()) line += L", " + l.nameFormat + L" names";
    return true;
}

}  // namespace sx
