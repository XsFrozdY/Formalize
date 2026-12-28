// The self-test's part for the front of a bar's fill (FZ_TEST_ONLY=front): on straight, slanted, curved, angled,
// S-shaped, very short, closed and irregular paths, from 0 to 100 % and back, on clean, noisy and resampled lines.
#include "SelfTestKit.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Export/Layout/Model.h"
#include "Tools/BarPath.h"
#include "Ui/Presets.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>

namespace fz::selftest::kit {

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Bar {
    std::string name;
    Shape shape;
    OutlinePos from, to;
    int turns = 0;        // how often the front's turning may change its way (an S does it once)
    std::vector<Vec2> centre;   // the line it was drawn along (empty: not checked)
};

Shape Outline(const std::vector<Vec2>& pts) {
    Shape s;
    s.closed = true;
    for (Vec2 p : pts) { PathPoint q; q.p = p; s.points.push_back(q); }
    return s;
}

// A band along a line, square at both ends (mitred bends). `rough` shakes the outline by that much.
Bar Along(const char* name, const std::vector<Vec2>& c, double width, int turns, double rough = 0) {
    std::vector<Vec2> top, bottom;
    unsigned seed = 7;
    const auto shake = [&] { seed = seed * 1103515245u + 12345u; return ((seed >> 16) % 1000 / 500.0 - 1.0) * rough; };
    for (size_t i = 0; i < c.size(); ++i) {
        const Vec2 a = i ? c[i] - c[i - 1] : c[i + 1] - c[i], b = i + 1 < c.size() ? c[i + 1] - c[i] : a;
        const Vec2 na{ -a.y / a.Len(), a.x / a.Len() }, nb{ -b.y / b.Len(), b.x / b.Len() };
        Vec2 m = na + nb;
        m = m * (1 / std::max(1e-9, m.Len()));
        const double h = width / 2 / std::max(0.3, m.x * na.x + m.y * na.y);
        top.push_back(c[i] + m * (h + shake()));
        bottom.push_back(c[i] - m * (h + shake()));
    }
    const int n = (int)c.size();
    std::vector<Vec2> all = top;
    all.insert(all.end(), bottom.rbegin(), bottom.rend());
    return { name, Outline(all), { 2 * n - 1, 0.5 }, { n - 1, 0.5 }, turns, rough > 0 ? std::vector<Vec2>{} : c };
}

std::vector<Vec2> Arc(Vec2 mid, double r, double from, double to, int n) {
    std::vector<Vec2> c;
    for (int k = 0; k <= n; ++k) { const double t = (from + (to - from) * k / n) * kPi / 180; c.push_back({ mid.x + r * std::cos(t), mid.y - r * std::sin(t) }); }
    return c;
}

std::vector<Bar> Bars() {
    FZ_TRACE();
    std::vector<Bar> v;
    v.push_back(Along("straight", { { 100, 100 }, { 700, 100 } }, 40, 0));
    v.push_back(Along("slanted", { { 100, 400 }, { 640, 130 } }, 40, 0));
    v.push_back({ "slanted with upright ends", Outline({ { 100, 380 }, { 700, 100 }, { 700, 150 }, { 100, 430 } }), { 3, 0.5 }, { 1, 0.5 }, 0, { { 100, 405 }, { 700, 125 } } });
    v.push_back(Along("curved", Arc({ 400, 500 }, 320, 160, 20, 48), 50, 0));
    v.push_back(Along("angled", { { 100, 400 }, { 350, 400 }, { 600, 180 }, { 860, 180 } }, 36, 1));
    v.push_back(Along("square corner", { { 100, 100 }, { 420, 100 }, { 420, 420 } }, 44, 0));
    {
        std::vector<Vec2> s;
        for (int k = 0; k <= 48; ++k) { const double u = k / 48.0; s.push_back({ 100 + 620 * u, 200 + 240 * u * u * (3 - 2 * u) }); }
        v.push_back(Along("S-shaped", s, 46, 1));
    }
    v.push_back(Along("very short", { { 100, 100 }, { 112, 100 } }, 10, 0));
    v.push_back(Along("closed ring", Arc({ 400, 400 }, 200, 90, -270 + 0.4, 96), 44, 0));
    {   // drawn by hand: the outline steps and shakes along a gentle wave
        std::vector<Vec2> s;
        for (int k = 0; k <= 60; ++k) { const double u = k / 60.0; s.push_back({ 100 + 800 * u, 300 + 60 * std::sin(u * kPi * 1.5) }); }
        v.push_back(Along("irregular", s, 50, 2, 3.0));
        s.clear();
        for (int k = 0; k <= 30; ++k) { s.push_back({ 100.0 + 20 * k, 400.0 - 8 * k }); if (k < 30) s.push_back({ 118.0 + 20 * k, 400.0 - 8 * k }); }
        std::vector<Vec2> up, down;
        for (Vec2 q : s) { up.push_back({ q.x, q.y - 20 }); down.push_back({ q.x, q.y + 20 }); }
        std::vector<Vec2> all = up;
        all.insert(all.end(), down.rbegin(), down.rend());
        v.push_back({ "slant drawn in steps", Outline(all), { (int)all.size() - 1, 0.5 }, { (int)up.size() - 1, 0.5 }, 0, {} });
    }
    {   // Circle Straight's bar: round the portrait, an S-bend, a long straight
        std::vector<Vec2> c = Arc({ 515, 540 }, 295, -4, -270, 60);
        const Vec2 top = c.back();
        for (int k = 1; k <= 14; ++k) { const double u = k / 14.0; c.push_back({ top.x + (860 - top.x) * u, top.y + (370 - top.y) * (u * u * (3 - 2 * u)) }); }
        for (int k = 1; k <= 12; ++k) c.push_back({ 860 + 885 * k / 12.0, 370 });
        v.push_back(Along("Circle Straight", c, 30, 2));
    }
    {   // Path_example: a "/" start, a run, an S-bend, a run, a "\" end
        std::vector<Vec2> p{ { 215, 210 } };
        const auto step = [](double u) { return u * u * (3 - 2 * u); };
        for (int k = 0; k <= 24; ++k) { const double u = k / 24.0; p.push_back({ 615 + 650 * u, 210 + 300 * step(u) }); }
        p.push_back({ 1630, 510 });
        p.push_back({ 1825, 680 });
        for (int k = 0; k <= 24; ++k) { const double u = 1 - k / 24.0; p.push_back({ 530 + 655 * u, 380 + 300 * step(u) }); }
        p.push_back({ 80, 380 });
        v.push_back({ "Path_example", Outline(p), { (int)p.size() - 1, 0.5 }, { 26, 0.5 }, 3, {} });
    }
    return v;
}

double Deg(double rad) { return rad * 180 / kPi; }
double Turn(sx::Pt a, sx::Pt b) { return Deg(std::atan2(a.x * b.y - a.y * b.x, a.x * b.x + a.y * b.y)); }

struct Cut {
    sx::Shape region, line;
    sx::Pt At(double f, sx::Pt* where = nullptr) const { sx::Pt p, d; sx::FrontAt({ &region }, line, f, p, d); if (where) *where = p; return d; }
    std::vector<sx::Poly> Fill(double f) const { std::vector<sx::Poly> v; sx::FillAlongPath({ &region }, line, f, v); return v; }
};

double Area(const std::vector<sx::Poly>& v) { double a = 0; for (auto& p : v) a += std::fabs(sx::PolyArea(p)); return a; }

int Winding(const sx::Poly& p, sx::Pt q) {
    int n = 0;
    for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
        if ((p[i].y > q.y) != (p[j].y > q.y) && q.x < (p[j].x - p[i].x) * (q.y - p[i].y) / (p[j].y - p[i].y) + p[i].x) n ^= 1;
    return n;
}

std::string Num(double v) { char b[32]; snprintf(b, sizeof b, "%.1f", v); return b; }

// What the game shows at that fraction: whole slices, and the one the front is in wiped straight across or, where
// the front is turned, faded in (`alpha`: how far; half in counts as there) (Kinds/BarPieces.lua).
std::vector<sx::Poly> InGame(const std::vector<sx::Slice>& slices, double f, std::vector<double>* alpha = nullptr) {
    std::vector<sx::Poly> out;
    for (auto& s : slices) {
        const double v = std::clamp((f - s.f0) / (s.f1 - s.f0), 0.0, 1.0);
        if (v <= 0) continue;
        if (s.fade) {
            if (!alpha && v < 0.5) continue;
            for (auto& pc : s.pieces) { out.push_back(pc.second); if (alpha) alpha->push_back(v); }
            continue;
        }
        double nx = 0, ny = 0, c = 0;
        if (s.dir == L"RIGHT") { nx = 1; c = s.x0 + (s.x1 - s.x0) * v; }
        else if (s.dir == L"LEFT") { nx = -1; c = -(s.x1 - (s.x1 - s.x0) * v); }
        else if (s.dir == L"DOWN") { ny = 1; c = s.y0 + (s.y1 - s.y0) * v; }
        else { ny = -1; c = -(s.y1 - (s.y1 - s.y0) * v); }
        for (auto& pc : s.pieces) { sx::Poly p = v >= 1 ? pc.second : sx::ClipHalfPlane(pc.second, nx, ny, c, true); if (p.size() >= 3) { out.push_back(p); if (alpha) alpha->push_back(1); } }
    }
    return out;
}

} // namespace

