#include "Export/FxBake.h"
#include "Anim/Keyframes.h"
#include "Anim/Pose.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/EffectParams.h"
#include "Doc/LookFx.h"
#include "Export/GameSupport.h"
#include "Render/FxRender.h"
#include "Render/RolePreview.h"
#include "Render/ShapeGeo.h"
#include "Render/Vectorize.h"
#include "Tools/Transform.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace fz::fxbake {

namespace {

std::string KindOf(const Node* fx) {
    std::string k = fx->Prop("effect.kind", "glow");
    return k == "glow.outer" || k == "glow.inner" ? "glow" : k;
}
bool Pooled(const std::string& k) { return k == "particles" || k == "burst" || k == "sparks" || k == "rain"; }
// Effects that only add something, so they fit over whatever the game draws there.
bool Adds(const Node* fx) {
    const std::string k = KindOf(fx);
    if (k == "gen.stroke") return fxp::Str(fx, "fx.style") == "original";
    if (k == "beam") return fxp::On(fx, "fx.over");
    if (k == "glow") return fxp::Str(fx, "fx.composite") == "above";
    for (const char* a : { "shadow", "lightning", "shine", "trail", "fractal", "gen.gradient" }) if (k == a) return true;
    return false;
}
// Roles the game fills with something of its own (a face, a map, icons): the drawn shape is only their place.
bool GameDraws(const Node* c) { return rolepreview::Filled(c); }
bool SameTrigger(const anim::Trigger& a, const anim::Trigger& b) { return a.mode == b.mode && a.event == b.event && a.spell == b.spell && a.command == b.command && a.logic == b.logic; }

// One round of an Effect in ms: 0 = it stands still. `ends` = it comes back to where it began.
double Round(const Node* fx, bool& ends) {
    const std::string k = KindOf(fx);
    auto N = [&](const char* key) { return fxp::Num(fx, key, 0); };
    auto per = [](double times) { times = std::fabs(times); return times < 1e-4 ? 0.0 : 1000 / times; };
    ends = true;
    if (k == "wave") { const std::string t = fxp::Str(fx, "fx.type"); if (t == "noise" || t == "smooth") { ends = false; return per(N("fx.speed")) > 0 ? 2400 : 0; } return per(N("fx.speed")); }
    if (k == "ripple") return per(N("fx.speed"));
    if (k == "twirl") return per(N("fx.turn"));
    if (k == "huesat") return per(N("fx.cycle"));
    if (k == "gen.stroke") return per(N("fx.travel"));
    if (k == "trail") return per(N("fx.speed") * std::max(1.0, std::floor(N("fx.count"))));
    if (k == "beam") return fxp::On(fx, "fx.auto") ? per(N("fx.speed")) : 0;
    if (k == "lightning") return N("fx.speed") > 0 ? 12000 / N("fx.speed") : 0;
    if (k == "noise") return N("fx.fps") > 0 ? 8000 / N("fx.fps") : 0;
    if (k == "displace" || k == "fractal") { ends = false; return std::fabs(N("fx.speed")) > 1e-4 ? 2400 : 0; }
    if (k == "wipe" || k == "dissolve" || k == "iris" || k == "blinds") return fxp::On(fx, "fx.auto") ? 2 * (std::max(0.001, N("fx.duration")) + N("fx.hold")) * 1000 : 0;
    if (k == "shine") return (1 / std::max(0.05, N("effect.speed") / 100) + N("fx.pause")) * 1000;
    return 0;
}

// The moments of one round a picture is made at.
std::vector<double> Moments(const std::vector<const Node*>& moving, double total, int most) {
    std::vector<double> t;
    auto even = [&](double a, double b, int n) { for (int i = 0; i < n; ++i) t.push_back(a + (b - a) * i / n); };
    if (total <= 0) return { 0 };
    if (moving.size() == 1) {
        const Node* fx = moving[0];
        const std::string k = KindOf(fx);
        if (k == "lightning") { even(0, total, 12); for (double& v : t) v += 0.5; return t; }
        if (k == "noise") { even(0, total, 8); for (double& v : t) v += 0.5; return t; }
        if (k == "shine") {
            const double go = 1000 / std::max(0.05, fxp::Num(fx, "effect.speed", 0) / 100);
            even(0, std::min(go, total), std::clamp((int)(go / 33), 8, most - 1));
            if (total > go + 1) t.push_back(go + 0.5);
            return t;
        }
        if (k == "wipe" || k == "dissolve" || k == "iris" || k == "blinds") {   // there, and the same pictures back
            const double dur = std::max(1.0, fxp::Num(fx, "fx.duration", 0) * 1000), hold = fxp::Num(fx, "fx.hold", 0) * 1000;
            const int n = std::clamp((int)(dur / 33), 6, most - 1);
            t.push_back(0);
            for (int i = 1; i < n; ++i) t.push_back(hold + dur * i / n);
            t.push_back(hold + dur);
            for (int i = 1; i < n; ++i) t.push_back(2 * hold + dur + dur * i / n);
            return t;
        }
    }
    even(0, total, std::clamp((int)std::lround(total / 40), 2, most));
    return t;
}

// What has to lie over `was` to look like `now`, as little of it as will do. False: it can't be done
// (something is taken away).
bool Over(const fxr::Img& now, const fxr::Img& was, fxr::Img& out) {
    out = fxr::Img(now.w, now.h);
    size_t bad = 0, all = 0;
    for (size_t p = 0; p + 3 < now.px.size(); p += 4) {
        const float* f = &now.px[p];
        const float* b = &was.px[p];
        if (f[3] < 0.01f && b[3] < 0.01f) continue;
        ++all;
        float far_ = 0;
        for (int c = 0; c < 4; ++c) far_ = std::max(far_, std::fabs(f[c] - b[c]));
        if (far_ < 0.012f) continue;
        double a = 0;
        if (b[3] < 0.97f) a = (f[3] - b[3]) / (1 - b[3]);
        if (f[3] < b[3] - 0.03f) { ++bad; continue; }
        for (int c = 0; c < 3; ++c) {
            const double B = b[3] < 0.97f ? b[c] / std::max(0.01f, b[3]) : b[c], F = b[3] < 0.97f ? f[c] / std::max(0.01f, f[3]) : f[c];
            // (counts only as far as there is something underneath)
            if (B > F + 1e-4) a = std::max(a, b[3] * (1 - F / B));
            else if (F > B + 1e-4) a = std::max(a, b[3] * (F - B) / std::max(1e-4, 1 - B));
        }
        a = std::clamp(a, 0.0, 1.0);
        float* o = &out.px[p];
        o[3] = (float)a;
        for (int c = 0; c < 3; ++c) o[c] = (float)std::clamp(f[c] - (1 - a) * b[c], 0.0, a);
    }
    return bad * 200 <= all;
}

// Where along the box a bar's fill has got to at each value.
void FillPath(const Node* comp, Steps& s) {
    std::vector<Vec2> p = comp->shape->barPath;
    const Rect b = comp->shape->Bounds();
    if (p.size() < 2) p = { { b.l, b.Center().y }, { b.r, b.Center().y } };
    const Vec2 go = p.back() - p.front();
    s.vertical = std::fabs(go.y) > std::fabs(go.x);
    s.reverse = s.vertical ? go.y < 0 : go.x < 0;   // up, or to the left
    double len = 0;
    std::vector<double> at{ 0 };
    for (size_t i = 1; i < p.size(); ++i) at.push_back(len += Dist(p[i - 1], p[i]));
    if (len <= 0) len = 1;
    double most = 0;
    s.path.push_back({ 0, 0 });
    for (int k = 0; k <= 20; ++k) {
        const double d = len * k / 20;
        size_t i = 1;
        while (i + 1 < p.size() && at[i] < d) ++i;
        const Vec2 q = Lerp(p[i - 1], p[i], (d - at[i - 1]) / std::max(1e-9, at[i] - at[i - 1]));
        double v = s.vertical ? (q.y - s.box.t) / s.box.H() : (q.x - s.box.l) / s.box.W();
        if (s.reverse) v = 1 - v;
        most = std::max(most, std::clamp(v, 0.0, 1.0));
        s.path.push_back({ k == 20 ? 0.998 : std::max(0.002, k / 20.0), most });
    }
    s.path.push_back({ 1, 1 });
}

} // namespace

