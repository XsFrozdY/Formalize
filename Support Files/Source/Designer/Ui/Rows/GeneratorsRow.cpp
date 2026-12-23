// A settings row: Wave, and a spline through the points.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::GeneratorsRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const std::string key = row.key;
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    double w = (r.W() - 6) / 2;
    Rect wb{ r.l, r.t, r.l + w, r.b }, sb{ wb.r + 6, r.t, r.r, r.b };
    std::string id = n->id;
    ui.Button(g, wb, L"Wave", [id] {
        app().Guard("Wave", [&] {
            Node* t2 = app().doc.Find(id);
            if (!t2) return;
            if (!t2->shape) t2->shape = std::make_unique<Shape>();
            Rect box = t2->shape->points.empty() ? Rect{ 100, 100, 400, 160 } : t2->shape->Bounds();
            shapegen::Wave wv;
            wv.amplitude = t2->PropNum("wave.amplitude", box.H() / 2);
            wv.wavelength = t2->PropNum("wave.wavelength", 40);
            wv.spacing = t2->PropNum("wave.spacing", 0);
            wv.phase = t2->PropNum("wave.phase", 0);
            wv.skew = t2->PropNum("wave.skew", 0);
            wv.seed = (int)t2->PropNum("wave.seed", 0);
            wv.curved = t2->PropBool("wave.curved", true);
            shapegen::MakeWave(*t2->shape, box, wv);
            t2->PutProp("shape.kind", "wave");
            app().Changed("Wave");
        });
    }, false, true, L"Makes a wave in this shape's box. Its settings appear below.");
    ui.Button(g, sb, L"Spline through points", [id] {
        app().Guard("Spline", [&] {
            Node* t2 = app().doc.Find(id);
            if (!t2 || !t2->shape || t2->shape->points.size() < 2) return;
            std::vector<Vec2> pts;
            for (auto& p : t2->shape->points) pts.push_back(p.p);
            shapegen::SplineThrough(*t2->shape, pts, t2->shape->closed);
            RebuildBarPath(t2);
            app().Changed("Spline through points");
        });
    }, false, n->shape && n->shape->points.size() >= 2, L"Turns the points into a smooth curve through all of them.");
    double used = 30;
    if (n->Prop("shape.kind") == "wave") {
        struct P { const char* key; const wchar_t* label; double lo, hi, step, def; };
        static const P wp[] = { { "wave.amplitude", L"Amplitude", 0, 400, 1, 10 }, { "wave.wavelength", L"Wavelength", 4, 800, 1, 40 },
                                { "wave.spacing", L"Spacing", 0, 400, 1, 0 }, { "wave.phase", L"Phase", 0, 1, 1, 0 },
                                { "wave.skew", L"Skew", -2, 2, 0.05, 0 }, { "wave.seed", L"Random seed (0 = even)", 0, 999, 1, 0 } };
        for (auto& p : wp) {
            Rect sr{ r.l, y + used, r.r, y + used + 32 };
            std::string key = p.key;
            ui.Slider(g, sr, p.label, n->PropNum(p.key, p.def), p.lo, p.hi, p.step, L"", [id, key](double v, bool fin) {
                Node* t2 = app().doc.Find(id);
                if (!t2 || !t2->shape) return;
                t2->PutProp(key, FormatNumber(v, 2));
                shapegen::Wave wv;
                wv.amplitude = t2->PropNum("wave.amplitude", 10); wv.wavelength = t2->PropNum("wave.wavelength", 40);
                wv.spacing = t2->PropNum("wave.spacing", 0); wv.phase = t2->PropNum("wave.phase", 0);
                wv.skew = t2->PropNum("wave.skew", 0); wv.seed = (int)t2->PropNum("wave.seed", 0);
                wv.curved = t2->PropBool("wave.curved", true);
                Rect box = t2->shape->Bounds();
                box.t = box.Center().y - wv.amplitude; box.b = box.Center().y + wv.amplitude;
                shapegen::MakeWave(*t2->shape, box, wv);
                if (fin) app().Changed("Wave"); else app().Refresh();
            });
            used += 36;
        }
        Rect cr{ r.l, y + used, r.r, y + used + 26 };
        ui.Checkbox(g, cr, L"Curved", n->PropBool("wave.curved", true), [this, n](bool v) { Commit(n, "wave.curved", v ? "1" : "0"); });
        used += 28;
    }
    return used;
}

} // namespace fz
