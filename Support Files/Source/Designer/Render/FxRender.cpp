#include "Render/Fx/Fx.h"
#include "Render/FxCard.h"
#include "Anim/Happening.h"
#include <array>
#include <list>
#include <cstring>
#include <map>
#include <unordered_map>

namespace fz::fxr {

// ------------------------------------------------------------------ one Effect

bool TreatsWhatIsUnder(const std::string& kind) {
    static const char* const all[] = { "tint", "huesat", "levels", "gradientmap", "posterize", "edges", "emboss" };
    return (kind.rfind("blur.", 0) == 0 && kind.rfind("blur.radial", 0) != 0) || std::any_of(std::begin(all), std::end(all), [&](const char* k) { return kind == k; });
}
bool Reshapes(const std::string& kind) {
    static const char* const all[] = { "wave", "displace", "twirl", "bulge", "ripple", "wipe", "dissolve", "iris", "blinds", "mosaic" };
    return std::any_of(std::begin(all), std::end(all), [&](const char* k) { return kind == k; });
}

void Apply(Img& img, const Node* fx, double ms, double s, double pad, const Rect& box, const Shape* outline) {
    FZ_TRACE();
    if (img.w < 2 || img.h < 2) return;
    const std::string kind = KindOf(fx);
    const Img before = fx->PropNum("opacity", 100) < 100 || !fx->Prop("anim.opacity").empty() ? img : Img{};
    Fx f(img, fx, ms, s, pad, box, outline);
    const Fx::Moved at = f.Where();
    if (!at.on || kind == "glow" || kind == "shadow" || kind == "particles" || kind == "burst" || kind == "sparks") Run(f, kind);   // Render/Fx/<Effect>.cpp
    else if (TreatsWhatIsUnder(kind)) {
        // it treats what lies under it: like an adjustment layer that was moved
        const Img was = img;
        Run(f, kind);
        const double room = Reach(fx, ms, box) * s, w = f.W / 2 + room, h = f.H / 2 + room;
        for (int y = 0; y < img.h; ++y) for (int x = 0; x < img.w; ++x) {
            const Vec2 q = at.From({ (double)x, (double)y }) - at.mid;
            const float k = Sat((w - std::fabs(q.x)) * at.z + 0.5) * Sat((h - std::fabs(q.y)) * at.z + 0.5);
            for (int c = 0; c < 4; ++c) img.At(x, y)[c] = was.At(x, y)[c] + (img.At(x, y)[c] - was.At(x, y)[c]) * k;
        }
    } else {
        // what it changes is worked out where it came from and laid where it went; the Component stays
        const Img was = img;
        Warp(img, [&](double x, double y) { return at.To({ x, y }); });
        const Img there = img;
        Run(f, kind);
        if (Reshapes(kind)) {
            Warp(img, [&](double x, double y) { return at.From({ x, y }); });
        } else {
        for (size_t q = 0; q < img.px.size(); ++q) img.px[q] -= there.px[q];
        Warp(img, [&](double x, double y) { return at.From({ x, y }); });
        for (size_t q = 0; q + 3 < img.px.size(); q += 4) {
            const float a = std::clamp(was.px[q + 3] + img.px[q + 3], 0.f, 1.f);
            for (int c = 0; c < 3; ++c) img.px[q + c] = std::clamp(was.px[q + c] + img.px[q + c], 0.f, a);
            img.px[q + 3] = a;
        }
        }
    }
    if (!before.px.empty()) {
        const float k = Sat(anim::Evaluate(anim::Read(fx, "opacity"), anim::LocalTime(fx, ms), fx->PropNum("opacity", 100)) / 100);
        for (size_t q = 0; q < img.px.size(); ++q) img.px[q] = before.px[q] + (img.px[q] - before.px[q]) * k;
    }
}

// -------------------------------------------------------------- the whole Component

std::string KindOf(const Node* fx) {
    const std::string k = fx->Prop("effect.kind", "glow");
    return k == "glow.outer" || k == "glow.inner" ? "glow" : k;
}

// How far an Effect may reach outside the Component's box (design px), before it is moved.
double Reach(const Node* fx, double ms, const Rect& b) {
    const std::string k = KindOf(fx);
    auto N = [&](const char* p) { return fxp::Num(fx, p, ms); };
    const double big = std::max(b.W(), b.H());
    if (k == "blur.box") return N("fx.radius") * std::min(3.0, std::sqrt(N("fx.iterations")) * 1.5);
    if (k == "blur.gaussian" || k == "blur.fast") return N("fx.blur") * 1.5;
    if (k == "blur.directional") return N("fx.length") / 2;
    if (k == "blur.radial") return fxp::Str(fx, "fx.type") == "spin" ? big * 0.3 : big * std::min(1.0, N("fx.amount") / 100);
    if (k == "blur.radialfast") return big * std::min(1.0, N("fx.amount") / 100);
    if (k == "glow") return N("fx.radius") * 1.5;
    if (k == "shadow") return N("fx.distance") + N("fx.size") * 1.5;
    if (k == "wave") return std::fabs(N("fx.height"));
    if (k == "displace") return N("fx.amount") * 0.8;
    if (k == "bulge" || k == "twirl") return big * 0.25;
    if (k == "ripple") return N("fx.height");
    if (k == "gen.stroke" || k == "trail") return N("fx.size");
    if (k == "beam") return std::max(N("fx.thick0"), N("fx.thick1")) + 20;
    if (k == "lightning") return N("fx.amp") * 1.6 + N("fx.width") * 2;
    if ((k == "particles" || k == "burst" || k == "sparks") && fx->PropBool("effect.clip", false)) return 0;
    if (k == "particles" || k == "burst") return N("fx.velocity") * N("fx.life") + std::max(N("fx.rx"), N("fx.ry")) + std::max(N("fx.size0"), N("fx.size1")) + std::fabs(N("fx.gravity")) * N("fx.life") * N("fx.life") / 2;
    if (k == "sparks") return N("fx.velocity") * N("fx.life") + N("fx.length") + std::fabs(N("fx.gravity")) * N("fx.life") * N("fx.life") / 2;
    return 0;
}

namespace {
D2D1_MATRIX_3X2_F Matrix(const anim::Pose& p) { return D2D1::Matrix3x2F((float)p.a, (float)p.b, (float)p.c, (float)p.d, (float)p.e, (float)p.f); }
} // namespace
anim::Pose Inverse(const anim::Pose& p) {
    anim::Pose r;
    const double det = p.a * p.d - p.b * p.c;
    if (std::fabs(det) < 1e-9) return r;
    r.a = p.d / det; r.b = -p.b / det; r.c = -p.c / det; r.d = p.a / det;
    r.e = -(p.e * r.a + p.f * r.c); r.f = -(p.e * r.b + p.f * r.d);
    return r;
}

namespace {
// What effects are drawn on, kept by size: the same Components ask for the same sizes for every picture.
struct Sheet { int w = 0, h = 0; IWICBitmap* bmp = nullptr; ID2D1RenderTarget* rt = nullptr; bool busy = false; unsigned long long used = 0; };
std::list<Sheet> g_sheets;
unsigned long long g_sheetTurn = 0;
constexpr size_t kSheetPixels = 6000000;   // all of them together

Sheet* SheetOf(int w, int h) {
    size_t all = (size_t)w * h;
    for (Sheet& s : g_sheets) {
        if (!s.busy && s.w == w && s.h == h) { s.used = ++g_sheetTurn; return &s; }
        all += (size_t)s.w * s.h;
    }
    while (all > kSheetPixels) {   // the one not asked for the longest makes room
        auto old = g_sheets.end();
        for (auto it = g_sheets.begin(); it != g_sheets.end(); ++it) if (!it->busy && (old == g_sheets.end() || it->used < old->used)) old = it;
        if (old == g_sheets.end()) break;
        all -= (size_t)old->w * old->h;
        DropRamps(old->rt);
        SafeRelease(old->rt);
        SafeRelease(old->bmp);
        g_sheets.erase(old);
    }
    Sheet s;
    s.w = w; s.h = h;
    if (!(s.bmp = gfx::NewSheet(w, h))) return nullptr;
    const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    if (FAILED(gfx::Factory()->CreateWicBitmapRenderTarget(s.bmp, props, &s.rt))) { SafeRelease(s.bmp); return nullptr; }
    KeepRamps(s.rt);
    s.used = ++g_sheetTurn;
    g_sheets.push_back(s);
    return &g_sheets.back();
}
} // namespace

// Draws with Direct2D into a picture; the drawing works in design px.

void DropSheets();
bool Paint(Img& out, double s, Vec2 origin, const std::function<void(Gfx&)>& draw) {
    Sheet* sh = SheetOf(out.w, out.h);
    if (!sh) return false;
    ID2D1RenderTarget* rt = sh->rt;
    sh->busy = true;   // (what is drawn may need a picture of the same size itself)
    bool ok;
    {
        Gfx g(rt);
        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        rt->SetTransform(D2D1::Matrix3x2F::Translation((float)-origin.x, (float)-origin.y) * D2D1::Matrix3x2F::Scale((float)s, (float)s));
        draw(g);
        ok = SUCCEEDED(rt->EndDraw());
    }
    sh->busy = false;
    if (ok) {
        static const std::array<float, 256> part = [] { std::array<float, 256> t{}; for (int k = 0; k < 256; ++k) t[(size_t)k] = k / 255.f; return t; }();
        IWICBitmapLock* lock = nullptr;
        const WICRect all{ 0, 0, out.w, out.h };
        UINT stride = 0, bytes = 0;
        BYTE* raw = nullptr;
        ok = SUCCEEDED(sh->bmp->Lock(&all, WICBitmapLockRead, &lock)) && SUCCEEDED(lock->GetStride(&stride)) && SUCCEEDED(lock->GetDataPointer(&bytes, &raw));
        for (int y = 0; ok && y < out.h; ++y) {
            const BYTE* q = raw + (size_t)y * stride;
            float* d = out.At(0, y);
            for (int x = 0; x < out.w; ++x, q += 4, d += 4) {
                if (!(q[0] | q[1] | q[2] | q[3])) { d[0] = d[1] = d[2] = d[3] = 0; continue; }
                d[0] = part[q[2]]; d[1] = part[q[1]]; d[2] = part[q[0]]; d[3] = part[q[3]];
            }
        }
        SafeRelease(lock);
    }
    if (!ok) DropSheets();
    return ok;
}

// The same picture again: from what was kept of it.
bool PaintKept(Img& out, uint64_t key, double s, Vec2 origin, const std::function<void(Gfx&)>& draw) {
    struct Kept { std::vector<float> px; unsigned long long used = 0; };
    static std::unordered_map<uint64_t, Kept> known;
    static unsigned long long turn = 0;
    static size_t all = 0;
    constexpr size_t kMost = 12000000;   // floats: 48 MB
    ++turn;
    if (const auto it = known.find(key); it != known.end() && it->second.px.size() == out.px.size()) { it->second.used = turn; out.px = it->second.px; return true; }
    if (!Paint(out, s, origin, draw)) return false;
    if (out.px.size() > kMost / 4) return true;
    while (all + out.px.size() > kMost && !known.empty()) {   // the one not asked for the longest makes room
        auto old = known.begin();
        for (auto it = known.begin(); it != known.end(); ++it) if (it->second.used < old->second.used) old = it;
        all -= old->second.px.size();
        known.erase(old);
    }
    all += out.px.size();
    known[key] = { out.px, turn };
    return true;
}

void FreeSheets() { oncard::Free(); DropSheets(); }
void DropSheets() {
    FZ_TRACE();
    for (auto it = g_sheets.begin(); it != g_sheets.end();) {
        if (it->busy) { ++it; continue; }
        DropRamps(it->rt);
        SafeRelease(it->rt);
        SafeRelease(it->bmp);
        it = g_sheets.erase(it);
    }
}

namespace {
ID2D1Bitmap* ToBitmap(ID2D1RenderTarget* rt, const Img& i) {
    static std::vector<BYTE> raw;   // (the canvas draws on one thread; asked for again for every Effect of every picture)
    raw.resize((size_t)i.w * i.h * 4);
    for (size_t k = 0; k + 3 < raw.size(); k += 4) {
        if (i.px[k] == 0 && i.px[k + 1] == 0 && i.px[k + 2] == 0 && i.px[k + 3] == 0) { raw[k] = raw[k + 1] = raw[k + 2] = raw[k + 3] = 0; continue; }
        const float a = std::clamp(i.px[k + 3], 0.f, 1.f);
        auto b = [&](float v) { return (BYTE)(std::clamp(v, 0.f, a) * 255.f + 0.5f); };
        raw[k] = b(i.px[k + 2]); raw[k + 1] = b(i.px[k + 1]); raw[k + 2] = b(i.px[k]); raw[k + 3] = (BYTE)(a * 255.f + 0.5f);
    }
    ID2D1Bitmap* bmp = nullptr;
    rt->CreateBitmap(D2D1::SizeU((UINT)i.w, (UINT)i.h), raw.data(), (UINT)i.w * 4,
                     D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96), &bmp);
    return bmp;
}

} // namespace