// It was moved, scaled or turned away from its Component.
static bool Moved(const Node* fx) {
    const auto off = [&](const char* k, double rest) { return std::fabs(fxp::Num(fx, k, 0) - rest) > 1e-6; };
    return fxp::Placed(KindOf(fx)) && (off("fx.movex", 0) || off("fx.movey", 0) || off("fx.movescale", 100) || off("fx.moveturn", 0));
}

Way WayOf(const Node* fx, std::wstring* why) {
    FZ_TRACE();
    auto no = [&](const wchar_t* w) { if (why) *why = w; return Way::None; };
    const std::string k = KindOf(fx);
    const Node* c = fx->parent;
    if (!c || c->level != Level::Component) return no(L"an Effect plays on the Component it sits in");
    if (gamesupport::PlayableKind(k)) return Way::Live;
    if (!c->shape || c->shape->points.size() < 2) return no(L"its Component has no shape");
    if (Pooled(k)) return Way::Particles;
    if (c->Prop("role") == "text") return no(L"the game writes a text's letters itself; put the Effect on a shape behind it");
    if (k == "matte") { if (fxp::Str(fx, "fx.layer").empty()) return no(L"it has no Matte Component yet"); }
    if (k == "posterizetime") return Way::Steps;
    if (GameDraws(c) && !Adds(fx)) return no(L"the game draws this Component's picture itself; only Effects that add something fit on it");
    if ((k == "glow" || k == "shadow") && !Moved(fx) && !c->action && anim::TriggerOf(fx).mode == "always" && !anim::HasOwnKeys(fx) && !anim::HasPointKeys(c)) {
        for (auto& o : c->children)
            if (o.get() != fx && o->level == Level::Effect && o->visible && !o->support && !gamesupport::PlayableKind(KindOf(o.get())) && !Pooled(KindOf(o.get())) &&
                ((KindOf(o.get()) != "glow" && KindOf(o.get()) != "shadow") || Moved(o.get()))) return Way::Steps;
        return Way::Look;
    }
    return Way::Steps;
}