void AddFrontSteps() {
    FZ_TRACE();
    S.steps.push_back([] {
        for (Bar& b : Bars()) {
            b.shape.pathStart = b.from; b.shape.pathEnd = b.to;
            const std::vector<Vec2> path = MakeBarPath(b.shape, b.from, b.to);
            const Cut cut{ sx::ShapeFromDesigner(b.shape), sx::PathFromDesigner(path) };
            const int n = 400;
            std::string bad;

            // up and down: the same front at the same percentage
            std::vector<sx::Pt> dir((size_t)n + 1), at((size_t)n + 1);
            for (int i = 0; i <= n; ++i) dir[(size_t)i] = cut.At((double)i / n, &at[(size_t)i]);
            for (int i = n; i >= 0; --i) { sx::Pt p; const sx::Pt d = cut.At((double)i / n, &p); if (d.x != dir[(size_t)i].x || d.y != dir[(size_t)i].y || p.x != at[(size_t)i].x || p.y != at[(size_t)i].y) { bad += "another front on the way down; "; break; } }

            // no jumps, no swinging to and fro
            double jump = 0, turned = 0, peak = 0;
            int flips = 0, way = 0;
            for (int i = 1; i <= n; ++i) {
                const double t = Turn(dir[(size_t)i - 1], dir[(size_t)i]);
                jump = std::max(jump, std::fabs(t));
                turned += t;
                const double back = way >= 0 ? peak - turned : turned - peak;
                if (way == 0) { if (std::fabs(turned) > 1.5) { way = turned > 0 ? 1 : -1; peak = turned; } }
                else if (back > 1.5) { ++flips; way = -way; peak = turned; }
                else if (back < 0) peak = turned;
            }
            if (jump > 6) bad += "the front jumps by " + Num(jump) + " degrees; ";
            if (flips > b.turns) bad += "it swings to and fro " + std::to_string(flips) + " times (" + std::to_string(b.turns) + " bends the other way); ";

            // a little noise on the line, or other points along it, hardly turns it
            const auto off = [&](const std::vector<Vec2>& other) {
                const Cut c2{ cut.region, sx::PathFromDesigner(other) };
                double w = 0;
                for (int i = 0; i <= n; i += 2) w = std::max(w, std::fabs(Turn(dir[(size_t)i], c2.At((double)i / n))));
                return w;
            };
            std::vector<Vec2> noisy = path, fewer;
            for (size_t i = 1; i + 1 < noisy.size(); ++i) noisy[i] = noisy[i] + Vec2{ i % 2 ? 0.3 : -0.3, i % 3 ? -0.3 : 0.3 };
            fewer = MakeBarPath(b.shape, b.from, b.to, 44);
            const double dn = off(noisy), df = std::max(off(fewer), off(MakeBarPath(b.shape, b.from, b.to, 128)));
            // drawn without curves: the line is the one it was drawn along, straight pieces and corners
            double astray = 0;
            for (const Vec2& q : path) {
                double d = b.centre.empty() ? 0 : 1e18;
                for (size_t i = 0; i + 1 < b.centre.size(); ++i) {
                    const Vec2 a = b.centre[i], ab = b.centre[i + 1] - a;
                    const double t = std::clamp(((q - a).x * ab.x + (q - a).y * ab.y) / (ab.x * ab.x + ab.y * ab.y), 0.0, 1.0);
                    d = std::min(d, Dist(q, a + ab * t));
                }
                astray = std::max(astray, d);
            }
            if (astray > 1.5) bad += "its line leaves the middle by " + Num(astray) + " px; ";
            if (dn > 4) bad += "noise turns the front by " + Num(dn) + " degrees; ";
            if (df > 4) bad += "other points turn it by " + Num(df) + " degrees; ";

            // empty at 0, full at 100, nothing lost or crossed on the way
            const double whole = std::fabs(sx::PolyArea([&] { bool c = false; return sx::Flatten(cut.region, c); }()));
            if (!cut.Fill(0).empty()) bad += "something shows at 0 %; ";
            if (std::fabs(Area(cut.Fill(1)) - whole) > whole * 1e-9) bad += "100 % isn't the whole shape (" + Num(Area(cut.Fill(1)) / whole * 100) + "); ";
            if (const double a = Area(cut.Fill(0.99999)); std::fabs(a - whole) > whole * 0.004) bad += "just under 100 % shows " + Num(a / whole * 100) + " % of the shape; ";
            const Rect box = b.shape.Bounds();
            bool cl = false;
            const sx::Poly poly = sx::Flatten(cut.region, cl);
            std::vector<std::pair<sx::Pt, bool>> grid;
            for (double y = box.t + 1.37; y < box.b; y += std::max(1.3, std::min(3.1, box.H() / 60))) for (double x = box.l + 1.13; x < box.r; x += std::max(1.3, std::min(3.7, box.W() / 90))) if (Winding(poly, { x, y })) grid.push_back({ { x, y }, false });
            int lost = 0, twice = 0;
            for (int i = 1; i <= 100; ++i) {
                const std::vector<sx::Poly> now = cut.Fill(i / 100.0);
                for (auto& g : grid) {
                    int in = 0;
                    for (auto& p : now) in += Winding(p, g.first);
                    if (g.second && !in) ++lost;
                    if (in > 1) ++twice;
                    g.second = in > 0;
                }
            }
            for (auto& g : grid) if (!g.second) ++lost;
            if (lost > 0) bad += "fronts cross: " + std::to_string(lost) + " spots go dark again or never fill; ";
            if (twice > (int)grid.size() / 200) bad += std::to_string(twice) + " spots are filled twice; ";

            // the game's slices follow the same front
            std::vector<sx::Slice> slices;
            double len = 0, worst = 0, sum = 0;
            std::wstring note;
            sx::SliceAlongPath({ &cut.region }, cut.line, slices, len, note);
            std::vector<double> parts;
            for (auto& s : slices) parts.push_back(Area(cut.Fill(s.f1)) - Area(cut.Fill(s.f0)));
            for (int i = 1; i < 60; ++i) {
                const double f = (i + 0.37) / 60;
                double lit = 0;
                for (size_t k = 0; k < slices.size(); ++k) {   // (each slice by its own part: they overlap a little)
                    const sx::Slice& s = slices[k];
                    if (f <= s.f0) continue;
                    std::vector<double> alpha;
                    double all = 0, now = 0;
                    for (auto& pc : s.pieces) all += std::fabs(sx::PolyArea(pc.second));
                    const std::vector<sx::Poly> have = InGame({ s }, f, &alpha);
                    for (size_t q = 0; q < have.size(); ++q) now += std::fabs(sx::PolyArea(have[q])) * alpha[q];
                    lit += now / all * parts[k];
                }
                const double off1 = std::fabs(lit - Area(cut.Fill((i + 0.37) / 60))) / whole * len;   // px of the line the two are apart
                worst = std::max(worst, off1); sum += off1 / 59;
            }
            Check(bad.empty(), "Fill front, " + b.name + ": steady from 0 to 100 % and back", bad + "(largest step " + Num(jump) + ", noise " + Num(dn) + ", resampled " + Num(df) + " degrees, line off by " + Num(astray) + " px, " + std::to_string(lost) + " spots lost, " + std::to_string(twice) + " twice)");
            // (how far the game's straight wipe may be off, on average: a pixel or two)
            // A slice wiped straight across must have a straight front: anything else shows as a notch running along it.
            double notch = 0;
            for (auto& s : slices) if (!s.fade) for (double f : { s.f0, (s.f0 + s.f1) / 2, s.f1 }) {
                const sx::Pt d = cut.At(f);
                notch = std::max(notch, std::min(len * (s.f1 - s.f0), whole / len * std::min(std::fabs(d.x), std::fabs(d.y)) / std::max(std::fabs(d.x), std::fabs(d.y))));
            }
            const std::string how = "off by " + Num(sum) + " px on average, " + Num(worst) + " at most, in " + std::to_string(slices.size()) + " slices, notch " + Num(notch) + " px";
            Check(sum < 2 && worst < 6 && notch < 2, "Fill front, " + b.name + ": the game's slices follow it", how);
        }
    });
    // The bars of everything that comes with Formalize.
    S.steps.push_back([] {
        std::string bad, seen;
        int bars = 0;
        std::error_code ec;
        for (auto& f : std::filesystem::directory_iterator(paths::Support(L"Presets\\Store"), ec)) {
            std::string text, err;
            Json j;
            Document d;
            if (!paths::ReadFile((f.path() / L"design.fpf").wstring(), text) || !Json::Parse(text, j) || !d.FromJson(j, err)) continue;
            const std::string where = Narrow(f.path().filename().wstring());
            const std::function<void(Node*)> each = [&](Node* n) {
                for (auto& c : n->children) each(c.get());
                if (!n->shape || !n->shape->closed || n->shape->barPath.size() < 2) return;
                ++bars;
                const Cut cut{ sx::ShapeFromDesigner(*n->shape), sx::PathFromDesigner(n->shape->barPath) };
                bool curves = false;
                for (auto& q : cut.region.nodes) curves = curves || q.inX != q.x || q.inY != q.y || q.outX != q.x || q.outY != q.y;
                double jump = 0, line = 0;
                sx::Pt was = cut.At(0);
                for (int i = 1; i <= 200; ++i) { const sx::Pt now = cut.At(i / 200.0); jump = std::max(jump, std::fabs(Turn(was, now))); was = now; }
                auto& p = n->shape->barPath;
                for (size_t i = 2; i < p.size(); ++i) { const Vec2 a = p[i - 1] - p[i - 2], b = p[i] - p[i - 1]; line += std::fabs(Turn({ a.x, a.y }, { b.x, b.y })); }
                const double all = std::fabs(sx::PolyArea([&] { bool c = false; return sx::Flatten(cut.region, c); }())), late = Area(cut.Fill(0.99999)) / std::max(1e-9, all);
                char b[300];
                snprintf(b, sizeof b, "%s / %s: %d points%s, line turns %.0f, front jumps %.1f, full %.3f\n", where.c_str(), n->name.c_str(), (int)cut.region.nodes.size(), curves ? " curved" : "", line, jump, late);
                if (jump > 8 || std::fabs(late - 1) > 0.01) bad += b;
                seen += b;
            };
            for (auto& r : d.roots) each(r.get());
        }
        paths::WriteFileAtomic(paths::Join(S.folder, L"shipped_bars.txt"), seen);
        Check(bad.empty() && bars > 50, "Fill front: steady on all " + std::to_string(bars) + " bars that come with Formalize", bad);
    });
    // Pictures: every kind of bar at 12, 30, 50, 70 and 88 %, as the canvas draws it and as the game shows it.
    S.steps.push_back([] {
        App& ap = app();
        const Json keep = ap.doc.ToJson();
        int k = 0;
        for (Bar& b : Bars()) {
            const std::vector<Vec2> path = MakeBarPath(b.shape, b.from, b.to);
            const Rect box = b.shape.Bounds();
            const double zoom = std::min({ 5.0, 900 / box.W(), 200 / box.H() }), rowH = box.H() * zoom + 14;
            ap.doc = Document();
            Node* w = ap.doc.Create(Level::Widget, nullptr, -1, "Front");
            const Cut cut{ sx::ShapeFromDesigner(b.shape), sx::PathFromDesigner(path) };
            std::vector<sx::Slice> slices;
            double len = 0;
            std::wstring note;
            sx::SliceAlongPath({ &cut.region }, cut.line, slices, len, note);
            int row = 0;
            for (int pct : { 12, 30, 50, 70, 88 }) {
                for (int side = 0; side < 2; ++side) {
                    const Vec2 to{ 20 + side * 950.0, 10 + row * rowH };
                    const auto place = [&](double x, double y) { return Vec2{ to.x + (x - box.l) * zoom, to.y + (y - box.t) * zoom }; };
                    const auto put = [&](const sx::Poly& p, uint32_t rgb, double alpha = 1, double hair = 0) {
                        Node* n = ap.doc.Create(Level::Component, w, -1, "Part");
                        Shape s;
                        s.closed = true;
                        for (auto& q : p) { PathPoint pt; pt.p = place(q.x, q.y); s.points.push_back(pt); }
                        s.fill = Color::Rgb(rgb).WithAlpha((float)alpha);
                        s.strokeOn = hair > 0;
                        if (hair > 0) { s.stroke = s.fill; s.strokeWidth = (float)hair; }
                        n->shape = std::make_unique<Shape>(s);
                    };
                    bool c = false;
                    put(sx::Flatten(cut.region, c), 0x2A3442);
                    if (side) {
                        std::vector<double> alpha;
                        const std::vector<sx::Poly> pieces = InGame(slices, pct / 100.0, &alpha);
                        for (size_t i = 0; i < pieces.size(); ++i) put(pieces[i], 0x4CBCFF, alpha[i], alpha[i] >= 1 ? 0.8 : 0);
                        continue;
                    }
                    Node* n = ap.doc.Create(Level::Component, w, -1, "Bar");
                    n->action = true;
                    Shape s = b.shape;
                    for (auto& q : s.points) q.p = place(q.p.x, q.p.y);
                    s.fill = Color::Rgb(0x4CFF84);
                    s.strokeOn = false;
                    s.pathStart = b.from; s.pathEnd = b.to;
                    for (const Vec2& q : path) s.barPath.push_back(place(q.x, q.y));
                    n->shape = std::make_unique<Shape>(s);
                    n->PutProp("bar.preview", std::to_string(pct));
                }
                ++row;
            }
            char name[64];
            snprintf(name, sizeof name, "front_%02d_", ++k);
            std::string file = name + b.name;
            std::replace(file.begin(), file.end(), ' ', '_');
            presets::WriteThumbnail(paths::Join(S.folder, Widen(file) + L".png"), 1920, 1080);
        }
        std::string why;
        ap.doc.FromJson(keep, why);
    });
}

} // namespace fz::selftest::kit
