#include "Anim/Keyframes.h"
#include "Core/Trace.h"
#include "Core/Text.h"
#include "Data/EffectParams.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace fz::anim {

const wchar_t* InterpName(Interp i) {
    FZ_TRACE();
    switch (i) {
    case Interp::Linear: return L"Linear";
    case Interp::EaseIn: return L"Ease in";
    case Interp::EaseOut: return L"Ease out";
    case Interp::EaseInOut: return L"Ease in / out";
    case Interp::Hold: return L"Hold";
    case Interp::Bezier: return L"Bezier";
    case Interp::AutoBezier: return L"Auto-bezier";
    case Interp::Continuous: return L"Continuous";
    default: return L"?";
    }
}
Interp NextInterp(Interp i) { return (Interp)(((int)i + 1) % (int)Interp::Count); }

std::vector<Channel> Channels(const Node* n) {
    FZ_TRACE();
    if (n && n->level == Level::Effect && !n->support) {
        std::vector<Channel> out;
        for (auto& p : fxp::For(n->Prop("effect.kind", "glow")))
            if (p.Animates() && fxp::Shown(n, p)) out.push_back({ ChannelOf(p.key), p.label, n->PropNum(p.key, p.def), p.lo, p.hi, p.step, p.unit });
        out.push_back({ "opacity", L"Effect opacity", n->PropNum("opacity", 100), 0, 100, 1, L"%" });
        return out;
    }
    return {
        { "x", L"Position X", 0, -20000, 20000, 1, L"px" }, { "y", L"Position Y", 0, -20000, 20000, 1, L"px" },
        { "scale", L"Scale", 100, 0, 10000, 1, L"%" }, { "rotation", L"Rotation", 0, -36000, 36000, 1, L"\u00B0" },
        { "opacity", L"Opacity", 100, 0, 100, 1, L"%" },
        { "anchorx", L"Anchor X", n ? n->PropNum("xf.anchorx", 50) : 50, 0, 100, 1, L"%" },
        { "anchory", L"Anchor Y", n ? n->PropNum("xf.anchory", 50) : 50, 0, 100, 1, L"%" },
    };
}

std::string PointChannel(int id, bool y) { return "pt." + std::to_string(id) + (y ? ".y" : ".x"); }

Channel ChannelNamed(const Node* n, const std::string& id) {
    FZ_TRACE();
    if (id.rfind("pt.", 0) == 0) return { id, id.back() == 'y' ? L"Y" : L"X", 0, -20000, 20000, 1, L"px" };
    for (auto& c : Channels(n)) if (c.id == id) return c;
    return { id, Widen(id), 0, -1e6, 1e6, 1, L"" };
}

std::string ChannelOf(const std::string& key) { return key == "effect.speed" ? "speed" : key; }

bool IsKeyProp(const std::string& k) {
    if (k.rfind("anim.", 0) != 0) return false;
    for (const char* not_ : { "anim.mode", "anim.start", "anim.end", "anim.trigger", "anim.event", "anim.spell", "anim.command", "anim.logic", "anim.len" })
        if (k == not_) return false;
    return true;
}

bool HasOwnKeys(const Node* n) {
    for (auto it = n->props.lower_bound("anim."); it != n->props.end() && it->first.compare(0, 5, "anim.") == 0; ++it)
        if (!it->second.empty() && IsKeyProp(it->first)) return true;
    return false;
}

bool HasPointKeys(const Node* n) { return n->shape && !n->Prop("anim.points").empty(); }

