#include "Doc/Document.h"
#include "Core/Ids.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace fz {

void ScreenSpec::Recalc() {
    FZ_TRACE();
    height = res;
    auto parts = Split(aspect, ':');
    double w = 16, h = 9;
    if (parts.size() == 2) { w = ParseNumber(parts[0], 16); h = ParseNumber(parts[1], 9); }
    if (w <= 0 || h <= 0) { w = 16; h = 9; }
    int wi = (int)std::lround(height * w / h);
    if (wi % 2) ++wi;
    width = wi;
}

std::string ScreenSpec::Label() const {
    FZ_TRACE();
    std::string p = res == 1440 ? "2K" : res == 2160 ? "4K" : res == 4320 ? "8K" : res == 8640 ? "16K" : std::to_string(res) + "p";
    if (res == 1440 || res >= 2160) p += " / " + std::to_string(res) + "p";
    return std::to_string(width) + " x " + std::to_string(height) + "  |  In-game screen bounds (" + p + ", " + aspect + ")";
}

Document::Document() { screen.Recalc(); }

void Document::Clear() {
    FZ_TRACE();
    roots.clear();
    screen = ScreenSpec{};
    screen.Recalc();
    docExtra = Json::Object();
    docProps.clear();
}

void Document::Walk(const std::function<void(Node*)>& fn) const {
    FZ_TRACE();
    struct W {
        static void Run(Node* n, const std::function<void(Node*)>& f) { f(n); for (auto& c : n->children) Run(c.get(), f); }
    };
    for (auto& r : roots) W::Run(r.get(), fn);
}

Node* Document::Find(const std::string& id) const {
    FZ_TRACE();
    if (id.empty()) return nullptr;
    struct F {
        static Node* In(Node* n, const std::string& id) {
            if (n->id == id) return n;
            for (auto& c : n->children) if (Node* f = In(c.get(), id)) return f;
            return nullptr;
        }
    };
    for (auto& r : roots) if (Node* f = F::In(r.get(), id)) return f;
    return nullptr;
}

std::vector<std::unique_ptr<Node>>& Document::SiblingsOf(Node* n) { return n->parent ? n->parent->children : roots; }

std::string Document::UniqueName(Node* holder, const std::string& base, const Node* except) const {
    FZ_TRACE();
    const auto& sib = holder ? holder->children : roots;
    auto taken = [&](const std::string& nm) {
        for (auto& s : sib) if (s.get() != except && s->name == nm) return true;
        return false;
    };
    if (!taken(base)) return base;
    // "Health Bar" -> "Health Bar 2"; "Health Bar 2" -> "Health Bar 3"
    std::string stem = base;
    size_t sp = stem.find_last_of(' ');
    if (sp != std::string::npos && sp + 1 < stem.size() && std::all_of(stem.begin() + (long)sp + 1, stem.end(), ::isdigit))
        stem = stem.substr(0, sp);
    for (int i = 2;; ++i) {
        std::string nm = stem + " " + std::to_string(i);
        if (!taken(nm)) return nm;
    }
}

Node* Document::Insert(std::unique_ptr<Node> n, Node* holder, int index) {
    FZ_TRACE();
    auto& sib = holder ? holder->children : roots;
    n->parent = holder;
    n->name = UniqueName(holder, n->name, n.get());
    if (index < 0 || index > (int)sib.size()) index = (int)sib.size();
    Node* raw = n.get();
    sib.insert(sib.begin() + index, std::move(n));
    return raw;
}

Node* Document::Create(Level level, Node* holder, int index, const std::string& name) {
    FZ_TRACE();
    auto n = std::make_unique<Node>();
    n->id = NewId();
    n->level = level;
    std::string base = name;
    if (base.empty()) base = level == Level::Component ? "Visual Component" : LevelName(level);
    n->name = base;
    if (level == Level::UI || level == Level::Window || level == Level::Widget) n->frameType = level == Level::UI ? "UI" : "Custom";
    if (level == Level::Component) n->shape = nullptr;
    Node* made = Insert(std::move(n), holder, index);
    Touch(made);   // what was just made lies on top
    return made;
}