Baked Bake(const Document& doc, const Node* comp, int most) {
    FZ_TRACE();
    Baked out;
    std::vector<const Node*> steps;
    for (const Node* fx : fxr::Active(comp)) {
        const Way w = WayOf(fx);
        if (w == Way::Steps) steps.push_back(fx);
        if (w != Way::Particles) continue;
        Particles p;
        p.trigger = anim::TriggerOf(fx);
        p.kind = KindOf(fx);
        const std::string b = fxp::Str(fx, "fx.blend");
        p.blend = p.kind != "rain" && (b == "add" || b == "screen") ? "ADD" : "BLEND";
        p.clip = fx->PropBool("effect.clip", false);
        p.look = p.kind == "sparks" || (p.kind == "rain" && fxp::Str(fx, "fx.type") == "rain") ? "streak" : p.kind == "rain" ? "soft" : fxp::Str(fx, "fx.kind");
        if (const std::string id = fxp::Str(fx, "fx.graphic"); !id.empty())
            for (auto& c : comp->children) if (c->id == id && c->support && c->shape && c->shape->points.size() >= 2) { p.graphic = c.get(); p.look = "own"; }
        auto put = [&](const char* name, double v) { p.fields += (p.fields.empty() ? "" : ",") + std::string(name) + "=" + FormatNumber(v, 3); };
        for (const auto& q : fxp::For(p.kind))
            if (q.kind == fxp::Kind::Number || q.kind == fxp::Kind::Angle) put(q.key.substr(q.key.rfind('.') + 1).c_str(), fxp::Num(fx, q.key, 0));
        if (p.kind == "rain") put("snow", fxp::Str(fx, "fx.type") == "snow");
        auto colour = [&](const char* a, const std::string& key) { const Color c = Color::Hex(fxp::Str(fx, key), Color::Rgb(0xFFFFFF)); const std::string n = a; put((n + "r").c_str(), c.r); put((n + "g").c_str(), c.g); put((n + "b").c_str(), c.b); };
        colour("a", "effect.color");
        colour("b", p.kind == "rain" ? "effect.color" : "fx.colorb");
        put("strength", fx->PropNum("opacity", 100) / 100);
        if (const anim::Making m = anim::MakingOf(fx); m.to >= 0) { put("from", m.from); put("to", m.to); put("again", m.loop ? 1 : 0); }
        const Rect box = comp->shape->Bounds();
        put("w", box.W()); put("h", box.H());
        if (p.kind == "particles" || p.kind == "burst") {
            p.tint = p.graphic && fxp::Str(fx, "fx.graphictint") == "tint";
            if (fxp::Str(fx, "fx.area") == "shape") p.inside = fxr::InsidePoints(comp->shape.get(), box);
        }
        if (p.clip && comp->action && fx->Prop("effect.on", "bar") == "bar") {
            Steps s;
            s.box = box;
            FillPath(comp, s);
            p.vertical = s.vertical; p.reverse = s.reverse; p.path = s.path;
        }
        out.particles.push_back(p);
    }
    if (steps.empty()) return out;

    // One set of pictures per trigger: what always plays, and that with what starts then.
    std::vector<anim::Trigger> triggers;
    std::vector<const Node*> always;
    for (const Node* fx : steps) {
        const anim::Trigger t = anim::TriggerOf(fx);
        if (t.mode == "always") { always.push_back(fx); continue; }
        if (std::none_of(triggers.begin(), triggers.end(), [&](const anim::Trigger& o) { return SameTrigger(o, t); })) triggers.push_back(t);
    }
    if (!always.empty()) triggers.insert(triggers.begin(), anim::Trigger{});

    const auto bounds = [](const Node* n) { return transform::Box(n); };
    fxr::Scene sc;
    sc.bounds = comp->shape->Bounds();
    const double line = comp->shape->strokeOn ? comp->shape->strokeWidth / 2 : 0;
    sc.bounds = { sc.bounds.l - line, sc.bounds.t - line, sc.bounds.r + line, sc.bounds.b + line };
    sc.poseAt = [&](double at) { return anim::PoseAt(comp, at, bounds); };
    sc.find = [&](const std::string& id) { return const_cast<Document&>(doc).Find(id); };
    sc.drawOther = [](Gfx& g, const Node* o) { DrawShapeWithLook(g, *o->shape, 1.f, look::Read([o](const std::string& k) { return o->Prop(k); })); };

    for (const anim::Trigger& trig : triggers)
        for (const bool back : { false, true }) {
            if (back && !(comp->action && comp->shape->closed && comp->PropBool("bar.bg", true))) continue;
            std::vector<const Node*> list, moving;
            bool own = false;
            for (const Node* fx : steps) {
                const anim::Trigger t = anim::TriggerOf(fx);
                if (t.mode != "always" && !SameTrigger(t, trig)) continue;
                const std::string on = comp->action ? fx->Prop("effect.on", "bar") : "bar";
                if (on != "both" && (on == "background") != back) continue;
                list.push_back(fx);
                own = own || SameTrigger(t, trig);
            }
            if (!own) continue;
            Steps s;
            s.trigger = trig;
            s.back = back;
            // how long one round is
            bool ends = true, keyed = false;
            double fps = 0;
            for (const Node* fx : list) {
                const std::string k = KindOf(fx);
                if (k == "posterizetime") { fps = std::max(0.5, fxp::Num(fx, "fx.fps", 0)); continue; }
                if (anim::HasOwnKeys(fx)) {
                    keyed = true;
                    moving.push_back(fx);
                    const anim::Mode m = anim::ItemMode(fx);
                    s.total = std::max(s.total, anim::Length(fx));
                    if (m == anim::Mode::Once) s.once = true;
                    continue;
                }
                bool e = true;
                const double r = Round(fx, e);
                if ((k == "echo" || k == "time.trails") && anim::HasKeys(comp)) { s.sync = true; moving.push_back(fx); s.total = std::max(s.total, anim::Length(comp)); continue; }
                if (r <= 0) continue;
                moving.push_back(fx);
                if (!e) ends = false;
                if (s.total <= 0) s.total = r;
                else {   // the shortest time both come round in, up to eight rounds
                    const double a = std::max(s.total, r), b = std::min(s.total, r);
                    int best = 1;
                    double off = 9;
                    for (int m = 1; m <= 8; ++m) { const double q = a * m / b, d = std::fabs(q - std::round(q)); if (d < off - 0.02) { off = d; best = m; } }
                    s.total = a * best;
                }
            }
            if (anim::HasPointKeys(comp)) { s.sync = true; s.total = std::max(s.total, anim::Length(comp)); }
            if (keyed || s.sync) ends = true;
            std::vector<double> times;
            if (keyed || s.sync) {
                const int n = std::clamp((int)std::lround(s.total / 40), 2, most - 1);
                for (int i = 0; i <= n; ++i) times.push_back(s.total * i / n);
                s.total += s.total / n;
            } else times = Moments(moving, s.total, ends ? most : most / 2 + 4);
            if (fps > 0 && times.size() > 1) {
                std::vector<double> held;
                for (double t : times) { const double q = std::floor(t * fps / 1000) * 1000 / fps; if (held.empty() || q > held.back()) held.push_back(q); }
                times = held;
            }

            // the pictures
            double pad = 2;
            for (double t : times) pad = std::max(pad, fxr::PadOf(comp, list, sc.bounds, sc.poseAt, t));
            pad = std::min(pad, 500.0);
            // (the same room left and above; the picture ends on a whole px)
            s.box = { sc.bounds.l - pad, sc.bounds.t - pad, sc.bounds.l - pad + std::ceil(sc.bounds.W() + 2 * pad), sc.bounds.t - pad + std::ceil(sc.bounds.H() + 2 * pad) };
            sc.draw = [&](Gfx& g, int, double ms) {
                if (comp->Blank()) return;   // nothing of its own to see
                Shape shape = anim::ShapeAt(comp, ms);
                if (comp->action) {
                    if (back) { shape.fill = shape.fill.Mix(Color::Rgb(0x000000), 0.65f); shape.gradient.type = GradientType::None; }
                    DrawShape(g, shape, 1.f);
                } else DrawShapeWithLook(g, shape, 1.f, look::Read([comp](const std::string& k) { return comp->Prop(k); }));
            };
            double scale = std::min(2.0, std::sqrt(160000 / std::max(1.0, s.box.W() * s.box.H())));
            // squares stay sharp when a sample is a whole px; grain is always coarser than the Preview's
            const auto has = [&](std::initializer_list<const char*> ks) { return std::any_of(list.begin(), list.end(), [&](const Node* fx) { const std::string k = KindOf(fx); return std::any_of(ks.begin(), ks.end(), [&](const char* q) { return k == q; }); }); };
            const bool cells = has({ "dissolve", "mosaic" }), grain = has({ "noise" });
            if (cells) scale = scale >= 1 ? 1 : scale;
            if (grain) scale = std::min(scale, 0.5);
            const size_t room = cells ? 260000 :  has({ "blinds", "displace", "twirl" }) ? 130000 : 64000;
            for (int attempt = 0; attempt < 4; ++attempt, scale *= 0.7) {
                std::vector<fxr::Img> whole, over;
                bool fits = true;
                for (double t : times) {
                    fxr::Img now, was, o;
                    if (!fxr::Compose(now, comp, list, sc, s.box, scale, t) || !fxr::Compose(was, comp, {}, sc, s.box, scale, t)) { fits = false; break; }
                    if (fits && !anim::HasPointKeys(comp)) { if (Over(now, was, o)) over.push_back(std::move(o)); else fits = false; } else fits = false;
                    whole.push_back(std::move(now));
                }
                if (whole.empty()) break;
                s.replace = !fits;
                s.svg = vectorize::Trace(fits ? over : whole, s.box.W(), s.box.H(), scale, cells);
                size_t bytes = 0;
                for (const std::string& v : s.svg) bytes += v.size();
                if (bytes / s.svg.size() < room) break;   // small enough for the game to load quickly
            }
            if (s.svg.empty()) continue;
            // one that never comes back to its start plays there and back
            std::vector<std::pair<double, size_t>> play;
            for (size_t i = 0; i < s.svg.size(); ++i) play.push_back({ times[i], i });
            if (!ends && play.size() > 2) {
                const double d = s.total / (double)play.size();
                for (size_t i = s.svg.size() - 1; i-- > 1;) play.push_back({ d * (double)play.size(), i });
                s.total = d * (double)play.size();
            }
            // the same picture twice is kept once
            std::map<std::string, int> seen;
            std::vector<std::string> kept;
            for (const auto& q : play) {
                auto it = seen.find(s.svg[q.second]);
                if (it == seen.end()) { it = seen.emplace(s.svg[q.second], (int)kept.size()).first; kept.push_back(s.svg[q.second]); }
                if (s.at.empty() || s.at.back().second != it->second) s.at.push_back({ q.first, it->second });
            }
            s.svg = kept;
            s.at.front().first = 0;
            if (comp->action && !back) FillPath(comp, s);
            out.steps.push_back(std::move(s));
        }
    return out;
}

} // namespace fz::fxbake
