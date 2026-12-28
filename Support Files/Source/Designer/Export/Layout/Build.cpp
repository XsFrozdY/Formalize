// The addon export: turns the document (objects + Frames / Layers tree +
// properties) into the design the addon will run.
//
// Everything comes from the snapshot: parent names and types, layer kinds
// (Visual / Action), and the format 6 properties (role, text.value, bar.source,
// portrait.unit, code, settings.links, opacity, bar.lag, ...; see docs/props_v6.md).
// Format 7 adds the page size (screen.width / screen.height). Files saved by
// older designers (format 4 and 5) have no properties; for those, a layer's name
// still gives a hint ("Health Bar", "Name Text", ...), as before.

#include "Roles/Role.h"

namespace sx {

// ---------------------------------------------------------------- the design

Design BuildDesign(const Doc& doc, const std::wstring& name, bool disableHidden) {
    FZ_TRACE();
    Design d;
    d.name = Trim(name).empty() ? L"My Design" : Trim(name);
    d.safe = SafeName(d.name);
    d.pageW = doc.pageW;
    d.pageH = doc.pageH;
    for (const TreeItem& it : doc.tree)
        if (d.author.empty() && !Trim(it.Prop(L"author")).empty()) d.author = Trim(it.Prop(L"author"));
    const Catalogue& cat = Sources();

    std::map<uint64_t, const TreeItem*> items;
    for (const TreeItem& it : doc.tree) items[it.id] = &it;
    std::map<uint64_t, std::vector<const Shape*>> byLayer;
    for (const Shape& s : doc.objects) {
        if (!s.visible || s.nodes.size() < 2) continue;
        byLayer[s.layerId].push_back(&s);
    }

    std::set<std::wstring> parentIds;
    parentIds.insert(L"style");   // 2.3.0: parts/style_*.svg are the style kit's files
    std::map<uint64_t, size_t> parentIndexByTree;

    // 2.4.0: parents may sit inside parents (format 8). A parent holding parents is a group parent: a pack.
    std::map<uint64_t, std::vector<const TreeItem*>> childParents;
    for (const TreeItem& it : doc.tree) {
        if (it.kind == 1 && it.parent && items.count(it.parent) && items[it.parent]->kind == 1 && it.parent != it.id) childParents[it.parent].push_back(&it);
    }
    auto isGroup = [&](uint64_t id) { return childParents.count(id) > 0; };
    auto treeInside = [&](uint64_t id, uint64_t ancestor) {
        for (size_t steps = 0; id && steps <= doc.tree.size(); ++steps) {
            if (id == ancestor) return true;
            auto f = items.find(id);
            if (f == items.end()) return false;
            id = f->second->parent;
        }
        return false;
    };
    // Parents in tree order (depth first, siblings in file order): the order the Frames / Layers tree shows.
    std::vector<const TreeItem*> parentOrder;
    {
        std::set<uint64_t> seen;
        std::function<void(const TreeItem*)> walk = [&](const TreeItem* it) {
            if (!seen.insert(it->id).second) return;
            parentOrder.push_back(it);
            auto c = childParents.find(it->id);
            if (c != childParents.end()) for (const TreeItem* k : c->second) walk(k);
        };
        for (const TreeItem& it : doc.tree) {
            bool nested = it.parent && items.count(it.parent) && items[it.parent]->kind == 1 && it.parent != it.id;
            if (it.kind == 1 && !nested) walk(&it);
        }
        for (const TreeItem& it : doc.tree) if (it.kind == 1) walk(&it);   // anything in a loop (files written by hand)
    }
    // The UI: the first one (its settings and layouts are the design's)
    for (const TreeItem* it : parentOrder) {
        if (it->Prop(L"ui.is") != L"1") continue;
        if (!d.uiName.empty()) {
            if (it->HasProp(L"layouts")) d.warnings.push_back(L"The design holds more than one UI: only '" + d.uiName + L"' gets its own tab and layouts in game. Export '" + it->name + L"' on its own.");
            continue;
        }
        d.uiName = it->name.empty() ? L"UI" : it->name;
        for (const std::wstring& kv : Split(it->Prop(L"settings.start"), L';')) {
            const size_t eq = kv.find(L'=');
            if (eq != std::wstring::npos && !Trim(kv.substr(0, eq)).empty()) d.uiStart.push_back({ Trim(kv.substr(0, eq)), Trim(kv.substr(eq + 1)) });
        }
        for (const std::wstring& k : Split(it->Prop(L"settings.fixed"), L';')) if (!Trim(k).empty()) d.uiFixed.push_back(Trim(k));
        for (const std::wstring& e : Split(it->Prop(L"layouts"), L';')) {
            const size_t eq = e.find(L'=');
            if (eq != std::wstring::npos && eq > 0) d.layouts.push_back({ e.substr(0, eq), e.substr(eq + 1) });
        }
        if (!d.layouts.empty()) d.layoutActive = it->Prop(L"layout.active", d.layouts[0].first);
        std::wstring names;
        for (auto& l : d.layouts) names += (names.empty() ? L"" : L", ") + l.second;
        d.summary.push_back(L"UI '" + d.uiName + L"': its own tab of settings in game" + (names.empty() ? L"" : L"; layouts " + names));
    }
    std::map<uint64_t, std::wstring> exportIdByTree;   // every parent, groups too
    for (const TreeItem* ptp : parentOrder) {
        const TreeItem& pt = *ptp;
        std::wstring pname = pt.name.empty() ? (pt.type.empty() ? L"Frame" : pt.type) : pt.name;
        OutParent p;
        // Eye closed in the designer: exported switched off (disabled) or as normal, as the person chose.
        p.disabled = !pt.visible && disableHidden;
        p.item = &pt;
        p.name = pname;
        p.type = pt.type.empty() ? L"Custom" : pt.type;
        p.id = Unique(IdFrom(pname, L"frame"), parentIds);
        exportIdByTree[pt.id] = p.id;
        p.treeId = pt.id;
        // 2.4.0: hidden when any parent above it is hidden too; groupId = the group parent it sits in
        bool chainShown = pt.visible;
        for (uint64_t up = pt.parent; up && items.count(up); up = items[up]->parent) {
            if (!items[up]->visible) chainShown = false;
            if (up == items[up]->parent) break;
        }
        p.disabled = !chainShown && disableHidden;
        if (pt.parent && exportIdByTree.count(pt.parent)) p.groupId = exportIdByTree[pt.parent];
        std::wstring group;
        std::wstring typeUnit = UnitForType(p.type, group);
        p.group = group;
        std::wstring unit = Lower(Trim(pt.Prop(L"unit")));
        if (!unit.empty() && !KnownUnit(unit)) {
            d.warnings.push_back(L"Frame '" + pname + L"' follows an unknown unit '" + unit + L"'; it was ignored.");
            unit.clear();
        }
        p.unit = unit.empty() ? typeUnit : unit;
        if (!p.group.empty()) {
            int def = p.group == L"party" ? 4 : p.group == L"raid" ? 20 : p.group == L"boss" ? 5 : 3;
            int hi = p.group == L"party" ? 4 : p.group == L"raid" ? 40 : p.group == L"boss" ? 8 : 5;
            p.groupCount = std::max(1, std::min(hi, static_cast<int>(ToNumber(pt.Prop(L"group.count"), def))));
            p.groupColumn = std::clamp(static_cast<int>(ToNumber(pt.Prop(L"group.column"), 5)), 1, 40);
        }
        std::wstring lt = Lower(p.type);
        p.settingsWindow = lt.find(L"settings") != std::wstring::npos && lt != L"game settings";   // Game Settings is a window skin
        if (p.settingsWindow) {
            p.unit.clear();
            auto listOf = [](std::wstring v) { std::replace(v.begin(), v.end(), L',', L';'); auto out = Split(v, L';'); for (auto& s : out) s = Trim(s); out.erase(std::remove(out.begin(), out.end(), std::wstring()), out.end()); return out; };
            p.links = listOf(pt.Prop(L"settings.links"));      // typed with commas in the Designer
            p.sections = listOf(pt.Prop(L"settings.sections"));
            for (const std::wstring& s : p.sections) {
                if (cat.loaded && !cat.sections.empty() && !cat.sections.count(s)) {
                    d.warnings.push_back(L"Settings Window '" + pname + L"' lists an unknown section '" + s + L"'.");
                }
            }
        }
        // actionbar.count on the parent is no longer used: every action bar layer is one Blizzard bar.
        p.actionbarButtons = std::max(1, std::min(12, static_cast<int>(ToNumber(pt.Prop(L"actionbar.buttons"), 12))));
        p.hideOthers = Trim(pt.Prop(L"hide.others", L"1")) != L"0";
        // Window skin: skin.frame, or the type's default frames.
        std::wstring skinList = pt.Prop(L"skin.frame");
        std::replace(skinList.begin(), skinList.end(), L',', L';');   // typed lists use commas
        for (std::wstring& f : (p.skinFrames = Split(skinList, L';'))) f = Trim(f);
        if (p.skinFrames.empty() && !p.settingsWindow) p.skinFrames = DefaultSkinFrames(p.type);
        if (p.skinFrames.empty() && !p.settingsWindow) p.skinFrames = DefaultSkinFrames(pt.Prop(L"skin.type"));   // its Window's type
        for (std::wstring& f : p.skinFrames) {
            std::wstring clean;
            for (wchar_t c : f) {
                if (std::iswalnum(c) || c == L'_' || c == L'.') clean.push_back(c);
            }
            if (clean != f) d.warnings.push_back(L"Frame '" + pname + L"': the window name '" + f + L"' may only hold letters, digits, _ and '.'; it was read as '" + clean + L"'.");
            f = clean;
        }
        p.skinFrames.erase(std::remove(p.skinFrames.begin(), p.skinFrames.end(), std::wstring()), p.skinFrames.end());
        if (!p.skinFrames.empty()) {
            p.unit.clear();
            p.group.clear();
            p.skinStrip = Trim(pt.Prop(L"skin.strip", L"1")) != L"0";
        }
        if (p.group == L"raid") p.when = Lower(Trim(pt.Prop(L"group.when"))) == L"always" ? L"always" : L"raid";
        // 2.3.0: draw order, when it is shown, how a window stretches
        {
            std::wstring st = Trim(pt.Prop(L"stack.level"));
            if (!st.empty()) {
                double n = ToNumber(st, -1);
                if (n >= 1 && n <= 1e9 && std::floor(n) == n) p.stack = static_cast<int>(n);
                else d.warnings.push_back(L"Frame '" + pname + L"' has the stack level '" + st + L"'; use a whole number from 0 (the bottom; higher is on top). It is stacked automatically.");
            }
            // starting settings and fixed ones (0.8)
            for (const std::wstring& kv : Split(pt.Prop(L"settings.start"), L';')) {
                size_t eq = kv.find(L'=');
                std::wstring k = Trim(eq == std::wstring::npos ? kv : kv.substr(0, eq));
                if (k.empty()) continue;
                if (eq == std::wstring::npos) { d.warnings.push_back(L"Frame '" + pname + L"': the starting setting '" + k + L"' has no value (key=value)."); continue; }
                p.startValues.push_back({ k, Trim(kv.substr(eq + 1)) });
            }
            for (const std::wstring& k : Split(pt.Prop(L"settings.fixed"), L';'))
                if (!Trim(k).empty()) p.fixed.push_back(Trim(k));
            for (const std::wstring& one : Split(pt.Prop(L"layout.places"), L';')) {   // id:dx:dy:scale:shown
                const auto q = Split(one, L':');
                if (q.size() != 5) continue;
                p.places.push_back({ q[0], ToNumber(q[1], 0), ToNumber(q[2], 0), ToNumber(q[3], 1), q[4] == L"0" });
            }
            if (const auto q = Split(pt.Prop(L"layout.drawn"), L':'); q.size() == 2) { p.drawnX = ToNumber(q[0], 0); p.drawnY = ToNumber(q[1], 0); }
            std::wstring sw = Lower(Trim(pt.Prop(L"show.when")));
            if (sw.empty() && fz::gamesupport::ComesAndGoes(ToUtf8(p.type))) sw = L"content";
            if (sw == L"target" || sw == L"combat" || sw == L"group" || sw == L"content") p.showWhen = sw;
            else if (!sw.empty() && sw != L"always") d.warnings.push_back(L"Frame '" + pname + L"' is shown '" + sw + L"' (always, target, combat, group or content); it is always shown.");
            std::wstring str = Lower(Trim(pt.Prop(L"stretch")));
            if (str.empty()) str = (IsWindowType(p.type) || IsWindowType(pt.Prop(L"skin.type"))) ? L"fit" : L"none";
            if (str != L"fit" && str != L"scroll" && str != L"none") {
                d.warnings.push_back(L"Frame '" + pname + L"' stretches '" + str + L"' (none, fit or scroll); it does not stretch.");
                str = L"none";
            }
            if (str != L"none") p.stretch = str;
            // Anchors and moving (1.9)
            std::wstring ap = Trim(pt.Prop(L"anchor.point"));
            static const std::set<std::wstring> points = { L"CENTER", L"TOPLEFT", L"TOP", L"TOPRIGHT", L"RIGHT", L"BOTTOMRIGHT", L"BOTTOM", L"BOTTOMLEFT", L"LEFT" };
            if (!ap.empty() && !points.count(ap)) {
                d.warnings.push_back(L"Frame '" + pname + L"' has the anchor point '" + ap + L"'; it is placed by its top left.");
                ap.clear();
            }
            p.anchorTo = Trim(pt.Prop(L"anchor.to"));
            if (ap.empty() && !p.anchorTo.empty()) ap = L"TOPLEFT";
            p.anchorPoint = ap;
            if (std::wstring v = Trim(pt.Prop(L"anchor.x")); !v.empty()) { p.anchorHasX = true; p.anchorX = ToNumber(v, 0); }
            if (std::wstring v = Trim(pt.Prop(L"anchor.y")); !v.empty()) { p.anchorHasY = true; p.anchorY = ToNumber(v, 0); }
            p.movable = Trim(pt.Prop(L"movable", L"1")) != L"0";
        }
        double parentAlpha = Opacity(pt);
        for (uint64_t up = pt.parent, steps = 0; up && items.count(up) && steps < 64; up = items[up]->parent, ++steps) parentAlpha *= Opacity(*items[up]);   // 2.4.0: every parent above it

        // Layers in drawing order (the order their shapes appear in the document).
        std::vector<const TreeItem*> layerItems;
        for (const TreeItem& lt2 : doc.tree) {
            if (lt2.kind != 1 && lt2.parent == pt.id) layerItems.push_back(&lt2);
        }
        auto firstOrder = [&](const TreeItem* l) {
            auto it = byLayer.find(l->id);
            if (it == byLayer.end() || it->second.empty()) return static_cast<size_t>(-1);
            return it->second.front()->order;
        };
        std::stable_sort(layerItems.begin(), layerItems.end(),
                         [&](const TreeItem* a, const TreeItem* b) { return firstOrder(a) < firstOrder(b); });

        std::vector<std::wstring> lines;
        std::vector<std::pair<size_t, size_t>> barLines;   // action bar layer index -> its summary line
        std::set<std::wstring> layerIds;
        const std::wstring partUnit = p.unit.empty() ? L"player" : p.unit;
        for (const TreeItem* lt2 : layerItems) {
            const TreeItem& li = *lt2;
            std::wstring lname = li.name.empty() ? (li.kind == 4 ? L"Action Layer" : L"Visual Layer") : li.name;
            std::wstring label = L"'" + lname + L"' in '" + pname + L"'";
            OutLayer l;
            l.disabled = !li.visible && disableHidden;
            l.item = &li;
            l.name = lname;
            l.id = Unique(IdFrom(lname, L"layer"), layerIds);
            // Effective opacity: layer x parent, unless the layer has Limit Break (opacity.break = 1).
            l.alpha = li.Prop(L"opacity.break") == L"1" ? Opacity(li) : Opacity(li) * parentAlpha;
            const bool action = li.kind == 4 || li.type == L"Action Layer" || li.type == L"Active Layer" ||
                                li.type == L"Progress Bar";
            for (const Shape* s : byLayer[li.id]) {
                if (action && IsPathLine(*s, li)) {
                    if (!l.pathLine) l.pathLine = s;
                    continue;
                }
                l.shapes.push_back(s);
            }
            std::wstring roleProp = li.Prop(L"role");
            l.role = action ? Role::Bar : RoleFrom(roleProp);
            if (action && !Trim(roleProp).empty() && RoleFrom(roleProp) != Role::Picture) l.role = RoleFrom(roleProp);
            std::wstring guessed;
            bool hasProps = !li.props.empty();
            if (!hasProps) {
                Role r = l.role;
                if (GuessFromName(lname, partUnit, action, r, guessed)) l.role = r;
            }

            l.blank = l.role == Role::Button && Lower(Trim(roleProp)) == L"blank";
            if (const std::wstring c = li.Prop(L"click.line"); !c.empty() && l.role == Role::Button) {
                l.clickLine = ToNumber(c.substr(0, c.find(L';')), 0);
                l.clickCap = static_cast<uint32_t>(ToNumber(c.substr(c.find(L';') + 1), 0));
            }

            Box box;
            double pad = l.blank ? 0 : 1;
            for (const Shape* s : l.shapes) {
                box.Add(s->box);
                if (l.blank) continue;   // (its box is where it is clicked)
                pad = std::max(pad, s->strokeWidth / 2 + 1);
                if (s->strokeWidth > 0) l.hasStroke = true;
            }
            if (l.role == Role::Picture) for (const Shape& s : li.frames) box.Add(s.box);   // room for its moving points
            if (l.clickLine > 0) pad = std::max(pad, l.clickLine / 2 + 1);
            if (!l.blank) pad = std::max(pad, LayerLook(&li).Pad() + 1);   // room for the drop shadow and the outer glow
            if (box.empty) {
                if (l.role == Role::Custom) {
                    l.x0 = l.y0 = 0;
                    l.x1 = l.y1 = 1;   // placed on the parent's box later
                } else {
                    lines.push_back(L"  " + lname + L": has no visible shape, not exported");
                    continue;
                }
            } else {
                l.x0 = static_cast<int>(std::floor(box.x0 - pad));
                l.y0 = static_cast<int>(std::floor(box.y0 - pad));
                l.x1 = std::max(l.x0 + 1, static_cast<int>(std::ceil(box.x1 + pad)));
                l.y1 = std::max(l.y0 + 1, static_cast<int>(std::ceil(box.y1 + pad)));
            }

            std::wstring line = L"  " + lname + L": " + RoleLabel(l.role);
            // 2.3.0: designed controls and the style kit (any role)
            l.control = ReadControl(li, label, d.warnings, d.errors);
            {
                std::wstring sp = Lower(Trim(li.Prop(L"style.part")));
                if (!sp.empty() && !StyleParts().count(sp)) {
                    d.warnings.push_back(label + L" is the style part '" + sp + L"', which does not exist; it was ignored.");
                    sp.clear();
                }
                l.stylePart = sp;
                std::wstring m = Trim(li.Prop(L"style.margin"));
                if (!m.empty() && !ParseMargins(m, l.margin)) {
                    d.warnings.push_back(label + L" has the corners (style.margin) '" + m + L"'; write four numbers \"L,T,R,B\" in px (or one for all). The default is used.");
                }
            }
            if (!RoleIn{ d, p, l, li, cat, lname, label, partUnit, guessed, hasProps, line }.Read()) {   // Roles/<Role>.cpp
                lines.push_back(line);
                continue;
            }
            // 2.4.0: collapse (left out in game when ..., the parent shrinks)
            {
                l.uiPart = li.Prop(L"ui.does");
                std::wstring c = Lower(Trim(li.Prop(L"collapse")));
                if (c == L"nostance" || c == L"nopet" || c == L"empty") l.collapse = c;
                else if (!c.empty() && c != L"none") d.warnings.push_back(label + L" collapses '" + c + L"' (none, nostance, nopet or empty); it never collapses.");
                if (!l.collapse.empty()) line += L", left out " + std::wstring(l.collapse == L"nostance" ? L"without a stance bar" : l.collapse == L"nopet" ? L"without a pet" : L"when empty");
            }
            line += ControlSummary(l.control);
            if (!l.stylePart.empty()) line += L", style part " + l.stylePart;
            if (l.alpha < 1) line += L", opacity " + Percent(l.alpha) + (l.alpha <= 0 ? L" (invisible)" : L"");
            if (!li.visible && pt.visible) line += l.disabled ? L", hidden: switched off in game" : L", hidden here but shown in game";
            lines.push_back(line);
            if (l.role == Role::ActionBar) barLines.push_back({p.layers.size(), lines.size() - 1});
            p.layers.push_back(std::move(l));
        }

        // Action bars: a layer without actionbar.bar gets the next free bar, by drawing order: 1 for the first,
        // 2 for the second... (pet or stance in a Pet Bar / Stance Bar parent).
        {
            const std::wstring t = Lower(p.type);
            std::set<std::wstring> used;
            for (const OutLayer& l : p.layers) {
                if (l.role != Role::ActionBar || l.bar.empty()) continue;
                if (used.count(l.bar)) d.warnings.push_back(L"Frame '" + pname + L"' has two action bar layers on bar " + l.bar + L"; they show the same buttons.");
                used.insert(l.bar);
            }
            int index = 0;
            for (OutLayer& l : p.layers) {
                if (l.role != Role::ActionBar) continue;
                ++index;
                if (!l.bar.empty()) continue;
                if (t == L"pet bar" && !used.count(L"pet")) l.bar = L"pet";
                else if (t == L"stance bar" && !used.count(L"stance")) l.bar = L"stance";
                else {
                    for (int n = index; n <= 8 && l.bar.empty(); ++n) {
                        if (!used.count(std::to_wstring(n))) l.bar = std::to_wstring(n);
                    }
                    for (int n = 1; n <= 8 && l.bar.empty(); ++n) {
                        if (!used.count(std::to_wstring(n))) l.bar = std::to_wstring(n);
                    }
                    if (l.bar.empty()) {
                        l.bar = L"8";
                        d.warnings.push_back(L"'" + l.name + L"' in '" + pname + L"': every action bar 1-8 is already used; it shows bar 8 again.");
                    }
                }
                used.insert(l.bar);
            }
            for (const auto& at : barLines) {   // the summary says which bar each layer became
                const OutLayer& l = p.layers[at.first];
                std::wstring& line = lines[at.second];
                const std::wstring head = L"  " + l.name + L": " + RoleLabel(Role::ActionBar);
                std::wstring what = L" (bar " + l.bar + L", " + std::to_wstring(l.buttons) + L" buttons";
                if (l.rows > 1) what += L" in " + std::to_wstring(l.rows) + L" rows";
                if (line.compare(0, head.size(), head) == 0) line.insert(head.size(), what + L")");
            }
        }

        for (OutLayer& l : p.layers) {
            if (l.role == Role::Custom && l.shapes.empty()) continue;
            if (!p.any) {
                p.x0 = l.x0; p.y0 = l.y0; p.x1 = l.x1; p.y1 = l.y1;
                p.any = true;
            } else {
                p.x0 = std::min(p.x0, l.x0); p.y0 = std::min(p.y0, l.y0);
                p.x1 = std::max(p.x1, l.x1); p.y1 = std::max(p.y1, l.y1);
            }
        }
        if (p.layers.empty() || !p.any) {
            if (!p.layers.empty()) {
                // only shapeless custom code: give it a small box of its own
                p.x0 = 0; p.y0 = 0; p.x1 = 64; p.y1 = 64;
                p.any = true;
            } else {
                if (isGroup(pt.id)) {
                    d.summary.push_back(L"Group '" + pname + L"' (" + (pt.Prop(L"pack.kind").empty() ? std::wstring(L"pack kind not chosen") : pt.Prop(L"pack.kind")) + L"): holds the frames below it");
                } else {
                    d.summary.push_back(L"Frame '" + pname + L"' has nothing to export.");
                }
                continue;
            }
        }
        for (OutLayer& l : p.layers) {
            if (l.role == Role::Custom && l.shapes.empty()) {
                l.x0 = p.x0; l.y0 = p.y0; l.x1 = p.x1; l.y1 = p.y1;
            }
        }
        // 2.3.0: a parent that fits its window stretches its shapes with fixed corners (nine-slice).
        if (p.stretch == L"fit") {
            for (OutLayer& l : p.layers) {
                if (l.role == Role::Picture && !l.shapes.empty()) NineMargins(l.x1 - l.x0, l.y1 - l.y0, l.margin, l.nine);
            }
        }
        // Hidden until opened: every shape lies outside the page (docs/props_v6.md).
        bool anyShape = false, onPage = false;
        for (const OutLayer& l : p.layers) {
            for (const Shape* s : l.shapes) {
                double pad = s->strokeWidth / 2;
                anyShape = true;
                if (s->box.x1 + pad > 0 && s->box.x0 - pad < d.pageW && s->box.y1 + pad > 0 && s->box.y0 - pad < d.pageH) {
                    onPage = true;
                }
            }
        }
        p.offscreen = anyShape && !onPage;

        // What this parent provides; two active designs that provide the same thing conflict in game.
        std::set<std::wstring> slots;
        if (p.settingsWindow) slots.insert(L"settings");
        else if (!p.group.empty()) slots.insert(L"group." + p.group);
        else if (!p.unit.empty()) slots.insert(L"frame." + p.unit);
        for (const OutLayer& l : p.layers) {
            if (l.role == Role::Bar && !TemplateSource(l.source)) slots.insert(l.source);
            if (l.role == Role::BagItems) slots.insert(L"onebag");   // 2.3.0: one bag window at a time
            if (l.role == Role::ActionBar) slots.insert(l.bar == L"pet" || l.bar == L"stance" ? L"actionbar." + l.bar : L"actionbar");
            if (l.role == Role::Map) slots.insert(L"minimap");
            // the real Blizzard chat, micro buttons and bag buttons can only be in one place
            if (l.role == Role::Chat) slots.insert(L"chat");
            if (l.role == Role::MicroMenu) slots.insert(L"micromenu");
            if (l.role == Role::Bags) slots.insert(L"bags");
            if (l.role == Role::Cooldowns) slots.insert(L"cooldowns");   // 2.4.0
        }
        if (!p.skinFrames.empty()) slots.insert(L"skin." + p.skinFrames.front());
        p.slots.assign(slots.begin(), slots.end());
        if (p.hideOthers) p.replaces = ReplacedFrames(p);

        std::wstring head = L"Frame '" + pname + L"' (" + p.type;
        if (!p.unit.empty() && p.group.empty()) head += L", follows " + p.unit;
        if (!p.group.empty()) head += L", " + std::to_wstring(p.groupCount) + L" " + p.group + L" cells";
        if (!p.when.empty()) head += p.when == L"always" ? L", in party and raid" : L", only in a raid";
        if (!p.skinFrames.empty()) {
            head += L", skins " + p.skinFrames.front();
            for (size_t i = 1; i < p.skinFrames.size(); ++i) head += L" / " + p.skinFrames[i];
            head += p.skinStrip ? L" (its own art hidden)" : L" (keeps its own art)";
        } else if (p.offscreen) {
            head += L", outside the page: hidden until opened, then centred";
        }
        if (p.stack > 0) head += L", stack level " + std::to_wstring(p.stack);
        if (p.showWhen == L"target") head += L", shown only with an enemy target";
        else if (p.showWhen == L"combat") head += L", shown only in combat";
        else if (p.showWhen == L"group") head += L", shown only in a group";
        else if (p.showWhen == L"content") head += L", shown while it has something to show";
        if (p.stretch == L"fit") head += L", stretches to fit (nine-slice shapes)";
        else if (p.stretch == L"scroll") head += L", fixed size, content scrolls";
        if (!p.hideOthers) head += L", Blizzard's own frames stay";
        else if (!p.replaces.empty()) head += L", hides " + std::to_wstring(p.replaces.size()) + (p.replaces.size() == 1 ? L" Blizzard frame" : L" Blizzard frames");
        if (!pt.visible) head += p.disabled ? L", hidden: switched off in game (can be turned on in the settings)" : L", hidden here but shown in game";
        head += L")";
        d.summary.push_back(head);
        d.summary.insert(d.summary.end(), lines.begin(), lines.end());
        parentIndexByTree[pt.id] = d.parents.size();
        d.parents.push_back(std::move(p));
    }

    // Settings links: the ids (or names) of the parents a Settings Window controls.
    for (OutParent& p : d.parents) {
        if (!p.settingsWindow) continue;
        std::vector<std::wstring> mapped;
        for (const std::wstring& link : p.links) {
            const OutParent* found = nullptr;
            uint64_t id = 0;
            bool numeric = !link.empty();
            for (wchar_t c : link) {
                if (c < L'0' || c > L'9') { numeric = false; break; }
                id = id * 10 + static_cast<uint64_t>(c - L'0');
            }
            if (numeric) {
                auto it = parentIndexByTree.find(id);
                if (it != parentIndexByTree.end()) found = &d.parents[it->second];
            }
            for (const OutParent& o : d.parents) {
                if (!found && (o.id == link || o.name == link)) found = &o;
            }
            if (found && found != &p) mapped.push_back(found->id);
            else d.warnings.push_back(L"Settings Window '" + p.name + L"' links to '" + link + L"', which is not exported.");
        }
        p.links = mapped;
    }
    // Buttons that open a parent: open:<tree id, id or name> becomes open:<exported parent id>.
    for (OutParent& p : d.parents) {
        for (OutLayer& l : p.layers) {
            if (l.role != Role::Button || l.action.compare(0, 5, L"open:") != 0) continue;
            const std::wstring target = l.action.substr(5);
            const OutParent* found = nullptr;
            uint64_t id = 0;
            bool numeric = !target.empty();
            for (wchar_t c : target) {
                if (c < L'0' || c > L'9') { numeric = false; break; }
                id = id * 10 + static_cast<uint64_t>(c - L'0');
            }
            if (numeric) {
                auto it = parentIndexByTree.find(id);
                if (it != parentIndexByTree.end()) found = &d.parents[it->second];
            }
            for (const OutParent& o : d.parents) {
                if (!found && (o.id == target || Lower(o.name) == Lower(target))) found = &o;
            }
            if (found) {
                // the summary line says which parent it opens
                const std::wstring before = L"  " + l.name + L": " + RoleLabel(Role::Button) + L" (" + l.action + L")";
                l.action = L"open:" + found->id;
                for (std::wstring& s : d.summary) {
                    if (s.compare(0, before.size(), before) == 0) {
                        s.replace(0, before.size(), L"  " + l.name + L": button (opens '" + found->name + L"')");
                        break;
                    }
                }
            } else {
                d.warnings.push_back(L"Button '" + l.name + L"' in '" + p.name + L"' opens '" + target +
                                     L"', which is not an exported parent; it does nothing in game.");
            }
        }
    }
    // A parent outside the page only appears when something opens it.
    for (const OutParent& p : d.parents) {
        if (!p.offscreen || p.settingsWindow || !p.skinFrames.empty()) continue;   // skins open with their Blizzard window
        bool bagWindow = Lower(p.type) == L"bag window";   // 2.3.0: the one-bag opens with the bag keys and buttons
        for (const OutLayer& l : p.layers) {
            if (l.role == Role::BagItems) bagWindow = true;
        }
        if (bagWindow) continue;
        bool linked = false;
        for (const OutParent& o : d.parents) {
            if (o.settingsWindow && std::find(o.links.begin(), o.links.end(), p.id) != o.links.end()) linked = true;
            for (const OutLayer& l : o.layers) {
                if (l.role == Role::Button && l.action == L"open:" + p.id) linked = true;
            }
        }
        if (!linked) {
            d.warnings.push_back(L"Frame '" + p.name + L"' lies outside the page, so it is hidden until opened, but no "
                                 L"Settings Window or button in this design opens it. Link it in a Settings Window "
                                 L"(settings.links), give a button the action open:<frame>, or move it onto the page.");
        }
    }
    // 2.3.0: template bars need the layer that clones them in the same parent.
    for (const OutParent& p : d.parents) {
        for (const OutLayer& l : p.layers) {
            if (l.role != Role::Bar || !TemplateSource(l.source)) continue;
            const Role owner = l.source == L"quest.progress" ? Role::QuestList : l.source == L"aura.time" ? Role::Aura : Role::Meter;
            bool found = false;
            for (const OutLayer& o : p.layers) found = found || o.role == owner;
            if (!found) {
                d.warnings.push_back(L"'" + l.name + L"' in '" + p.name + L"' is a template bar (" + l.source + L"), but the frame has no " +
                                     (owner == Role::QuestList ? L"quest list" : owner == Role::Aura ? L"aura row" : L"meter") +
                                     L" to clone it; it shows nothing.");
            }
        }
    }
    // 2.4.0: packs. Every group parent is one; a document without groups is one "UI" pack holding everything.
    {
        std::vector<const TreeItem*> groups;
        for (const TreeItem* it : parentOrder) if (isGroup(it->id)) groups.push_back(it);
        auto exportedInside = [&](uint64_t groupTree) {
            std::vector<std::wstring> ids;
            for (const OutParent& p : d.parents) if (treeInside(p.treeId, groupTree)) ids.push_back(p.id);
            return ids;
        };
        for (const TreeItem* g : groups) {
            OutPack pack;
            pack.id = exportIdByTree[g->id];
            pack.name = g->name.empty() ? L"Group" : g->name;
            const bool top = !(g->parent && exportIdByTree.count(g->parent));
            if (!top) pack.parent = exportIdByTree[g->parent];
            std::wstring kind = Trim(g->Prop(L"pack.kind"));
            bool known = false;
            for (const wchar_t* k : {L"UI", L"UF Pack", L"Action Bar Pack", L"Widget Pack", L"Window Pack", L"Map Pack", L"Chat Pack", L"Bag Pack", L"Other"}) {
                if (Lower(kind) == Lower(k)) { kind = k; known = true; }
            }
            if (!known) {
                if (!kind.empty()) d.warnings.push_back(L"Group '" + pack.name + L"' is the pack '" + kind + L"', which does not exist (UI, UF Pack, Action Bar Pack, Widget Pack, Window Pack, Map Pack, Chat Pack, Bag Pack or Other).");
                else if (top) d.warnings.push_back(L"Group '" + pack.name + L"' has no pack kind (Pack in its properties); it is exported as a UI. Sharing needs one.");
                kind = top ? L"UI" : L"Other";
            }
            pack.kind = kind;
            pack.parents = exportedInside(g->id);
            d.summary.push_back(L"Pack '" + pack.name + L"' (" + pack.kind + (pack.parent.empty() ? L"" : L", inside '" + pack.parent + L"'") + L"): " + std::to_wstring(pack.parents.size()) + L" frames");
            d.packs.push_back(pack);
        }
        std::vector<std::wstring> loose;
        for (const OutParent& p : d.parents) if (p.groupId.empty() && !isGroup(p.treeId)) loose.push_back(p.id);
        if (groups.empty()) {
            OutPack pack;
            pack.id = Unique(L"ui", parentIds);
            pack.name = d.name;
            pack.kind = L"UI";
            pack.parents = loose;
            d.packs.push_back(pack);
        } else if (!loose.empty()) {
            OutPack pack;
            pack.id = Unique(L"ungrouped", parentIds);
            pack.name = L"Other frames";
            pack.kind = L"Other";
            pack.parents = loose;
            d.summary.push_back(L"Pack 'Other frames' (Other): " + std::to_wstring(loose.size()) + L" frames that are in no group");
            d.packs.push_back(pack);
        }
    }
    // 2.3.0: the style kit (top-level `style`).
    BuildStyleKit(d);
    if (!d.style.parts.empty()) {
        std::wstring names;
        bool derived = false;
        for (const StylePart& sp : d.style.parts) {
            names += (names.empty() ? L"" : L", ") + sp.name;
            derived = derived || sp.derived;
        }
        d.summary.push_back(std::wstring(L"Style kit") + (derived ? L" (worked out from the Settings Window controls)" : L"") + L": " + names +
                            L"; accent " + d.style.accent + L", text " + d.style.text + L", muted " + d.style.muted);
    }
    if (d.parents.empty()) d.errors.push_back(L"There is nothing to export: no frame has a visible shape.");
    return d;
}

}  // namespace sx
