#include "Render/FxCard.h"
#include "Anim/Happening.h"
#include "Render/Card.h"
#include "Render/Fx/Fx.h"
#include <cstring>
#include <list>
#include <memory>
#include <unordered_map>

namespace fz::fxr::oncard {

namespace {

#include "Render/Shaders/Effects.inc"   // kCode: the shaders, made by Build/shaders.sh

enum Shader { kBox, kAffine, kSmear, kGlow, kShadow, kColours, kDistort, kDrawn, kBlocks, kGone, kTwo, kLast, kPut, kShaders };
enum Kind { Floats, Paper, Shown };   // worked on; drawn on by Direct2D; shown in a window

// A picture on the card; `w`, `h`: its room (what is used of it lies at the top left).
struct Tex {
    Kind kind = Floats;
    int w = 0, h = 0;
    ID3D11Texture2D* t = nullptr;
    ID3D11ShaderResourceView* in = nullptr;
    ID3D11UnorderedAccessView* out = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    unsigned turn = 0;
    unsigned long long used = 0;
    ~Tex() {
        if (rt) DropRamps(rt);
        SafeRelease(rt); SafeRelease(out); SafeRelease(in); SafeRelease(t);
    }
    size_t Bytes() const { return (size_t)w * h * (kind == Floats ? 16 : 4); }
};
using Ref = std::shared_ptr<Tex>;

struct Consts { int size[2]; int kind, flags; float v[6][4]; float c[3][4]; };
static_assert(sizeof(Consts) == 160);

// A list for the shaders, written anew for every use.
struct Buf {
    ID3D11Buffer* b = nullptr;
    ID3D11ShaderResourceView* in = nullptr;
    size_t room = 0;
    void Drop() { SafeRelease(in); SafeRelease(b); room = 0; }
    bool Fill(const void* data, size_t n, size_t each) {
        ID3D11Device* dev = card::Device();
        if (n > room) {
            Drop();
            const size_t want = std::max<size_t>(1024, n * 3 / 2);
            D3D11_BUFFER_DESC d{};
            d.ByteWidth = (UINT)(want * each);
            d.Usage = D3D11_USAGE_DYNAMIC;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            d.StructureByteStride = (UINT)each;
            if (FAILED(dev->CreateBuffer(&d, nullptr, &b)) || FAILED(dev->CreateShaderResourceView(b, nullptr, &in))) { Drop(); return false; }
            room = want;
        }
        D3D11_MAPPED_SUBRESOURCE m{};
        if (FAILED(card::Context()->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return false;
        std::memcpy(m.pData, data, n * each);
        card::Context()->Unmap(b, 0);
        return true;
    }
};

// What the card sees of a Thing (Fx.h); the shader's own order.
struct ThingIn { float p[2], q[2], r0, r1, soft, alpha, c0[4], c1[4]; int kind, mode; float turn; int tint; };
static_assert(sizeof(ThingIn) == 80);

struct All {
    unsigned turn = 0;
    bool ready = false, broken = false;
    ID3D11ComputeShader* cs[kShaders] = {};
    ID3D11Buffer* consts = nullptr;
    Buf things, starts, list;
    std::list<Ref> pool;                 // every picture there is; free when nobody else holds it
    std::vector<Ref> shown;              // in the picture being drawn now
    struct Kept { Ref tex; unsigned long long used = 0; };
    std::unordered_map<uint64_t, Kept> kept;
    struct Own { Img img; Ref tex; };
    std::list<Own> own;                  // the shapes particles are made of
    unsigned long long clock = 0;
    Uses uses;
};
All& A() { static All a; return a; }
constexpr size_t kMost = 200u << 20;     // bytes, all of them together
constexpr size_t kMostKept = 48u << 20;  // of them, pictures that stay the same

void Clear() {
    All& a = A();
    a.shown.clear(); a.kept.clear(); a.own.clear(); a.pool.clear();
    for (auto& s : a.cs) SafeRelease(s);
    SafeRelease(a.consts);
    a.things.Drop(); a.starts.Drop(); a.list.Drop();
    a.ready = false;
}

bool Ready() {
    All& a = A();
    if (!card::On()) { if (a.ready) Clear(); return false; }
    if (a.turn != card::Turn()) { Clear(); a.turn = card::Turn(); a.broken = false; }
    if (a.ready || a.broken) return a.ready;
    FZ_TRACE();
    a.broken = true;
    for (int k = 0; k < kShaders; ++k)
        if (FAILED(card::Device()->CreateComputeShader(kCode[k].data, kCode[k].size, nullptr, &a.cs[k]))) { Clear(); return false; }
    D3D11_BUFFER_DESC d{};
    d.ByteWidth = sizeof(Consts);
    d.Usage = D3D11_USAGE_DYNAMIC;
    d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(card::Device()->CreateBuffer(&d, nullptr, &a.consts))) { Clear(); return false; }
    a.broken = false;
    return a.ready = true;
}

// A free picture of at least that size, or a new one.
Ref Take(Kind kind, int w, int h) {
    All& a = A();
    w = (w + 31) / 32 * 32;
    h = (h + 31) / 32 * 32;
    size_t bytes = 0;
    for (Ref& r : a.pool) {
        if (r.use_count() == 1 && r->kind == kind && r->w == w && r->h == h) { r->used = ++a.clock; return r; }
        bytes += r->Bytes();
    }
    Ref n = std::make_shared<Tex>();
    n->kind = kind; n->w = w; n->h = h;
    for (bytes += n->Bytes(); bytes > kMost;) {   // the one not asked for the longest makes room
        auto old = a.pool.end();
        for (auto it = a.pool.begin(); it != a.pool.end(); ++it) if (it->use_count() == 1 && (old == a.pool.end() || (*it)->used < (*old)->used)) old = it;
        if (old == a.pool.end()) break;
        bytes -= (*old)->Bytes();
        a.pool.erase(old);
    }
    D3D11_TEXTURE2D_DESC d{};
    d.Width = (UINT)w; d.Height = (UINT)h;
    d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1;
    d.Format = kind == Floats ? DXGI_FORMAT_R32G32B32A32_FLOAT : kind == Paper ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE | (kind == Paper ? D3D11_BIND_RENDER_TARGET : D3D11_BIND_UNORDERED_ACCESS);
    ID3D11Device* dev = card::Device();
    if (FAILED(dev->CreateTexture2D(&d, nullptr, &n->t)) || FAILED(dev->CreateShaderResourceView(n->t, nullptr, &n->in))) return nullptr;
    if (kind != Paper) { if (FAILED(dev->CreateUnorderedAccessView(n->t, nullptr, &n->out))) return nullptr; }
    else {
        IDXGISurface* s = nullptr;
        const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        const bool ok = SUCCEEDED(n->t->QueryInterface(__uuidof(IDXGISurface), (void**)&s)) && SUCCEEDED(gfx::Factory()->CreateDxgiSurfaceRenderTarget(s, &props, &n->rt));
        SafeRelease(s);
        if (!ok) return nullptr;
        KeepRamps(n->rt);
    }
    n->used = ++a.clock;
    a.pool.push_back(n);
    return n;
}

// A picture going through its steps. Each one reads what is there and writes a new one; the one before is free again.
struct Work_ {
    int w, h;
    Ref now;
    bool ok = true;
    Consts c{};

