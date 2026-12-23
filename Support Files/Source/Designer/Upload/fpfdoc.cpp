// .fpf checks and canonical rebuild (see fpfdoc.h).
#include "fpfdoc.h"

#include "json.h"
#include "luascan.h"

#include "Core/Json.h"
#include "Core/Trace.h"
#include "Doc/Document.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>

namespace fz::upload {
namespace {

bool AllDigits(const std::string& s, size_t maxLen) {
    if (s.empty() || s.size() > maxLen) return false;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

// A plain decimal: optional minus, digits, optional fraction.
bool PlainNumber(const std::string& v) {
    size_t i = !v.empty() && v[0] == '-' ? 1 : 0, digits = 0, frac = 0;
    while (i < v.size() && v[i] >= '0' && v[i] <= '9') { ++i; ++digits; }
    if (i < v.size() && v[i] == '.') {
        ++i;
        while (i < v.size() && v[i] >= '0' && v[i] <= '9') { ++i; ++frac; }
        if (frac == 0) return false;
    }
    return i == v.size() && digits > 0 && digits <= 9 && frac <= 9;
}

std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t b = 0;
    for (;;) {
        size_t e = s.find(sep, b);
        out.push_back(s.substr(b, e == std::string::npos ? std::string::npos : e - b));
        if (e == std::string::npos) break;
        b = e + 1;
    }
    return out;
}

// Digits only, from `at` to `end`, one to four of them.
bool FewDigits(const std::string& s, size_t at, size_t end) {
    if (end > s.size() || end <= at || end - at > 4) return false;
    for (size_t i = at; i < end; ++i) if (s[i] < '0' || s[i] > '9') return false;
    return true;
}
// "layout.at.<number>" (a Widget's place in that layout) has one rule for every number.
std::string RuleKey(const std::string& key) {
    return key.compare(0, 10, "layout.at.") == 0 && FewDigits(key, 10, key.size()) ? "layout.at.*" : key;
}
// The lists name the party's members only: raid members have the same sources.
std::string ListedSource(const std::string& id) {
    const size_t dot = id.find('.', 7);
    return id.compare(0, 7, "uf.raid") == 0 && dot != std::string::npos && FewDigits(id, 7, dot) ? "uf.party1" + id.substr(dot) : id;
}

// Decodes UTF-8 (already checked by the JSON reader) into code points.
std::vector<uint32_t> CodePoints(const std::string& s) {
    std::vector<uint32_t> cps;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp;
        size_t len;
        if (c < 0x80) { cp = c; len = 1; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; len = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; len = 3; }
        else { cp = c & 0x07; len = 4; }
        for (size_t k = 1; k < len && i + k < s.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        cps.push_back(cp);
        i += len;
    }
    return cps;
}

// What each level may hold (Doc/Node.cpp CanHold); the roots may be a UI, a Window, a Widget or (an Element) a Component.
bool Holds(const std::string& holder, const std::string& child) {
    if (holder.empty()) return child == "ui" || child == "window" || child == "widget" || child == "component";   // an Element may be one Component
    if (holder == "ui") return child == "window" || child == "widget";
    if (holder == "window") return child == "widget" || child == "window";
    if (holder == "widget") return child == "component";
    if (holder == "component") return child == "effect";
    return false;
}

class Checker {
public:
    Checker(const Policy& p, Report& r) : p_(p), r_(r) {}