std::vector<Vec2> InsidePoints(const Shape* s, const Rect& box) {
    FZ_TRACE();
    if (!s || s->points.size() < 3 || box.W() <= 0 || box.H() <= 0) return {};
    const std::vector<Vec2> line = s->Flatten(1.0);
    uint64_t key = 1469598103934665603ull;
    const auto add = [&](double v) { key = (key ^ (uint64_t)(int64_t)std::llround(v * 16)) * 1099511628211ull; };
    for (const Vec2& q : line) { add(q.x - box.l); add(q.y - box.t); }
    static std::map<uint64_t, std::vector<Vec2>> known;
    if (const auto it = known.find(key); it != known.end()) return it->second;
    const auto in = [&](Vec2 p) {
        bool odd = false;
        for (size_t i = 0, j = line.size() - 1; i < line.size(); j = i++)
            if ((line[i].y > p.y) != (line[j].y > p.y) && p.x < (line[j].x - line[i].x) * (p.y - line[i].y) / (line[j].y - line[i].y) + line[i].x) odd = !odd;
        return odd;
    };
    const auto halton = [](int i, int b) { double f = 1, r = 0; for (; i > 0; i /= b) { f /= b; r += f * (i % b); } return r; };
    std::vector<Vec2> out;
    for (double m = std::min(box.W(), box.H()) * 0.22; out.size() < 24 && m > 0.05; m /= 2.5) {   // away from the edge, as far as it is wide enough for that
        out.clear();
        for (int i = 1; i < 4000 && out.size() < 64; ++i) {
            const Vec2 q{ halton(i, 2), halton(i, 3) }, p{ box.l + q.x * box.W(), box.t + q.y * box.H() };
            if (in(p) && in({ p.x - m, p.y }) && in({ p.x + m, p.y }) && in({ p.x, p.y - m }) && in({ p.x, p.y + m })) out.push_back(q);
        }
    }
    if (known.size() > 400) known.clear();
    return known[key] = out;
}

