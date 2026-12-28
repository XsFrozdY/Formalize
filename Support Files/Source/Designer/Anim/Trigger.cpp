#include "Anim/Trigger.h"
#include "Anim/Logic.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <unordered_map>

namespace fz::anim {

const char* TriggerChoices() {
    return "always=Always,during=During Event,event=On Event,after=After Event,stopon=Stop On Event,stopduring=Stop During Event,"
           "command=On Command,toggle=During Toggle,logic=Logic (rules)";
}

const char* EventChoices() {
    return "casting=Casting,combat=In combat,target=Having a target,lowhealth=Low health,fullhealth=Full health,lowpower=Low resource,"
           "fullpower=Full resource,resting=Resting,proc=A proc is lit up,levelup=Level up,powergain=Gaining resource,xpgain=Gaining experience";
}

static std::wstring LabelIn(const char* list, const std::string& v) {
    for (auto& e : Split(list, ',')) if (size_t eq = e.find('='); e.substr(0, eq) == v) return Widen(e.substr(eq + 1));
    return Widen(v);
}

bool KnownEvent(const std::string& ev) {
    FZ_TRACE();
    for (auto& e : Split(EventChoices(), ',')) if (e.substr(0, e.find('=')) == ev) return true;
    return false;
}

Trigger TriggerOf(const Node* n) {
    FZ_TRACE();
    Trigger t;
    std::string m = n->Prop("anim.trigger");
    if (m.empty() && n->level == Level::Effect) {
        const std::string old = n->Prop("effect.trigger");
        if (!old.empty() && old != "always") {
            t.mode = old == "combat" || old == "low" || old == "full" ? "during" : "event";
            t.event = old == "low" ? "lowhealth" : old == "full" ? "fullhealth" : old;
        }
        return t;
    }
    static const std::vector<std::string> modes = [] {
        std::vector<std::string> v;
        for (auto& e : Split(TriggerChoices(), ',')) v.push_back(e.substr(0, e.find('=')));
        return v;
    }();
    for (const std::string& e : modes) if (e == m) t.mode = m;
    if (t.NeedsEvent()) {
        t.event = n->Prop("anim.event", "casting");
        if (t.event == "casting") t.spell = n->Prop("anim.spell");
    }
    if (t.mode == "logic") {
        const std::string as = n->Prop("anim.logic");
        thread_local std::unordered_map<std::string, std::string> clean;   // the text as written -> as it is meant
        auto it = clean.find(as);
        if (it == clean.end()) {
            if (clean.size() > 2000) clean.clear();
            std::string c = logic::Write(logic::Read(as));
            if (c.empty()) c = logic::Write({ logic::Stack{} });   // the first rule as the Properties panel shows it
            it = clean.emplace(as, std::move(c)).first;
        }
        t.logic = it->second;
    }
    if (t.NeedsCommand()) t.command = CleanCommand(n->Prop("anim.command"));
    return t;
}

void Upgrade(Node* n) {
    FZ_TRACE();
    if (n->level != Level::Effect || !n->props.count("effect.trigger")) return;
    const Trigger t = TriggerOf(n);
    n->props.erase("effect.trigger");
    if (!n->props.count("anim.trigger") && t.mode != "always") {
        n->PutProp("anim.trigger", t.mode);
        if (!t.event.empty()) n->PutProp("anim.event", t.event);
    }
}

std::wstring Describe(const Trigger& t) {
    FZ_TRACE();
    if (t.mode == "always") return L", always";
    if (t.mode == "logic") return L", " + logic::Describe(logic::Read(t.logic));
    if (t.NeedsCommand()) {
        if (t.command.empty()) return L" (it has no command name, so it plays always)";
        return t.mode == "toggle" ? L", while /flz toggle " + Widen(t.command) + L" is on" : L", on /flz play " + Widen(t.command);
    }
    std::wstring s = L", " + LabelIn(TriggerChoices(), t.mode) + L": " + LabelIn(EventChoices(), t.event);
    if (!t.spell.empty()) s += L" " + Widen(t.spell);
    return s;
}

std::string CleanCommand(const std::string& s) {
    FZ_TRACE();
    std::string out;
    for (wchar_t wc : Widen(s)) if ((wc < 128 && isalnum((int)wc)) || wc == L'-') out += (char)tolower((int)wc);
    if (out.size() > 32) out.resize(32);
    return out;
}

} // namespace fz::anim
