#include "Tools/Transform.h"
#include "Anim/Hang.h"
#include "Anim/Keyframes.h"
#include "Core/Text.h"
#include "Data/EffectParams.h"
#include "Core/Trace.h"
#include "Tools/ToolHelpers.h"
#include <algorithm>
#include <cmath>

namespace fz::transform {

Rect Box(const Node* n) {
    FZ_TRACE();
    Rect r{};
    bool any = false;
    for (Node* s : ShapeNodes({ const_cast<Node*>(n) })) {
        if (!s->shape || s->shape->points.empty()) continue;
        const Rect b = s->shape->Bounds();
        if (!any) { r = b; any = true; } else { r.Add({ b.l, b.t }); r.Add({ b.r, b.b }); }
    }
    return r;
}

Vec2 AnchorOf(const Node* n) {
    const Rect b = Box(n);
    return { b.l + b.W() * n->PropNum("xf.anchorx", 50) / 100, b.t + b.H() * n->PropNum("xf.anchory", 50) / 100 };
}

static void Put(Node* n, const char* key, double v, double def) {
    if (std::fabs(v - def) < 1e-6) n->props.erase(key);
    else n->PutProp(key, FormatNumber(v, 3));
}

static double Wrap(double d) { d = std::fmod(d, 360); return d > 180 ? d - 360 : d <= -180 ? d + 360 : d; }

double Get(const Node* n, const std::string& ch, double ms, bool base) {
    FZ_TRACE();
    const Rect b = Box(n);
    if (ch == "w") return b.W();
    if (ch == "h") return b.H();
    const auto keys = base ? std::vector<anim::Key>{} : anim::Read(n, ch);
    const double t = anim::LocalTime(n, ms);
    if (ch == "x") return b.l + anim::Evaluate(keys, t, 0);
    if (ch == "y") return b.t + anim::Evaluate(keys, t, 0);
    if (ch == "scale") return n->PropNum("xf.scale", 100) * anim::Evaluate(keys, t, 100) / 100;
    if (ch == "rotation") return n->PropNum("xf.rotation", 0) + anim::Evaluate(keys, t, 0);
    if (ch == "opacity") return n->PropNum("opacity", 100) * anim::Evaluate(keys, t, 100) / 100;
    return anim::Evaluate(keys, t, n->PropNum(ch == "anchorx" ? "xf.anchorx" : "xf.anchory", 50));
}

void Set(Node* n, const std::string& ch, double v, double ms, bool base) {
    FZ_TRACE();
    const Rect b = Box(n);
    const bool keyed = !base && !anim::Read(n, ch).empty();
    // (and what hangs on it and takes this over)
    std::vector<Node*> with;
    if (!keyed && (ch == "x" || ch == "y")) with = anim::Following({ n }, anim::What::Move);
    else if (!keyed && ch == "scale") with = anim::Following({ n }, anim::What::Scale);
    else if (!keyed && ch == "rotation") with = anim::Following({ n }, anim::What::Turn);
    std::vector<Node*> all{ n };
    all.insert(all.end(), with.begin(), with.end());
    const std::vector<Node*> shapes = ShapeNodes(all);
    if (ch == "x" || ch == "y") {
        const double now = ch == "x" ? b.l : b.t;
        if (keyed) { anim::SetKey(n, ch, ms, v - now); return; }
        const Vec2 d = ch == "x" ? Vec2{ v - now, 0 } : Vec2{ 0, v - now };
        for (Node* s : shapes) s->shape->Translate(d);
        return;
    }
    if (ch == "w" || ch == "h") {
        Rect to = b;
        v = std::max(1.0, v);
        if (ch == "w") to.r = to.l + v; else to.b = to.t + v;
        for (Node* s : shapes) { s->shape->Transform(b, to); RebuildBarPath(s); }
        return;
    }
    if (ch == "scale") {
        const double was = n->PropNum("xf.scale", 100);
        if (keyed) { anim::SetKey(n, ch, ms, v / std::max(0.01, was) * 100); return; }
        v = std::clamp(v, 1.0, 10000.0);
        const double k = v / std::max(0.01, was);
        const Vec2 a = AnchorOf(n);
        const Rect from{ a.x, a.y, a.x + 1, a.y + 1 }, to{ a.x, a.y, a.x + k, a.y + k };
        for (Node* s : shapes) {
            s->shape->Transform(from, to);
            s->shape->strokeWidth *= k;
            if (s->props.count("text.size")) s->PutProp("text.size", FormatNumber(s->PropNum("text.size", 14) * k, 2));
            RebuildBarPath(s);
        }
        Put(n, "xf.scale", v, 100);
        for (Node* f : with) Scaled(f, k);
        return;
    }
    if (ch == "rotation") {
        const double was = n->PropNum("xf.rotation", 0);
        if (keyed) { anim::SetKey(n, ch, ms, v - was); return; }
        const Vec2 a = AnchorOf(n);
        for (Node* s : shapes) { s->shape->RotateAround(a, (v - was) * kPi / 180); RebuildBarPath(s); }
        Put(n, "xf.rotation", v, 0);
        for (Node* f : with) Turned(f, v - was);
        return;
    }
    if (ch == "opacity") {
        v = std::clamp(v, 0.0, 100.0);
        if (!keyed) { n->PutProp("opacity", FormatNumber(v, 2)); return; }
        // One number while it is animated: the keyframes take over what was set.
        const double was = n->PropNum("opacity", 100);
        if (was < 100) {
            auto keys = anim::Read(n, ch);
            for (auto& k : keys) k.value *= was / 100;
            anim::Write(n, ch, keys);
            n->PutProp("opacity", "100");
        }
        anim::SetKey(n, ch, ms, v);
        return;
    }
    v = std::clamp(v, 0.0, 100.0);
    if (keyed) anim::SetKey(n, ch, ms, v);
    else Put(n, ch == "anchorx" ? "xf.anchorx" : "xf.anchory", v, 50);
}

void AddKey(Node* n, const std::string& ch, double ms) {
    FZ_TRACE();
    const auto keys = anim::Read(n, ch);
    double v = anim::Evaluate(keys, anim::LocalTime(n, ms), ch.rfind("pt.", 0) == 0 ? 0 : anim::ChannelNamed(n, ch).def);
    if (n->level == Level::Effect && ch != "opacity") v = Value(n, ch, ms);
    if (ch == "opacity" && keys.empty() && n->level != Level::Effect) { v = n->PropNum("opacity", 100); n->PutProp("opacity", "100"); }
    anim::SetKey(n, ch, ms, v);
}

static bool PointOf(const Node* n, const std::string& ch, size_t& at, bool& y) {
    if (ch.rfind("pt.", 0) != 0 || !n->shape || ch.size() < 6) return false;
    const int i = n->shape->IndexOf(std::atoi(ch.c_str() + 3));
    y = ch.back() == 'y';
    at = (size_t)std::max(0, i);
    return i >= 0;
}

static std::string FxKey(const Node* fx, const std::string& ch) {
    for (auto& p : fxp::For(fx->Prop("effect.kind", "glow"))) if (p.Animates() && anim::ChannelOf(p.key) == ch) return p.key;
    return ch;
}

double Value(const Node* n, const std::string& ch, double ms) {
    FZ_TRACE();
    size_t i = 0; bool y = false;
    if (PointOf(n, ch, i, y)) return (y ? n->shape->points[i].p.y : n->shape->points[i].p.x) + anim::Evaluate(anim::Read(n, ch), anim::LocalTime(n, ms), 0);
    if (n->level == Level::Effect && ch != "opacity") return fxp::Num(n, FxKey(n, ch), ms);
    return Get(n, ch, ms);
}

void SetValue(Node* n, const std::string& ch, double v, double ms) {
    FZ_TRACE();
    size_t i = 0; bool y = false;
    const bool keyed = !anim::Read(n, ch).empty();
    if (PointOf(n, ch, i, y)) {
        double& own = y ? n->shape->points[i].p.y : n->shape->points[i].p.x;
        if (keyed) anim::SetKey(n, ch, ms, v - own); else { own = v; RebuildBarPath(n); }
    } else if (n->level == Level::Effect && ch != "opacity") {
        if (keyed) anim::SetKey(n, ch, ms, v); else n->PutProp(FxKey(n, ch), FormatNumber(v, 3));
    } else Set(n, ch, v, ms);
}

void Turned(Node* n, double deg) { Put(n, "xf.rotation", Wrap(n->PropNum("xf.rotation", 0) + deg), 0); }

void Scaled(Node* n, double k) { Put(n, "xf.scale", n->PropNum("xf.scale", 100) * k, 100); }

void Fresh(Node* n) { n->props.erase("xf.rotation"); n->props.erase("xf.scale"); }

} // namespace fz::transform