std::vector<const Node*> Active(const Node* comp) {
    std::vector<const Node*> v;
    if (!comp || comp->level != Level::Component) return v;
    for (auto& c : comp->children) if (c->level == Level::Effect && !c->support && c->visible) v.push_back(c.get());
    std::stable_sort(v.begin(), v.end(), [](const Node* a, const Node* b) { return a->stack < b->stack; });
    return v;
}

bool Moves(const Node* comp) {
    for (const Node* fx : Active(comp)) if (MovesByItself(fx)) return true;
    return false;
}

std::vector<const Node*> Playing(const Node* comp, const Scene& sc) {
    std::vector<const Node*> all = Active(comp);
    const happening::Acting acting(sc.acts);
    all.erase(std::remove_if(all.begin(), all.end(), [&](const Node* fx) {
        if (sc.only && !sc.only(fx)) return true;
        const std::string k = KindOf(fx);   // (particles look at the moment each one is born)
        return sc.acts && k != "particles" && k != "burst" && k != "sparks" && !happening::Plays(fx, sc.ms);
    }), all.end());
    return all;
}

bool MovesByItself(const Node* fx) {
        const std::string k = KindOf(fx);
        if (anim::HasOwnKeys(fx)) return true;
        for (const char* m : { "wave", "displace", "ripple", "noise", "fractal", "gen.stroke", "beam", "lightning", "particles", "burst", "trail", "rain", "sparks", "wipe",
                               "dissolve", "iris", "blinds", "pulse", "flash", "fade", "spin", "shine", "echo", "time.trails" })
            if (k == m) return true;
        if (k == "twirl" && fxp::Num(fx, "fx.turn", 0) > 0) return true;
        return k == "huesat" && std::fabs(fxp::Num(fx, "fx.cycle", 0)) > 1e-6;
}

