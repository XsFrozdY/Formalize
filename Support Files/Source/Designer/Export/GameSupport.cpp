// Which effects and animations play in game (see GameSupport.h). Keep this table in step with
// the addon's Anim.lua: a kind listed as playing here must be played there.
#include "Export/GameSupport.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Anim/Keyframes.h"
#include "Anim/Trigger.h"
#include "Export/FxBake.h"

namespace fz::gamesupport {

bool PlayableKind(const std::string& k) {
    FZ_TRACE();
    return k == "pulse" || k == "flash" || k == "fade" || k == "spin";
}

Verdict ForEffect(const Node* fx) {
    FZ_TRACE();
    Verdict v;
    const std::string k = fx->Prop("effect.kind", "glow");
    const anim::Trigger trig = anim::TriggerOf(fx);
    if (fx->support) { v.how = L"a Support Effect is graphics for another Effect (its Own graphic setting), not played on its own"; return v; }
    if (!fx->parent || fx->parent->level != Level::Component) { v.how = L"an Effect plays on the Component it sits in"; return v; }
    const Node* c = fx->parent;
    if (PlayableKind(k)) {
        if (trig.NeedsEvent() && !anim::KnownEvent(trig.event)) { v.how = L"the trigger \"" + Widen(trig.event) + L"\" isn't an event the game tells addons about"; return v; }
        static const wchar_t* kHow[][2] = { { L"pulse", L"its Component grows and shrinks" }, { L"flash", L"its Component blinks" },
                                            { L"fade", L"its Component fades out and in" }, { L"spin", L"its Component's pictures turn" } };
        for (auto& h : kHow) if (Widen(k) == h[0]) v.how = h[1];
        if (fx->Prop("effect.region") == "unbound" && (k == "flash" || k == "fade")) v.how = k == "flash" ? L"the screen flashes in its colour" : L"the screen tints in its colour and back";
        else if (c->action && c->PropBool("bar.bg", true) && fx->Prop("effect.on", "bar") != "both") v.how += L" (in game the bar and its background together)";
        v.how += anim::Describe(trig);
        v.plays = true;
        return v;
    }
    std::wstring why;
    const fxbake::Way way = fxbake::WayOf(fx, &why);
    if (way == fxbake::Way::None) { v.how = why; return v; }
    if (trig.NeedsEvent() && !anim::KnownEvent(trig.event)) { v.how = L"the trigger \"" + Widen(trig.event) + L"\" isn't an event the game tells addons about"; return v; }
    v.plays = true;
    if (way == fxbake::Way::Look) v.how = k == "shadow" ? L"drawn with its Component, softened a little differently" : L"drawn with its Component as a soft edge glow";
    else if (way == fxbake::Way::Particles) v.how = L"small vector pictures the game moves, at most 200 of this Effect and 600 in all at once";
    else v.how = c->action ? L"as vector pictures on the bar, up to where it is filled" : L"as vector pictures, up to 40 a round";
    v.how += anim::Describe(trig);
    return v;
}

std::vector<std::wstring> List(const Document& doc) {
    FZ_TRACE();
    std::vector<std::wstring> out;
    doc.Walk([&](const Node* n) {
        if (n->level == Level::Effect) {
            Verdict v = ForEffect(n);
            out.push_back(std::wstring(v.plays ? L"\u2714 " : L"\u2718 ") + Widen(n->name) + L" (" + Widen(n->Prop("effect.kind", "glow")) + L"): " + v.how);
            return;
        }
        if (!anim::HasOwnKeys(n)) return;
        const bool points = anim::HasPointKeys(n);
        bool more = false;
        for (auto& ch : anim::Channels(n)) more = more || !anim::Read(n, ch.id).empty();
        if (points && n->action) out.push_back(L"\u2718 " + Widen(n->name) + L" (moving points): a bar's points only move in the Designer; its fill is cut to the shape as drawn");
        if (points && !n->action && !more) out.push_back(L"\u2714 " + Widen(n->name) + L" (moving points): its outline plays as up to 40 vector pictures" + anim::Describe(anim::TriggerOf(n)));
        if (!more) return;
        out.push_back(L"\u2714 " + Widen(n->name) + L" (keyframes): position, scale, turn and opacity" + (points && !n->action ? L", and its moving points," : L"") + L" play" + anim::Describe(anim::TriggerOf(n)));
    });
    return out;
}

bool ComesAndGoes(const std::string& type) {
    FZ_TRACE();
    for (const char* t : { "Flight Progress", "Crafting Progress", "Swing Timer", "Diminishing Returns", "Totem Bar", "Combo Points", "Raid Cooldowns", "Cooldown Tracker" })
        if (_stricmp(t, type.c_str()) == 0) return true;
    return false;
}

} // namespace fz::gamesupport