namespace {

// Preview asks for the same channels for every picture: what a text says is kept by the text itself, so it can't go stale.
std::vector<Key> Parse(const std::string& text) {
    std::vector<Key> out;
    if (text.empty()) return out;
    thread_local std::unordered_map<std::string, std::vector<Key>> known;
    if (const auto it = known.find(text); it != known.end()) return it->second;
    for (auto& part : Split(text, ';')) {
        auto f = Split(part, ':');
        if (f.size() < 2) continue;
        Key k;
        k.ms = ParseNumber(f[0], 0);
        k.value = ParseNumber(f[1], 0);
        if (f.size() > 2) k.mode = (Interp)std::clamp(std::atoi(f[2].c_str()), 0, (int)Interp::Count - 1);
        out.push_back(k);
    }
    std::sort(out.begin(), out.end(), [](const Key& a, const Key& b) { return a.ms < b.ms; });
    if (known.size() > 5000) known.clear();
    return known[text] = out;
}

std::string Join(std::vector<Key> keys) {
    std::sort(keys.begin(), keys.end(), [](const Key& a, const Key& b) { return a.ms < b.ms; });
    std::string s;
    for (auto& k : keys) {
        if (!s.empty()) s += ";";
        s += FormatNumber(std::max(0.0, std::round(k.ms)), 0) + ":" + FormatNumber(k.value, 3) + ":" + std::to_string((int)k.mode);
    }
    return s;
}

// All points' keyframes sit in one prop, "anim.points" = "3.x=ms:value:mode;...|3.y=...".
std::map<std::string, std::string> PointKeys(const Node* n) {
    std::map<std::string, std::string> out;
    const std::string all = n->Prop("anim.points");
    if (all.empty()) return out;
    for (auto& e : Split(all, '|')) if (size_t eq = e.find('='); eq != std::string::npos) out[e.substr(0, eq)] = e.substr(eq + 1);
    return out;
}

void PutPointKeys(Node* n, const std::map<std::string, std::string>& m) {
    std::string s;
    for (auto& kv : m) if (!kv.second.empty()) s += (s.empty() ? "" : "|") + kv.first + "=" + kv.second;
    if (s.empty()) n->props.erase("anim.points");
    else n->PutProp("anim.points", s);
}

} // namespace

std::vector<Key> Read(const Node* n, const std::string& ch) {
    FZ_TRACE();
    if (ch.rfind("pt.", 0) == 0) {
        auto m = PointKeys(n);
        auto it = m.find(ch.substr(3));
        return it == m.end() ? std::vector<Key>{} : Parse(it->second);
    }
    return Parse(n->Prop("anim." + ch));
}

void Write(Node* n, const std::string& ch, std::vector<Key> keys) {
    FZ_TRACE();
    const std::string s = Join(std::move(keys));
    if (ch.rfind("pt.", 0) == 0) {
        auto m = PointKeys(n);
        m[ch.substr(3)] = s;
        PutPointKeys(n, m);
        return;
    }
    if (s.empty()) n->props.erase("anim." + ch);
    else n->PutProp("anim." + ch, s);
}

void SetKey(Node* n, const std::string& ch, double ms, double value) {
    FZ_TRACE();
    const double t = std::round(LocalTime(n, ms));
    auto keys = Read(n, ch);
    Interp mode = Interp::Linear;
    for (auto& k : keys) {
        if (std::fabs(k.ms - t) < 0.5) { k.value = value; Write(n, ch, keys); return; }
        if (k.ms < t) mode = k.mode;
    }
    keys.push_back({ t, value, mode });
    Write(n, ch, keys);
}

bool KeyAt(const Node* n, const std::string& ch, double ms) {
    const double t = std::round(LocalTime(n, ms));
    for (auto& k : Read(n, ch)) if (std::fabs(k.ms - t) < 0.5) return true;
    return false;
}

void RemoveKey(Node* n, const std::string& ch, double ms) {
    FZ_TRACE();
    const double t = std::round(LocalTime(n, ms));
    auto keys = Read(n, ch);
    keys.erase(std::remove_if(keys.begin(), keys.end(), [&](const Key& k) { return std::fabs(k.ms - t) < 0.5; }), keys.end());
    Write(n, ch, keys);
}

void ForgetPoints(Node* n) {
    FZ_TRACE();
    if (n->Prop("anim.points").empty()) return;
    auto m = PointKeys(n);
    for (auto it = m.begin(); it != m.end();)
        it = n->shape && n->shape->IndexOf(std::atoi(it->first.c_str())) >= 0 ? std::next(it) : m.erase(it);
    PutPointKeys(n, m);
}

namespace {
double Ease(Interp m, double t, double slopeA, double slopeB) {
    FZ_TRACE();
    switch (m) {
    case Interp::Linear: return t;
    case Interp::EaseIn: return t * t;
    case Interp::EaseOut: return 1 - (1 - t) * (1 - t);
    case Interp::EaseInOut: case Interp::Bezier: return t * t * (3 - 2 * t);
    case Interp::Hold: return 0;
    case Interp::AutoBezier: case Interp::Continuous: {
        // Hermite with tangents from the neighbouring keys (smooth through them).
        double t2 = t * t, t3 = t2 * t;
        return (-2 * t3 + 3 * t2) + (t3 - 2 * t2 + t) * slopeA + (t3 - t2) * slopeB;
    }
    default: return t;
    }
}
} // namespace