Color ScreenTint(const Node* fx, double ms) {
    const std::string k = KindOf(fx);
    if (fx->Prop("effect.region") != "unbound" || (k != "flash" && k != "fade")) return Color{ 0, 0, 0, 0 };
    const double sp = fxp::Num(fx, "effect.speed", ms) / 100, op = fx->PropNum("opacity", 100) / 100;
    const double a = k == "flash" ? 0.35 * (0.5 + 0.5 * std::cos(2 * kPi * ms * sp / 600)) : 0.25 * (0.5 - 0.5 * std::cos(2 * kPi * ms * sp / 2000));
    return Color::Hex(fxp::Str(fx, "effect.color"), Color::Rgb(0xFFFFFF)).WithAlpha((float)(a * op));
}

// The room Effects need round the box.
double PadOf(const Node*, const std::vector<const Node*>& all, const Rect& bounds, const std::function<anim::Pose(double)>& poseAt, double ms) {
    double pad = 2;
    for (const Node* fx : all) {
        const double reach = Reach(fx, ms, bounds), z = std::max(0.01, fxp::Num(fx, "fx.movescale", ms) / 100), turn = fxp::Num(fx, "fx.moveturn", ms);
        pad += reach;
        if (!fxp::Placed(KindOf(fx))) continue;
        const double big = std::max(bounds.W(), bounds.H()) / 2, small = std::min(bounds.W(), bounds.H()) / 2;
        pad += std::max(std::fabs(fxp::Num(fx, "fx.movex", ms)), std::fabs(fxp::Num(fx, "fx.movey", ms)));
        if (std::fabs(z - 1) > 1e-6) pad += (std::min(4.0, std::max(z, 1 / z)) - 1) * (big + reach);
        if (std::fabs(turn) > 1e-6) pad += (std::hypot(big, small) - small) + reach * 0.42;
    }
    if (!poseAt) return pad;
    const anim::Pose back = Inverse(poseAt(ms));
    // echoes and trails need room for where it was
    for (const Node* fx : all) {
        const std::string k = KindOf(fx);
        if ((k != "echo" && k != "time.trails") || !poseAt) continue;
        const int n = (int)fxp::Num(fx, "fx.count", ms);
        const double step = k == "echo" ? fxp::Num(fx, "fx.time", ms) : -fxp::Num(fx, "fx.time", ms) / std::max(1, n);
        for (int q = 1; q <= n; ++q) {
            const anim::Pose rel = poseAt(std::max(0.0, ms + step * q)).Then(back);
            for (Vec2 c : { Vec2{ bounds.l, bounds.t }, Vec2{ bounds.r, bounds.t }, Vec2{ bounds.l, bounds.b }, Vec2{ bounds.r, bounds.b } }) {
                const Vec2 m = rel.Apply(c);
                pad = std::max({ pad, bounds.l - m.x, m.x - bounds.r, bounds.t - m.y, m.y - bounds.b });
            }
        }
    }
    return pad;
}

