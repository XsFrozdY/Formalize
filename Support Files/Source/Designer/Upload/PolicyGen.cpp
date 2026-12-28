// Builds the upload policy (see PolicyGen.h) from what the Designer itself knows, so the policy
// never drifts from the program: the property rows, the shape and animation keys, the data
// catalogues, the addon's sandbox lists and, last, the shipped presets (trusted, so whatever
// they use is learned and logged).
#include "PolicyGen.h"

#include "sha512.h"

#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Anim/Keyframes.h"
#include "Anim/Logic.h"
#include "Data/EffectParams.h"
#include "Data/Elements.h"
#include "Doc/ShapeGen.h"
#include "Ui/PropRows.h"

#include <filesystem>
#include <functional>
#include <map>
#include <regex>
#include <set>

namespace fz::upload {
namespace {

struct Spec {
    std::string type;
    std::set<std::string> values;
    std::vector<std::string> prefixes;
    bool hasMin = false, hasMax = false;
    double min = 0, max = 0;
    int maxChars = 0;
    std::string charset;
    std::set<std::string> scopes;
};

const std::set<std::string> kAll = { "parent", "visual", "action", "effect" };

std::set<std::string> ChoiceValues(const std::string& spec) {
    FZ_TRACE();
    std::set<std::string> out;
    for (const std::string& part : Split(spec, ',')) {
        size_t eq = part.find('=');
        if (eq != std::string::npos && eq > 0) out.insert(part.substr(0, eq));
    }
    return out;
}

std::vector<std::string> CatalogueIds(const std::string& name) {
    FZ_TRACE();
    std::vector<std::string> ids;
    std::string text;
    if (!paths::ReadFile(paths::Support(L"Data\\" + Widen(name) + L".txt"), text)) return ids;
    for (std::string line : Split(text, '\n')) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f = Split(line, '|');
        if (f.size() >= 2 && !Trim(f[1]).empty()) ids.push_back(Trim(f[1]));
    }
    return ids;
}

// Which kinds of item a row shows on, from its condition ("level=component;role=text", ...):
// each ";" clause narrows, each "|" alternative widens.
std::set<std::string> ScopesOf(const std::string& when, const std::set<std::string>& visualRoles, const std::set<std::string>& actionRoles) {
    FZ_TRACE();
    std::set<std::string> result = kAll;
    if (when.empty()) return result;
    for (const std::string& clause : Split(when, ';')) {
        std::set<std::string> c;
        bool limits = false;
        for (const std::string& alt : Split(clause, '|')) {
            if (alt == "level=component") { c.insert("visual"); c.insert("action"); limits = true; }
            else if (alt == "level=effect" || alt == "support") { c.insert("effect"); limits = true; }
            else if (alt == "action") { c.insert("action"); limits = true; }
            else if (alt == "container" || alt == "level=ui" || alt == "level=window" || alt == "level=widget" || StartsWith(alt, "frame=")) { c.insert("parent"); limits = true; }
            else if (StartsWith(alt, "role=")) {
                std::string r = alt.substr(5);
                if (visualRoles.count(r)) c.insert("visual");
                if (actionRoles.count(r)) c.insert("action");
                limits = true;
            } else {
                c = kAll;   // prop:..., !level=..., anything else: no limit from this clause
                limits = false;
                break;
            }
        }
        if (!limits) continue;
        std::set<std::string> both;
        for (const std::string& s : result) if (c.count(s)) both.insert(s);
        result = both;
    }
    return result;
}

void Merge(std::map<std::string, Spec>& props, const std::string& key, Spec s) {
    FZ_TRACE();
    auto it = props.find(key);
    if (it == props.end()) { props[key] = std::move(s); return; }
    Spec& o = it->second;
    o.scopes.insert(s.scopes.begin(), s.scopes.end());
    o.values.insert(s.values.begin(), s.values.end());
    if (s.hasMin) o.min = o.hasMin ? std::min(o.min, s.min) : s.min, o.hasMin = true;
    if (s.hasMax) o.max = o.hasMax ? std::max(o.max, s.max) : s.max, o.hasMax = true;
}

Spec Num(double lo, double hi, std::set<std::string> scopes) {
    FZ_TRACE();
    Spec s;
    s.type = "number";
    s.hasMin = s.hasMax = true;
    s.min = lo;
    s.max = hi;
    s.scopes = std::move(scopes);
    return s;
}

Spec Of(const std::string& type, std::set<std::string> scopes, std::set<std::string> values = {}) {
    FZ_TRACE();
    Spec s;
    s.type = type;
    s.scopes = std::move(scopes);
    s.values = std::move(values);
    return s;
}

// The custom-code lists, read from the addon's own sandbox.
void Sandbox(const std::string& src, ::fz::Json& code, std::string& log) {
    FZ_TRACE();
    auto block = [&](const std::string& name) {
        std::smatch m;
        std::regex re("local\\s+" + name + "\\s*=\\s*\\{([\\s\\S]*?)\\n\\}");
        return std::regex_search(src, m, re) ? m[1].str() : std::string();
    };
    auto all = [](const std::string& text, const std::string& pattern) {
        std::set<std::string> out;
        std::regex re(pattern);
        for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it) out.insert((*it)[1].str());
        return out;
    };
    std::set<std::string> safe = all(block("SAFE_GLOBALS"), "\"([A-Za-z_][A-Za-z0-9_]*)\"");
    for (const std::string& e : all(src, "\\benv\\.([A-Za-z_][A-Za-z0-9_]*)\\s*(?:,|=)")) if (e != "_ENV") safe.insert(e);
    for (const std::string& e : all(src, "\\benv\\.[A-Za-z_]+\\s*,\\s*env\\.([A-Za-z_][A-Za-z0-9_]*)\\s*=")) safe.insert(e);
    std::set<std::string> names = all(block("BLOCKED_NAMES"), "([A-Za-z_][A-Za-z0-9_]*)\\s*=\\s*true");
    for (const char* n : { "collectgarbage", "newproxy", "gcinfo", "coroutine", "module", "package", "loadfile", "getmetatable", "rawequal", "rawlen", "setfenv", "getfenv" }) names.insert(n);
    std::set<std::string> fields = all(block("BLOCKED_METHODS"), "([A-Za-z_][A-Za-z0-9_]*)\\s*=\\s*true");
    for (const char* n : { "dump", "loadstring", "RunScript", "SetBinding", "Click" }) fields.insert(n);
    std::set<std::string> texts = { "\\\\", "file:", "javascript:" };
    std::smatch bt;
    if (std::regex_search(src, bt, std::regex("BLOCKED_TEXT\\s*=\\s*\\{([^}]*)\\}"))) {
        for (std::string t : all(bt[1].str(), "\"((?:[^\"\\\\]|\\\\.)*)\"")) {   // Lua patterns -> plain lower-case text
            for (size_t p; (p = t.find("\\\\")) != std::string::npos;) t.replace(p, 2, "\\");
            for (size_t p; (p = t.find("%.")) != std::string::npos;) t.replace(p, 2, ".");
            for (size_t p; (p = t.find("[cC]")) != std::string::npos;) t.replace(p, 4, "c");
            texts.insert(ToLower(t));
        }
    }
    if (safe.size() < 20 || names.size() < 10 || fields.size() < 5 || texts.size() < 6) log += "sandbox lists look short: is Sandbox.lua there?\n";
    auto arr = [](const std::set<std::string>& s) { ::fz::Json a = ::fz::Json::Array(); for (const auto& v : s) a.Push(v); return a; };
    code.Set("sandbox_globals", arr(safe));
    code.Set("denied_names", arr(names));
    code.Set("denied_fields", arr(fields));
    code.Set("denied_field_substrings", arr({ "Attribute", "Secure" }));
    code.Set("denied_text", arr(texts));
    code.Set("denied_string_escapes", "HhTtKkAa");
}