    void Document(const Json& j) {
        if (j.type != Json::Object) { r_.Add("FPF_STRUCTURE", Severity::Format, "the file is not a JSON object"); return; }
        Keys(j, { "format", "version", "screen", "props", "tree" }, "the file");
        const Json* f = j.Get("format");
        if (!f || f->type != Json::String || f->str != p_.magic) {
            r_.Add("FPF_MAGIC", Severity::Format, "not a Formalize Project File");
            return;
        }
        const Json* v = j.Get("version");
        if (!v || v->type != Json::Number || v->num != std::floor(v->num) || !p_.versions.count(static_cast<uint32_t>(v->num))) {
            r_.Add("FPF_VERSION", Severity::Format, "a file version this Designer doesn't read");
            return;
        }
        if (const Json* s = j.Get("screen")) {
            if (s->type != Json::Object) r_.Add("FPF_STRUCTURE", Severity::Format, "screen is not an object");
            else {
                Keys(*s, { "res", "aspect", "width", "height" }, "screen");
                for (const auto& kv : s->obj) {
                    std::string text = kv.second.type == Json::String ? kv.second.str
                                     : kv.second.type == Json::Number ? NumberText(kv.second.num) : std::string("\x01");
                    DocProp("screen." + kv.first, text);
                }
            }
        }
        if (const Json* pr = j.Get("props")) {
            if (pr->type != Json::Object) r_.Add("FPF_STRUCTURE", Severity::Format, "props is not an object");
            else {
                if (pr->obj.size() > p_.limits.maxDocProps) r_.Add("FPF_LIMIT", Severity::Policy, "too many document properties");
                for (const auto& kv : pr->obj) {
                    if (r_.Full()) break;
                    if (kv.second.type != Json::String) { r_.Add("FPF_PROP_VALUE", Severity::Format, "a property that isn't text", "document property " + Quote(kv.first)); continue; }
                    DocProp(kv.first, kv.second.str);
                }
            }
        }
        const Json* tree = j.Get("tree");
        if (!tree || tree->type != Json::Array) { r_.Add("FPF_STRUCTURE", Severity::Format, "no tree"); return; }
        // A ready-made effect (VFX) is a file of nothing but Effects; next to anything else they can't sit at the top.
        onlyEffects_ = !tree->arr.empty();
        for (const Json& n : tree->arr) {
            const Json* lv = n.type == Json::Object ? n.Get("level") : nullptr;
            onlyEffects_ &= lv && lv->type == Json::String && lv->str == "effect";
        }
        for (size_t i = 0; i < tree->arr.size() && !r_.Full(); ++i) Node(tree->arr[i], "", 1, "tree item " + std::to_string(i));
        if (codeLayers_ > p_.code.maxLayersWithCode)
            r_.Add("CODE_TOO_LONG", Severity::Policy, std::to_string(codeLayers_) + " Components with custom code (most " + std::to_string(p_.code.maxLayersWithCode) + ")");
        if (codeBytes_ > p_.code.maxTotalBytes)
            r_.Add("CODE_TOO_LONG", Severity::Policy, std::to_string(codeBytes_) + " bytes of custom code in total");
        if (totalPoints_ > p_.limits.maxTotalPoints) r_.Add("FPF_LIMIT", Severity::Policy, "too many points in total");
        if (totalChars_ > p_.limits.maxTotalStringChars) r_.Add("FPF_LIMIT", Severity::Policy, "too much text in total");
    }

    uint64_t Nodes() const { return nodes_; }
    uint64_t RootComponents() const { return rootComponents_; }
    bool OnlyEffects() const { return onlyEffects_; }

private:
    static std::string NumberText(double d) {
        if (!std::isfinite(d)) return "\x01";
        if (d == std::floor(d) && std::fabs(d) < 1e15) return std::to_string(static_cast<long long>(d));
        char b[64];
        std::snprintf(b, sizeof b, "%.9g", d);
        return b;
    }

    // Only these keys; anything else is refused (the Designer would keep it and write it out again).
    void Keys(const Json& o, std::initializer_list<const char*> allowed, const std::string& where) {
        for (const auto& kv : o.obj) {
            bool ok = false;
            for (const char* a : allowed) ok |= kv.first == a;
            if (!ok) r_.Add("FPF_KEY_UNKNOWN", Severity::Policy, "an unknown key \"" + Quote(kv.first) + "\"", where);
        }
    }

    void DocProp(const std::string& key, const std::string& value) {
        std::string where = "document property " + Quote(key);
        auto it = p_.docProps.find(key);
        if (it == p_.docProps.end()) { r_.Add("FPF_PROP_UNKNOWN", Severity::Policy, "unknown document property", where); return; }
        Value(it->second, key, value, where);
    }

    bool Num(const Json* v, double lo, double hi) { return v && v->type == Json::Number && std::isfinite(v->num) && v->num >= lo && v->num <= hi; }
    bool Vec(const Json* v) {
        const double m = p_.limits.maxCoordinate;
        return v && v->type == Json::Array && v->arr.size() == 2 && Num(&v->arr[0], -m, m) && Num(&v->arr[1], -m, m);
    }
    bool Bool(const Json* v) { return v && v->type == Json::Bool; }
    bool Colour(const Json* v) {
        if (!v || v->type != Json::String || (v->str.size() != 7 && v->str.size() != 9) || v->str[0] != '#') return false;
        for (size_t i = 1; i < v->str.size(); ++i) if (!std::isxdigit(static_cast<unsigned char>(v->str[i]))) return false;
        return true;
    }