Whole WholeOf(const Node* fx, const std::string& k, const Scene& sc, double ms, Vec2 mid) {
    Whole r;
    const bool own = k == "pulse" || k == "flash" || k == "fade";
    const double sp = own || k == "spin" ? fxp::Num(fx, "effect.speed", ms) / 100 : 1;
    r.strength = anim::Evaluate(anim::Read(fx, "opacity"), anim::LocalTime(fx, ms), fx->PropNum("opacity", 100)) / 100 * (sc.acts && own ? happening::Strength(fx, ms) : 1);
    if (k == "pulse") r.grow = 1 + r.strength * fxp::Num(fx, "fx.amount", ms) / 100 * std::sin(2 * kPi * ms * sp / 1000);
    if (k == "spin") r.turn = (fxp::On(fx, "fx.back") ? -1 : 1) * 2 * kPi * ms * sp / 2000;
    if (k == "pulse" || k == "spin") {
        const double cs = std::cos(r.turn) * r.grow, sn = std::sin(r.turn) * r.grow;
        anim::Pose& p = r.move;
        p.a = cs; p.b = sn; p.c = -sn; p.d = cs; p.moved = true;
        p.e = mid.x - (cs * mid.x - sn * mid.y); p.f = mid.y - (sn * mid.x + cs * mid.y);
    }
    if (k == "flash" || k == "fade") {
        const double lo = fxp::Num(fx, "fx.low", ms) / 100, c = 0.5 + 0.5 * std::cos(2 * kPi * ms * sp / (k == "flash" ? 600 : 2000));
        r.fade = (float)(1 - r.strength + r.strength * (lo + (1 - lo) * c));
    }
    return r;
}

