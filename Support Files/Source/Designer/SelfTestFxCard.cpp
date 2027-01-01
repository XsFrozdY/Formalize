// Self-test (and by itself --card-check <report file>): every Effect with every choice it has, moved, half see-through and at
// several sizes, once by the processor and once by the graphics card (Render/FxCard.h). Both have to give the same picture,
// the card has to have done the work, and the time of both is written down. Then the card is taken away and comes back.
#include "SelfTestKit.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/EffectParams.h"
#include "Render/Card.h"
#include "Render/FxCard.h"
#include "Render/ShapeGeo.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace fz::selftest::kit {

namespace {

double Now() {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000 / (double)f.QuadPart;
}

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
    s.gradient.stops = { { 0, Color::Rgb(0x1B4FA8), 1 }, { 1, Color::Rgb(0x63C7F2), 0.8 } };
    s.strokeOn = true; s.stroke = Color::Rgb(0xE8D9A0); s.strokeWidth = 3;
    return s;
}

struct Apart { double mean = 0, worst = 0, off = 0; };   // 0..1; off: the share of pixels more than 3/255 apart
Apart Between(const fxr::Img& a, const fxr::Img& b) {
    Apart r;
    size_t n = 0, wide = 0;
    for (size_t k = 0; k + 3 < a.px.size(); k += 4) {
        double most = 0;
        for (int q = 0; q < 4; ++q) {   // as they are shown
            const double x = std::clamp(a.px[k + q], 0.f, 1.f), y = std::clamp(b.px[k + q], 0.f, 1.f);
            most = std::max(most, std::isfinite(a.px[k + q]) && std::isfinite(b.px[k + q]) ? std::fabs(x - y) : 1.0);
        }
        r.mean += most; r.worst = std::max(r.worst, most); wide += most > 3.0 / 255; ++n;
    }
    if (n) { r.mean /= (double)n; r.off = (double)wide / (double)n; }
    return r;
}
} // namespace

