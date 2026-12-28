// Upload criteria for Widgets and UIs (see UploadRules.h).
#include "Data/UploadRules.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include <algorithm>
#include <functional>
#include <set>

namespace fz::rules {

namespace {

// '*' matches any run of characters; case is ignored.
bool Glob(const std::string& pat, const std::string& s) {
    FZ_TRACE();
    size_t p = 0, i = 0, star = std::string::npos, mark = 0;
    auto eq = [](char a, char b) { return std::tolower((unsigned char)a) == std::tolower((unsigned char)b); };
    while (i < s.size()) {
        if (p < pat.size() && pat[p] == '*') { star = p++; mark = i; }
        else if (p < pat.size() && eq(pat[p], s[i])) { ++p; ++i; }
        else if (star != std::string::npos) { p = star + 1; i = ++mark; }
        else return false;
    }
    while (p < pat.size() && pat[p] == '*') ++p;
    return p == pat.size();
}

// The {tokens} of a text format: "{uf.player.health.current} / {uf.player.health.max}".
std::vector<std::string> Tokens(const std::string& v) {
    FZ_TRACE();
    std::vector<std::string> out;
    for (size_t a = v.find('{'); a != std::string::npos; a = v.find('{', a + 1)) {
        size_t b = v.find('}', a);
        if (b == std::string::npos) break;
        out.push_back(Trim(v.substr(a + 1, b - a - 1)));
    }
    return out;
}

std::string RoleOf(const Node& n) {
    FZ_TRACE();
    std::string r = ToLower(Trim(n.Prop("role")));
    if (r.empty() && n.action && !n.Prop("bar.source").empty()) r = "bar";
    if (r.empty() && n.action) r = "bar";
    return r;
}

bool HasDrawing(const Node& n) {
    FZ_TRACE();
    return n.shape && n.shape->points.size() >= 2;
}

bool Animated(const Node& n) {
    FZ_TRACE();
    if (n.level == Level::Effect) return true;
    for (auto& kv : n.props)
        if (kv.first.rfind("anim.", 0) == 0 && kv.first != "anim.mode" && kv.first != "anim.start" && kv.first != "anim.end" && !kv.second.empty())
            return true;
    return false;
}

bool IsVisual(const Node& n) {
    FZ_TRACE();
    const std::string r = RoleOf(n);
    return n.level == Level::Component && !n.action && HasDrawing(n) && (r.empty() || r == "picture");
}

bool Matches(const Node& n, const Json& m) {
    FZ_TRACE();
    if (n.level != Level::Component && n.level != Level::Effect) return false;
    const std::string role = RoleOf(n);
    if (m.Has("role") && role != ToLower(m.Get("role").Str())) return false;
    if (m.Has("source")) {
        const std::string pat = m.Get("source").Str();
        bool hit = false;
        if (role == "bar" || n.action) hit = Glob(pat, n.Prop("bar.source"));
        if (!hit && role == "text") {
            hit = Glob(pat, n.Prop("text.source"));
            for (auto& t : Tokens(n.Prop("text.value"))) hit = hit || Glob(pat, t);
        }
        if (!hit) return false;
    }
    if (m.Has("unit")) {
        // the Component's own unit, else the nearest Widget's, else the player
        std::string u = Trim(n.Prop(role + ".unit"));
        for (const Node* p = n.parent; u.empty() && p; p = p->parent) u = Trim(p->Prop("unit"));
        if (u.empty()) u = "player";
        if (!Glob(m.Get("unit").Str(), u) && !(u == "party" && Glob(m.Get("unit").Str(), "party1")) && !(u == "raid" && Glob(m.Get("unit").Str(), "raid1")))
            return false;
    }
    if (m.Get("visual").AsBool(false) && !IsVisual(n)) return false;
    if (m.Get("static_region").AsBool(false) && !(IsVisual(n) && n.shape->closed && !Animated(n))) return false;
    if (m.Get("animated").AsBool(false)) {
        bool any = false;
        for (const Node* p = &n; p && !any; p = p->parent) any = Animated(*p);
        if (!any) return false;
    }
    if (m.Has("name_has") && ToLower(n.name).find(ToLower(m.Get("name_has").Str())) == std::string::npos) return false;
    // "prop": { "ab.bar": "pet" } -- each named prop matches one of its comma-separated globs;
    // "!a,b" matches none of them. "ab.x" is also read as its export name "actionbar.x".
    if (m.Get("prop").IsObject())
        for (auto& kv : m.Get("prop").Members()) {
            std::string v = Trim(n.Prop(kv.first));
            if (v.empty() && kv.first.rfind("ab.", 0) == 0) v = Trim(n.Prop("actionbar." + kv.first.substr(3)));
            std::string pat = kv.second.Str();
            const bool neg = !pat.empty() && pat[0] == '!';
            if (neg) pat = pat.substr(1);
            bool any = false;
            for (size_t a = 0; a <= pat.size();) {
                size_t c = pat.find(',', a);
                if (c == std::string::npos) c = pat.size();
                any = any || Glob(Trim(pat.substr(a, c - a)), v);
                a = c + 1;
            }
            if (any == neg) return false;
        }
    return true;
}

// A requirement "decorates": a visual Component (a design of its own) that lies under or over a
// part matching the matcher -- an Action Bar's background or overlay design.
bool DecoratedIn(const Node& root, const Json& target) {
    FZ_TRACE();
    std::vector<const Node*> parts, looks;
    std::function<void(const Node&)> walk = [&](const Node& n) {
        if (Matches(n, target) && n.shape) parts.push_back(&n);
        else if (IsVisual(n) && n.shape->closed) looks.push_back(&n);
        for (auto& c : n.children) walk(*c);
    };
    walk(root);
    for (const Node* a : parts) {
        const Rect ra = a->shape->Bounds();
        for (const Node* b : looks)
            if (b->shape->Bounds().Intersects(ra)) return true;
    }
    return false;
}

bool AnyIn(const Node& root, const Json& any);
bool ReqMet(const Node& root, const Json& req) {
    FZ_TRACE();
    if (req.Has("decorates")) return DecoratedIn(root, req.Get("decorates"));
    return AnyIn(root, req.Get("any"));
}

bool AnyIn(const Node& root, const Json& any) {
    FZ_TRACE();
    bool hit = false;
    std::function<void(const Node&)> walk = [&](const Node& n) {
        if (hit) return;
        for (auto& m : any.Items()) if (Matches(n, m)) { hit = true; return; }
        for (auto& c : n.children) walk(*c);
    };
    walk(root);
    return hit;
}

bool IsType(const Node& n, const Json& types) {
    FZ_TRACE();
    if (n.frameType.empty()) return false;
    for (auto& t : types.Items()) if (_stricmp(t.Str().c_str(), n.frameType.c_str()) == 0) return true;
    return false;
}

std::vector<const Node*> OfTypes(const Document& doc, const Json& types) {
    FZ_TRACE();
    std::vector<const Node*> out;
    doc.Walk([&](Node* n) { if (n->IsContainer() && IsType(*n, types)) out.push_back(n); });
    return out;
}

const Json* WidgetRule(const Json& rules, const std::string& name) {
    FZ_TRACE();
    for (auto& w : rules.Get("widgets").Items()) if (w.Get("name").Str() == name) return &w;
    return nullptr;
}

} // namespace

std::string Result::Text(size_t maxLines) const {
    FZ_TRACE();
    std::string s;
    size_t lines = 0;
    for (auto& u : unmet) {
        if (++lines > maxLines) { s += "...and " + std::to_string(unmet.size() - maxLines) + " more\n"; break; }
        std::string list;
        for (size_t i = 0; i < u.missing.size(); ++i) list += (i ? ", " : "") + u.missing[i];
        s += (u.node.empty() ? u.widget : u.widget + " \"" + u.node + "\"") + " still needs: " + list + "\n";
    }
    return s;
}

bool ParseRules(const std::string& text, Json& out, std::string& error) {
    FZ_TRACE();
    if (!Json::Parse(text, out, &error)) return false;
    if (out.Get("format").Str() != "formalize-upload-requirements-1") { error = "not an upload requirements file"; return false; }
    return true;
}

namespace { const Json* g_testRules = nullptr; }
void SetRulesForTest(const Json* rules) { FZ_TRACE(); g_testRules = rules; }

const Json& Rules() {
    FZ_TRACE();
    if (g_testRules) return *g_testRules;
    static Json r;
    static bool loaded = false;
    if (!loaded) {
        std::string text, err;
        paths::ReadFile(paths::Support(L"Data\\upload_requirements.json"), text);
        if (!ParseRules(text, r, err)) r = Json::Object();
        loaded = true;
    }
    return r;
}

Result Check(const Document& doc, const Json& rules) {
    FZ_TRACE();
    Result res;
    doc.Walk([&](Node* n) { if (n->level == Level::UI) res.ui = true; });
    // every Widget (or Window) of a listed kind holds all of its list
    for (auto& w : rules.Get("widgets").Items()) {
        for (const Node* node : OfTypes(doc, w.Get("types"))) {
            Unmet u;
            u.widget = w.Get("name").Str();
            u.node = node->name;
            u.nodeId = node->id;
            for (auto& req : w.Get("requires").Items()) {
                bool ok = ReqMet(*node, req);
                // a Player Frame's pet parts may sit in the design's Pet Frame instead (and the same for others)
                if (!ok && req.Has("also_in"))
                    for (const Node* other : OfTypes(doc, req.Get("also_in"))) ok = ok || ReqMet(*other, req);
                if (!ok) u.missing.push_back(req.Get("label").Str());
            }
            if (!u.missing.empty()) res.unmet.push_back(u);
        }
    }
    if (!res.ui) return res;
    // a UI: every stated Widget, every kind of Window, and its own look for the settings window
    const Json& ui = rules.Get("ui");
    Unmet u;
    u.widget = "UI";
    for (auto& name : ui.Get("requires_widgets").Items()) {
        const Json* w = WidgetRule(rules, name.Str());
        if (w && OfTypes(doc, w->Get("types")).empty()) u.missing.push_back(name.Str());
    }
    if (const Json* every = WidgetRule(rules, ui.Get("requires_every_type_of").Str()))
        for (auto& t : every->Get("types").Items()) {
            Json one = Json::Array();
            one.Push(t);
            if (OfTypes(doc, one).empty()) u.missing.push_back(t.Str());
        }
    const Json& sw = ui.Get("settings_window");
    if (sw.IsObject()) {
        Json one = Json::Array();
        one.Push(sw.Get("type"));
        bool ok = false;
        for (const Node* n : OfTypes(doc, one)) ok = ok || AnyIn(*n, sw.Get("any"));
        if (!ok) u.missing.push_back(sw.Get("label").Str());
    }
    if (!u.missing.empty()) res.unmet.insert(res.unmet.begin(), u);
    return res;
}

bool IsActionText(const Node& n) {
    FZ_TRACE();
    if (n.level != Level::Component || RoleOf(n) != "text") return false;
    const std::string src = Trim(n.Prop("text.source"));
    if (!src.empty() && src != "text") return true;
    return !Tokens(n.Prop("text.value")).empty();
}

bool IsStatusIcon(const Node& n, const Json& rules) {
    FZ_TRACE();
    if (n.level != Level::Component) return false;
    const std::string r = RoleOf(n);
    for (auto& s : rules.Get("status_icon_roles").Items()) if (s.Str() == r) return true;
    return false;
}

int StripSupplied(Document& doc, const Json& rules) {
    FZ_TRACE();
    int changed = 0;
    doc.Walk([&](Node* n) {
        if (IsActionText(*n)) {
            if (!n->Prop("text.value").empty() || n->Prop("supplied") != "designer") {
                n->props.erase("text.value");
                n->PutProp("supplied", "designer");
                ++changed;
            }
        } else if (IsStatusIcon(*n, rules) && n->shape) {
            if (n->Prop("supplied") == "designer" && n->shape->points.size() == 4 && !n->shape->fillOn && !n->shape->strokeOn) return;
            // only the place stays: a plain box where the icon was
            const Rect b = n->shape->Bounds();
            Shape box;
            box.closed = true;
            box.fillOn = false;
            box.strokeOn = false;
            for (Vec2 p : { Vec2{ b.l, b.t }, Vec2{ b.r, b.t }, Vec2{ b.r, b.b }, Vec2{ b.l, b.b } }) {
                PathPoint pp;
                pp.p = p;
                box.points.push_back(pp);
            }
            *n->shape = box;
            n->PutProp("supplied", "designer");
            ++changed;
        }
    });
    return changed;
}

bool IsStripped(const Document& doc, const Json& rules, std::string& first) {
    FZ_TRACE();
    bool ok = true;
    doc.Walk([&](Node* n) {
        if (!ok) return;
        if (IsActionText(*n) && !n->Prop("text.value").empty()) { ok = false; first = doc.PathOf(n) + " (Action Text wording)"; }
        else if (IsStatusIcon(*n, rules) && n->shape && (n->shape->points.size() != 4 || n->shape->fillOn || n->shape->strokeOn)) {
            ok = false;
            first = doc.PathOf(n) + " (status icon art)";
        }
    });
    return ok;
}

int RefillSupplied(Document& doc) {
    FZ_TRACE();
    int changed = 0;
    doc.Walk([&](Node* n) {
        if (n->Prop("supplied") != "designer" || RoleOf(*n) != "text" || !n->Prop("text.value").empty()) return;
        const std::string src = Trim(n->Prop("text.source"));
        if (src.empty()) return;
        n->PutProp("text.value", "{" + src + "}");   // the Designer's built-in wording for that source
        ++changed;
    });
    return changed;
}

namespace {
bool OnFile(std::string& text, int* changed, const std::function<int(Document&)>& fn) {
    FZ_TRACE();
    Json j;
    std::string err;
    Document doc;
    if (!Json::Parse(text, j) || !doc.FromJson(j, err)) return false;
    const int n = fn(doc);
    if (changed) *changed = n;
    if (n > 0) text = doc.ToJson().Dump(true);
    return true;
}
} // namespace

bool StripFile(std::string& fpfText, int* changed) {
    FZ_TRACE();
    return OnFile(fpfText, changed, [](Document& d) {
        int n = StripSupplied(d);
        for (auto it = d.docProps.begin(); it != d.docProps.end();) {   // (the maker's own view of the recommended sizes)
            if (it->first.rfind("guides.", 0) == 0) { it = d.docProps.erase(it); ++n; } else ++it;
        }
        d.Walk([&n](Node* q) {   // (and how it was on another page)
            for (auto it = q->props.lower_bound("fit."); it != q->props.end() && it->first.compare(0, 4, "fit.") == 0;) { it = q->props.erase(it); ++n; }
        });
        return n;
    });
}

bool RefillFile(std::string& fpfText, int* changed) {
    FZ_TRACE();
    return OnFile(fpfText, changed, [](Document& d) { return RefillSupplied(d); });
}

} // namespace fz::rules