double Evaluate(const std::vector<Key>& k, double ms, double def) {
    FZ_TRACE();
    if (k.empty()) return def;
    if (ms <= k.front().ms) return k.front().value;
    if (ms >= k.back().ms) return k.back().value;
    for (size_t i = 0; i + 1 < k.size(); ++i) {
        const Key& a = k[i];
        const Key& b = k[i + 1];
        if (ms < a.ms || ms > b.ms) continue;
        double span = std::max(1e-9, b.ms - a.ms);
        double t = (ms - a.ms) / span;
        double dv = b.value - a.value;
        double sa = 0, sb = 0;
        if (std::fabs(dv) > 1e-12) {
            if (i > 0) sa = ((b.value - k[i - 1].value) / (b.ms - k[i - 1].ms)) * span / dv * (a.mode == Interp::Continuous ? 1 : 0.5);
            if (i + 2 < k.size()) sb = ((k[i + 2].value - a.value) / (k[i + 2].ms - a.ms)) * span / dv * (a.mode == Interp::Continuous ? 1 : 0.5);
        }
        return a.value + dv * Ease(a.mode, t, sa, sb);
    }
    return k.back().value;
}

double Speed(const std::vector<Key>& k, double ms, double def) {
    FZ_TRACE();
    double h = 1;
    return (Evaluate(k, ms + h, def) - Evaluate(k, ms - h, def)) / (2 * h) * 1000;
}

Mode ItemMode(const Node* n) {
    FZ_TRACE();
    std::string m = n->Prop("anim.mode");
    if (m == "loop") return Mode::Loop;
    if (m == "continuous") return Mode::Continuous;
    if (m == "endless") return Mode::Endless;
    return Mode::Once;
}

double Length(const Node* n) {
    FZ_TRACE();
    double end = 0;
    for (auto& kv : n->props) {
        if (!IsKeyProp(kv.first)) continue;
        if (kv.first == "anim.points") { for (auto& p : PointKeys(n)) for (auto& k : Parse(p.second)) end = std::max(end, k.ms); }
        else for (auto& k : Parse(kv.second)) end = std::max(end, k.ms);
    }
    for (auto& c : n->children) end = std::max(end, Length(c.get()));
    return end;
}

Making MakingOf(const Node* fx) {
    FZ_TRACE();
    Making m;
    const std::string mode = fx->Prop("anim.mode");
    const double a = std::max(0.0, fx->PropNum("anim.start", 0)), b = fx->PropNum("anim.end", 0);
    if ((mode != "once" && mode != "continuous" && mode != "loop") || b - a < 1) return m;   // Endless, or no end set
    m.from = a; m.to = b; m.loop = mode == "loop";
    return m;
}

double LocalTime(const Node* n, double ms) {
    FZ_TRACE();
    Mode m = ItemMode(n);
    if (m == Mode::Once || m == Mode::Continuous) return ms;
    double start = n->PropNum("anim.start", 0);
    double end = n->PropNum("anim.end", Length(n));
    if (end - start < 1 || ms < start) return ms;
    return start + std::fmod(ms - start, end - start);
}

std::wstring FormatTime(double ms) {
    FZ_TRACE();
    if (ms < 0) ms = 0;
    long long t = (long long)std::llround(ms);
    long long h = t / 3600000, m = (t / 60000) % 60, s = (t / 1000) % 60, r = t % 1000;
    wchar_t buf[48];
    swprintf(buf, 48, L"%lld:%02lld:%02lld;%03lld", h, m, s, r);
    return buf;
}

bool ParseTime(const std::wstring& in, double& ms) {
    FZ_TRACE();
    std::string s = Narrow(in);
    double msPart = 0;
    auto semi = s.find(';');
    if (semi != std::string::npos) { msPart = ParseNumber(s.substr(semi + 1), 0); s = s.substr(0, semi); }
    auto parts = Split(s, ':');
    if (parts.empty() || parts.size() > 3) return false;
    double total = 0;
    for (auto& p : parts) total = total * 60 + ParseNumber(p, 0);
    ms = total * 1000 + msPart;
    return ms >= 0;
}

} // namespace fz::anim
