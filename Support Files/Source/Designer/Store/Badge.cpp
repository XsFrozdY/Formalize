// The Verified badge's list (see Badge.h).
#include "Store/Badge.h"
#include "Core/Trace.h"

namespace fz::store::badge {

std::vector<Criterion> Check(const Facts& f, const Json& v) {
    FZ_TRACE();
    std::vector<Criterion> out;
    const Json& c = v.Get("criteria");
    auto number = [&](const char* id, int usual, int have, const std::string& before, const std::string& after) {
        Criterion x;
        x.id = id;
        x.need = c.Get(id).AsInt(usual);
        x.have = have;
        x.met = have >= x.need;
        x.text = before + std::to_string(x.need) + after;
        if (x.need > 0) out.push_back(x);
    };
    auto rule = [&](const char* id, const char* text, bool met) { out.push_back({ id, text, 1, met ? 1 : 0, met }); };
    number("uploads", 3, f.uploads, "At least ", " entries of your own in the store");
    number("likes", 25, f.likes, "At least ", " likes from others on them");
    number("days", 30, f.days, "Your first entry has been in the store for ", " days");
    rule("about", "Your About page has a name and a note, so people know who made it", f.about);
    rule("banned", "No ban on you or on one of your entries", !f.banned);
    rule("names", "No name change is waiting for you", !f.renaming);
    return out;
}

bool AllMet(const std::vector<Criterion>& c) { FZ_TRACE(); for (auto& x : c) if (!x.met) return false; return true; }

std::string InWords(const std::vector<Criterion>& c) {
    FZ_TRACE();
    std::string s;
    for (auto& x : c) s += std::string(s.empty() ? "" : "\n") + (x.met ? "[x] " : "[ ] ") + x.text + (x.need > 1 ? " (" + std::to_string(x.have) + ")" : "");
    return s;
}

bool Has(const Json& v, const std::string& login) { FZ_TRACE(); return !login.empty() && v.Get("logins").Get(login).IsObject(); }

} // namespace fz::store::badge