std::vector<std::pair<anim::Pose, double>> Echoes(const Node* fx, const std::string& k, const Scene& sc, double ms, const anim::Pose& back, std::string& mode) {
    const bool echo = k == "echo";
    const int n = (int)fxp::Num(fx, "fx.count", ms);
    const double step = echo ? fxp::Num(fx, "fx.time", ms) : -fxp::Num(fx, "fx.time", ms) / std::max(1, n);
    mode = echo ? fxp::Str(fx, "fx.op") : "back";
    double a = echo ? fxp::Num(fx, "fx.start", ms) : fxp::Num(fx, "fx.opacity", ms) / 100;
    const double keep = echo ? fxp::Num(fx, "fx.decay", ms) : 1;
    std::vector<std::pair<anim::Pose, double>> copies;
    for (int q = 1; q <= n; ++q) {
        a *= keep;
        if (ms + step * q < 0) break;
        copies.push_back({ Inverse(sc.poseAt(ms + step * q).Then(back)), echo ? a : a * (1 - (double)(q - 1) / n) / std::max(1.0, n / 4.0) });
    }
    return copies;
}

uint64_t LooksKey(uint64_t looks, Vec2 origin, double s, int part, int w, int h) {
    uint64_t key = 1469598103934665603ull;
    const double all[] = { origin.x, origin.y, s, (double)part, (double)w, (double)h };
    for (const double v : all) { uint64_t u; std::memcpy(&u, &v, 8); key = (key ^ u) * 0xff51afd7ed558ccdull; key ^= key >> 32; }
    key = (key ^ looks) * 0xff51afd7ed558ccdull;
    return key ^ (key >> 32);
}