std::unique_ptr<Node> Document::Detach(Node* n) {
    FZ_TRACE();
    auto& sib = SiblingsOf(n);
    for (auto it = sib.begin(); it != sib.end(); ++it) {
        if (it->get() == n) {
            std::unique_ptr<Node> out = std::move(*it);
            sib.erase(it);
            out->parent = nullptr;
            return out;
        }
    }
    return nullptr;
}

void Document::Remove(Node* n) { Detach(n); }

bool Document::Move(Node* n, Node* newHolder, int index) {
    FZ_TRACE();
    if (!n || n == newHolder || (newHolder && n->IsAncestorOf(newHolder))) return false;
    if (newHolder && !CanHold(newHolder->level, n->level)) return false;
    if (!newHolder && n->level != Level::UI && n->level != Level::Window && n->level != Level::Widget) return false;
    // Index is counted in the destination before removal; adjust if moving down in the same list.
    if (n->parent == newHolder && index > n->IndexInParent() && index >= 0) --index;
    auto owned = Detach(n);
    Insert(std::move(owned), newHolder, index);
    return true;
}

std::string Document::PathOf(const Node* n) const {
    FZ_TRACE();
    std::vector<std::string> parts;
    for (const Node* p = n; p; p = p->parent) parts.push_back(p->name);
    std::string out;
    for (size_t i = parts.size(); i-- > 0;) { out += parts[i]; if (i) out += " > "; }
    return out;
}

Node* Document::WidgetOf(Node* n) const {
    FZ_TRACE();
    for (Node* p = n; p; p = p->parent)
        if (p->IsContainer()) return p;
    return nullptr;
}

void Document::Touch(Node* n) {
    FZ_TRACE();
    for (Node* p = n; p; p = p->parent) p->lastUsed = useCounter;
    ++useCounter;
}

void Document::Repair() {
    FZ_TRACE();
    // Gather misplaced items first, then lift each to the nearest holder that can take it.
    std::vector<Node*> bad;
    Walk([&](Node* n) {
        bool ok = n->parent ? CanHold(n->parent->level, n->level)
                            : (n->level == Level::UI || n->level == Level::Window || n->level == Level::Widget);
        if (!ok) bad.push_back(n);
    });
    // One Widget is made per place that lost Components (for example a Window that held
    // Components directly), inside that place, so they stay together and where they were.
    std::map<Node*, Node*> made;
    for (Node* n : bad) {
        Node* h = n->parent;
        while (h && !CanHold(h->level, n->level)) h = h->parent;
        if (!h && !(n->level == Level::UI || n->level == Level::Window || n->level == Level::Widget)) {
            Node* place = n->parent;   // the nearest holder that can take a Widget
            while (place && !CanHold(place->level, Level::Widget)) place = place->parent;
            Node*& w = made[place];
            if (!w) w = Create(Level::Widget, place, -1, "Recovered Widget");
            h = w;
            if (n->level == Level::Effect) h = Create(Level::Component, w, -1, "Recovered Component");
        }
        auto owned = Detach(n);
        Insert(std::move(owned), h, -1);
    }
    // Only Components (and Support Effects) hold a drawn shape, one each (checklist 0.8): a shape
    // on a UI, Window or Widget moves into a new Visual Component inside it (in a new Widget when
    // the place can't hold Components), one on a plain Effect into a Support Effect next to it.
    std::vector<Node*> shaped;
    Walk([&](Node* n) {
        if (n->shape && n->level != Level::Component && !(n->level == Level::Effect && n->support)) shaped.push_back(n);
    });
    for (Node* n : shaped) {
        Node* comp = nullptr;
        if (n->level == Level::Effect) {
            comp = Create(Level::Effect, n->parent, -1, UniqueName(n->parent, "Support Effect", nullptr));
            comp->support = true;
        } else {
            Node* place = n;
            if (!CanHold(n->level, Level::Component)) place = Create(Level::Widget, n, 0, UniqueName(n, n->name + " Shape", nullptr));
            comp = Create(Level::Component, place, 0, UniqueName(place, "Visual Component", nullptr));
        }
        comp->shape = std::move(n->shape);
    }
    // IDs are permanent and one of a kind (0.7): a second item with an ID already used (a file
    // edited by hand, or two merged) gets a new one; the first keeps it.
    std::set<std::string> seenIds;
    Walk([&](Node* n) {
        if (!IsValidId(n->id) || seenIds.count(n->id)) {
            do n->id = NewId(); while (seenIds.count(n->id));
        }
        seenIds.insert(n->id);
    });
    uint64_t maxUse = 0;
    Walk([&](Node* n) { maxUse = std::max(maxUse, n->lastUsed); });
    useCounter = maxUse + 1;
}

