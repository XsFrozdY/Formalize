// The addon export. Designed controls (toggles, sliders, tabs, ...).
#include "Parts.h"

namespace sx {

// control.* of a layer (any role). Warnings go to `warn`.
// (errors: a control that would do nothing in game is refused, checklist 4.1 "no decorative fakes")
ControlInfo ReadControl(const TreeItem& li, const std::wstring& label, std::vector<std::wstring>& warn, std::vector<std::wstring>& errors) {
    FZ_TRACE();
    static const std::set<std::wstring> kinds = {L"toggle", L"slider", L"dropdown", L"tab", L"page", L"scroll", L"list", L"value"};
    static const std::set<std::wstring> parts = {L"box", L"on", L"off", L"track", L"fill", L"knob", L"text", L"selected", L"arrow", L"row"};
    const Catalogue& cat = Sources();
    ControlInfo c;
    c.page = Trim(li.Prop(L"control.page"));
    std::wstring kind = Lower(Trim(li.Prop(L"control.kind")));
    if (!kind.empty() && !kinds.count(kind)) {
        warn.push_back(label + L" is a control of the unknown kind '" + kind + L"' (toggle, slider, dropdown, tab, page, scroll, list or value); it is exported as a picture.");
        kind.clear();
    }
    if (kind.empty()) return c;
    c.kind = kind;
    c.bind = Trim(li.Prop(L"control.bind"));
    std::wstring part = Lower(Trim(li.Prop(L"control.part")));
    if (part.empty()) part = L"box";
    if (!parts.count(part)) {
        warn.push_back(label + L" is the control part '" + part + L"', which does not exist; it is the click area (box).");
        part = L"box";
    }
    c.part = part;
    if (kind == L"toggle" || kind == L"slider" || kind == L"dropdown" || kind == L"value") {
        if (c.bind.empty()) {
            errors.push_back(label + L" is a " + kind + L" bound to no setting (control.bind): it would do nothing in game. Pick its setting.");
        } else if (cat.loaded && !cat.settingKeys.empty() && !cat.settingKeys.count(c.bind)) {
            warn.push_back(label + L" binds to '" + c.bind + L"', which is not a Formalize setting (setting_keys.txt); it is kept as a plain value.");
        }
    } else if (kind == L"tab" || kind == L"page") {
        if (c.bind.empty()) errors.push_back(label + L" is a " + kind + L" without a page name (control.bind): it would do nothing in game. Name its page.");
    } else if (kind == L"list") {
        std::wstring b = Lower(c.bind);
        if (b != L"frames" && b != L"profiles" && b != L"tabs" && b != L"ui" && b != L"interface" && b != L"formalize" && b != L"widgets" && b != L"components") {
            warn.push_back(label + L" lists '" + c.bind + L"'; a list shows \"tabs\", \"ui\", \"widgets\", \"components\", \"frames\" or \"profiles\". It lists the frames.");
            b = L"frames";
        }
        c.bind = b;
    }
    if (kind == L"toggle" || kind == L"slider" || kind == L"dropdown") {
        c.def = Trim(li.Prop(L"control.default"));
        c.locked = Trim(li.Prop(L"control.locked")) == L"1";
        if (c.locked && c.def.empty()) warn.push_back(label + L" is fixed in game without a starting value; it stays at Formalize's own default.");
    }
    if (kind == L"dropdown") {
        for (const std::wstring& o : Split(li.Prop(L"control.options"), L'|')) {
            size_t eq = o.find(L'=');
            std::wstring v = Trim(eq == std::wstring::npos ? o : o.substr(0, eq));
            std::wstring t = Trim(eq == std::wstring::npos ? o : o.substr(eq + 1));
            if (!v.empty()) c.options.push_back({v, t.empty() ? v : t});
        }
    }
    return c;
}

std::wstring ControlSummary(const ControlInfo& c) {
    FZ_TRACE();
    if (!c.Any()) return L"";
    std::wstring s;
    if (!c.kind.empty()) {
        s = L", " + c.kind + L" control";
        if (!c.bind.empty()) s += L" '" + c.bind + L"'";
        if (c.part != L"box") s += L" (" + c.part + L")";
    }
    if (!c.page.empty()) s += L", on page '" + c.page + L"'";
    return s;
}

}  // namespace sx
