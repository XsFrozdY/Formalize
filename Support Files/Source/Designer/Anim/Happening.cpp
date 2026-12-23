#include "Anim/Happening.h"
#include "Anim/Logic.h"
#include "Anim/Trigger.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/EffectParams.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace fz::happening {

namespace {
Mode g_mode = Mode::Fight;

struct When { const char* what; double from, to; };   // seconds of a round
constexpr When kPlayer[] = {
    { "combat", 2, 34 }, { "target", 2, 36 }, { "exists", 0, 40 }, { "casting", 4, 6.5 }, { "casting", 12, 14.5 }, { "casting", 20, 22 }, { "channeling", 28, 31 },
    { "hot", 8, 20 }, { "hot", 26, 34 }, { "healing", 7, 9.5 }, { "healing", 18, 20.5 }, { "healing", 26, 28.5 }, { "healing", 30, 31.5 }, { "healbroken", 31.5, 32 },
    { "dotpoison", 4, 13 }, { "dotdisease", 9, 18 }, { "dotbleed", 6, 16 }, { "dotcurse", 14, 23 }, { "dotspell", 19, 27 }, { "dotother", 23, 30 },
    { "debuff", 4, 30 }, { "buff", 0, 40 }, { "powergain", 3, 4.2 }, { "powergain", 11, 12.2 }, { "powergain", 19, 20.2 }, { "powergain", 27, 28.2 }, { "powergain", 33, 34.2 },
    { "xpgain", 35.5, 36.7 }, { "levelup", 37, 38.5 }, { "proc", 15, 20 }, { "resting", 36, 40 }, { "running", 0, 3 }, { "running", 35, 40 },
    { "friendly", 0, 40 }, { "isplayer", 0, 40 }, { "grouped", 0, 40 },
};
constexpr double kLater = 3;   // whatever happens to the target happens this much later

double Along(std::initializer_list<std::pair<double, double>> pts, double t) {
    double a = 0, va = 1;
    for (const auto& p : pts) {
        if (t <= p.first) return p.first > a ? va + (p.second - va) * (t - a) / (p.first - a) : p.second;
        a = p.first; va = p.second;
    }
    return va;
}
double Second(double ms) { return std::fmod(std::max(0.0, ms), kRound) / 1000; }
} // namespace

static bool g_acting = false;
Acting::Acting(bool on) : was_(g_acting) { g_acting = on; }
Acting::~Acting() { g_acting = was_; }
bool Acting::On() { return g_acting; }

Mode Now() { return g_mode; }
void Set(Mode m) { g_mode = m; }
const char* Choices() { return "fight=A fight,everything=Everything at once,quiet=Nothing"; }
std::string Id(Mode m) { return m == Mode::Fight ? "fight" : m == Mode::Everything ? "everything" : "quiet"; }
Mode Of(const std::string& id) { return id == "everything" ? Mode::Everything : id == "quiet" ? Mode::Quiet : Mode::Fight; }

std::string UnitOf(const Node* n) {
    for (const Node* q = n; q; q = q->parent)
        if (q->level == Level::Widget) {
            const std::string u = q->Prop("unit");
            return u.empty() ? "player" : u;
        }
    return "player";
}

double Share(const std::string& what, const std::string& unit, double ms) {
    FZ_TRACE();
    if (g_mode != Mode::Fight) return -1;
    double t = Second(ms);
    if (what == "xp") return t < 35.6 ? 0.42 : t < 36.6 ? 0.42 + 0.16 * (t - 35.6) * (t - 35.6) * (3 - 2 * (t - 35.6)) : 0.58;
    if (unit != "player") {
        if (what == "health") return Along({ { 2, 1 }, { 34, 0.04 }, { 36, 0.04 }, { 36.5, 1 } }, t);
        return what == "power" ? Along({ { 4, 1 }, { 30, 0.35 }, { 40, 1 } }, t) : -1;
    }
    if (what == "health") return Along({ { 2, 1 }, { 7, 0.8 }, { 9.5, 0.86 }, { 18, 0.52 }, { 20.5, 0.6 }, { 26, 0.2 }, { 28.5, 0.45 }, { 34, 0.8 }, { 38, 1 } }, t);
    if (what == "power") return Along({ { 3, 1 }, { 4.2, 1 }, { 11, 0.55 }, { 12.2, 0.72 }, { 19, 0.35 }, { 20.2, 0.52 }, { 27, 0.12 }, { 28.2, 0.35 }, { 33, 0.6 }, { 34.2, 0.85 }, { 37, 1 } }, t);
    return -1;
}

bool Is(const std::string& trigger, const std::string& whom, double ms) {
    FZ_TRACE();
    if (g_mode == Mode::Everything) return trigger != "healbroken";   // (a heal is on its way or interrupted, never both)
    if (g_mode == Mode::Quiet) return false;
    const bool me = whom == "player" || whom.empty();
    if (trigger == "lowhealth") return Share("health", whom, ms) < 0.35;
    if (trigger == "fullhealth") return Share("health", whom, ms) >= 0.999;
    if (trigger == "lowpower") return Share("power", whom, ms) < 0.25;
    if (trigger == "fullpower") return Share("power", whom, ms) >= 0.999;
    if (trigger == "hostile") return !me;
    const double t = Second(ms) - (me ? 0 : kLater);
    for (const When& w : kPlayer) if (trigger == w.what && t >= w.from && t < w.to) return true;
    return false;
}

bool Plays(const Node* fx, double ms) {
    FZ_TRACE();
    const anim::Trigger t = anim::TriggerOf(fx);
    if (t.mode == "always" || (g_mode == Mode::Everything && t.mode != "logic")) return true;
    if (g_mode == Mode::Quiet) return t.mode == "stopon" || t.mode == "stopduring";
    const std::string unit = UnitOf(fx);
    if (t.mode == "logic") {
        const auto rules = logic::Read(t.logic);
        return logic::Evaluate(rules, [&](int i) { const auto& s = rules[(size_t)i]; return Is(s.trigger, s.whom == "this" ? unit : s.whom, ms); }) >= 0;
    }
    if (t.NeedsCommand()) return false;
    if (t.mode == "during") return Is(t.event, "player", ms);
    if (t.mode == "stopduring") return !Is(t.event, "player", ms);
    if (t.mode == "stopon") return true;
    // "on" and "after" an event: the second and a half that follow it
    for (double b = 0; b < 1500; b += 100) {
        const bool now = Is(t.event, "player", ms - b), was = Is(t.event, "player", ms - b - 100);
        if (ms - b - 100 >= 0 && now != was && now == (t.mode == "event")) return true;
    }
    return false;
}

double Strength(const Node* fx, double ms) {
    FZ_TRACE();
    const std::string by = fxp::Str(fx, "fx.follow");
    if (by.empty() || by == "none") return 1;
    double v = Share(by, UnitOf(fx), ms);
    if (v < 0) return g_mode == Mode::Quiet ? 0 : 1;
    const double from = fxp::Num(fx, "fx.fstart", ms) / 100, full = fxp::Num(fx, "fx.ffull", ms) / 100;
    if (from <= full) return v <= full ? 1 : 0;
    return std::clamp((from - v) / (from - full), 0.0, 1.0);
}

} // namespace fz::happening
