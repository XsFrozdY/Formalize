// A number of a node with its keyframe diamond, used by several rows.
#include "Ui/Rows/Rows.h"

namespace fz {

void PropertiesPanel::ChannelField(Gfx& g, const Rect& r, const std::wstring& label, const std::string& nodeId, const std::string& ch, double value,
                                 double lo, double hi, double step, const std::wstring& unit, std::function<void(Node*, double)> set,
                                 const std::wstring& tip, bool knob) {
    FZ_TRACE();
    // label | knob | number | diamond
    const double key = 24, bw = std::clamp(r.W() * 0.34, 62.0, 110.0), kn = knob ? 28 : 0, cy = r.Center().y;
    const Rect lab{ r.l, r.t, r.r - key - bw - kn - 6, r.b }, box{ r.r - key - bw, cy - 12, r.r - key, cy + 12 };
    const bool wrap = g.TextWidth(label, 12.f) > lab.W();
    g.Text(label, lab, wrap ? 10.f : 12.f, T().text, Align::Left, false, true, wrap);
    auto change = [nodeId, set, label](double v, bool fin) {
        app().Guard("Change setting", [&] {
            Node* n = app().doc.Find(nodeId);
            if (!n) return;
            set(n, v);
            if (fin) app().Changed("Change " + Narrow(label)); else app().Refresh();
        });
    };
    ui.NumberBox(g, box, "sld:" + Narrow(label), label, value, lo, hi, step, unit, change, tip);
    if (knob) ui.Knob(g, { box.l - 28, cy - 12, box.l - 4, cy + 12 }, "knob:" + Narrow(label), value, change, L"Drag round it to turn (Shift: steps of 15).");
    if (ch.empty()) return;
    const Node* n = app().doc.Find(nodeId);
    if (!n) return;
    const double ms = app().PlayMs();
    const bool here = anim::KeyAt(n, ch, ms), any = !anim::Read(n, ch).empty();
    ui.Diamond(g, { r.r - 20, cy - 10, r.r, cy + 10 }, "key:" + ch, here, any, [nodeId, ch, here, ms] {
        app().Guard("Keyframe", [&] {
            Node* t2 = app().doc.Find(nodeId);
            if (!t2) return;
            if (here) anim::RemoveKey(t2, ch, ms); else transform::AddKey(t2, ch, ms);
            app().Changed(here ? "Remove keyframe" : "Add keyframe");
        });
    }, here ? L"Removes the keyframe at the playhead." : L"Sets a keyframe at the playhead with this value. From then on, changing the value sets a keyframe where the playhead is.");
}

} // namespace fz