namespace {
// The Effects of `list` on a picture, in order. `move` and `alpha`: what Pulse, Spin, Flash and Fade do to
// the whole (moves), else they are drawn into the picture.
void Run(Img& img, const Node* comp, const std::vector<const Node*>& list, const Scene& sc, double ms, double s, Vec2 origin, double pad, bool moves,
         anim::Pose& move, float& alpha) {
    const Vec2 mid = sc.bounds.Center();
    const anim::Pose back = Inverse(sc.poseAt ? sc.poseAt(ms) : anim::Pose{});
    for (const Node* fx : list) {
        const std::string k = KindOf(fx);
        const Whole now = WholeOf(fx, k, sc, ms, mid);
        const double op = now.strength;
        if (k == "posterizetime") continue;
        if (k == "pulse" || k == "spin") {
            if (moves) move = move.Then(now.move);
            else {
                const Vec2 c{ (mid.x - origin.x) * s, (mid.y - origin.y) * s };
                Warp(img, [&](double x, double y) { return c + Rotate((Vec2{ x, y } - c) / std::max(0.01, now.grow), {}, -now.turn); });
            }
        } else if (k == "flash" || k == "fade") {
            if (fx->Prop("effect.region") == "unbound") continue;   // the screen's (ScreenTint)
            if (moves) alpha *= now.fade; else for (float& q : img.px) q *= now.fade;
        } else if (k == "echo" || k == "time.trails") {
            if (!sc.poseAt) continue;
            std::string mode;
            const Img src = img;
            const auto copies = Echoes(fx, k, sc, ms, back, mode);
            if (mode == "back") std::fill(img.px.begin(), img.px.end(), 0.f);
            for (size_t q = copies.size(); q-- > 0;) {
                const anim::Pose& r = copies[q].first;
                const float ca = Sat(copies[q].second * op);
                if (ca <= 0.002f) continue;
                for (int y = 0; y < img.h; ++y)
                    for (int x = 0; x < img.w; ++x) {
                        const Vec2 o = r.Apply({ x / s + origin.x, y / s + origin.y });
                        P4 v = Sample(src, (o.x - origin.x) * s, (o.y - origin.y) * s);
                        if (v.a <= 0) continue;
                        v = { v.r * ca, v.g * ca, v.b * ca, v.a * ca };
                        float* d = img.At(x, y);
                        if (mode == "max") { d[0] = std::max(d[0], v.r); d[1] = std::max(d[1], v.g); d[2] = std::max(d[2], v.b); d[3] = std::max(d[3], v.a); }
                        else Blend(d, v, mode == "add" || mode == "screen" ? mode : "opaque");
                    }
            }
            if (mode == "back") for (int y = 0; y < img.h; ++y) for (int x = 0; x < img.w; ++x) Blend(img.At(x, y), Get(src, x, y, false), "opaque");
        } else if (k == "matte") {
            Node* m = sc.find ? sc.find(fxp::Str(fx, "fx.layer")) : nullptr;
            if (!m || m == comp || !m->shape || !sc.drawOther) continue;
            Img mask(img.w, img.h);
            if (!Paint(mask, s, origin, [&](Gfx& mg) { sc.drawOther(mg, m); })) continue;
            const std::string t = fxp::Str(fx, "fx.type");
            const bool luma = t.rfind("luma", 0) == 0, inv = t == "alphainv" || t == "lumainv";
            for (size_t q = 0; q + 3 < img.px.size(); q += 4) {
                float v = luma ? (float)(Lum(&mask.px[q]) * mask.px[q + 3]) : mask.px[q + 3];
                if (inv) v = 1 - v;
                v = (float)(1 - op + op * v);
                for (int c = 0; c < 4; ++c) img.px[q + c] *= v;
            }
        } else {
            const std::vector<float> was = fx->PropBool("effect.clip", false) ? img.px : std::vector<float>{};
            const Shape at = anim::ShapeAt(comp, ms);
            Apply(img, fx, ms, s, pad, sc.bounds, comp->shape ? &at : nullptr);
            for (size_t q = 0; q + 3 < was.size(); q += 4) for (int c = 0; c < 4; ++c) img.px[q + c] *= was[q + 3];
        }
    }
}
} // namespace

bool Compose(Img& out, const Node* comp, const std::vector<const Node*>& list, const Scene& sc, const Rect& box, double scale, double ms) {
    FZ_TRACE();
    for (const Node* fx : list) if (KindOf(fx) == "posterizetime") { const double f = 1000 / std::max(0.5, fxp::Num(fx, "fx.fps", ms)); ms = std::floor(ms / f) * f; }
    out = Img(std::max(2, (int)std::ceil(box.W() * scale)), std::max(2, (int)std::ceil(box.H() * scale)));
    const Vec2 origin{ box.l, box.t };
    if (!Paint(out, scale, origin, [&](Gfx& g) { sc.draw(g, 0, ms); })) return false;
    // Apply() reckons with the same room on every side: the box is laid out that way
    Scene in = sc;
    in.bounds = { sc.bounds.l, sc.bounds.t, sc.bounds.r, sc.bounds.b };
    anim::Pose move;
    float alpha = 1;
    Run(out, comp, list, in, ms, scale, origin, sc.bounds.l - box.l, false, move, alpha);
    return true;
}

