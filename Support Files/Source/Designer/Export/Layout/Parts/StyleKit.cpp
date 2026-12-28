// The addon export. The style kit: the parts a design lends to built-in windows.
#include "Parts.h"

namespace sx {

const std::set<std::wstring>& StyleParts() {
    FZ_TRACE();
    static const std::set<std::wstring> parts = {
        L"panel", L"inset", L"titlebar", L"close", L"button", L"button.hover", L"checkbox", L"checkbox.tick",
        L"slider.track", L"slider.fill", L"slider.knob", L"dropdown", L"dropdown.arrow", L"menu", L"menu.highlight",
        L"tab", L"tab.selected", L"scrollbar.track", L"scrollbar.thumb", L"editbox", L"slot", L"slot.border",
        L"tooltip", L"row", L"row.alt"};
    return parts;
}

// The parts that stretch (nine-slice); the others are drawn as one stretched picture.
bool StretchablePart(const std::wstring& part) {
    FZ_TRACE();
    static const std::set<std::wstring> parts = {
        L"panel", L"inset", L"titlebar", L"button", L"button.hover", L"dropdown", L"menu", L"tab", L"tab.selected",
        L"editbox", L"row", L"row.alt", L"tooltip", L"slider.track", L"slider.fill", L"scrollbar.track"};
    return parts.count(part) > 0;
}

// "L,T,R,B" (or one number for all four sides) -> margin[4]; false when it can't be read.
bool ParseMargins(const std::wstring& text, int margin[4]) {
    FZ_TRACE();
    std::vector<std::wstring> parts = Split(text, L',');
    if (parts.size() != 1 && parts.size() != 4) return false;
    int v[4];
    for (size_t i = 0; i < parts.size(); ++i) {
        double n = ToNumber(parts[i], -1);
        if (n < 0 || n > 4096) return false;
        v[i] = static_cast<int>(std::lround(n));
    }
    for (int i = 0; i < 4; ++i) margin[i] = parts.size() == 1 ? v[0] : v[i];
    return true;
}

// The colour a part's main shape shows: its stroke (stroke = true and it has one) or its fill.
std::wstring ShapeColor(const OutLayer& l, bool stroke) {
    FZ_TRACE();
    for (const Shape* s : l.shapes) {
        if (stroke && s->strokeWidth > 0) return Color(s->strokeColor);
    }
    for (const Shape* s : l.shapes) {
        if (s->closed && s->filled) return Color(s->hasFill && !s->fill.stops.empty() ? s->fill.stops.front().color : s->fillColor);
    }
    return L"";
}

// The style kit: layers with style.part (the Settings Window's first), else worked out from the Settings Window controls.
void BuildStyleKit(Design& d) {
    FZ_TRACE();
    StyleKit& kit = d.style;
    std::vector<size_t> order;   // parents: Settings Window first
    for (size_t i = 0; i < d.parents.size(); ++i) if (d.parents[i].settingsWindow) order.push_back(i);
    for (size_t i = 0; i < d.parents.size(); ++i) if (!d.parents[i].settingsWindow) order.push_back(i);
    std::set<std::wstring> have;
    auto add = [&](const std::wstring& name, size_t pi, size_t li, bool derived) {
        if (have.count(name)) return false;
        const OutLayer& l = d.parents[pi].layers[li];
        if (l.shapes.empty()) return false;
        StylePart part;
        part.name = name;
        part.parent = pi;
        part.layer = li;
        part.w = l.x1 - l.x0;
        part.h = l.y1 - l.y0;
        part.derived = derived;
        if (StretchablePart(name)) NineMargins(part.w, part.h, l.margin, part.nine);
        kit.parts.push_back(part);
        have.insert(name);
        return true;
    };
    for (size_t pi : order) {
        const OutParent& p = d.parents[pi];
        for (size_t li = 0; li < p.layers.size(); ++li) {
            const OutLayer& l = p.layers[li];
            if (l.stylePart.empty()) continue;
            if (l.shapes.empty()) {
                d.warnings.push_back(L"'" + l.name + L"' in '" + p.name + L"' is the style part '" + l.stylePart + L"' but has no shape; it was left out of the style kit.");
            } else if (have.count(l.stylePart)) {
                d.warnings.push_back(L"'" + l.name + L"' in '" + p.name + L"' is the style part '" + l.stylePart + L"' again; the first one is used.");
            } else {
                add(l.stylePart, pi, li, false);
            }
        }
    }
    const OutParent* sw = nullptr;
    size_t swIndex = 0;
    for (size_t i = 0; i < d.parents.size() && !sw; ++i) {
        if (d.parents[i].settingsWindow) { sw = &d.parents[i]; swIndex = i; }
    }
    if (kit.parts.empty() && sw) {
        // No style.part anywhere: the Settings Window's own controls are the style (contract 0.5.0 §1).
        const auto& ls = sw->layers;
        auto find = [&](const wchar_t* kind, const wchar_t* part, const std::wstring& bind) -> long {
            for (size_t i = 0; i < ls.size(); ++i) {
                if (ls[i].control.kind == kind && ls[i].control.part == part && (bind.empty() || ls[i].control.bind == bind) && !ls[i].shapes.empty()) return static_cast<long>(i);
            }
            return -1;
        };
        auto pair = [&](const wchar_t* kind, const wchar_t* boxPart, const wchar_t* boxName, const wchar_t* otherPart, const wchar_t* otherName) {
            long a = find(kind, boxPart, L"");
            if (a < 0) return;
            add(boxName, swIndex, static_cast<size_t>(a), true);
            long b = find(kind, otherPart, ls[static_cast<size_t>(a)].control.bind);
            if (b < 0) b = find(kind, otherPart, L"");
            if (b >= 0 && otherName) add(otherName, swIndex, static_cast<size_t>(b), true);
        };
        pair(L"toggle", L"box", L"checkbox", L"on", L"checkbox.tick");
        pair(L"slider", L"track", L"slider.track", L"fill", L"slider.fill");
        {
            long t = find(L"slider", L"track", L"");
            long k = find(L"slider", L"knob", t >= 0 ? ls[static_cast<size_t>(t)].control.bind : L"");
            if (k < 0) k = find(L"slider", L"knob", L"");
            if (k >= 0) add(L"slider.knob", swIndex, static_cast<size_t>(k), true);
        }
        pair(L"dropdown", L"box", L"dropdown", L"arrow", L"dropdown.arrow");
        pair(L"tab", L"box", L"tab", L"selected", L"tab.selected");
        if (find(L"tab", L"box", L"") < 0) {   // a tab drawn only as its selected look
            long t = find(L"tab", L"selected", L"");
            if (t >= 0) add(L"tab.selected", swIndex, static_cast<size_t>(t), true);
        }
        const int pw = sw->x1 - sw->x0, ph = sw->y1 - sw->y0;
        for (size_t i = 0; i < ls.size(); ++i) {
            const OutLayer& l = ls[i];
            const std::wstring n = Lower(Trim(l.name));
            if (l.role == Role::Picture && !have.count(L"panel") && (l.x1 - l.x0) >= pw * 0.9 && (l.y1 - l.y0) >= ph * 0.9) add(L"panel", swIndex, i, true);
            if (n == L"title bar" || n == L"titlebar") add(L"titlebar", swIndex, i, true);
            if (n == L"content panel" || n == L"content inset") add(L"inset", swIndex, i, true);
            if (l.role == Role::Button && !l.blank && l.action == L"close") add(L"close", swIndex, i, true);
            if (l.role == Role::Button && !l.blank && l.action != L"close" && l.control.kind.empty()) add(L"button", swIndex, i, true);
        }
    }
    // Colours: accent = the tick's stroke or the title bar's fill; text / muted = the first two text colours.
    auto partLayer = [&](const wchar_t* name) -> const OutLayer* {
        for (const StylePart& sp : kit.parts) if (sp.name == name) return &d.parents[sp.parent].layers[sp.layer];
        return nullptr;
    };
    std::wstring accent;
    if (const OutLayer* tick = partLayer(L"checkbox.tick")) accent = ShapeColor(*tick, true);
    if (accent.empty()) { if (const OutLayer* bar = partLayer(L"titlebar")) accent = ShapeColor(*bar, false); }
    if (!accent.empty()) kit.accent = accent;
    std::vector<std::wstring> colors;
    auto collect = [&](const OutParent& p) {
        for (const OutLayer& l : p.layers) {
            if (l.role == Role::Text && std::find(colors.begin(), colors.end(), l.color) == colors.end()) colors.push_back(l.color);
        }
    };
    if (sw) collect(*sw);
    if (colors.empty()) for (const OutParent& p : d.parents) collect(p);
    if (!colors.empty()) kit.text = colors[0];
    if (colors.size() > 1) kit.muted = colors[1];
    // 2.4.0: the slot part: the largest upright rectangle inside its shape (icons are scaled into it) and a mask picture
    for (StylePart& sp : kit.parts) {
        if (sp.name != L"slot") continue;
        const OutLayer& l = d.parents[sp.parent].layers[sp.layer];
        const int w = std::max(1, l.x1 - l.x0), h = std::max(1, l.y1 - l.y0);
        double inset = 0;
        for (const Shape* s : l.shapes) inset = std::max(inset, s->strokeWidth / 2);
        std::vector<bool> cells = InsideMask(l, w, h, inset);
        if (LargestRect(cells, w, h, sp.inner)) {
            sp.hasInner = true;
            sp.mask = L"parts/style_slot_mask.tga";
        } else {
            d.warnings.push_back(L"The style part 'slot' has no closed filled shape, so it has no inner rectangle or mask; icons fill the whole slot.");
        }
    }
}

}  // namespace sx
