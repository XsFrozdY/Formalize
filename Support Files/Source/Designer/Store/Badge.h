// The Verified badge: what it takes to ask for one. Asking is all this does; the store's author decides,
// and a badge never lets anything into the store unchecked. The store can change the numbers
// (store/verified.json: "criteria"), and lists who has the badge ("logins").
#pragma once
#include "Core/Json.h"
#include <string>
#include <vector>

namespace fz::store::badge {

struct Facts {
    int uploads = 0, likes = 0, days = 0;   // entries in the store, likes others gave them, days since the first one
    bool banned = false, renaming = false, about = false;   // about: a name and a note on the About page
};
struct Criterion {
    std::string id, text;   // "Three uploads in the store"
    int need = 0, have = 0;
    bool met = false;
};
// verified: store/verified.json (an empty object: the usual numbers).
std::vector<Criterion> Check(const Facts& f, const Json& verified);
bool AllMet(const std::vector<Criterion>& c);
std::string InWords(const std::vector<Criterion>& c);   // one line each, for the store's author
bool Has(const Json& verified, const std::string& login);

} // namespace fz::store::badge