    void Node(const Json& n, const std::string& holder, uint64_t depth, const std::string& where) {
        if (++nodes_ > p_.limits.maxTreeItems) {
            if (nodes_ == p_.limits.maxTreeItems + 1) r_.Add("FPF_LIMIT", Severity::Policy, "more than " + std::to_string(p_.limits.maxTreeItems) + " items");
            return;
        }
        if (n.type != Json::Object) { r_.Add("FPF_STRUCTURE", Severity::Format, "a tree item that isn't an object", where); return; }
        Keys(n, { "id", "level", "kind", "name", "visible", "stack", "lastUsed", "frameType", "props", "shape", "children" }, where);
        const Json* id = n.Get("id");
        bool idOk = id && id->type == Json::String && !id->str.empty() && id->str.size() <= 32;
        for (char c : idOk ? id->str : std::string()) idOk &= std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-';
        if (!idOk) r_.Add("FPF_ID", Severity::Format, "a missing or odd ID", where);
        else if (!ids_.insert(id->str).second) r_.Add("FPF_ID", Severity::Format, "an ID used twice", where);
        const Json* lv = n.Get("level");
        std::string level = lv && lv->type == Json::String ? lv->str : "";
        if (!p_.levels.count(level)) { r_.Add("FPF_LEVEL", Severity::Policy, "unknown level \"" + Quote(level) + "\"", where); return; }
        if (!Holds(holder, level) && !(holder.empty() && level == "effect" && onlyEffects_)) { r_.Add("FPF_TREE", Severity::Format, "a " + level + " can't sit " + (holder.empty() ? std::string("at the top") : "in a " + holder), where); return; }
        if (holder.empty() && level == "component") ++rootComponents_;
        if (depth > p_.limits.maxParentDepth) { r_.Add("FPF_TREE_DEPTH", Severity::Policy, "nested deeper than " + std::to_string(p_.limits.maxParentDepth), where); return; }
        const Json* kind = n.Get("kind");
        std::string k = kind && kind->type == Json::String ? kind->str : "";
        unsigned scope = kScopeParent;
        if (level == "component") {
            if (k != "visual" && k != "action") r_.Add("FPF_KIND", Severity::Policy, "a Component is visual or action", where);
            scope = k == "action" ? kScopeAction : kScopeVisual;
        } else if (level == "effect") {
            if (k != "effect" && k != "support") r_.Add("FPF_KIND", Severity::Policy, "an Effect is an effect or a support effect", where);
            scope = kScopeEffect;
        } else if (kind) {
            r_.Add("FPF_KIND", Severity::Policy, "only Components and Effects have a kind", where);
        }
        const Json* name = n.Get("name");
        if (!name || name->type != Json::String) r_.Add("FPF_STRUCTURE", Severity::Format, "no name", where);
        else { totalChars_ += name->str.size(); CheckTextRules(name->str, p_.limits.maxNameChars, p_, r_, where + " name"); }
        if (const Json* v = n.Get("visible"); v && !Bool(v)) r_.Add("FPF_STRUCTURE", Severity::Format, "visible is not true or false", where);
        if (const Json* v = n.Get("stack"); v && !(Num(v, 0, 1000) && v->num == std::floor(v->num))) r_.Add("FPF_NUMBER", Severity::Policy, "stack level out of range", where);
        if (const Json* v = n.Get("lastUsed"); v && !Num(v, 0, 1e15)) r_.Add("FPF_NUMBER", Severity::Policy, "lastUsed out of range", where);
        if (const Json* ft = n.Get("frameType")) {
            if (ft->type != Json::String) r_.Add("FPF_STRUCTURE", Severity::Format, "frameType is not text", where);
            else if (scope != kScopeParent && !ft->str.empty()) r_.Add("FPF_TYPE_UNKNOWN", Severity::Policy, "only UIs, Windows and Widgets have a frame type", where);
            else if (!ft->str.empty() && !p_.parentTypes.count(ft->str)) r_.Add("FPF_TYPE_UNKNOWN", Severity::Policy, "unknown frame type \"" + Quote(ft->str) + "\"", where);
        }
        if (const Json* pr = n.Get("props")) {
            if (pr->type != Json::Object) r_.Add("FPF_STRUCTURE", Severity::Format, "props is not an object", where);
            else {
                if (pr->obj.size() > p_.limits.maxPropsPerItem) r_.Add("FPF_LIMIT", Severity::Policy, "too many properties", where);
                for (const auto& kv : pr->obj) {
                    if (r_.Full()) break;
                    std::string w = where + " prop " + Quote(kv.first);
                    if (kv.first.size() > p_.limits.maxKeyChars) { r_.Add("FPF_PROP_UNKNOWN", Severity::Policy, "a property name that long", w); continue; }
                    if (kv.second.type != Json::String) { r_.Add("FPF_PROP_VALUE", Severity::Format, "a property that isn't text", w); continue; }
                    totalChars_ += kv.second.str.size();
                    auto spec = p_.props.find(RuleKey(kv.first));
                    if (spec == p_.props.end()) {
                        if (p_.rejectUnknownProps) r_.Add("FPF_PROP_UNKNOWN", Severity::Policy, "unknown property", w);
                        continue;
                    }
                    if (spec->second.scopes && !(spec->second.scopes & scope)) { r_.Add("FPF_PROP_SCOPE", Severity::Policy, "property not allowed on this kind of item", w); continue; }
                    Value(spec->second, kv.first, kv.second.str, w);
                }
            }
        }
        if (const Json* sh = n.Get("shape")) {
            if (level != "component" && level != "effect") r_.Add("FPF_STRUCTURE", Severity::Format, "only Components and Effects have a shape", where);
            else Shape(*sh, where + " shape");
        }
        if (const Json* ch = n.Get("children")) {
            if (ch->type != Json::Array) { r_.Add("FPF_STRUCTURE", Severity::Format, "children is not a list", where); return; }
            for (size_t i = 0; i < ch->arr.size() && !r_.Full(); ++i) Node(ch->arr[i], level, depth + 1, where + "/" + std::to_string(i));
        }
    }