::fz::Json SpecJson(const Spec& s) {
    FZ_TRACE();
    ::fz::Json j = ::fz::Json::Object();
    j.Set("type", s.type);
    if (!s.values.empty()) { ::fz::Json a = ::fz::Json::Array(); for (const auto& v : s.values) a.Push(v); j.Set("values", a); }
    if (!s.prefixes.empty()) { ::fz::Json a = ::fz::Json::Array(); for (const auto& v : s.prefixes) a.Push(v); j.Set("prefixes", a); }
    if (s.hasMin) j.Set("min", s.min);
    if (s.hasMax) j.Set("max", s.max);
    if (s.maxChars) j.Set("max_chars", s.maxChars);
    if (!s.charset.empty()) j.Set("charset", s.charset);
    if (!s.scopes.empty()) { ::fz::Json a = ::fz::Json::Array(); for (const auto& v : s.scopes) a.Push(v); j.Set("scopes", a); }
    return j;
}

::fz::Json Strs(const std::vector<std::string>& v) {
    FZ_TRACE();
    ::fz::Json a = ::fz::Json::Array();
    for (const auto& s : v) a.Push(s);
    return a;
}

}  // namespace

bool BuildPolicy(std::string& out, std::string& log) {
    FZ_TRACE();
    std::set<std::string> visualRoles = ChoiceValues(VisualRoles()), actionRoles = ChoiceValues(ActionRoles());
    visualRoles.insert("blank");   // (chosen as its Kind)
    std::map<std::string, Spec> props;
    const std::set<std::string> comp = { "visual", "action" }, shapes = { "visual", "action", "effect" };

    // 1. The property rows of the right panel.
    for (const PropRow& r : PropertyRows()) {
        std::string key = r.key ? r.key : "";
        if (key.empty() || key[0] == '@' || r.kind == RowKind::Heading || r.kind == RowKind::Special) continue;
        Spec s;
        s.scopes = ScopesOf(r.when ? r.when : "", visualRoles, actionRoles);
        std::string spec = r.spec ? r.spec : "";
        switch (r.kind) {
        case RowKind::Check: s.type = "bool"; break;
        case RowKind::Number: {
            std::vector<std::string> f = Split(spec, ';');
            s = Num(f.size() > 0 ? ParseNumber(f[0], 0) : 0, f.size() > 1 ? ParseNumber(f[1], 0) : 0, s.scopes);
            break;
        }
        case RowKind::Choice: s.type = "enum"; s.values = ChoiceValues(spec); break;
        case RowKind::Catalog:
            if (spec == "settings_sections") s.type = "catalog_list";
            else s.type = "enum";
            for (const std::string& id : CatalogueIds(spec)) s.values.insert(id);
            break;
        case RowKind::Text: s.type = "string"; s.maxChars = 1024; break;
        case RowKind::MultiText: s.type = "template"; s.maxChars = 4096; break;
        case RowKind::Code: s.type = "code"; break;
        case RowKind::Color: s.type = "color"; break;
        default: continue;
        }
        Merge(props, key, s);
    }

    // 2. What the rows can't say: special rows, shape and animation keys, and list formats.
    props["settings.controls"].type = "idlist";
    props["settings.controls"].maxChars = 0;
    props["style.corners"].type = "margin";
    props["style.corners"].maxChars = 0;
    props["control.choices"].type = "options";
    props["control.choices"].maxChars = 4096;
    props["unit"].type = "enum_prefixed";
    props["unit"].prefixes = { "arena", "boss", "party", "raid" };
    std::set<std::string> roles = visualRoles;
    roles.insert(actionRoles.begin(), actionRoles.end());
    Merge(props, "role", Of("enum", comp, roles));
    std::set<std::string> kinds = { "wave", "hexagon" };   // (hexagon: *gon before it had a number of sides)
    for (const auto& k : shapegen::Kinds()) kinds.insert(k.id);
    Merge(props, "shape.kind", Of("enum", shapes, kinds));
    Merge(props, "shape.radius", Num(0, 4000, shapes));
    Merge(props, "shape.points", Num(3, 100, shapes));
    Merge(props, "shape.inner", Num(0.05, 0.95, shapes));
    Merge(props, "shape.thickness", Num(0.05, 0.95, shapes));
    Merge(props, "shape.sweep", Num(1, 360, shapes));
    Merge(props, "shape.slant", Num(0, 0.9, shapes));
    Merge(props, "shape.sides", Num(3, 100, shapes));
    Merge(props, "shape.bend", Num(-200, 200, shapes));
    Merge(props, "shape.filled", Of("bool", shapes));
    Spec size = Of("string", shapes);   // "width,height" before it was made a line
    size.charset = "name";
    size.maxChars = 32;
    Merge(props, "shape.box", size);
    Merge(props, "opacity", Num(0, 100, kAll));
    Merge(props, "xf.scale", Num(0, 10000, kAll));
    Merge(props, "xf.rotation", Num(-36000, 36000, kAll));
    Merge(props, "xf.anchorx", Num(0, 100, kAll));
    Merge(props, "xf.anchory", Num(0, 100, kAll));
    Spec style = Of("string", shapes);
    style.charset = "name";
    style.maxChars = 64;
    Merge(props, "shape.style", style);
    Merge(props, "wave.amplitude", Num(0, 400, shapes));
    Merge(props, "wave.wavelength", Num(4, 800, shapes));
    Merge(props, "wave.spacing", Num(0, 400, shapes));
    Merge(props, "wave.phase", Num(0, 1, shapes));
    Merge(props, "wave.skew", Num(-2, 2, shapes));
    Merge(props, "wave.seed", Num(0, 999, shapes));
    Merge(props, "anchor.to", Of("idref", { "parent", "visual", "action" }));
    for (const char* k : { "anchor.take.move", "anchor.take.scale", "anchor.take.fade", "anchor.take.turn" }) Merge(props, k, Of("bool", { "parent", "visual", "action" }));
    Merge(props, "group.count", Num(1, 40, { "parent" }));
    Merge(props, "group.column", Num(1, 40, { "parent" }));
    Merge(props, "text.source", Of("token", comp));
    // Addition.md: the mark on Action Text and status icons whose wording or art the Designer supplies
    Merge(props, "supplied", Of("enum", comp, { "designer" }));
    Merge(props, "stretch.lines", Of("stretchlines", comp, { "static", "horizontal", "vertical", "both.exclusive", "both.nonexclusive" }));
    std::set<std::string> fx;
    for (const std::string& k : fxp::Kinds()) {
        fx.insert(k);
        // every Effect's own settings (Data/EffectParams.cpp) and their keyframes
        for (const fxp::Param& q : fxp::For(k)) {
            switch (q.kind) {
            case fxp::Kind::Number: case fxp::Kind::Angle:
                Merge(props, q.key, Num(q.lo, q.hi, { "effect" }));
                Merge(props, "anim." + anim::ChannelOf(q.key), Of("keyframes", { "effect" }));
                break;
            case fxp::Kind::Check: Merge(props, q.key, Of("bool", { "effect" })); break;
            case fxp::Kind::Choice: Merge(props, q.key, Of("enum", { "effect" }, ChoiceValues(q.choices))); break;
            case fxp::Kind::Color: Merge(props, q.key, Of("color", { "effect" })); break;
            case fxp::Kind::Component: case fxp::Kind::Support: Merge(props, q.key, Of("idref", { "effect" })); break;
            case fxp::Kind::Centre: break;   // fx.cx and fx.cy, which are numbers of their own
            }
        }
    }
    Merge(props, "effect.trigger", Of("enum", { "effect" }, { "always", "combat", "casting", "target", "levelup", "lowhealth", "low", "full", "change", "proc" }));   // before anim.trigger
    Merge(props, "anim.points", Of("pointkeys", comp));
    {   // a UI's layouts, and each Widget's place in them ("layout.at.<number>", one rule for all)
        Spec names = Of("string", { "parent" }), id = names, place = names;
        names.maxChars = 1024; id.maxChars = 8; place.maxChars = 96;
        Merge(props, "layouts", names);
        Merge(props, "layout.active", id);
        Merge(props, "layout.at.*", place);
    }
    for (const std::string& e : Split(elements::EffectLibrary(), ',')) {
        std::vector<std::string> kv = Split(e, '|');
        if (kv.size() == 2) fx.insert(kv[1]);
    }
    Merge(props, "effect.kind", Of("enum", { "effect" }, fx));
    Merge(props, "anim.mode", Of("enum", kAll, { "once", "loop", "continuous", "endless" }));
    {
        std::set<std::string> words;
        for (const char* list : { logic::Statements(true), logic::Statements(false), logic::Whoms(), logic::Triggers(), logic::Durations() })
            for (const std::string& w : ChoiceValues(list)) words.insert(w);
        Merge(props, "anim.logic", Of("logic", kAll, words));
    }
    Merge(props, "anim.start", Num(0, 86400000, kAll));
    Merge(props, "anim.end", Num(0, 86400000, kAll));
    for (const char* ch : { "x", "y", "scale", "rotation", "opacity", "anchorx", "anchory", "amount", "speed" })
        Merge(props, std::string("anim.") + ch, Of("keyframes", kAll));

    std::vector<std::string> frameTypes = CatalogueIds("frame_types");
    std::set<std::string> frameSet(frameTypes.begin(), frameTypes.end());
    std::vector<std::string> tokenList = CatalogueIds("text_sources");
    std::set<std::string> tokens(tokenList.begin(), tokenList.end());

    // 3. Learn from the shipped presets (trusted): keys, kinds, values, tokens and frame types they use.
    size_t files = 0;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(paths::Support(L"Presets"), ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (it->path().extension() != L".fpf") continue;
        std::string text;
        ::fz::Json doc;
        if (!paths::ReadFile(it->path().wstring(), text) || !::fz::Json::Parse(text, doc)) { log += "unreadable preset " + Narrow(it->path().wstring()) + "\n"; continue; }
        ++files;
        std::string from = Narrow(it->path().filename().wstring());
        std::function<void(const ::fz::Json&)> walk = [&](const ::fz::Json& n) {
            std::string level = n.Get("level").Str();
            std::string scope = level == "component" ? (n.Get("kind").Str() == "action" ? "action" : "visual") : level == "effect" ? "effect" : "parent";
            std::string ft = n.Get("frameType").Str();
            if (!ft.empty() && !frameSet.count(ft)) { frameSet.insert(ft); log += "learned frame type " + ft + " from " + from + "\n"; }
            for (const auto& kv : n.Get("props").Members()) {
                const std::string k = kv.first.rfind("layout.at.", 0) == 0 ? "layout.at.*" : kv.first;
                std::string v = kv.second.Str();
                auto p = props.find(k);
                if (p == props.end()) {
                    Spec s = Of("string", { scope });
                    s.maxChars = 256;
                    props[k] = s;
                    log += "learned key " + k + " (no row or hand rule) from " + from + "\n";
                    continue;
                }
                Spec& s = p->second;
                if (!s.scopes.count(scope)) { s.scopes.insert(scope); log += "learned scope " + scope + " for " + k + "\n"; }
                if (v.empty()) continue;
                if (s.type == "enum" && !s.values.count(v)) { s.values.insert(v); log += "learned value " + v + " for " + k + "\n"; }
                if (s.type == "number") {
                    double d = ParseNumber(v, 0);
                    if (s.hasMin && d < s.min) { s.min = d; log += "learned minimum " + v + " for " + k + "\n"; }
                    if (s.hasMax && d > s.max) { s.max = d; log += "learned maximum " + v + " for " + k + "\n"; }
                }
                if (s.type == "token" && !tokens.count(v)) { tokens.insert(v); log += "learned text source " + v + "\n"; }
                if (s.type == "template") {
                    for (size_t i = v.find('{'); i != std::string::npos; i = v.find('{', i + 1)) {
                        size_t e = v.find('}', i);
                        if (e == std::string::npos) break;
                        std::string t = v.substr(i + 1, e - i - 1);
                        if (!tokens.count(t)) { tokens.insert(t); log += "learned text source {" + t + "} from " + from + "\n"; }
                    }
                }
            }
            for (const auto& c : n.Get("children").Items()) walk(c);
        };
        for (const auto& n : doc.Get("tree").Items()) walk(n);
    }
    if (files < 100) log += "only " + std::to_string(files) + " presets found: run --make-presets and build first\n";

    // 4. The policy file.
    ::fz::Json j = ::fz::Json::Object();
    j.Set("schema", 1);
    j.Set("policy_version", "");
    j.Set("comment", "Generated by \"Formalize Designer.exe\" --make-policy from the property rows, the data catalogues, "
                     "the addon's Sandbox.lua and the shipped presets. Don't edit by hand: change the Designer and run it again.");
    ::fz::Json format = ::fz::Json::Object();
    format.Set("magic", "Formalize Project File");
    ::fz::Json versions = ::fz::Json::Array();
    versions.Push(1);
    format.Set("versions", versions);
    ::fz::Json pts = ::fz::Json::Array();
    for (int i = 0; i <= 4; ++i) pts.Push(i);
    format.Set("point_types", pts);
    format.Set("levels", Strs({ "ui", "window", "widget", "component", "effect" }));
    format.Set("line_caps", Strs({ "rounded", "flat", "squared", "pointed" }));
    format.Set("gradient_types", Strs({ "linear", "radial" }));
    j.Set("format", format);
    ::fz::Json lim = ::fz::Json::Object();
    const std::pair<const char*, double> limits[] = {
        { "max_upload_bytes", 8 * 1024 * 1024 }, { "max_doc_bytes", 4 * 1024 * 1024 }, { "max_objects", 20000 },
        { "max_points_per_object", 4096 }, { "max_total_points", 400000 }, { "max_gradient_stops", 64 },
        { "max_coordinate", 1000000 }, { "max_stroke_width", 1000 }, { "max_tree_items", 5000 }, { "max_parent_depth", 12 },
        { "max_props_per_item", 64 }, { "max_doc_props", 32 }, { "max_name_chars", 128 }, { "max_key_chars", 64 },
        { "max_value_chars", 1024 }, { "max_total_string_chars", 4000000 }, { "max_text_tokens", 32 } };
    for (const auto& l : limits) lim.Set(l.first, l.second);
    j.Set("limits", lim);
    j.Set("frame_types", Strs(std::vector<std::string>(frameSet.begin(), frameSet.end())));
    j.Set("unknown_props", "reject");
    ::fz::Json pj = ::fz::Json::Object();
    for (const auto& kv : props) pj.Set(kv.first, SpecJson(kv.second));
    j.Set("props", pj);
    std::map<std::string, Spec> docProps;
    docProps["screen.res"] = Of("enum", {}, { "480", "720", "1080", "1440", "1920", "2160", "2560", "4320", "8640" });
    docProps["screen.aspect"] = Of("aspect", {});
    Spec side = Of("integer", {});
    side.hasMin = side.hasMax = true;
    side.min = 16;
    side.max = 65536;
    docProps["screen.width"] = side;
    docProps["screen.height"] = side;
    ::fz::Json dj = ::fz::Json::Object();
    for (const auto& kv : docProps) dj.Set(kv.first, SpecJson(kv.second));
    j.Set("doc_props", dj);
    j.Set("text_tokens", Strs(std::vector<std::string>(tokens.begin(), tokens.end())));
    j.Set("unknown_text_tokens", "reject");
    ::fz::Json strings = ::fz::Json::Object();
    strings.Set("forbid_wow_escapes", "cCrRtTHhKkAagGnN1234");
    strings.Set("forbid_bidi_controls", true);
    j.Set("strings", strings);
    ::fz::Json code = ::fz::Json::Object();
    code.Set("allowed", true);
    const std::pair<const char*, int> codeLimits[] = {
        { "max_bytes", 16384 }, { "max_total_bytes", 65536 }, { "max_layers_with_code", 16 }, { "max_lines", 600 },
        { "max_line_chars", 400 }, { "max_string_literal_bytes", 4096 }, { "max_long_bracket_level", 4 },
        { "max_nesting", 48 }, { "max_tokens", 12000 } };
    for (const auto& l : codeLimits) code.Set(l.first, l.second);
    code.Set("reject_endless_loops", true);
    std::string sandbox;
    if (!paths::ReadFile(paths::Support(L"Addon\\Formalize_Addon\\Sandbox.lua"), sandbox)) { log += "Support Files\\Addon\\Formalize_Addon\\Sandbox.lua is missing\n"; return false; }
    Sandbox(sandbox, code, log);
    j.Set("custom_code", code);
    ::fz::Json pack = ::fz::Json::Object();
    pack.Set("max_depth", 1);
    pack.Set("max_entries", 16);
    pack.Set("max_entry_bytes", 4 * 1024 * 1024);
    pack.Set("max_total_bytes", 7 * 1024 * 1024);
    pack.Set("max_ratio", 100);
    pack.Set("max_name_chars", 64);
    pack.Set("max_comment_bytes", 0);
    pack.Set("required", Strs({ "design.fpf" }));
    ::fz::Json entries = ::fz::Json::Array();
    auto entry = [&](const char* by, const char* name, const char* type, int max) {
        ::fz::Json e = ::fz::Json::Object();
        e.Set(by, name);
        e.Set("type", type);
        if (max) e.Set("max", max);
        entries.Push(e);
    };
    entry("name", "design.fpf", "fpf", 0);
    entry("name", "thumbnail.png", "png", 0);
    entry("name", "info.txt", "info", 0);
    entry("suffix", ".fpf", "fpf", 8);
    entry("suffix", ".fapi", "lua", 4);   // addon plugins: Lua, scanned like Custom Code
    pack.Set("entries", entries);
    j.Set("pack", pack);
    ::fz::Json png = ::fz::Json::Object();
    png.Set("max_width", 2048);
    png.Set("max_height", 2048);
    png.Set("keep_chunks", Strs({ "IDAT", "IEND", "IHDR", "PLTE", "tRNS" }));
    png.Set("max_chunks", 4096);
    j.Set("png", png);
    ::fz::Json info = ::fz::Json::Object();
    info.Set("keys", Strs({ "Name", "Format", "Section", "Version", "Created", "Updated", "Date", "Author", "AuthorId", "Description", "Parents", "Packs", "Contains" }));
    info.Set("max_bytes", 16384);
    info.Set("max_value_chars", 4096);
    j.Set("info", info);

    std::string body = j.Dump(true);
    std::string hash = Sha512Hex(std::vector<uint8_t>(body.begin(), body.end()));
    j.Set("policy_version", "p1-" + hash.substr(0, 16));
    out = j.Dump(true) + "\n";
    log += "policy " + j.Get("policy_version").Str() + ": " + std::to_string(props.size()) + " properties, " + std::to_string(frameSet.size()) +
           " frame types, " + std::to_string(tokens.size()) + " text sources, learned from " + std::to_string(files) + " presets\n";
    return true;
}

