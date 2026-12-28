#include "Anim/Hang.h"
#include "Core/Trace.h"
#include <algorithm>
#include <functional>

namespace fz::anim {

Takes TakenBy(const Node* n) {
    const auto on = [n](const char* key) { const auto it = n->props.find(key); return it != n->props.end() && it->second == "1"; };
    return { on("anchor.take.move"), on("anchor.take.scale"), on("anchor.take.turn"), on("anchor.take.fade") };
}

static Node* In(Node* n, const std::string& id) {
    if (n->id == id) return n;
    for (auto& c : n->children) if (Node* f = In(c.get(), id)) return f;
    return nullptr;
}

Node* HangsOn(const Node* n) {
    const auto it = n->props.find("anchor.to");
    if (it == n->props.end() || it->second.empty()) return nullptr;
    // (nearest first: mostly a neighbour)
    for (Node* q = n->parent; q; q = q->parent) if (!q->parent || q == n->parent) if (Node* f = In(q, it->second)) return f == n ? nullptr : f;
    return nullptr;
}

static void Add(const Node* item, const Takes& mask, const Node* whom, std::vector<Link>& out, int depth) {
    const Takes m = mask.And(TakenBy(item));
    if (!m.Any() || depth > 16) return;
    for (const Node* h = HangsOn(item); h; h = h->parent) {
        if (h == whom || h->IsAncestorOf(whom)) break;
        if (std::any_of(out.begin(), out.end(), [h](const Link& l) { return l.of == h; })) break;   // (a circle)
        out.push_back({ h, m });
        Add(h, m, whom, out, depth + 1);
    }
}

std::vector<Link> LinksOf(const Node* n) {
    std::vector<Link> out;
    if (n->props.count("anchor.to")) Add(n, { true, true, true, true }, n, out, 0);
    return out;
}

bool Circle(const Node* n, const Node* on) {
    FZ_TRACE();
    int left = 64;
    std::function<bool(const Node*)> reaches = [&](const Node* q) {
        for (; q && --left > 0; q = q->parent) {
            if (q == n) return true;
            if (const Node* t = HangsOn(q); t && reaches(t)) return true;
        }
        return false;
    };
    return n == on || n->IsAncestorOf(on) || reaches(on);
}

std::vector<Node*> Following(const std::vector<Node*>& items, What what) {
    FZ_TRACE();
    std::vector<Node*> out, roots;
    const auto within = [](const std::vector<Node*>& v, const Node* q) { return std::any_of(v.begin(), v.end(), [q](const Node* i) { return i == q || i->IsAncestorOf(q); }); };
    for (Node* i : items) {
        Node* r = i;
        while (r->parent) r = r->parent;
        if (std::find(roots.begin(), roots.end(), r) == roots.end()) roots.push_back(r);
    }
    std::function<void(Node*)> look = [&](Node* n) {
        if (within(items, n)) return;
        for (const Link& l : LinksOf(n)) {
            const bool takes = what == What::Move ? l.takes.move : what == What::Scale ? l.takes.scale : what == What::Turn ? l.takes.turn : l.takes.fade;
            if (takes && std::find(items.begin(), items.end(), l.of) != items.end()) { out.push_back(n); return; }   // (and all it holds with it)
        }
        for (auto& c : n->children) look(c.get());
    };
    for (Node* r : roots) look(r);
    return out;
}

} // namespace fz::anim