    void Shape(const Json& s, const std::string& where) {
        if (s.type != Json::Object) { r_.Add("FPF_STRUCTURE", Severity::Format, "the shape is not an object", where); return; }
        Keys(s, { "points", "closed", "fillOn", "fill", "gradient", "strokeOn", "stroke", "strokeWidth", "cap", "barPath" }, where);
        const Json* pts = s.Get("points");
        if (!pts || pts->type != Json::Array) { r_.Add("FPF_STRUCTURE", Severity::Format, "a shape without points", where); return; }
        if (pts->arr.size() > p_.limits.maxPointsPerObject) { r_.Add("FPF_LIMIT", Severity::Policy, "too many points", where); return; }
        totalPoints_ += pts->arr.size();
        for (const Json& p : pts->arr) {
            if (p.type != Json::Object) { r_.Add("FPF_STRUCTURE", Severity::Format, "a point that isn't an object", where); return; }
            Keys(p, { "p", "in", "out", "type", "id" }, where + " point");
            bool ok = Vec(p.Get("p"));
            if (const Json* v = p.Get("in")) ok &= Vec(v);
            if (const Json* v = p.Get("out")) ok &= Vec(v);
            if (const Json* v = p.Get("id")) ok &= Num(v, 1, 1000000) && v->num == std::floor(v->num);
            if (const Json* v = p.Get("type")) ok &= Num(v, 0, 1000) && p_.pointTypes.count(static_cast<uint32_t>(v->num)) && v->num == std::floor(v->num);
            if (!ok) { r_.Add("FPF_NUMBER", Severity::Policy, "a point out of range or of an unknown type", where); return; }
        }
        for (const char* b : { "closed", "fillOn", "strokeOn" })
            if (const Json* v = s.Get(b); v && !Bool(v)) r_.Add("FPF_STRUCTURE", Severity::Format, std::string(b) + " is not true or false", where);
        for (const char* c : { "fill", "stroke" })
            if (const Json* v = s.Get(c); v && !Colour(v)) r_.Add("FPF_COLOUR", Severity::Policy, std::string(c) + " is not a #RRGGBB(AA) colour", where);
        if (const Json* v = s.Get("strokeWidth"); v && !Num(v, 0, p_.limits.maxStrokeWidth)) r_.Add("FPF_NUMBER", Severity::Policy, "line width out of range", where);
        if (const Json* v = s.Get("cap"); v && !(v->type == Json::String && p_.lineCaps.count(v->str))) r_.Add("FPF_VALUE", Severity::Policy, "unknown line end", where);
        if (const Json* g = s.Get("gradient")) {
            if (g->type != Json::Object) r_.Add("FPF_STRUCTURE", Severity::Format, "the gradient is not an object", where);
            else {
                Keys(*g, { "type", "from", "to", "stops" }, where + " gradient");
                const Json* t = g->Get("type");
                if (!t || t->type != Json::String || !p_.gradientTypes.count(t->str)) r_.Add("FPF_VALUE", Severity::Policy, "unknown gradient kind", where);
                if (!Vec(g->Get("from")) || !Vec(g->Get("to"))) r_.Add("FPF_NUMBER", Severity::Policy, "gradient ends out of range", where);
                const Json* st = g->Get("stops");
                if (!st || st->type != Json::Array || st->arr.size() > p_.limits.maxGradientStops) r_.Add("FPF_LIMIT", Severity::Policy, "no or too many gradient stops", where);
                else for (const Json& o : st->arr) {
                    if (o.type == Json::Object) Keys(o, { "offset", "color", "opacity" }, where + " gradient stop");
                    if (o.type != Json::Object || !Num(o.Get("offset"), 0, 1) || !Num(o.Get("opacity"), 0, 1) || !Colour(o.Get("color"))) {
                        r_.Add("FPF_NUMBER", Severity::Policy, "a gradient stop out of range", where);
                        break;
                    }
                }
            }
        }
        if (const Json* bp = s.Get("barPath")) {
            bool ok = bp->type == Json::Object;
            if (ok) {
                Keys(*bp, { "start", "end", "line" }, where + " barPath");
                for (const char* e : { "start", "end" }) {
                    const Json* v = bp->Get(e);
                    ok &= v && v->type == Json::Array && v->arr.size() == 2 && Num(&v->arr[0], 0, static_cast<double>(pts->arr.size())) &&
                          v->arr[0].num == std::floor(v->arr[0].num) && Num(&v->arr[1], 0, 1);
                }
                const Json* line = bp->Get("line");
                ok &= line && line->type == Json::Array && line->arr.size() <= p_.limits.maxPointsPerObject;
                if (ok) { totalPoints_ += line->arr.size(); for (const Json& q : line->arr) ok &= Vec(&q); }
            }
            if (!ok) r_.Add("FPF_STRUCTURE", Severity::Format, "a bar path that doesn't fit its shape", where);
        }
    }

