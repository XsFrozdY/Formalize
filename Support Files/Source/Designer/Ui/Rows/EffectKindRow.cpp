// A settings row: Which Effect it is.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::EffectKindRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    ui.Dropdown(g, r, row.label, fxp::LabelOf(n->Prop("effect.kind", "glow")), [this, n](const Rect& s) {
        std::string pick;
        if (elements::PickEffect(hwnd(), s, L"Changes this Effect to", n->Prop("effect.kind", "glow"), pick)) {
            const std::string id = n->id;
            app().Guard("Change effect", [&] {
                Node* t2 = app().doc.Find(id);
                if (!t2) return;
                // a name nobody typed follows the Effect
                const std::string was = Narrow(fxp::LabelOf(t2->Prop("effect.kind", "glow")));
                if (t2->name.rfind(was, 0) == 0 && (t2->name.size() == was.size() || t2->name[was.size()] == ' ')) t2->name = app().doc.UniqueName(t2->parent, Narrow(fxp::LabelOf(pick)), t2);
                t2->PutProp("effect.kind", pick);
                app().Changed("Change effect");
            });
        }
    }, row.tip);
    return 30;
}

} // namespace fz