    Consts& New(int kind = 0, int flags = 0) { c = {}; c.size[0] = w; c.size[1] = h; c.kind = kind; c.flags = flags; return c; }
    void Set(int row, double x, double y = 0, double z = 0, double v = 0) { c.v[row][0] = (float)x; c.v[row][1] = (float)y; c.v[row][2] = (float)z; c.v[row][3] = (float)v; }
    void Col(int k, const Color& q) { c.c[k][0] = q.r; c.c[k][1] = q.g; c.c[k][2] = q.b; c.c[k][3] = q.a; }

    Ref Make(Shader s, const Ref& t0, const Ref& t1 = nullptr, Kind kind = Floats, bool lists = false) {
        All& a = A();
        Ref to = ok ? Take(kind, w, h) : nullptr;
        D3D11_MAPPED_SUBRESOURCE m{};
        ID3D11DeviceContext* x = card::Context();
        if (!to || FAILED(x->Map(a.consts, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { ok = false; return nullptr; }
        std::memcpy(m.pData, &c, sizeof c);
        x->Unmap(a.consts, 0);
        ID3D11ShaderResourceView* in[6] = { t0 ? t0->in : nullptr, t1 ? t1->in : nullptr, nullptr, lists ? a.things.in : nullptr, lists ? a.starts.in : nullptr, lists ? a.list.in : nullptr };
        ID3D11ShaderResourceView* none[6] = {};
        ID3D11UnorderedAccessView* noOut = nullptr;
        x->CSSetShader(a.cs[s], nullptr, 0);
        x->CSSetConstantBuffers(0, 1, &a.consts);
        x->CSSetUnorderedAccessViews(0, 1, &to->out, nullptr);
        x->CSSetShaderResources(0, 6, in);
        x->Dispatch((UINT)(w + 7) / 8, (UINT)(h + 7) / 8, 1);
        x->CSSetShaderResources(0, 6, none);
        x->CSSetUnorderedAccessViews(0, 1, &noOut, nullptr);
        ++a.uses.steps;
        return to;
    }
    void Step(Shader s, const Ref& t1 = nullptr) { now = Make(s, now, t1); }

    // ---- the helpers of Render/Fx/Helpers.cpp
    void BoxPass(double radius, bool horizontal, bool edge) {
        const int n = horizontal ? w : h;
        const double r = std::min(radius, n * 1.0);
        if (r < 0.05 || n < 2) return;
        New(horizontal, edge);
        Set(0, r);
        Step(kBox);
    }
    void Gaussian(double radius, const std::string& dims, bool edge) {
        for (int k = 0; k < 3; ++k) {
            if (dims != "v") BoxPass(radius / 2, true, edge);
            if (dims != "h") BoxPass(radius / 2, false, edge);
        }
    }
    // a pixel comes from where `m` takes it
    void From(const anim::Pose& m) { New(); Set(0, m.a, m.b, m.c, m.d); Set(1, m.e, m.f); Step(kAffine); }
    void Two(int kind, int flags, const Ref& other, double by = 1) { New(kind, flags); Set(0, by); Step(kTwo, other); }
    // `img`'s things (drawn through Capsule, Stamp and Splat), laid in their order on what is there
    void Put(const Things& t, bool onNothing);
};

// An affine map from a function that is one.
template <class F> anim::Pose Of(F f) {
    const Vec2 o = f(Vec2{ 0, 0 }), x = f(Vec2{ 1000, 0 }), y = f(Vec2{ 0, 1000 });
    anim::Pose p;
    p.a = (x.x - o.x) / 1000; p.b = (x.y - o.y) / 1000; p.c = (y.x - o.x) / 1000; p.d = (y.y - o.y) / 1000; p.e = o.x; p.f = o.y;
    return p;
}

int Mode(const std::string& m) { return m == "add" ? 1 : m == "screen" ? 2 : m == "sub" ? 3 : m == "mul" ? 4 : m == "key" ? 5 : 0; }

Ref Upload(const Img& i) {
    Ref r = Take(Floats, i.w, i.h);
    if (!r) return nullptr;
    const D3D11_BOX box{ 0, 0, 0, (UINT)i.w, (UINT)i.h, 1 };
    card::Context()->UpdateSubresource(r->t, 0, &box, i.px.data(), (UINT)i.w * 16, 0);
    return r;
}

void Work_::Put(const Things& t, bool onNothing) {
    All& a = A();
    if (!ok || (t.all.empty() && !onNothing)) return;
    const int across = (w + 15) >> 4, down = (h + 15) >> 4;
    static std::vector<ThingIn> in;
    static std::vector<uint32_t> starts, list;
    struct Span { int l, t, r, b; };
    static std::vector<Span> spans;
    in.clear(); spans.clear();
    starts.assign((size_t)across * down + 1, 0);
    const double gw = t.own.w, gh = t.own.h;
    for (const Thing& q : t.all) {
        double room = std::max(q.r0, q.r1) + 2;
        if (q.kind == Thing::Square || q.kind == Thing::Star) room = q.r0 * 1.5 + 2;
        if (q.kind == Thing::Own) room = std::hypot(gw, gh) / (gw / std::max(0.8, 2 * q.r0)) / 2 + 2;
        const double l = std::min(q.p.x, q.q.x) - room, u = std::min(q.p.y, q.q.y) - room, r = std::max(q.p.x, q.q.x) + room, b = std::max(q.p.y, q.q.y) + room;
        if (!(r >= 0 && b >= 0 && l < w && u < h)) continue;
        const Span s{ (int)std::max(0.0, l) >> 4, (int)std::max(0.0, u) >> 4, (int)std::min(w - 1.0, r) >> 4, (int)std::min(h - 1.0, b) >> 4 };
        for (int y = s.t; y <= s.b; ++y) for (int x = s.l; x <= s.r; ++x) ++starts[(size_t)y * across + x + 1];
        spans.push_back(s);
        in.push_back({ { (float)q.p.x, (float)q.p.y }, { (float)q.q.x, (float)q.q.y }, (float)q.r0, (float)q.r1, (float)q.soft, (float)q.alpha,
                       { q.c0.r, q.c0.g, q.c0.b, q.c0.a }, { q.c1.r, q.c1.g, q.c1.b, q.c1.a }, q.kind, q.mode, (float)q.turn, q.tint });
    }
    for (size_t k = 1; k < starts.size(); ++k) starts[k] += starts[k - 1];
    list.assign(std::max<size_t>(1, starts.back()), 0);
    static std::vector<uint32_t> at;
    at.assign(starts.begin(), starts.end());
    for (size_t k = 0; k < spans.size(); ++k)
        for (int y = spans[k].t; y <= spans[k].b; ++y) for (int x = spans[k].l; x <= spans[k].r; ++x) list[at[(size_t)y * across + x]++] = (uint32_t)k;
    if (in.empty()) in.push_back({});
    if (!a.things.Fill(in.data(), in.size(), sizeof(ThingIn)) || !a.starts.Fill(starts.data(), starts.size(), 4) || !a.list.Fill(list.data(), list.size(), 4)) { ok = false; return; }
    Ref shape;
    if (t.own.w) {   // taken to the card once
        for (auto it = a.own.begin(); it != a.own.end() && !shape; ++it) if (it->img.w == t.own.w && it->img.h == t.own.h && it->img.px == t.own.px) { shape = it->tex; a.own.splice(a.own.begin(), a.own, it); }
        if (!shape) {
            if (!(shape = Upload(t.own))) { ok = false; return; }
            a.own.push_front({ t.own, shape });
            if (a.own.size() > 32) a.own.pop_back();
        }
    }
    New(0, onNothing ? 1 : 0);
    Set(0, gw, gh);
    now = Make(kPut, onNothing ? nullptr : now, shape, Floats, true);
}

// ------------------------------------------------------------------ one Effect, as its file in Render/Fx does it

template <size_t N> int Which(const std::string& v, const char* const (&all)[N], int other = 0) {
    for (size_t k = 0; k < N; ++k) if (v == all[k]) return (int)k;
    return other;
}
int Pin(const std::string& p) { static const char* const k[] = { "none", "centre", "left", "right", "top", "bottom", "all" }; return Which(p, k); }

bool One(Work_& p, Fx& f, const std::string& kind) {
    const double s = f.s, sec = f.sec;
    const auto N = [&](const char* k) { return f.N(k); };
    const auto T = [&](const char* k) { return f.T(k); };
    const auto box = [&] { p.Set(0, f.L, f.Tp, f.W, f.H); };
    const auto smear = [&](int passes, int way, int keep, const std::function<void(double t)>& set) {
        for (int q = 0; q < passes; ++q) { p.New(way, keep); set((double)(1 << q) / (1 << passes)); p.Step(kSmear); }
    };
    if (kind == "blur.gaussian") { p.Gaussian(N("fx.blur") * s, T("fx.dims"), false); return true; }
    if (kind == "blur.box" || kind == "blur.fast") {
        const bool fast = kind == "blur.fast", rep = f.On1("fx.repeat");
        const std::string dims = T("fx.dims");
        const double r = fast ? N("fx.blur") * s * 0.7 : N("fx.radius") * s;
        for (int k = 0, n = fast ? 2 : (int)N("fx.iterations"); k < n; ++k) {
            if (dims != "v") p.BoxPass(r, true, rep);
            if (dims != "h") p.BoxPass(r, false, rep);
        }
        return true;
    }
    if (kind == "blur.directional") {
        const double len = N("fx.length") * s;
        if (len < 0.5) return true;
        const Vec2 d = Dir(N("fx.dir")) * len;
        p.From(Of([&](Vec2 q) { return q - d / 2; }));
        smear(PassesFor(len), 0, 0, [&](double t) { p.Set(0, d.x * t, d.y * t); });
        return true;
    }
    if (kind == "blur.radial") {
        const Vec2 c = f.At("fx.cx", "fx.cy");
        const std::string type = T("fx.type"), aa = T("fx.aa");
        const int most = aa == "low" ? 4 : aa == "medium" ? 5 : aa == "high" ? 6 : 7;
        const double am = N("fx.amount"), far_ = std::hypot(f.W, f.H) / 2;
        if (type == "spin") {
            const double a = Rad(am);
            p.From(Of([&](Vec2 q) { return Rotate(q, c, -a / 2); }));
            smear(std::min(most, PassesFor(a * far_)), 1, 0, [&](double t) { p.Set(0, c.x, c.y, std::sin(a * t), std::cos(a * t)); });
            return true;
        }
        const double zoom = am / 100;
        const bool wave = type == "wave";
        const Vec2 d = Dir(N("fx.moddir"));
        const int seed = (int)N("fx.seed");
        smear(std::min(most, PassesFor(zoom * far_)), wave ? 3 : 2, 0, [&](double t) {
            p.Set(0, c.x, c.y, std::max(0.05, 1 + zoom * t));
            if (!wave) return;
            p.Set(1, t, zoom, std::max(1.0, N("fx.modradius") * s), N("fx.modint") / 100);
            p.Set(2, d.x, d.y, f.On1("fx.moddiron"), Rnd(seed));
            p.Set(3, seed);
        });
        return true;
    }
    if (kind == "blur.radialfast") {
        const Vec2 c = f.At("fx.cx", "fx.cy");
        const double z = N("fx.amount") / 100;
        const std::string how = T("fx.zoom"), mode = T("fx.blend");
        const Ref src = p.now;
        smear(PassesFor(z * std::hypot(f.W, f.H) / 2), 2, how == "bright" ? 1 : how == "dark" ? 2 : 0, [&](double t) { p.Set(0, c.x, c.y, 1 + z * t); });
        if (mode != "opaque") { const Ref img = p.now; p.now = src; p.Two(0, Mode(mode), img); }
        return true;
    }
    if (kind == "glow") {
        const Ref src = p.now;
        const std::string cols = T("fx.colors"), mode = T("fx.blend"), comp = T("fx.composite");
        p.New(0, T("fx.basedon") == "color"); p.Set(0, N("fx.threshold") / 100); p.Step(kGlow);
        p.Gaussian(N("fx.radius") * s, T("fx.dims"), false);
        static const std::pair<const char*, unsigned> kNamed[] = { { "red", 0xFF2A2A }, { "green", 0x34FF5A }, { "blue", 0x2E6BFF }, { "purple", 0xA63CFF }, { "teal", 0x1FE0D0 }, { "yellow", 0xFFE02E } };
        unsigned named = 0;
        for (auto& kv : kNamed) if (cols == kv.first) named = kv.second;
        static const char* const loops[] = { "abcba", "bcab", "cbac", "acba", "bacb", "cabc" };
        static const int order[][3] = { { 0, 1, 2 }, { 1, 2, 0 }, { 2, 1, 0 }, { 0, 2, 1 }, { 1, 0, 2 }, { 2, 0, 1 } };
        const std::string loop = T("fx.looping");
        const bool two = loop == "sawab" || loop == "sawba";
        const Color a = f.Col("fx.colora"), b = f.Col("fx.colorb");
        p.New(1, named ? 1 : cols == "map" ? 2 : cols == "ab" ? (two ? 3 : 4) : 0);
        p.Set(0, N("fx.intensity"), N("fx.loops"), Fract(N("fx.phase") / 360), std::clamp(N("fx.mid") / 100, 0.01, 0.99));
        const int* o = order[Which(loop, loops)];
        p.Set(1, o[0], o[1], o[2]);
        p.Col(0, named ? Color::Rgb(named) : loop == "sawba" ? b : a);
        p.Col(1, loop == "sawba" ? a : b);
        p.Col(2, f.Col("fx.colorc"));
        p.Step(kGlow);
        if (const Fx::Moved at = f.Where(); at.on) p.From(Of([&](Vec2 q) { return at.From(q); }));
        if (comp == "none") return true;
        const Ref glow = p.now;
        if (comp == "behind") {
            const int m = mode == "sub" || mode == "mul" ? 0 : Mode(mode);
            if (m) { p.now = nullptr; p.Two(0, m, glow); }   // laid on nothing
            p.Two(0, 0, src);
        } else { p.now = src; p.Two(0, Mode(mode), glow); }
        return true;
    }
    if (kind == "shadow") {
        const Vec2 off = Dir(N("fx.angle")) * (N("fx.distance") * s);
        const double soft = N("fx.size") * s;
        const Fx::Moved at = f.Where();
        const Ref src = p.now;
        p.From(Of([&](Vec2 q) { return at.From(q) - off; }));
        if (soft > 0.3) p.Gaussian(soft, "both", false);
        p.New(Mode(T("fx.blend")));
        p.Set(0, N("fx.spread") / 100, N("fx.noise") / 100, N("fx.opacity") / 100);
        p.Col(0, f.Col("effect.color"));
        p.Step(kShadow, src);
        return true;
    }
    if (kind == "tint") { p.New(0); p.Set(0, N("fx.amount") / 100); p.Col(0, f.Col("fx.black")); p.Col(1, f.Col("fx.white")); p.Step(kColours); return true; }
    if (kind == "huesat") {
        p.New(1, f.On1("fx.colorize"));
        p.Set(0, std::fmod(N("fx.hue") + N("fx.cycle") * 360 * sec, 360.0), N("fx.sat") / 100, N("fx.light") / 100);
        p.Step(kColours);
        return true;
    }
    if (kind == "levels") {
        const std::string ch = T("fx.channel");
        p.New(2, ch == "rgb" ? 7 : ch == "r" ? 1 : ch == "g" ? 2 : ch == "b" ? 4 : ch == "a" ? 8 : 0);
        p.Set(0, N("fx.inblack") / 255, N("fx.inwhite") / 255, 1 / N("fx.gamma"));
        p.Set(1, N("fx.outblack") / 255, N("fx.outwhite") / 255);
        p.Step(kColours);
        return true;
    }
    if (kind == "gradientmap") {
        p.New(3);
        p.Set(0, N("fx.mid") / 100, N("fx.amount") / 100);
        p.Col(0, f.Col("fx.colora")); p.Col(1, f.Col("fx.colorb")); p.Col(2, f.Col("fx.colorc"));
        p.Step(kColours);
        return true;
    }
    if (kind == "posterize") { p.New(4); p.Set(0, std::max(1.0, std::floor(N("fx.levels")) - 1)); p.Step(kColours); return true; }
    if (kind == "wave") {
        static const char* const types[] = { "sine", "square", "triangle", "saw", "circle", "semi", "uncircle", "noise", "smooth" };
        const Vec2 d = Dir(N("fx.dir"));
        const int type = Which(T("fx.type"), types);
        const double ph = N("fx.phase") / 360 + sec * N("fx.speed");
        p.New(0, Pin(T("fx.pin"))); box();
        p.Set(1, N("fx.height") * s, std::max(0.5, N("fx.width") * s), type < 7 ? Fract(ph) : ph, type);
        p.Set(2, d.x, d.y);
        p.Step(kDistort);
        return true;
    }
    if (kind == "displace") {
        static const char* const types[] = { "both", "v", "h", "bulge", "twist" };
        const std::string type = T("fx.type");
        const double sz = std::max(1.0, N("fx.size") * s);
        p.New(1, Pin(T("fx.pin"))); box();
        p.Set(1, N("fx.amount") * s * 0.8, sz, N("fx.evolution") / 360 * 4 + sec * N("fx.speed"), type == "smoother" ? sz * 1.8 : sz);
        p.Set(2, std::min(6, (int)N("fx.complexity")), (int)N("fx.seed"), Which(type, types));
        p.Step(kDistort);
        return true;
    }
    if (kind == "twirl") {
        const Vec2 c = f.At("fx.cx", "fx.cy");
        const double turn = N("fx.turn");
        p.New(2); box();
        p.Set(1, c.x, c.y, std::max(1.0, N("fx.radius") / 100 * std::max(f.W, f.H)), Rad(N("fx.angle")) * (turn > 0 ? std::sin(2 * kPi * sec * turn) : 1));
        p.Step(kDistort);
        return true;
    }
    if (kind == "bulge") {
        const Vec2 c = f.At("fx.cx", "fx.cy");
        const double rx = std::max(1.0, N("fx.rx") * s), ry = std::max(1.0, N("fx.ry") * s);
        p.New(3, f.On1("fx.pinall")); box();
        p.Set(1, c.x, c.y, rx, ry);
        p.Set(2, N("fx.height"), N("fx.taper") * s / std::max(rx, ry));
        p.Step(kDistort);
        return true;
    }
    if (kind == "ripple") {
        const Vec2 c = f.At("fx.cx", "fx.cy");
        p.New(4, T("fx.type") == "sym"); box();
        p.Set(1, c.x, c.y, std::max(1.0, N("fx.radius") / 100 * std::hypot(f.W, f.H) / 2), std::max(1.0, N("fx.width") * s));
        p.Set(2, N("fx.height") * s, Fract(N("fx.phase") / 360 + sec * N("fx.speed")));
        p.Step(kDistort);
        return true;
    }
    if (kind == "gen.gradient") {
        const Vec2 a = f.At("fx.sx", "fx.sy"), b = f.At("fx.ex", "fx.ey");
        p.New(0, T("fx.type") == "radial"); box();
        p.Set(1, a.x, a.y, b.x, b.y);
        p.Set(2, N("fx.scatter") * s, N("fx.mix") / 100, std::max(1.0, (b - a).Len2()));
        p.Col(0, f.Col("fx.colora")); p.Col(1, f.Col("fx.colorb"));
        p.Step(kDrawn);
        return true;
    }
    if (kind == "noise") {
        const double fps = N("fx.fps");
        p.New(1, (f.On1("fx.color") ? 1 : 0) | (f.On1("fx.clip") ? 2 : 0)); box();
        p.Set(1, N("fx.amount") / 100, std::max(1.0, N("fx.size") * s), fps > 0 ? std::floor(sec * fps) : 0);
        p.Step(kDrawn);
        return true;
    }
    if (kind == "fractal") {
        static const char* const types[] = { "basic", "turbbasic", "turbsharp", "turbsmooth", "max", "strings", "dynamic", "cloudy" };
        const std::string mode = T("fx.blend");
        p.New(2, f.On1("fx.invert")); box();
        p.Set(1, std::max(1.0, N("fx.scale") * s * 0.6), N("fx.contrast") / 100, N("fx.brightness") / 100, N("fx.subinf") / 100);
        p.Set(2, 100 / std::max(10.0, N("fx.subscale")), N("fx.evolution") / 360 * 4 + sec * N("fx.speed"), N("fx.opacity") / 100, Rad(N("fx.rotation")));
        p.Set(3, N("fx.ox") * s, N("fx.oy") * s, (int)N("fx.complexity"), (int)N("fx.seed"));
        p.Set(4, Which(T("fx.type"), types), mode == "opaque" ? 6 : Mode(mode));
        p.Col(0, f.Col("effect.color"));
        p.Step(kDrawn);
        return true;
    }
    if (kind == "shine") {
        const double w = std::max(1.0, N("fx.width") * s), a = Rad(N("fx.angle")), lean = std::fabs(std::tan(a)) * f.H, span = f.W + lean + 2 * w;
        const double go = 1.0 / std::max(0.05, N("effect.speed") / 100), all = go + N("fx.pause");
        p.New(3); box();
        p.Set(1, std::fmod(sec, all) / go * span - w - lean / 2, w, N("fx.soft") / 100, N("fx.intensity") / 100);
        p.Set(2, std::tan(a));
        p.Col(0, f.Col("effect.color"));
        p.Step(kDrawn);
        return true;
    }
    if (kind == "edges") { p.New(4, f.On1("fx.invert")); box(); p.Set(1, Sat(N("fx.mix") / 100)); p.Step(kDrawn); return true; }
    if (kind == "emboss") {
        const Vec2 d = Dir(N("fx.dir")) * std::max(0.5, N("fx.relief") * s);
        p.New(5); box();
        p.Set(1, Sat(N("fx.mix") / 100), N("fx.contrast") / 100, d.x, d.y);
        p.Step(kDrawn);
        return true;
    }
    if (kind == "mosaic") {
        for (const bool along : { true, false }) {
            p.New(along, f.On1("fx.sharp"));
            p.Set(0, along ? f.L : f.Tp, std::max(1.0, along ? f.W / N("fx.nx") : f.H / N("fx.ny")));
            p.Step(kBlocks);
        }
        return true;
    }
    if (kind == "wipe" || kind == "dissolve" || kind == "iris" || kind == "blinds") {
        const double d = Done(f.fx, f.ms), fe = std::max(1.0, N("fx.feather") * s);
        p.New(kind == "wipe" ? 0 : kind == "dissolve" ? 1 : kind == "iris" ? 2 : 3); box();
        if (kind == "wipe") {
            const Vec2 v = Dir(N("fx.angle"));
            const double span = std::fabs(v.x) * f.W + std::fabs(v.y) * f.H;
            p.Set(1, v.x, v.y, d * (span + fe) - fe, fe);
            p.Set(2, span / 2);
        } else if (kind == "dissolve") {
            p.Set(1, std::max(1.0, N("fx.bw") * s), std::max(1.0, N("fx.bh") * s), std::min(1.0, N("fx.feather") / 50), d);
            p.Set(2, (int)N("fx.seed"));
        } else if (kind == "iris") {
            const Vec2 c = f.At("fx.cx", "fx.cy");
            const int n = (int)N("fx.points");
            const double in = N("fx.inner") / 100;
            p.Set(1, c.x, c.y, d * (std::hypot(f.W, f.H) * 0.75 / std::max(0.3, in * std::cos(kPi / n)) + fe) - fe, fe);
            p.Set(2, n, in, Rad(N("fx.rotation")));
        } else {
            const Vec2 v = Dir(N("fx.dir")).Perp();
            const double w = std::max(1.0, N("fx.width") * s), fo = std::min(fe, w);
            p.Set(1, v.x, v.y, d * (w + fo) - fo, fo);
            p.Set(2, w);
        }
        p.Step(kGone);
        return true;
    }
    if (kind == "particles" || kind == "burst" || kind == "sparks" || kind == "rain" || kind == "trail" || kind == "beam" || kind == "lightning" || kind == "gen.stroke") {
        Things things;   // the Effect's own file says what is where; the card lays it down
        f.img.onCard = &things;
        Run(f, kind);
        f.img.onCard = nullptr;
        if (kind == "gen.stroke") {
            const Ref src = p.now;
            const std::string style = T("fx.style");
            p.Put(things, true);
            const Ref ink = p.now;
            p.now = src;
            p.New(9, style == "reveal" ? 2 : style == "transparent" ? 1 : 0);
            p.Set(0, Sat(N("fx.opacity") / 100));
            p.Col(0, f.Col("effect.color"));
            p.Step(kTwo, ink);
        } else p.Put(things, kind == "beam" && !f.On1("fx.over"));
        return true;
    }
    return kind.empty();
}

// As Apply (FxRender.cpp): the Effect where it was moved to, and at its opacity.
bool Apply(Work_& p, const Node* fx, double ms, double s, double pad, const Rect& box, const Shape* outline) {
    Img blank;
    blank.w = p.w; blank.h = p.h;
    const std::string kind = KindOf(fx);
    const Ref before = p.now;
    Fx f(blank, fx, ms, s, pad, box, outline);
    const Fx::Moved at = f.Where();
    const auto back = [&] { return Of([&](Vec2 q) { return at.From(q); }); };
    bool did;
    if (!at.on || kind == "glow" || kind == "shadow" || kind == "particles" || kind == "burst" || kind == "sparks") did = One(p, f, kind);
    else if (TreatsWhatIsUnder(kind)) {
        did = One(p, f, kind);
        const double room = Reach(fx, ms, box) * s;
        const anim::Pose m = back();
        const Ref img = p.now;
        p.now = before;
        p.New(7);
        p.Set(0, m.a, m.b, m.c, m.d);
        p.Set(1, at.mid.x, at.mid.y, f.W / 2 + room, f.H / 2 + room);
        p.Set(2, at.z, m.e, m.f);
        p.Step(kTwo, img);
    } else {
        p.From(Of([&](Vec2 q) { return at.To(q); }));
        const Ref there = p.now;
        did = One(p, f, kind);
        if (!Reshapes(kind)) {
            const Ref img = p.now;
            p.now = there;
            p.Two(4, 0, img);
            p.From(back());
            const Ref more = p.now;
            p.now = before;
            p.Two(5, 0, more);
        } else p.From(back());
    }
    if (fx->PropNum("opacity", 100) < 100 || !fx->Prop("anim.opacity").empty()) {
        const Ref img = p.now;
        p.now = before;
        p.Two(1, 0, img, Sat(anim::Evaluate(anim::Read(fx, "opacity"), anim::LocalTime(fx, ms), fx->PropNum("opacity", 100)) / 100));
    }
    return did && p.ok;
}

// Draws with Direct2D on a picture of the card.
Ref Paint(int w, int h, double s, Vec2 origin, const std::function<void(Gfx&)>& draw) {
    Ref r = Take(Paper, w, h);
    if (!r) return nullptr;
    r->rt->BeginDraw();
    {
        Gfx g(r->rt);
        r->rt->SetTransform(D2D1::Matrix3x2F::Identity());
        r->rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        r->rt->SetTransform(D2D1::Matrix3x2F::Translation((float)-origin.x, (float)-origin.y) * D2D1::Matrix3x2F::Scale((float)s, (float)s));
        draw(g);
    }
    return SUCCEEDED(r->rt->EndDraw()) ? r : nullptr;
}

// As Run (FxRender.cpp): the Effects of `list`, in order.
bool Run(Work_& p, const Node* comp, const std::vector<const Node*>& list, const Scene& sc, double ms, double s, Vec2 origin, double pad, bool moves, anim::Pose& move, float& alpha) {
    const Vec2 mid = sc.bounds.Center();
    const anim::Pose back = Inverse(sc.poseAt ? sc.poseAt(ms) : anim::Pose{});
    for (const Node* fx : list) {
        const std::string k = KindOf(fx);
        const Whole now = WholeOf(fx, k, sc, ms, mid);
        if (k == "posterizetime") continue;
        if (k == "pulse" || k == "spin") {
            if (moves) { move = move.Then(now.move); continue; }
            const Vec2 c{ (mid.x - origin.x) * s, (mid.y - origin.y) * s };
            p.From(Of([&](Vec2 q) { return c + Rotate((q - c) / std::max(0.01, now.grow), {}, -now.turn); }));
        } else if (k == "flash" || k == "fade") {
            if (fx->Prop("effect.region") == "unbound") continue;
            if (moves) alpha *= now.fade; else p.Two(2, 0, nullptr, now.fade);
        } else if (k == "echo" || k == "time.trails") {
            if (!sc.poseAt) continue;
            std::string mode;
            const auto copies = Echoes(fx, k, sc, ms, back, mode);
            const Ref src = p.now;
            if (mode == "back") p.now = nullptr;
            for (size_t q = copies.size(); q-- > 0;) {
                const float ca = Sat(copies[q].second * now.strength);
                if (ca <= 0.002f) continue;
                const anim::Pose& r = copies[q].first;
                const Ref under = p.now;
                p.now = src;
                p.From(Of([&](Vec2 v) { const Vec2 o = r.Apply({ v.x / s + origin.x, v.y / s + origin.y }); return Vec2{ (o.x - origin.x) * s, (o.y - origin.y) * s }; }));
                const Ref copy = p.now;
                p.now = under;
                p.Two(mode == "max" ? 8 : 0, mode == "add" ? 1 : mode == "screen" ? 2 : 0, copy, ca);
            }
            if (mode == "back") p.Two(0, 0, src);
        } else if (k == "matte") {
            Node* m = sc.find ? sc.find(fxp::Str(fx, "fx.layer")) : nullptr;
            if (!m || m == comp || !m->shape || !sc.drawOther) continue;
            const Ref mask = Paint(p.w, p.h, s, origin, [&](Gfx& mg) { sc.drawOther(mg, m); });
            if (!mask) continue;
            const std::string t = fxp::Str(fx, "fx.type");
            p.Two(6, (t.rfind("luma", 0) == 0 ? 1 : 0) | (t == "alphainv" || t == "lumainv" ? 2 : 0), mask, now.strength);
        } else {
            const Ref was = p.now;
            const Shape at = anim::ShapeAt(comp, ms);
            if (!Apply(p, fx, ms, s, pad, sc.bounds, comp->shape ? &at : nullptr)) return false;
            if (fx->PropBool("effect.clip", false)) p.Two(3, 0, was);
        }
        if (!p.ok) return false;
    }
    return p.ok;
}

// Whether a picture of the card can be shown on `rt` (one of its own: a window's, or a part of one).
ID2D1Bitmap* Share(ID2D1RenderTarget* rt, const Ref& r) {
    IDXGISurface* s = nullptr;
    ID2D1Bitmap* b = nullptr;
    const auto props = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_R8G8B8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    if (r && SUCCEEDED(r->t->QueryInterface(__uuidof(IDXGISurface), (void**)&s)) && FAILED(rt->CreateSharedBitmap(__uuidof(IDXGISurface), s, &props, &b))) b = nullptr;
    SafeRelease(s);
    return b;
}
} // namespace

bool Draw(Gfx& g, const Node* comp, const std::vector<Pass>& passes, const std::vector<const Node*>& whole, const Scene& sc, double ms, double s, Vec2 origin, double pad, int w, int h) {
    if (!Ready()) return false;
    FZ_TRACE();
    All& a = A();
    {   // (a picture for a file, drawn by the processor, has no use for the card)
        Ref small = Take(Shown, 32, 32);
        ID2D1Bitmap* b = Share(g.rt(), small);
        if (!b) return false;
        b->Release();
    }
    anim::Pose move;
    float alpha = 1;
    Ref total;
    for (const Pass& q : passes) {
        const auto paint = [&](Gfx& pg) { sc.draw(pg, q.part, ms); };
        Work_ p{ w, h, nullptr };
        if (sc.looks && q.part != 2) {   // what holds still is drawn once
            const uint64_t key = LooksKey(sc.looks, origin, s, q.part, w, h);
            All::Kept& kept = a.kept[key];
            kept.used = ++a.clock;
            if (!kept.tex) kept.tex = Paint(w, h, s, origin, paint);
            p.now = kept.tex;
            if (!p.now) { a.kept.erase(key); return false; }
            size_t bytes = 0;
            for (const auto& e : a.kept) bytes += e.second.tex ? e.second.tex->Bytes() : 0;
            while (bytes > kMostKept && a.kept.size() > 1) {
                auto old = a.kept.begin();
                for (auto it = a.kept.begin(); it != a.kept.end(); ++it) if (it->second.used < old->second.used) old = it;
                bytes -= old->second.tex->Bytes();
                a.kept.erase(old);
            }
        } else if (!(p.now = Paint(w, h, s, origin, paint))) return false;
        if (!Run(p, comp, *q.fx, sc, ms, s, origin, pad, passes.size() == 1, move, alpha)) return false;
        if (total) { const Ref over = p.now; p.now = total; p.Two(0, 0, over); }
        if (!p.ok) return false;
        total = p.now;
    }
    Work_ p{ w, h, total };
    if (!total || (!whole.empty() && !Run(p, comp, whole, sc, ms, s, origin, pad, true, move, alpha))) return false;
    p.New();
    const Ref last = p.Make(kLast, p.now, nullptr, Shown);
    ID2D1Bitmap* bmp = last ? Share(g.rt(), last) : nullptr;
    if (!bmp) return false;
    a.shown.push_back(last);   // (read when the window's picture is done)
    D2D1_MATRIX_3X2_F old;
    g.rt()->GetTransform(&old);
    if (move.moved) g.rt()->SetTransform(D2D1::Matrix3x2F((float)move.a, (float)move.b, (float)move.c, (float)move.d, (float)move.e, (float)move.f) * old);
    const D2D1_RECT_F from = D2D1::RectF(0, 0, (float)w, (float)h);
    g.rt()->DrawBitmap(bmp, D2D1::RectF((float)origin.x, (float)origin.y, (float)(origin.x + w / s), (float)(origin.y + h / s)), std::clamp(sc.opacity * alpha, 0.f, 1.f), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &from);
    g.rt()->SetTransform(old);
    bmp->Release();
    ++a.uses.pictures;
    return true;
}

void FrameDone() { A().shown.clear(); }
void Free() { FZ_TRACE(); Clear(); }
Uses Used() { return A().uses; }

bool Work(Img& img, const Node* comp, const std::vector<const Node*>& list, const Scene& sc, double ms, double s, Vec2 origin, double pad) {
    FZ_TRACE();
    if (!Ready()) return false;
    Work_ p{ img.w, img.h, Upload(img) };
    anim::Pose move;
    float alpha = 1;
    if (!p.now || !Run(p, comp, list, sc, ms, s, origin, pad, false, move, alpha)) return false;
    if (!p.now) return false;
    D3D11_TEXTURE2D_DESC d{};
    p.now->t->GetDesc(&d);
    if (d.Format != DXGI_FORMAT_R32G32B32A32_FLOAT) return false;
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* t = nullptr;
    D3D11_MAPPED_SUBRESOURCE m{};
    if (FAILED(card::Device()->CreateTexture2D(&d, nullptr, &t))) return false;
    card::Context()->CopyResource(t, p.now->t);
    const bool ok = SUCCEEDED(card::Context()->Map(t, 0, D3D11_MAP_READ, 0, &m));
    if (ok) {
        for (int y = 0; y < img.h; ++y) std::memcpy(img.At(0, y), (const BYTE*)m.pData + (size_t)y * m.RowPitch, (size_t)img.w * 16);
        card::Context()->Unmap(t, 0);
    }
    t->Release();
    return ok;
}

} // namespace fz::fxr::oncard