    bool Text(const std::string& s, uint64_t maxChars, const std::string& where) { return CheckTextRules(s, maxChars, p_, r_, where); }

    void Bad(const std::string& key, const std::string& value, const std::string& where, const std::string& why) {
        r_.Add("FPF_PROP_VALUE", Severity::Policy, why + " (" + key + " = \"" + Quote(value) + "\")", where);
    }

    // One property value against its spec (the same rules as sUIte's .suiDoc check).
    void Value(const PropSpec& s, const std::string& key, const std::string& v, const std::string& where) {
        if (s.type == "code") {
            if (v.empty()) return;
            ++codeLayers_;
            codeBytes_ += v.size();
            ScanLuaCode(v, p_.code, r_, where);
            return;
        }
        uint64_t max = s.type == "template" || s.type == "options" || s.type == "string" ? s.maxChars : p_.limits.maxValueChars;
        if (s.type == "options") {
            if (v.size() > max) { r_.Add("FPF_STRING_TOO_LONG", Severity::Policy, "choices list too long", where); return; }
            for (const std::string& part : Split(v, '|')) if (!Text(part, max, where)) return;
        } else if (s.type == "template") {
            for (const std::string& line : Split(v, '\n')) if (!Text(line, max, where)) return;   // several lines
        } else if (!Text(v, max, where)) {
            return;
        }
        if (v.empty()) return;   // an empty value means "default" for every property
        const std::string& t = s.type;
        if (t == "enum") {
            if (!s.values.count(v) && !(key == "bar.source" && s.values.count(ListedSource(v)))) Bad(key, v, where, "not one of the allowed values");
        } else if (t == "enum_prefixed") {
            if (s.values.count(v)) return;
            for (const std::string& pre : s.prefixes)
                if (v.size() > pre.size() && v.compare(0, pre.size(), pre) == 0 && v.size() - pre.size() <= 64) return;
            Bad(key, v, where, "not one of the allowed values");
        } else if (t == "number" || t == "integer") {
            size_t i = 0;
            bool neg = v[0] == '-' && t == "number";
            if (neg) ++i;
            size_t digits = 0, frac = 0;
            while (i < v.size() && v[i] >= '0' && v[i] <= '9') { ++i; ++digits; }
            if (t == "number" && i < v.size() && v[i] == '.') {
                ++i;
                while (i < v.size() && v[i] >= '0' && v[i] <= '9') { ++i; ++frac; }
                if (frac == 0) digits = 0;
            }
            if (i != v.size() || digits == 0 || digits > 9 || frac > 9) { Bad(key, v, where, t == "integer" ? "not a whole number" : "not a plain decimal number"); return; }
            double d = std::strtod(v.c_str(), nullptr);
            if ((s.hasMin && d < s.min) || (s.hasMax && d > s.max)) Bad(key, v, where, "out of range");
        } else if (t == "bool") {
            if (v != "0" && v != "1") Bad(key, v, where, "not 0 or 1");
        } else if (t == "color") {
            bool ok = (v.size() == 7 || v.size() == 9) && v[0] == '#';
            for (size_t i = 1; ok && i < v.size(); ++i) ok = std::isxdigit(static_cast<unsigned char>(v[i])) != 0;
            if (!ok) Bad(key, v, where, "not a #RRGGBB colour");
        } else if (t == "string") {
            if (s.charset == "name") {
                for (char c : v) {
                    bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-' ||
                              c == ':' || c == ' ' || c == '&' || c == ',' || c == '/' || c == '(' || c == ')' || c == '+' || c == '\'';
                    if (!ok) { Bad(key, v, where, "has characters a key or name can't have"); return; }
                }
            }
        } else if (t == "token") {
            if (!p_.textTokens.count(ListedSource(v)) && p_.rejectUnknownTokens) r_.Add("FPF_TEXT_TOKEN", Severity::Policy, "unknown text source \"" + Quote(v) + "\"", where);
        } else if (t == "template") {
            uint64_t tokens = 0;
            for (size_t i = 0; i < v.size(); ++i) {
                if (v[i] != '{') continue;
                size_t e = v.find('}', i + 1);
                size_t nested = v.find('{', i + 1);
                if (e == std::string::npos || (nested != std::string::npos && nested < e)) { Bad(key, v, where, "unbalanced { }"); return; }
                std::string tok = v.substr(i + 1, e - i - 1);
                if (++tokens > p_.limits.maxTextTokens) { Bad(key, v, where, "too many {tokens}"); return; }
                if (p_.rejectUnknownTokens && !p_.textTokens.count(ListedSource(tok))) {
                    r_.Add("FPF_TEXT_TOKEN", Severity::Policy, "unknown text source {" + Quote(tok) + "}", where);
                    return;
                }
                i = e;
            }
        } else if (t == "idlist") {
            std::vector<std::string> parts = Split(v, ',');
            if (parts.size() > s.maxItems) { Bad(key, v, where, "too many names"); return; }
            for (std::string part : parts) {
                while (!part.empty() && part.front() == ' ') part.erase(part.begin());
                if (!Text(part, p_.limits.maxNameChars, where)) return;
            }
        } else if (t == "idref") {
            bool ok = v.size() <= 32;
            for (char c : v) ok &= std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-';
            if (!ok) Bad(key, v, where, "not an ID");
        } else if (t == "catalog_list" || t == "framelist") {
            std::vector<std::string> parts = Split(v, ';');
            if (parts.size() > 256) { Bad(key, v, where, "too many entries"); return; }
            for (size_t i = 0; i < parts.size(); ++i) {
                if (parts[i].empty() && i + 1 == parts.size()) continue;
                if (!s.values.count(parts[i])) { Bad(key, v, where, "\"" + Quote(parts[i]) + "\" is not allowed"); return; }
            }
        } else if (t == "options") {
            for (const std::string& part : Split(v, '|')) {
                size_t eq = part.find('=');
                if (eq == std::string::npos || eq == 0) { Bad(key, v, where, "choices must be value=Label|value=Label"); return; }
                for (size_t i = 0; i < eq; ++i) {
                    char c = part[i];
                    bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
                    if (!ok) { Bad(key, v, where, "a choice value has odd characters"); return; }
                }
            }
        } else if (t == "margin") {
            std::vector<std::string> parts = Split(v, ',');
            if (parts.size() != 1 && parts.size() != 4) { Bad(key, v, where, "not N or L,T,R,B"); return; }
            for (const std::string& part : parts) if (!AllDigits(part, 4)) { Bad(key, v, where, "not N or L,T,R,B"); return; }
        } else if (t == "keyframes") {
            // "ms:value:mode;..." (Anim/Keyframes.cpp)
            KeyList(key, v, v, where);
        } else if (t == "logic") {
            // "statement~whom~trigger~text~duration~ms~until;..." (Anim/Logic.cpp)
            const std::vector<std::string> rules = Split(v, ';');
            if (rules.size() > 200) { Bad(key, v, where, "too many rules"); return; }
            for (const std::string& rule : rules) {
                const std::vector<std::string> f = Split(rule, '~');
                bool ok = f.size() == 7 && f[3].size() <= 80 && AllDigits(f[5], 8);
                for (const size_t k : { 0, 1, 2, 4, 6 }) ok = ok && s.values.count(f[k]);
                if (!ok) { Bad(key, v, where, "not a list of logic rules"); return; }
                if (!f[3].empty() && !Text(f[3], 80, where)) return;
            }
        } else if (t == "pointkeys") {
            // "<point id>.x=ms:value:mode;...|<point id>.y=..." (Anim/Keyframes.cpp)
            std::vector<std::string> lists = Split(v, '|');
            if (lists.size() > 2 * p_.limits.maxPointsPerObject) { Bad(key, v, where, "too many points"); return; }
            for (const std::string& one : lists) {
                const size_t eq = one.find('=');
                const std::string id = one.substr(0, eq == std::string::npos ? 0 : eq);
                if (id.size() < 3 || !AllDigits(id.substr(0, id.size() - 2), 7) || (id.substr(id.size() - 2) != ".x" && id.substr(id.size() - 2) != ".y")) {
                    Bad(key, v, where, "not a list of point keys");
                    return;
                }
                if (!KeyList(key, v, one.substr(eq + 1), where)) return;
            }
        } else if (t == "stretchlines") {
            // "segment=mode;..." (Export/Layout/LineStretch.cpp)
            std::vector<std::string> parts = Split(v, ';');
            if (parts.size() > p_.limits.maxPointsPerObject) { Bad(key, v, where, "too many lines"); return; }
            for (const std::string& part : parts) {
                if (part.empty()) continue;
                size_t eq = part.find('=');
                if (eq == std::string::npos || !AllDigits(part.substr(0, eq), 6) || !s.values.count(part.substr(eq + 1))) {
                    Bad(key, v, where, "not a list of line=mode");
                    return;
                }
            }
        } else if (t == "aspect") {
            size_t c = v.find(':');
            if (c == std::string::npos || !AllDigits(v.substr(0, c), 3) || !AllDigits(v.substr(c + 1), 3)) Bad(key, v, where, "not W:H");
        } else {
            Bad(key, v, where, "property type not handled");
        }
    }

