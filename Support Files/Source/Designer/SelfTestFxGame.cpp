// Self-test (--selftest, and by itself --fx-check <folder>): every Effect of the library on a Circle
// Straight shape, as the game will show it (Export/FxBake.cpp: the vector pictures drawn over or instead of
// the Component), next to the Preview's own picture of the same moment. They have to look the same.
#include "SelfTestKit.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/EffectParams.h"
#include "Data/Elements.h"
#include "Export/FxBake.h"
#include "Export/GameSupport.h"
#include "Render/FxRender.h"
#include "Render/ImageOut.h"
#include "Render/ShapeGeo.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <nanosvg.h>
#include <nanosvgrast.h>

namespace fz::selftest::kit {

namespace {

// A ring's circle with a long straight out of its top right, in a gradient.
Shape CircleStraight() {
    Shape s;
    s.closed = true;
    auto put = [&](double x, double y) { PathPoint p; p.p = { x, y }; s.points.push_back(p); };
    for (int k = 0; k <= 30; ++k) { const double a = (-40 - k * 280.0 / 30) * 3.14159265 / 180; put(260 + 50 * std::cos(a), 250 + 50 * std::sin(a)); }
    put(330, 262); put(520, 262); put(532, 250); put(520, 218); put(330, 218);
    s.fill = Color::Rgb(0x2E7BD6);
    s.gradient.type = GradientType::Linear;
    s.gradient.from = { 0, 0 }; s.gradient.to = { 1, 0.4 };
    s.gradient.stops = { { 0, Color::Rgb(0x1B4FA8), 1 }, { 1, Color::Rgb(0x63C7F2), 1 } };
    s.strokeOn = true; s.stroke = Color::Rgb(0xE8D9A0); s.strokeWidth = 3;
    return s;
}

bool Raster(const std::string& svg, int w, int h, fxr::Img& out) {
    std::vector<char> buf(svg.begin(), svg.end());
    buf.push_back(0);
    NSVGimage* img = nsvgParse(buf.data(), "px", 96.f);
    if (!img) return false;
    NSVGrasterizer* r = nsvgCreateRasterizer();
    std::vector<unsigned char> px((size_t)w * h * 4);
    nsvgRasterize(r, img, 0, 0, 1, px.data(), w, h, w * 4);
    nsvgDeleteRasterizer(r);
    nsvgDelete(img);
    out = fxr::Img(w, h);
    for (size_t k = 0; k + 3 < px.size(); k += 4) { const float a = px[k + 3] / 255.f; for (int c = 0; c < 3; ++c) out.px[k + c] = px[k + c] / 255.f * a; out.px[k + 3] = a; }
    return true;
}

void Save(const std::wstring& path, const std::vector<fxr::Img>& cells, int across) {
    if (cells.empty()) return;
    const int w = cells[0].w, h = cells[0].h, rows = ((int)cells.size() + across - 1) / across;
    std::vector<BYTE> px((size_t)w * across * h * rows * 4, 255);
    for (size_t i = 0; i < cells.size(); ++i)
        for (int y = 0; y < std::min(h, cells[i].h); ++y)
            for (int x = 0; x < std::min(w, cells[i].w); ++x) {
                const float* p = cells[i].At(x, y);
                BYTE* q = &px[(((size_t)(i / across) * h + y) * w * across + (i % across) * w + x) * 4];
                for (int c = 0; c < 3; ++c) q[c] = (BYTE)std::clamp((p[2 - c] + 0.16f * (1 - p[3])) * 255.f, 0.f, 255.f);
            }
    std::vector<BYTE> png;
    if (imageout::EncodePng(w * across, h * rows, px, png)) paths::WriteFileAtomic(path, std::string(png.begin(), png.end()));
}

} // namespace

// Every kind; false when one looks different in game. report: a line per kind.
bool FxGameCheck(const std::wstring& folder, const std::string& only, std::string& report) {
    FZ_TRACE();
    bool good = true;
    paths::EnsureDir(folder);
    Document d;
    Node* ui = d.Create(Level::UI, nullptr, -1, "Effects");
    Node* wid = d.Create(Level::Widget, ui, -1, "Widget");
    Node* other = d.Create(Level::Component, wid, -1, "Matte");
    other->shape = std::make_unique<Shape>(CircleStraight());
    other->shape->Translate({ 40, 12 });
    Node* c = d.Create(Level::Component, wid, -1, "Plate");
    c->shape = std::make_unique<Shape>(CircleStraight());
    for (const std::string& entry : Split(fxp::Library(), ',')) {
        const std::string kind = entry.substr(entry.find('|') + 1);
        if (!only.empty() && kind != only) continue;
        c->children.clear();
        Node* fx = d.Create(Level::Effect, c, -1, "Fx");
        fx->PutProp("effect.kind", kind);
        if (kind == "matte") fx->PutProp("fx.layer", other->id);
        if (kind == "echo" || kind == "time.trails") c->PutProp("anim.x", "0:0:0;500:60:0;1000:0:0");
        else c->PutProp("anim.x", "");
        const fxbake::Way way = fxbake::WayOf(fx);
        if (way == fxbake::Way::Live || way == fxbake::Way::Look) { report += kind + ": " + (way == fxbake::Way::Live ? "played by the addon itself\n" : "drawn with its Component\n"); if (way == fxbake::Way::Live) continue; fx->PutProp("anim.trigger", "event"); fx->PutProp("anim.event", "casting"); }
        const DWORD t0 = GetTickCount();
        const fxbake::Baked b = fxbake::Bake(d, c);
        const DWORD took = GetTickCount() - t0;
        if (way == fxbake::Way::Particles) {
            const bool ok = b.particles.size() == 1 && b.particles[0].fields.size() > 40;
            good = good && ok;
            report += kind + ": " + (ok ? "particles, " + b.particles[0].look : std::string("FAIL no particles")) + "\n";
            continue;
        }
        if (b.steps.size() != 1 || (kind != "posterizetime" && b.steps[0].svg.empty())) { good = false; report += kind + ": FAIL no pictures\n"; continue; }
        const fxbake::Steps& s = b.steps[0];
        size_t bytes = 0;
        for (const std::string& v : s.svg) bytes += v.size();
        fxr::Scene sc;
        sc.bounds = c->shape->Bounds();
        sc.bounds = { sc.bounds.l - 1.5, sc.bounds.t - 1.5, sc.bounds.r + 1.5, sc.bounds.b + 1.5 };
        sc.poseAt = [&](double at) { return anim::PoseAt(c, at, [](const Node* n) { return n->shape ? n->shape->Bounds() : Rect{}; }); };
        sc.find = [&](const std::string& id) { return d.Find(id); };
        sc.draw = [&](Gfx& g, int, double) { DrawShape(g, *c->shape, 1.f); };
        sc.drawOther = [](Gfx& g, const Node* o) { DrawShape(g, *o->shape, 1.f); };
        double worst = 0;
        std::vector<fxr::Img> cells;
        const size_t n = s.at.size();
        const bool there = kind == "displace" || kind == "fractal";   // (plays there and back: its second half is another moment)
        for (size_t at : { n / 6, n / 3, there ? n * 9 / 20 : n * 3 / 5 }) {
            fxr::Img want, base, over;
            const double ms = s.at[at].first;
            fxr::Compose(want, c, { fx }, sc, s.box, 1, ms);
            fxr::Compose(base, c, {}, sc, s.box, 1, ms);
            if (!Raster(s.svg[(size_t)s.at[at].second], want.w, want.h, over)) { worst = 9; break; }
            fxr::Img got = s.replace ? over : base;
            if (!s.replace) for (size_t k = 0; k < got.px.size(); ++k) got.px[k] = over.px[k] + got.px[k] * (1 - over.px[k / 4 * 4 + 3]);
            double sum = 0, area = 0;
            for (size_t k = 0; k + 3 < got.px.size(); k += 4) {
                if (want.px[k + 3] < 0.02f && got.px[k + 3] < 0.02f) continue;
                area += 1;
                for (int q = 0; q < 4; ++q) sum += std::fabs(want.px[k + q] - got.px[k + q]) / 4;
            }
            worst = std::max(worst, area > 0 ? sum / area : 0);
            cells.push_back(want); cells.push_back(got);
        }
        Save(paths::Join(folder, L"fx_" + Widen(kind) + L".png"), cells, 2);
        // (grain of single pixels can't be told apart in shapes: only its overall look)
        const double limit = kind == "noise" || kind == "fractal" ? 0.12 : 0.05;
        const bool ok = worst <= limit;
        good = good && ok;
        report += kind + ": " + (ok ? "" : "FAIL ") + FormatNumber(worst * 100, 2) + " % off, " + std::to_string(s.svg.size()) + " pictures (" + std::to_string(bytes / 1024 / std::max<size_t>(1, s.svg.size())) + " KB each), " +
                  (s.replace ? "instead of it" : "over it") + ", " + FormatNumber(s.total, 0) + " ms, made in " + std::to_string(took) + " ms\n";
    }
    return good;
}

// Every Effect that makes a picture, moved, scaled and turned: each of the three has to show, the Component stays
// where it is, and the game is sent the moved one.
bool FxMoveCheck(const std::wstring& folder, std::string& report) {
    FZ_TRACE();
    bool good = true;
    paths::EnsureDir(folder);
    Document d;
    Node* wid = d.Create(Level::Widget, d.Create(Level::UI, nullptr, -1, "Effects"), -1, "Widget");
    Node* c = d.Create(Level::Component, wid, -1, "Plate");
    c->shape = std::make_unique<Shape>(CircleStraight());
    fxr::Scene sc;
    sc.bounds = c->shape->Bounds();
    sc.poseAt = [](double) { return anim::Pose{}; };
    sc.draw = [&](Gfx& g, int, double) { DrawShape(g, *c->shape, 1.f); };
    const Rect box{ sc.bounds.l - 160, sc.bounds.t - 160, sc.bounds.r + 160, sc.bounds.b + 160 };
    for (const std::string& entry : Split(fxp::Library(), ',')) {
        const std::string kind = entry.substr(entry.find('|') + 1);
        if (!fxp::Placed(kind)) continue;
        std::vector<fxr::Img> cells;
        const auto show = [&](const char* key, const char* value, bool turned) {
            c->children.clear();
            Node* fx = d.Create(Level::Effect, c, -1, "Fx");
            fx->PutProp("effect.kind", kind);
            if (turned) fx->PutProp("fx.moveturn", "35");   // (a level wipe moved up looks the same)
            if (key) fx->PutProp(key, value);
            fxr::Img out;
            fxr::Compose(out, c, { fx }, sc, box, 1, 700);
            cells.push_back(out);
            if (key && (kind == "glow" || kind == "shadow") && fxbake::WayOf(fx) != fxbake::Way::Steps) return std::string(" (not sent)");
            if (key && fxbake::WayOf(fx) == fxbake::Way::Particles) {
                const fxbake::Baked b = fxbake::Bake(d, c);
                const std::string name = std::string(key).substr(3) + "=" + value;
                if (b.particles.empty() || b.particles[0].fields.find(name) == std::string::npos) return std::string(" (not sent)");
            }
            return std::string();
        };
        show(nullptr, nullptr, false);
        show(nullptr, nullptr, true);
        std::string bad;
        const std::pair<const char*, const char*> kAll[] = { { "fx.movex", "47" }, { "fx.movey", "33" }, { "fx.movescale", "50" }, { "fx.moveturn", "35" } };
        for (auto& [key, value] : kAll) {
            const bool by = std::string(key) == "fx.movex" || std::string(key) == "fx.movey";
            bad += show(key, value, by);
            double sum = 0;
            for (size_t k = 0; k < cells[0].px.size(); ++k) sum += std::fabs(cells.back().px[k] - cells[by ? 1 : 0].px[k]);
            if (sum < 20) bad += std::string(" ") + key;
        }
        Save(paths::Join(folder, L"moved_" + Widen(kind) + L".png"), cells, 6);
        good = good && bad.empty();
        report += "moved " + kind + ": " + (bad.empty() ? "ok" : "FAIL" + bad) + "\n";
    }
    return good;
}

void AddFxGameSteps() {
    FZ_TRACE();
    // the ready-made ones go onto the selected Component, one undo each, and every one plays in game
    S.steps.push_back([] {
        App& a = app();
        const std::string kept = a.doc.ToJson().Dump();
        Node* wid = a.doc.Create(Level::Widget, nullptr, -1, "Ready-made");
        Node* c = a.doc.Create(Level::Component, wid, -1, "Plate");
        c->shape = std::make_unique<Shape>(CircleStraight());
        const std::string id = c->id;
        a.Changed("Test");
        int files = 0;
        std::string bad;
        std::error_code ec;
        for (auto it = std::filesystem::recursive_directory_iterator(paths::Support(L"Presets\\Elements\\9 VFX"), ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
            if (it->path().extension() != L".fpf") continue;
            ++files;
            a.Select(a.doc.Find(id));
            const bool in = elements::Insert(it->path().wstring());
            Node* n = a.doc.Find(id);
            if (!in || !n || n->children.empty()) { bad += Narrow(it->path().stem().wstring()) + "; "; continue; }
            for (auto& fx : n->children) if (fx->support) {   // a shape: an Effect beside it has to use it
                if (std::none_of(n->children.begin(), n->children.end(), [&](const auto& o) { return !o->support && o->Prop("fx.graphic") == fx->id; })) bad += fx->name + " (its shape is used by nothing); ";
            } else if (const auto v = gamesupport::ForEffect(fx.get()); !v.plays) bad += fx->name + ": " + Narrow(v.how) + "; ";
            a.Undo();
            if (Node* n2 = a.doc.Find(id); !n2 || !n2->children.empty()) bad += Narrow(it->path().stem().wstring()) + " (undo); ";
        }
        a.SelectNone();
        const bool none = !elements::Insert(paths::Support(L"Presets\\Elements\\9 VFX\\4 Light\\1 Soft Glow.fpf"));
        Check(files >= 26 && bad.empty() && none, "VFX: the ready-made Effects (" + std::to_string(files) + ") go onto the selected Component and play in game", bad);
        Json j;
        std::string err;
        if (Json::Parse(kept, j)) a.doc.FromJson(j, err);
        a.hist.Reset();
        a.Refresh();
    });
    S.steps.push_back([] {
        std::string report;
        const bool ok = FxGameCheck(paths::Join(S.folder, L"Effects"), "", report);
        paths::WriteFileAtomic(paths::Join(S.folder, L"effects_in_game.txt"), report);
        Check(ok, "every Effect looks the same in game as in the Preview", report);
        std::string moved;
        const bool all = FxMoveCheck(paths::Join(S.folder, L"Effects"), moved);
        Check(all, "every Effect that makes a picture can be moved, scaled and turned", moved);
    });
}

} // namespace fz::selftest::kit
