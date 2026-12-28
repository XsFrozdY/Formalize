// A settings row: What it hangs on.
#include "Ui/Rows/Rows.h"
#include "Anim/Hang.h"

namespace fz {

double PropertiesPanel::AnchorToRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    std::string cur = n->Prop("anchor.to");
    Node* target = cur.empty() ? nullptr : app().doc.Find(cur);
    const bool part = n->level == Level::Component;   // (a part always moves with its Widget, so it hangs on that or on another part)
    ui.Dropdown(g, r, row.label, target ? Widen(target->name) : part ? L"Its Widget" : L"Screen", [this, n, part](const Rect& s) {
        const std::string now = n->Prop("anchor.to");
        std::vector<MenuItem> items;
        MenuItem scr; scr.label = part ? L"Its Widget" : L"Screen"; scr.value = "-"; scr.checked = now.empty(); items.push_back(scr);
        const auto add = [&](std::vector<MenuItem>& to, Node* o, const std::wstring& label) {
            MenuItem m; m.label = label; m.value = o->id; m.checked = o->id == now; m.enabled = !anim::Circle(n, o);
            if (!m.enabled) m.hint = L"hangs on this";
            to.push_back(m);
        };
        if (part) {
            if (n->parent) for (auto& o : n->parent->children) if (o.get() != n && o->level == Level::Component) add(items, o.get(), Widen(o->name));
        } else {
            // one sub-menu for each Widget: itself and its parts; the Windows first
            const Node* root = n;
            while (root->parent) root = root->parent;
            app().doc.Walk([&](Node* o) {
                const Node* top = o;
                while (top->parent) top = top->parent;
                if (top != root || o == n || n->IsAncestorOf(o)) return;
                if (o->level == Level::Window && !o->IsAncestorOf(n)) add(items, o, Widen(o->name));
                if (o->level != Level::Widget) return;
                MenuItem w; w.label = Widen(o->name); w.checked = o->id == now;
                add(w.sub, o, L"The whole Widget");
                for (auto& c : o->children) if (c->level == Level::Component) { add(w.sub, c.get(), Widen(c->name)); w.checked |= c->id == now; }
                items.push_back(w);
            });
        }
        std::string pick;
        if (!ShowMenu(hwnd(), s, items, pick, s.W()) || pick.empty()) return;
        if (pick == "-") { Commit(n, "anchor.to", ""); return; }
        // first time: everything but the rotation is taken over
        if (!n->props.count("anchor.take.move"))
            for (const char* k : { "move", "scale", "fade", "turn" }) n->PutProp(std::string("anchor.take.") + k, std::string(k) == "turn" ? "0" : "1");
        Commit(n, "anchor.to", pick);
    }, row.tip);
    if (!target) return 30;
    struct Mark { const char* key; const wchar_t* label; const wchar_t* tip; };
    double h = 30;
    for (const Mark& m : { Mark{ "anchor.take.move", L"Takes over its position", L"Moves along with what it hangs on, also while that is animated." },
                           Mark{ "anchor.take.scale", L"Takes over its scale", L"Grows and shrinks with what it hangs on, about that one's own anchor." },
                           Mark{ "anchor.take.fade", L"Takes over its opacity", L"Fades with what it hangs on." },
                           Mark{ "anchor.take.turn", L"Takes over its rotation", L"Turns with what it hangs on, about that one's own anchor. Off: it stays upright and in place while that turns." } }) {
        const std::string key = m.key;
        ui.Checkbox(g, { r.l + 12, y + h, r.r, y + h + 24 }, m.label, n->Prop(key) == "1", [this, n, key](bool on) { Commit(n, key, on ? "1" : "0"); }, m.tip);
        h += 28;
    }
    return h;
}

} // namespace fz
