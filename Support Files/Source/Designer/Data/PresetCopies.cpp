#include "Data/PresetCopies.h"
#include "Core/Paths.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>

namespace fz::copies {

namespace {

const std::map<std::string, std::set<std::string>>& Known() {
    FZ_TRACE();
    static const std::map<std::string, std::set<std::string>> all = [] {
        std::map<std::string, std::set<std::string>> m;
        std::string text;
        Json j;
        if (paths::ReadFile(paths::Support(L"Data\\preset_prints.json"), text) && Json::Parse(text, j))
            for (auto& kv : j.Get("presets").Members()) {
                auto& one = m[kv.first];
                const std::string s = kv.second.Str();
                for (size_t i = 0; i + 8 <= s.size(); i += 8) one.insert(s.substr(i, 8));
            }
        return m;
    }();
    return all;
}

} // namespace

std::vector<std::string> Prints(const Document& doc) {
    FZ_TRACE();
    std::vector<std::string> out;
    doc.Walk([&](const Node* n) {
        if (n->level != Level::Component || !n->shape || n->shape->points.size() < 2 || (!n->shape->fillOn && !n->shape->strokeOn)) return;
        const std::string role = n->Prop("role");
        if (role == "text" || role == "icon" || n->Prop("supplied") == "designer") return;   // (the Designer supplies those)
        const Rect b = n->shape->Bounds();
        const double w = std::max(0.01, b.W()), h = std::max(0.01, b.H());
        std::uint32_t x = 2166136261u;
        const auto add = [&x](const std::string& s) { for (const char c : s) x = (x ^ (unsigned char)c) * 16777619u; x = (x ^ 255u) * 16777619u; };
        add(role + "|" + n->Prop("bar.source") + "|" + (n->shape->closed ? "c" : "o"));
        // (a bit beside the middle of a step: sizes that were scaled don't fall on the other side of it)
        add(std::to_string((int)std::floor(std::log(w / h) / 0.06 + 0.37)));
        for (const auto& p : n->shape->points)
            add(std::to_string((int)std::floor((p.p.x - b.l) / w * 20 + 0.37)) + "," + std::to_string((int)std::floor((p.p.y - b.t) / h * 20 + 0.37)));
        char hex[9];
        std::snprintf(hex, sizeof hex, "%08x", (unsigned)x);
        out.push_back(hex);
    });
    return out;
}

Likeness Nearest(const Document& doc) {
    FZ_TRACE();
    const std::vector<std::string> own = Prints(doc);
    Likeness best;
    best.all = (int)own.size();
    for (auto& [name, prints] : Known()) {
        const int same = (int)std::count_if(own.begin(), own.end(), [&prints = prints](const std::string& p) { return prints.count(p) > 0; });
        if (same > best.same) { best.same = same; best.preset = name; }
    }
    return best;
}

std::string Refusal(const Document& doc) {
    FZ_TRACE();
    if (doc.screen.width < doc.screen.height)
        return "it is made for an upright window (" + std::to_string(doc.screen.width) + " x " + std::to_string(doc.screen.height) + "). Choose a page that is at least as wide as it is high";
    const Likeness l = Nearest(doc);
    // (one or two plain bars look like someone's anyway)
    if (l.same < 4 || l.Percent() <= kMost) return "";
    return std::to_string(l.Percent()) + "% of what it draws is Formalize's preset " + l.preset + (l.same == l.all ? " as it is" : ", only slightly changed") +
           ". New colours, names, places and sizes don't count: at least " + std::to_string(100 - kMost) + "% of the shapes must be your own";
}

int MakePrints(const std::wstring& folder, const std::wstring& out) {
    FZ_TRACE();
    std::map<std::string, std::string> all;
    std::error_code ec;
    for (auto& f : std::filesystem::directory_iterator(folder, ec)) {
        std::string text, err;
        Json j;
        Document d;
        if (!paths::ReadFile((f.path() / L"design.fpf").wstring(), text) || !Json::Parse(text, j) || !d.FromJson(j, err)) continue;
        const std::vector<std::string> p = Prints(d);
        std::string s;
        for (const std::string& one : std::set<std::string>(p.begin(), p.end())) s += one;
        all[f.path().filename().u8string()] = s;
    }
    Json presets = Json::Object(), j = Json::Object();
    for (auto& kv : all) presets.Set(kv.first, kv.second);
    j.Set("format", "Formalize preset prints");
    j.Set("presets", presets);
    paths::WriteFileAtomic(out, j.Dump(true) + "\n");
    return (int)all.size();
}

} // namespace fz::copies