void Draw(Gfx& g, const Node* comp, bool bar, const Scene& sc) {
    FZ_TRACE();
    const std::vector<const Node*> all = Playing(comp, sc);
    double ms = sc.ms;
    const happening::Acting acting(sc.acts);
    for (const Node* fx : all) if (KindOf(fx) == "posterizetime") { const double f = 1000 / std::max(0.5, fxp::Num(fx, "fx.fps", ms)); ms = std::floor(ms / f) * f; }

    // Which Effects work on which part of a bar: its fill (unless chosen otherwise), its background, or all of it.
    struct Pass { int part; std::vector<const Node*> fx; };
    std::vector<Pass> passes;
    std::vector<const Node*> whole;
    if (bar) {
        passes = { { 1, {} }, { 2, {} } };
        for (const Node* fx : all) {
            const std::string on = fx->Prop("effect.on", "bar");
            if (on == "both") whole.push_back(fx); else passes[on == "background" ? 0 : 1].fx.push_back(fx);
        }
    } else passes = { { 0, all } };

    double pad = std::min(PadOf(comp, all, sc.bounds, sc.poseAt, ms), 700.0);
    const Vec2 origin{ sc.bounds.l - pad, sc.bounds.t - pad };
    const double w = sc.bounds.W() + 2 * pad, h = sc.bounds.H() + 2 * pad;
    double s = std::clamp(sc.pxPerUnit, 0.05, 4.0);
    s = std::min(s, std::sqrt(500000.0 / std::max(1.0, w * h)));   // big things are worked on smaller, so they still play smoothly
    const int iw = std::max(2, (int)std::ceil(w * s)), ih = std::max(2, (int)std::ceil(h * s));

    {
        std::vector<oncard::Pass> on;
        for (const Pass& p : passes) on.push_back({ p.part, &p.fx });
        if (oncard::Draw(g, comp, on, whole, sc, ms, s, origin, pad, iw, ih)) return;
    }

    anim::Pose move;
    float alpha = 1;
    auto run = [&](Img& img, const std::vector<const Node*>& list, bool moves) { Run(img, comp, list, sc, ms, s, origin, pad, moves, move, alpha); };

    Img total;
    for (Pass& p : passes) {
        Img img(iw, ih);
        const auto paint = [&](Gfx& pg) { sc.draw(pg, p.part, ms); };
        // A bar's background and whatever holds still are drawn once, not for every picture.
        if (sc.looks && p.part != 2) {
            const uint64_t key = LooksKey(sc.looks, origin, s, p.part, iw, ih);
            if (!PaintKept(img, key, s, origin, paint)) continue;
        } else if (!Paint(img, s, origin, paint)) continue;
        run(img, p.fx, passes.size() == 1);
        if (total.px.empty()) total = std::move(img);
        else for (size_t k = 0; k + 3 < img.px.size(); k += 4) {   // laid over what is there; most of it is empty
            const float* q = &img.px[k];
            if (q[0] == 0 && q[1] == 0 && q[2] == 0 && q[3] == 0) continue;
            Blend(&total.px[k], { q[0], q[1], q[2], q[3] }, "opaque");
        }
    }
    if (total.px.empty()) return;
    if (!whole.empty()) run(total, whole, true);

    ID2D1Bitmap* bmp = ToBitmap(g.rt(), total);
    if (!bmp) return;
    D2D1_MATRIX_3X2_F old;
    g.rt()->GetTransform(&old);
    if (move.moved) g.rt()->SetTransform(Matrix(move) * old);
    g.rt()->DrawBitmap(bmp, D2D1::RectF((float)origin.x, (float)origin.y, (float)(origin.x + iw / s), (float)(origin.y + ih / s)), std::clamp(sc.opacity * alpha, 0.f, 1.f), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    g.rt()->SetTransform(old);
    bmp->Release();
}

} // namespace fz::fxr