std::vector<Node*> Document::DrawOrder() const {
    FZ_TRACE();
    // Each container draws its children sorted by (stack, lastUsed, tree order); the
    // result is flattened depth first, so a holder's own drawing comes before what it holds.
    std::vector<Node*> out;
    struct D {
        static void Sort(std::vector<Node*>& v) {
            std::stable_sort(v.begin(), v.end(), [](Node* a, Node* b) {
                if (a->stack != b->stack) return a->stack < b->stack;
                return a->lastUsed < b->lastUsed;
            });
        }
        static void Run(const std::vector<std::unique_ptr<Node>>& list, std::vector<Node*>& out) {
            std::vector<Node*> v;
            for (auto& c : list) v.push_back(c.get());
            Sort(v);
            for (Node* n : v) { out.push_back(n); Run(n->children, out); }
        }
    };
    D::Run(roots, out);
    return out;
}

Json Document::ToJson() const {
    FZ_TRACE();
    Json j = docExtra.IsObject() ? docExtra : Json::Object();
    j.Set("format", "Formalize Project File");
    j.Set("version", 1);
    Json s = Json::Object();
    s.Set("res", screen.res);
    s.Set("aspect", screen.aspect);
    s.Set("width", screen.width);
    s.Set("height", screen.height);
    j.Set("screen", s);
    Json p = Json::Object();
    for (auto& kv : docProps) p.Set(kv.first, kv.second);
    j.Set("props", p);
    Json tree = Json::Array();
    for (auto& r : roots) tree.Push(r->ToJson());
    j.Set("tree", tree);
    return j;
}

bool Document::FromJson(const Json& j, std::string& error) {
    FZ_TRACE();
    if (!j.IsObject() || j.Get("format").Str() != "Formalize Project File") {
        error = "This isn't a Formalize Project File.";
        return false;
    }
    int ver = j.Get("version").AsInt(0);
    if (ver < 1) { error = "The project file has no version."; return false; }
    Clear();
    const Json& s = j.Get("screen");
    screen.res = s.Get("res").AsInt(1080);
    screen.aspect = s.Get("aspect").Str("16:9");
    screen.Recalc();
    for (auto& kv : j.Get("props").Members()) docProps[kv.first] = kv.second.Str();
    for (auto& t : j.Get("tree").Items()) {
        auto n = Node::FromJson(t);
        n->parent = nullptr;
        roots.push_back(std::move(n));
    }
    static const char* known[] = { "format", "version", "screen", "props", "tree" };
    for (auto& kv : j.Members()) {
        bool k = false;
        for (auto x : known) if (kv.first == x) k = true;
        if (!k) docExtra.Set(kv.first, kv.second);
    }
    Repair();
    return true;
}

double EffectiveOpacity(const Node* n) {
    FZ_TRACE();
    double a = n->PropNum("opacity", 100) / 100.0;
    if (n->PropBool("opacity.break", false)) return std::clamp(a, 0.0, 1.0);
    for (const Node* p = n->parent; p; p = p->parent) {
        a *= p->PropNum("opacity", 100) / 100.0;
        if (p->PropBool("opacity.break", false)) break;
    }
    return std::clamp(a, 0.0, 1.0);
}

bool EffectivelyVisible(const Node* n) {
    FZ_TRACE();
    for (const Node* p = n; p; p = p->parent) if (!p->visible) return false;
    return true;
}

} // namespace fz
