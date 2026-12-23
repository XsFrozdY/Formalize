// A settings row: The gradient's stops.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::GradientStopsRow(Gfx& g, const PropRow&, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    Shape* s = n->shape.get();
    if (!s) return 0;
    double used = 0;
    for (size_t i = 0; i < s->gradient.stops.size(); ++i) {
        GradientStop st = s->gradient.stops[i];
        Rect sr{ r.l, y + used, r.l + r.W() * 0.5 - 4, y + used + 32 };
        std::string id = n->id;
        ui.Slider(g, sr, L"Stop " + std::to_wstring(i + 1), st.offset * 100, 0, 100, 1, L"%", [id, i](double v, bool fin) {
            Node* t2 = app().doc.Find(id);
            if (!t2 || !t2->shape || i >= t2->shape->gradient.stops.size()) return;
            t2->shape->gradient.stops[i].offset = v / 100;
            if (fin) app().Changed("Gradient stop"); else app().Refresh();
        });
        Rect cr{ sr.r + 8, y + used + 4, r.r - 26, y + used + 28 };
        ui.ColorField(g, cr, L"", st.color.WithAlpha((float)st.opacity), [id, i](Color c) {
            Node* t2 = app().doc.Find(id);
            if (!t2 || !t2->shape || i >= t2->shape->gradient.stops.size()) return;
            t2->shape->gradient.stops[i].color = c.WithAlpha(1);
            t2->shape->gradient.stops[i].opacity = c.a;
            app().Changed("Gradient stop");
        });
        Rect xr{ r.r - 22, y + used + 6, r.r, y + used + 26 };
        ui.Button(g, xr, L"\u00D7", [id, i] {
            Node* t2 = app().doc.Find(id);
            if (!t2 || !t2->shape || t2->shape->gradient.stops.size() <= 2) return;
            t2->shape->gradient.stops.erase(t2->shape->gradient.stops.begin() + (long)i);
            app().Changed("Remove gradient stop");
        }, false, s->gradient.stops.size() > 2, L"Removes this stop (a gradient keeps at least two).");
        used += 36;
    }
    Rect ab{ r.l, y + used, r.r, y + used + 26 };
    std::string id = n->id;
    ui.Button(g, ab, L"+ Add stop", [id] {
        Node* t2 = app().doc.Find(id);
        if (!t2 || !t2->shape) return;
        auto& st = t2->shape->gradient.stops;
        GradientStop ns{ 0.5, st.empty() ? Color::Rgb(0xFFFFFF) : st.back().color, 1 };
        st.push_back(ns);
        std::sort(st.begin(), st.end(), [](const GradientStop& x, const GradientStop& z) { return x.offset < z.offset; });
        app().Changed("Add gradient stop");
    });
    return used + 30;
}

} // namespace fz
