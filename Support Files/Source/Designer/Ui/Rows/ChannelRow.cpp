// A settings row: A value that can be animated: its number and keyframe diamond.
#include "Ui/Rows/Rows.h"
#include "Tools/Modes.h"

namespace fz {

double PropertiesPanel::ChannelRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const std::string key = row.key;
    Rect r{ a.l + kPad, y, a.r - kPad, y };
    r.b = r.t + 28;
    const Spec s = ParseNum(row.spec);
    const double ms = app().PlayMs();
    const bool base = modes::Now() == modes::Mode::Preview;   // (not the moment's animated value)
    if (n->level == Level::Effect) {   // an Effect's opacity
        const auto keys = base ? std::vector<anim::Key>{} : anim::Read(n, key);
        const double v = anim::Evaluate(keys, anim::LocalTime(n, ms), n->PropNum(key, s.def));
        ChannelField(g, r, row.label, n->id, key, v, s.lo, s.hi, s.step, s.unit, [key, base](Node* t2, double nv) {
            if (base || anim::Read(t2, key).empty()) t2->PutProp(key, FormatNumber(nv, 2)); else anim::SetKey(t2, key, app().PlayMs(), nv);
        }, row.tip);
    } else {
        const bool size = key == "w" || key == "h";
        ChannelField(g, r, row.label, n->id, size ? "" : key, transform::Get(n, key, ms, base), s.lo, s.hi, s.step, s.unit,
                   [key, base](Node* t2, double nv) { transform::Set(t2, key, nv, app().PlayMs(), base); }, row.tip, key == "rotation");
    }
    return 30;
}

} // namespace fz
