#include "Ui/SizeGuides.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/Catalog.h"
#include <algorithm>
#include <cstdio>

namespace fz::guides {

namespace {

// Project properties: guides.shape = "wide" when that is the usual one (else Tall), guides.other = the types
// that are the other way, one after the other with ";" between.
constexpr const char* kShape = "guides.shape";
constexpr const char* kOther = "guides.other";

std::string Of(const Document& d, const char* key) {
    FZ_TRACE();
    const auto it = d.docProps.find(key);
    return it == d.docProps.end() ? std::string() : it->second;
}
void Put(Document& d, const char* key, const std::string& v) {
    FZ_TRACE();
    if (v.empty()) d.docProps.erase(key); else d.docProps[key] = v;
}
bool Other(const Document& d, const std::string& type) {
    FZ_TRACE();
    return (";" + Of(d, kOther) + ";").find(";" + type + ";") != std::string::npos;
}

} // namespace

bool Wide(const Document& d, const std::string& type) {
    FZ_TRACE();
    return (Of(d, kShape) == "wide") != Other(d, type);
}

void SetWide(Document& d, const std::string& type, bool wide) {
    FZ_TRACE();
    if (Wide(d, type) == wide) return;
    std::string list;
    bool was = false;
    for (const std::string& t : Split(Of(d, kOther), ';')) {
        if (t.empty()) continue;
        if (t == type) { was = true; continue; }
        list += (list.empty() ? "" : ";") + t;
    }
    if (!was) list += (list.empty() ? "" : ";") + type;
    Put(d, kOther, list);
}

void SetAll(Document& d, bool wide) {
    FZ_TRACE();
    Put(d, kShape, wide ? "wide" : "");
    Put(d, kOther, "");
}

double Unit(const Document& d) { return std::min(d.screen.width, d.screen.height) / 1080.0; }   // (an upright page keeps the sizes of a lying one)

const std::vector<Guide>& All(const Document& d) {
    FZ_TRACE();
    static std::vector<Guide> list;
    static std::string made;
    static const void* from = nullptr;
    const auto& table = Catalog::Get("recommended_sizes").Entries();
    const std::string want = Of(d, kShape) + "|" + Of(d, kOther) + "|" + std::to_string(Unit(d)) + "|" + std::to_string(table.size());
    if (made == want && from == (const void*)table.data()) return list;
    made = want;
    from = table.data();
    list.clear();
    std::vector<std::wstring> groups;
    for (const CatalogEntry& e : table) {
        int tw = 0, th = 0, ww = 0, wh = 0;
        if (std::sscanf(e.extra.c_str(), "%d,%d;%d,%d", &tw, &th, &ww, &wh) != 4) continue;
        Guide q;
        q.type = e.id;
        q.label = Widen(e.Label());
        const size_t slash = e.path.find('/');
        q.group = slash == std::string::npos ? L"Custom" : Widen(e.path.substr(0, slash));
        q.choice = q.group == L"Unit Frames";
        q.wide = q.choice && Wide(d, e.id);
        q.w = q.wide ? ww : tw;
        q.h = q.wide ? wh : th;
        if (std::find(groups.begin(), groups.end(), q.group) == groups.end()) groups.push_back(q.group);
        list.push_back(q);
    }
    if (const auto custom = std::find(groups.begin(), groups.end(), L"Custom"); custom != groups.end()) std::rotate(custom, custom + 1, groups.end());   // the free one last
    // One block for each group, the first next to the page; in it columns from the top down, read
    // from the left. The list is in the order of the blocks.
    std::stable_sort(list.begin(), list.end(), [&](const Guide& a, const Guide& b) {
        return std::find(groups.begin(), groups.end(), a.group) < std::find(groups.begin(), groups.end(), b.group);
    });
    const double u = Unit(d), text = 18 * u, gap = 26 * u;
    double right = -120 * u;
    for (const std::wstring& group : groups) {
        const double full = group == L"Windows" ? 5200 * u : 1500 * u;
        std::vector<std::pair<std::vector<Guide*>, double>> columns;   // and how wide each is
        std::vector<Guide*> column;
        double y = 0, wide = 0;
        auto flush = [&] {
            if (!column.empty()) columns.push_back({ column, wide });
            column.clear();
            y = wide = 0;
        };
        for (Guide& q : list) {
            if (q.group != group) continue;
            const double h = text + q.h * u;
            if (y > 0 && y + h > full) flush();
            q.cell = { 0, y, 0, y + h };
            q.at = { 0, y + text, 0, y + h };
            // the name, its size and the Tall / Wide button stand above it: about 7 px a letter
            wide = std::max({ wide, q.w * u, ((q.label.size() + 12) * 7.0 + 46) * u });
            column.push_back(&q);
            y += h + gap;
        }
        flush();
        for (size_t k = columns.size(); k-- > 0;) {
            const double left = right - columns[k].second;
            for (Guide* q : columns[k].first) {
                q->at = { left, q->at.t, left + q->w * u, q->at.b };
                q->cell = { left, q->cell.t, right, q->cell.b };
            }
            right = left - gap * 1.6;
        }
        right -= 60 * u;
    }
    return list;
}

Rect Bounds(const Document& d) {
    FZ_TRACE();
    Rect r;
    bool first = true;
    for (const Guide& q : All(d)) {
        if (first) r = q.cell;
        first = false;
        r.Add(Vec2{ q.cell.l, q.cell.t });
        r.Add(Vec2{ q.cell.r, q.cell.b });
    }
    r.t -= 90 * Unit(d);
    return r;
}

} // namespace fz::guides
