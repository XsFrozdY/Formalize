#include "Doc/Node.h"
#include "Core/Trace.h"
#include "Core/Ids.h"
#include "Core/Text.h"

namespace fz {

const char* LevelName(Level l) {
    FZ_TRACE();
    switch (l) {
    case Level::UI: return "UI";
    case Level::Window: return "Window";
    case Level::Widget: return "Widget";
    case Level::Component: return "Component";
    case Level::Effect: return "Effect";
    }
    return "?";
}

const char* LevelKey(Level l) {
    FZ_TRACE();
    switch (l) {
    case Level::UI: return "ui";
    case Level::Window: return "window";
    case Level::Widget: return "widget";
    case Level::Component: return "component";
    case Level::Effect: return "effect";
    }
    return "component";
}

Level LevelFromKey(const std::string& k, Level fb) {
    FZ_TRACE();
    if (k == "ui") return Level::UI;
    if (k == "window") return Level::Window;
    if (k == "widget") return Level::Widget;
    if (k == "component") return Level::Component;
    if (k == "effect") return Level::Effect;
    return fb;
}

bool CanHold(Level holder, Level child) {
    FZ_TRACE();
    switch (holder) {
    case Level::UI: return child == Level::Window || child == Level::Widget;
    case Level::Window: return child == Level::Widget || child == Level::Window;   // a skin window may hold sub-windows
    case Level::Widget: return child == Level::Component;
    case Level::Component: return child == Level::Effect;
    case Level::Effect: return false;
    }
    return false;
}

Level ChildLevelOf(Level holder) {
    FZ_TRACE();
    switch (holder) {
    case Level::UI: return Level::Window;
    case Level::Window: return Level::Widget;
    case Level::Widget: return Level::Component;
    default: return Level::Effect;
    }
}

std::string Node::Prop(const std::string& k, const std::string& def) const {
    FZ_TRACE();
    auto it = props.find(k);
    return it == props.end() ? def : it->second;
}
double Node::PropNum(const std::string& k, double def) const { return ParseNumber(Prop(k), def); }
bool Node::PropBool(const std::string& k, bool def) const {
    FZ_TRACE();
    auto it = props.find(k);
    if (it == props.end() || it->second.empty()) return def;
    return it->second == "1" || it->second == "true";
}
void Node::PutProp(const std::string& k, const std::string& v) {
    FZ_TRACE();
    if (v.empty()) props.erase(k); else props[k] = v;
}

std::string Node::KindLabel() const {
    FZ_TRACE();
    if (level == Level::Component) return action ? "Action Component" : Blank() ? "Blank Action" : "Visual Component";
    if (level == Level::Effect) return support ? "Support Effect" : "Effect";
    return LevelName(level);
}

bool Node::ClicksLine() const {
    FZ_TRACE();
    if (level != Level::Component || action || !shape || (!Blank() && Prop("role") != "button")) return false;
    const std::string v = Prop("button.area");
    return v.empty() ? Blank() && !shape->closed : v == "line";
}

int Node::IndexInParent() const {
    FZ_TRACE();
    if (!parent) return -1;
    for (size_t i = 0; i < parent->children.size(); ++i)
        if (parent->children[i].get() == this) return (int)i;
    return -1;
}

bool Node::IsAncestorOf(const Node* n) const {
    FZ_TRACE();
    for (const Node* p = n ? n->parent : nullptr; p; p = p->parent)
        if (p == this) return true;
    return false;
}

int Node::CountDescendants() const {
    FZ_TRACE();
    int c = 0;
    for (auto& ch : children) c += 1 + ch->CountDescendants();
    return c;
}

Json Node::ToJson() const {
    FZ_TRACE();
    Json j = extra.IsObject() ? extra : Json::Object();
    j.Set("id", id);
    j.Set("level", LevelKey(level));
    if (level == Level::Component) j.Set("kind", action ? "action" : "visual");
    if (level == Level::Effect) j.Set("kind", support ? "support" : "effect");
    j.Set("name", name);
    j.Set("visible", visible);
    j.Set("stack", stack);
    if (lastUsed) j.Set("lastUsed", (double)lastUsed);
    if (!frameType.empty()) j.Set("frameType", frameType);
    Json p = Json::Object();
    for (auto& kv : props) p.Set(kv.first, kv.second);
    j.Set("props", p);
    if (shape) j.Set("shape", shape->ToJson()); else j.Erase("shape");
    Json ch = Json::Array();
    for (auto& c : children) ch.Push(c->ToJson());
    j.Set("children", ch);
    return j;
}

std::unique_ptr<Node> Node::FromJson(const Json& j) {
    FZ_TRACE();
    auto n = std::make_unique<Node>();
    n->id = j.Get("id").Str();
    if (!IsValidId(n->id)) n->id = NewId();
    n->level = LevelFromKey(j.Get("level").Str(), Level::Component);
    std::string kind = j.Get("kind").Str();
    n->action = kind == "action";
    n->support = kind == "support";
    n->name = j.Get("name").Str(LevelName(n->level));
    n->visible = j.Get("visible").AsBool(true);
    n->stack = j.Get("stack").AsInt(0);
    if (n->stack < 0) n->stack = 0;
    n->lastUsed = (uint64_t)j.Get("lastUsed").AsNumber(0);
    n->frameType = j.Get("frameType").Str();
    for (auto& kv : j.Get("props").Members())
        n->props[kv.first] = kv.second.IsString() ? kv.second.AsString() : kv.second.Dump(false);
    if (j.Get("shape").IsObject()) n->shape = std::make_unique<Shape>(Shape::FromJson(j.Get("shape")));
    for (auto& c : j.Get("children").Items()) {
        auto child = FromJson(c);
        if (!CanHold(n->level, child->level)) {
            // A level that can't sit here is kept, not lost: it's lifted to a level that fits
            // when the document is checked (Document::Repair).
        }
        child->parent = n.get();
        n->children.push_back(std::move(child));
    }
    // Keep every key we don't know, so newer files survive a round trip.
    static const char* known[] = { "id", "level", "kind", "name", "visible", "stack", "lastUsed", "frameType", "props", "shape", "children" };
    for (auto& kv : j.Members()) {
        bool k = false;
        for (auto s : known) if (kv.first == s) { k = true; break; }
        if (!k) n->extra.Set(kv.first, kv.second);
    }
    return n;
}

std::unique_ptr<Node> Node::Clone(bool newIds, std::map<std::string, std::string>* ids) const {
    FZ_TRACE();
    auto n = FromJson(ToJson());
    if (newIds) {
        using Ids = std::map<std::string, std::string>;
        struct R { static void Run(Node* x, Ids& m) { const std::string was = x->id; x->id = NewId(); m[was] = x->id; for (auto& c : x->children) Run(c.get(), m); } };
        Ids own;
        R::Run(n.get(), own);
        n->Follow(own);
        if (ids) ids->insert(own.begin(), own.end());
    }
    return n;
}

void Node::Follow(const std::map<std::string, std::string>& ids) {
    FZ_TRACE();
    for (auto& p : props) if (const auto it = ids.find(p.second); it != ids.end()) p.second = it->second;
    for (auto& c : children) c->Follow(ids);
}

} // namespace fz