    // "ms:value:mode;ms:value:mode;..."; `v` is the whole property, for the report.
    bool KeyList(const std::string& key, const std::string& v, const std::string& list, const std::string& where) {
        std::vector<std::string> parts = Split(list, ';');
        if (parts.size() > 4096) { Bad(key, v, where, "too many keys"); return false; }
        for (const std::string& part : parts) {
            std::vector<std::string> f = Split(part, ':');
            bool ok = (f.size() == 2 || f.size() == 3) && PlainNumber(f[0]) && PlainNumber(f[1]);
            if (ok) {
                double ms = std::strtod(f[0].c_str(), nullptr);
                ok = ms >= 0 && ms <= 86400000.0 && std::fabs(std::strtod(f[1].c_str(), nullptr)) <= 1e6;
            }
            if (ok && f.size() == 3) ok = AllDigits(f[2], 1) && f[2][0] <= '7';
            if (!ok) { Bad(key, v, where, "not a list of ms:value:mode keys"); return false; }
        }
        return true;
    }

    const Policy& p_;
    Report& r_;
    std::set<std::string> ids_;
    bool onlyEffects_ = false;
    uint64_t nodes_ = 0, rootComponents_ = 0, codeLayers_ = 0, codeBytes_ = 0, totalPoints_ = 0, totalChars_ = 0;
};

}  // namespace

bool CheckTextRules(const std::string& s, uint64_t maxChars, const Policy& p, Report& r, const std::string& where) {
    std::vector<uint32_t> cps = CodePoints(s);
    if (cps.size() > maxChars) {
        r.Add("FPF_STRING_TOO_LONG", Severity::Policy, std::to_string(cps.size()) + " characters (most " + std::to_string(maxChars) + ")", where);
        return false;
    }
    for (size_t i = 0; i < cps.size(); ++i) {
        uint32_t c = cps[i];
        bool bad = c < 0x20 || (c >= 0x7F && c <= 0x9F) || c == 0xFFFE || c == 0xFFFF;
        bool bidi = c == 0x061C || c == 0x200E || c == 0x200F || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069) ||
                    c == 0xFEFF || (c >= 0xFFF9 && c <= 0xFFFB) || (c >= 0xE0000 && c <= 0xE007F);
        if (bad || (bidi && p.forbidBidi)) {
            r.Add("FPF_STRING_CHARS", Severity::Policy, "a control or direction-changing character", where);
            return false;
        }
        if (c == '|' && i + 1 < cps.size()) {
            uint32_t n = cps[i + 1];
            if (n == '|') { ++i; continue; }
            if (n < 0x80 && p.wowEscapes.find(static_cast<char>(n)) != std::string::npos) {
                r.Add("FPF_STRING_ESCAPE", Severity::Malicious, "a WoW escape sequence (|" + std::string(1, static_cast<char>(n)) + ") in a text", where);
                return false;
            }
        }
    }
    return true;
}