std::string AddonPolicyLua(const std::string& text) {
    FZ_TRACE();
    ::fz::Json j;
    if (!::fz::Json::Parse(text, j) || !j.Get("custom_code").IsObject()) return "";
    auto lua = [](const std::string& v) {
        std::string o = "\"";
        for (unsigned char c : v) {
            if (c == '\\' || c == '"') { o += '\\'; o += (char)c; }
            else if (c < 32 || c > 126) { char b[8]; snprintf(b, sizeof b, "\\%03u", c); o += b; }
            else o += (char)c;
        }
        return o + "\"";
    };
    auto list = [&](const char* k) {
        std::string o = "{";
        int n = 0;
        for (auto& v : j.Get("custom_code").Get(k).Items()) {
            if (!v.IsString()) continue;
            o += (n++ % 6 == 0 ? "\r\n        " : " ") + lua(v.Str()) + ",";
        }
        return o + "\r\n    }";
    };
    std::string out = "-- Formalize: the shared scan policy's rules for custom code (upload_policy.json, written by\r\n"
                      "-- the Designer when it installs the addon). The sandbox blocks these on top of its own list,\r\n"
                      "-- so the addon, the Designer and the store gate judge code the same way.\r\n"
                      "Formalize.Policy = {\r\n    version = " + lua(j.Get("policy_version").Str()) + ",\r\n";
    out += "    denied_names = " + list("denied_names") + ",\r\n";
    out += "    denied_fields = " + list("denied_fields") + ",\r\n";
    out += "    denied_field_substrings = " + list("denied_field_substrings") + ",\r\n";
    out += "    denied_text = " + list("denied_text") + ",\r\n";
    out += "    denied_string_escapes = " + lua(j.Get("custom_code").Get("denied_string_escapes").Str()) + ",\r\n}\r\n";
    return out;
}

int MakePolicy(const std::wstring& outPath, std::string& log) {
    FZ_TRACE();
    std::string text;
    if (!BuildPolicy(text, log)) return 2;
    paths::EnsureDir(paths::Parent(outPath));
    if (!paths::WriteFileAtomic(outPath, text)) { log += "could not write " + Narrow(outPath) + "\n"; return 2; }
    log += "wrote " + Narrow(outPath) + "\n";
    return 0;
}

}  // namespace fz::upload
