#include "Anim/Logic.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <unordered_map>
#include <algorithm>

namespace fz::logic {

const char* Statements(bool first) {
    return first ? "if=If"
                 : "and=And,or=Or,nand=Nand (not both),nor=Nor (neither),xor=Xor (one of them),xnor=Xnor (both or neither),"
                   "thenif=Then if,elseif=Else if,else=Else then,if=If (a new rule)";
}
const char* Whoms() {
    return "player=Self,this=The unit shown here,target=Target,targettarget=Target of target,focus=Focus,pet=Pet,mouseover=Mouseover,party=Anyone in the party,raid=Anyone in the raid,boss=Any boss";
}
const char* Triggers() {
    return "combat=In combat,casting=Casting,channeling=Channeling,running=Running,exists=There is one,dead=Dead,lowhealth=Low health,fullhealth=Full health,"
           "lowpower=Low resource,fullpower=Full resource,buff=Has buff,debuff=Has debuff,friendly=Friendly,hostile=Hostile,isplayer=Is a player,"
           "resting=Resting,mounted=Mounted,flying=Flying,swimming=Swimming,stealthed=Stealthed,grouped=In a group,pvp=Flagged for PvP,proc=A proc is lit up,command=Command is on,"
           "hot=Healing over time,healing=Incoming heal,healbroken=Incoming heal interrupted,dotdisease=Damaging Disease,dotcurse=Damaging Bane / Curse,dotpoison=Damaging Poison,dotbleed=Damaging Bleed,"
           "dotspell=Damaging Spell,dotother=Damage that can't be dispelled,powergain=Gains resource,xpgain=Gains experience";
}
const char* Durations() {
    return "once=Run once,oncestop=Run once and stop at,forever=Forever,loop=Loop,looptime=Loop until (time),looptrigger=Loop until (trigger)";
}
bool WantsText(const std::string& t) { return t == "casting" || t == "channeling" || t == "buff" || t == "debuff" || t == "command"; }
const wchar_t* TextLabel(const std::string& t) { return t == "command" ? L"Command name" : t == "buff" || t == "debuff" ? L"Its name (empty = any)" : L"Spell (empty = any)"; }
bool WantsTime(const std::string& d) { return d == "oncestop" || d == "looptime"; }
bool WantsUntil(const std::string& d) { return d == "looptrigger"; }

static std::string Known(const char* list, const std::string& v) {
    std::string first;
    for (auto& e : Split(list, ',')) {
        const std::string k = e.substr(0, e.find('='));
        if (first.empty()) first = k;
        if (k == v) return v;
    }
    return first;
}
static std::wstring Label(const char* list, const std::string& v) {
    for (auto& e : Split(list, ',')) if (const size_t eq = e.find('='); e.substr(0, eq) == v) return Widen(e.substr(eq + 1));
    return Widen(v);
}

Stack Clean(Stack s, bool first) {
    s.statement = Known(Statements(first), s.statement);
    s.whom = Known(Whoms(), s.whom);
    s.trigger = Known(Triggers(), s.trigger);
    s.duration = Known(Durations(), s.duration);
    s.until = Known(Triggers(), s.until);
    s.ms = std::clamp(s.ms, 0.0, 86400000.0);
    for (char& c : s.text) if (c == '|' || c == '~' || c == ';' || c == '"' || c == '\\' || (unsigned char)c < 32) c = ' ';
    s.text = WantsText(s.trigger) ? Trim(s.text) : "";
    if (s.text.size() > 80) s.text.resize(80);
    return s;
}

std::vector<Stack> Read(const std::string& prop) {
    FZ_TRACE();
    std::vector<Stack> out;
    thread_local std::unordered_map<std::string, std::vector<Stack>> known;   // (by the text itself: Preview reads them for every picture)
    if (const auto it = known.find(prop); it != known.end()) return it->second;
    for (const std::string& part : Split(prop, ';')) {
        const std::vector<std::string> f = Split(part, '~');
        if (f.size() < 5) continue;
        Stack s;
        s.statement = f[0]; s.whom = f[1]; s.trigger = f[2]; s.text = f[3]; s.duration = f[4];
        if (f.size() > 5) s.ms = ParseNumber(f[5], 1000);
        if (f.size() > 6 && !f[6].empty()) s.until = f[6];
        out.push_back(Clean(s, out.empty()));
        if (out.size() >= 200) break;
    }
    if (known.size() > 2000) known.clear();
    return known[prop] = out;
}

std::string Write(const std::vector<Stack>& stacks) {
    FZ_TRACE();
    std::string out;
    bool first = true;
    for (const Stack& q : stacks) {
        const Stack s = Clean(q, first);
        first = false;
        out += (out.empty() ? "" : ";") + s.statement + "~" + s.whom + "~" + s.trigger + "~" + s.text + "~" + s.duration + "~" + FormatNumber(s.ms, 0) + "~" + s.until;
    }
    return out;
}

int Evaluate(const std::vector<Stack>& v, const std::function<bool(int)>& is) {
    FZ_TRACE();
    int plays = -1;          // the last stack of the first branch that is true
    bool any = false;        // a branch of this rule was true already
    bool cur = false;        // the branch being read
    int last = -1;
    auto close = [&] { if (cur && plays < 0) plays = last; any = any || cur; };
    for (int i = 0; i < (int)v.size(); ++i) {
        const std::string& s = v[(size_t)i].statement;
        if (i == 0 || s == "if") { if (i) close(); any = false; cur = is(i); }
        else if (s == "elseif") { close(); cur = !any && is(i); }
        else if (s == "else") { close(); cur = !any; }
        else {
            const bool b = is(i);
            if (s == "and" || s == "thenif") cur = cur && b;
            else if (s == "or") cur = cur || b;
            else if (s == "nand") cur = !(cur && b);
            else if (s == "nor") cur = !(cur || b);
            else if (s == "xor") cur = cur != b;
            else cur = cur == b;
        }
        last = i;
    }
    if (!v.empty()) close();
    return plays;
}

std::wstring Describe(const std::vector<Stack>& v) {
    FZ_TRACE();
    std::wstring s;
    for (size_t i = 0; i < v.size() && i < 8; ++i) {
        const Stack& q = v[i];
        std::wstring st = Label(Statements(i == 0), q.statement);
        if (const size_t p = st.find(L" ("); p != std::wstring::npos) st.resize(p);
        s += (i ? L", " : L"") + st;
        if (q.statement != "else") s += L" " + Label(Whoms(), q.whom) + L": " + Label(Triggers(), q.trigger) + (q.text.empty() ? L"" : L" " + Widen(q.text));
        if (i + 1 == v.size() || v[i + 1].statement == "elseif" || v[i + 1].statement == "else" || v[i + 1].statement == "if") s += L" \u2192 " + Label(Durations(), q.duration);
    }
    if (v.size() > 8) s += L", \u2026";
    return s;
}

} // namespace fz::logic