bool ValidateFpf(const Bytes& bytes, const Policy& policy, Bytes& canonical, Report& r) {
    FZ_TRACE();
    if (bytes.size() > policy.limits.maxDocBytes) {
        r.Add("FPF_TOO_BIG", Severity::Policy, std::to_string(bytes.size()) + " bytes (most " + std::to_string(policy.limits.maxDocBytes) + ")");
        return false;
    }
    const std::string text(bytes.begin(), bytes.end());
    Json j;
    std::string err;
    if (!ParseJson(text, j, err)) {
        r.Add(err.find("duplicate") != std::string::npos ? "FPF_DUPLICATE_KEY" : "FPF_JSON",
              err.find("duplicate") != std::string::npos ? Severity::Malicious : Severity::Format, "not valid JSON: " + Quote(err));
        return false;
    }
    Checker c(policy, r);
    c.Document(j);
    if (!r.Ok()) return false;

    // The rebuild: the Designer's own reader and writer, with nothing unknown kept.
    ::fz::Json dj;
    std::string derr;
    ::fz::Document doc;
    bool read = ::fz::Json::Parse(text, dj, &derr);
    if (read && c.OnlyEffects()) {
        // A ready-made effect: the Designer keeps Effects in a Component only, so they get one for the rebuild.
        ::fz::Json comp = ::fz::Json::Object(), widget = ::fz::Json::Object(), kids = ::fz::Json::Array(), tree = ::fz::Json::Array();
        comp.Set("id", "FzWrapC1"); comp.Set("level", "component"); comp.Set("kind", "visual"); comp.Set("name", "Effects");
        comp.Set("children", dj.Get("tree"));
        kids.Push(comp);
        widget.Set("id", "FzWrapW1"); widget.Set("level", "widget"); widget.Set("name", "Effects");
        widget.Set("children", kids);
        tree.Push(widget);
        dj.Set("tree", tree);
    }
    if (!read || !doc.FromJson(dj, derr)) {
        r.Add("FPF_REBUILD", Severity::Format, "the Designer could not read the file again: " + Quote(derr));
        return false;
    }
    uint64_t rebuilt = 0;
    doc.docExtra = ::fz::Json::Object();
    doc.Walk([&](::fz::Node* n) { ++rebuilt; n->extra = ::fz::Json::Object(); });
    // The Designer puts a top-level Component (an Element) into a Widget of its own when it reads it.
    const uint64_t extra = c.OnlyEffects() ? 2 : 0;
    if (rebuilt < c.Nodes() + extra || rebuilt > c.Nodes() + extra + c.RootComponents()) {
        r.Add("FPF_REBUILD", Severity::Format, "the rebuilt file has " + std::to_string(rebuilt) + " items, the upload " + std::to_string(c.Nodes()));
        return false;
    }
    ::fz::Json made = doc.ToJson();
    if (c.OnlyEffects()) {   // (and out of it again)
        const ::fz::Json effects = made.Get("tree")[0].Get("children")[0].Get("children");
        if (made.Get("tree").size() != 1 || effects.size() != c.Nodes()) {
            r.Add("FPF_REBUILD", Severity::Format, "the Effects did not survive the rebuild");
            return false;
        }
        made.Set("tree", effects);
    }
    std::string out = made.Dump(true);
    canonical.assign(out.begin(), out.end());
    return true;
}

}  // namespace fz::upload