bool FxCardCheck(std::string& report) {
    FZ_TRACE();
    if (!card::On()) { report = "No graphics card that can do it here: the processor does the Effects.\n"; return true; }
    report = "Card: " + Narrow(card::Name()) + "\n";
    const auto before = fxr::oncard::Used();
    Document d;
    Node* wid = d.Create(Level::Widget, d.Create(Level::UI, nullptr, -1, "Effects"), -1, "Widget");
    Node* other = d.Create(Level::Component, wid, -1, "Matte");
    other->shape = std::make_unique<Shape>(CircleStraight());
    other->shape->Translate({ 40, 12 });
    Node* c = d.Create(Level::Component, wid, -1, "Plate");
    c->shape = std::make_unique<Shape>(CircleStraight());
    fxr::Scene sc;
    sc.bounds = c->shape->Bounds();
    sc.poseAt = [&](double at) { return anim::PoseAt(c, at, [](const Node* n) { return n->shape ? n->shape->Bounds() : Rect{}; }); };
    sc.find = [&](const std::string& id) { return d.Find(id); };
    sc.draw = [&](Gfx& g, int, double) { DrawShape(g, *c->shape, 1.f); };
    sc.drawOther = [](Gfx& g, const Node* o) { DrawShape(g, *o->shape, 1.f); };
    const double pad = 60;
    const Rect box{ sc.bounds.l - pad, sc.bounds.t - pad, sc.bounds.r + pad, sc.bounds.b + pad };
    const Vec2 origin{ box.l, box.t };
    std::map<int, fxr::Img> plain;   // by scale in hundredths
    for (const double s : { 1.0, 1.37 }) if (!fxr::Compose(plain[(int)(s * 100)], c, {}, sc, box, s, 0)) { report += "FAIL nothing to work on\n"; return false; }
    bool good = true;
    int tried = 0;
    std::string bad;
    for (const std::string& entry : Split(fxp::Library(), ',')) {
        const std::string kind = entry.substr(entry.find('|') + 1);
        double own = 0, cards = 0, worst = 0;
        int of = 0;
        const auto one = [&](const std::vector<std::pair<std::string, std::string>>& set, double s, double ms) {
            c->children.clear();
            Node* shape = d.Create(Level::Effect, c, -1, "Shape");
            shape->support = true;
            shape->shape = std::make_unique<Shape>(CircleStraight());
            Node* fx = d.Create(Level::Effect, c, -1, "Fx");
            fx->PutProp("effect.kind", kind);
            if (kind == "matte") fx->PutProp("fx.layer", other->id);
            c->PutProp("anim.x", kind == "echo" || kind == "time.trails" ? "0:0:0;500:60:0;1000:0:0" : "");
            std::string what;
            for (const auto& [k, v] : set) { fx->PutProp(k, v == "@shape" ? shape->id : v); what += " " + k + "=" + v; }
            fxr::Img a, b = plain[(int)(s * 100)];
            double t = Now();
            if (!fxr::Compose(a, c, { fx }, sc, box, s, ms)) return;
            own += Now() - t;
            t = Now();
            const bool did = fxr::oncard::Work(b, c, { fx }, sc, ms, s, origin, pad);
            cards += Now() - t;
            ++tried; ++of;
            const Apart x = did ? Between(a, b) : Apart{ 1, 1, 1 };
            worst = std::max(worst, x.mean);
            // a hard edge (a square wave, a block's side, a pixel's own noise) may fall on the next pixel
            const bool same = did && x.mean < 0.6 / 255 && x.off < 0.006;
            if (!same) { good = false; bad += "FAIL " + kind + what + " at " + std::to_string((int)ms) + " ms, scale " + std::to_string(s).substr(0, 4) + (did ? "" : ": not done") + ": mean " + std::to_string(x.mean * 255).substr(0, 6) + "/255, " + std::to_string(x.off * 100).substr(0, 5) + " % apart, worst " + std::to_string((int)(x.worst * 255)) + "/255\n"; }
        };
        for (const double ms : { 130.0, 700.0, 1910.0 }) one({}, 1, ms);
        one({}, 1.37, 700);
        one({ { "opacity", "45" } }, 1, 700);
        one({ { "effect.clip", "1" } }, 1, 700);
        if (fxp::Placed(kind)) one({ { "fx.movex", "21" }, { "fx.movey", "-13" }, { "fx.movescale", "80" }, { "fx.moveturn", "25" } }, 1, 700);
        const std::vector<fxp::Param> params = fxp::For(kind);
        for (const fxp::Param& p : params) {
            std::vector<std::pair<std::string, std::string>> with;
            if (!p.when.empty() && p.when.find('=') != std::string::npos) with.push_back({ p.when.substr(0, p.when.find('=')), Split(p.when.substr(p.when.find('=') + 1), '/')[0] });
            if (p.kind == fxp::Kind::Choice) for (const std::string& ch : Split(p.choices, ',')) { auto w = with; w.push_back({ p.key, ch.substr(0, ch.find('=')) }); one(w, 1, 700); }
            else if (p.kind == fxp::Kind::Check) for (const char* v : { "0", "1" }) { auto w = with; w.push_back({ p.key, v }); one(w, 1, 700); }
            else if (p.key == "fx.graphic") { auto w = with; w.push_back({ p.key, "@shape" }); one(w, 1, 700); }
        }
        char line[200];
        std::snprintf(line, sizeof line, "%-18s %3d ways  %6.2f ms by the processor  %6.2f ms with the card (there and back)  apart %.3f/255\n", kind.c_str(), of, own / std::max(1, of), cards / std::max(1, of), worst * 255);
        report += line;
    }
    const auto after = fxr::oncard::Used();
    const bool used = after.steps - before.steps > (unsigned long long)tried;
    report += bad + std::to_string(tried) + " pictures compared, " + std::to_string(after.steps - before.steps) + " steps done on the card\n";
    if (!used) { good = false; report += "FAIL the card did not do them\n"; }
    // Taken away: what was made on it is let go, and it is found again.
    card::Lost();
    const fxr::Img was = plain[100];
    c->children.clear();
    Node* fx = d.Create(Level::Effect, c, -1, "Fx");
    fx->PutProp("effect.kind", "glow");
    fxr::Img a, b = was;
    const bool again = fxr::Compose(a, c, { fx }, sc, box, 1, 700) && fxr::oncard::Work(b, c, { fx }, sc, 700, 1, origin, pad) && Between(a, b).mean < 0.6 / 255;
    report += again ? "The card was lost and is used again\n" : "FAIL after the card was lost\n";
    return good && again;
}

void AddFxCardSteps() {
    FZ_TRACE();
    S.steps.push_back([] {
        std::string report;
        const bool ok = FxCardCheck(report);
        paths::WriteFileAtomic(paths::Join(S.folder, L"effects_on_card.txt"), report);
        Check(ok, "every Effect looks the same by the graphics card as by the processor", report);
    });
}

} // namespace fz::selftest::kit
