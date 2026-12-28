// What the store knows about people: which rights somebody has at the moment, the days they came, the news
// they read, and how far they are on the Verified badge's list (Store/Badge.h).
//
// Admin/people.json (private): login -> { reset, days: { last, run, best }, news: [ post ids ], news_from,
//                              reports, reports_from, strikes, ... }
// Admin/bans.json "restricted": login -> { what: [ rights ], until ("" = until it is lifted), since, reason }
// store/users/<login>.json "progress": the numbers alone, so the Designer can show them
#pragma once
#include "Store/Badge.h"
#include "Store/Protocol.h"
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace fz::store::standing {

struct Right { const char* id; const char* name; };
const std::vector<Right>& Rights();                      // uploads, comments, reporting, requesting, messaging, issues, pulls
std::string RightName(const std::string& id);
// The right an action needs, "" when everybody may.
std::string RightOf(const std::string& kind, const std::map<std::string, std::string>& fields);
// What is taken from somebody right now (bans: Admin/bans.json, or the public store/bans.json).
// `now` always from GitHub (Core/Clock.h; the store's own runs: the issue's time). "" = not known: nothing has ended then.
bool InForce(const Json& ban, const std::string& now);   // ends at the very second of "until"
std::vector<std::string> Restricted(const Json& bans, const std::string& login, const std::string& nowUtc);

long long Seconds(const std::string& utc);               // "YYYY-MM-DDTHH:MM:SSZ"; -1 when it isn't one
std::string AddDays(const std::string& utc, int days);

// A visit: the day counts once, a run goes on when it is the day after the last one.
void Visit(Json& person, const std::string& day);
// News opened; what was read before doesn't count again. How many were new.
int ReadNews(Json& person, const std::vector<std::string>& posts);

// Everybody's numbers, from the store's files.
std::map<std::string, badge::Facts> Gather(const std::string& storeDir, const std::string& adminDir, const std::string& nowUtc);
Json ToJson(const badge::Facts& f);
badge::Facts FromJson(const Json& j);

} // namespace fz::store::standing
