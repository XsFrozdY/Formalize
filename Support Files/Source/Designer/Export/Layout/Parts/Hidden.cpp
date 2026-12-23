// The addon export. Elements hidden in the Designer: the question before an export.
#include "Parts.h"

namespace sx {

std::vector<std::wstring> HiddenElements(const Doc& doc) {
    FZ_TRACE();
    std::set<uint64_t> withShapes;
    for (const Shape& s : doc.objects) {
        if (s.visible && s.nodes.size() >= 2) withShapes.insert(s.layerId);
    }
    std::map<uint64_t, const TreeItem*> items;
    for (const TreeItem& it : doc.tree) items[it.id] = &it;
    // 2.4.0: parents may sit inside parents. Is `id` the parent `ancestor` or inside it? Are all parents above `id` shown?
    auto inside = [&](uint64_t id, uint64_t ancestor) {
        for (size_t steps = 0; id && steps <= doc.tree.size(); ++steps) {
            if (id == ancestor) return true;
            auto f = items.find(id);
            if (f == items.end()) return false;
            id = f->second->parent;
        }
        return false;
    };
    auto aboveShown = [&](const TreeItem& it) {
        uint64_t id = it.parent;
        for (size_t steps = 0; id && steps <= doc.tree.size(); ++steps) {
            auto f = items.find(id);
            if (f == items.end()) return true;
            if (!f->second->visible) return false;
            id = f->second->parent;
        }
        return true;
    };
    // something of it would be exported: a shape, or custom code
    auto exportable = [&](const TreeItem& layer) {
        return withShapes.count(layer.id) > 0 || Lower(Trim(layer.Prop(L"role"))) == L"custom";
    };
    std::vector<std::wstring> names;
    for (const TreeItem& pt : doc.tree) {
        if (pt.kind != 1 || pt.visible || !aboveShown(pt)) continue;   // a hidden parent inside a hidden parent is covered by it
        bool any = false;
        for (const TreeItem& l : doc.tree) {
            if (l.kind != 1 && inside(l.parent, pt.id) && exportable(l)) any = true;
        }
        if (any) names.push_back(pt.name.empty() ? (pt.type.empty() ? L"Frame" : pt.type) : pt.name);
    }
    for (const TreeItem& l : doc.tree) {
        if (l.kind == 1 || l.visible || !exportable(l)) continue;
        auto p = items.find(l.parent);
        if (p == items.end() || !p->second->visible || !aboveShown(*p->second)) continue;   // covered by a hidden parent
        names.push_back(l.name.empty() ? (l.kind == 4 ? L"Action Layer" : L"Visual Layer") : l.name);
    }
    return names;
}

std::wstring HiddenQuestion(const std::vector<std::wstring>& names) {
    FZ_TRACE();
    if (names.empty()) return L"";
    std::vector<std::wstring> shown = names;
    std::wstring more;
    if (names.size() > 6) {
        shown.resize(5);
        more = std::to_wstring(names.size() - 5) + L" more";
    }
    std::wstring list;
    std::vector<std::wstring> parts = shown;
    if (!more.empty()) parts.push_back(more);
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) list += i + 1 == parts.size() ? L" and " : L", ";
        list += parts[i];
    }
    if (names.size() == 1) return list + L" is hidden here. Do you want to deactivate it in-game too?";
    return list + L" are hidden here. Do you want to deactivate them in-game too?";
}

}  // namespace sx
