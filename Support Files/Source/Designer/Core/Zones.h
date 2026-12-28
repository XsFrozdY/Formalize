// Countries, their time zones and daylight saving, from the data Windows itself keeps up to date
// (its ICU library, icu.dll; nothing of it comes with Formalize).
#pragma once
#include <string>
#include <vector>

namespace fz::zones {

struct Country { std::string code; std::wstring name; };          // "JP", "Japan"
struct Zone { std::string id; std::wstring name; };               // "America/New_York", "New York"

bool Ready();                                                     // this Windows has the data
const std::vector<Country>& Countries();                          // by name
std::string CountryFrom(const std::string& text);                 // "japan", "JP", "JPN" or "Japan " -> "JP"; "" = no country
std::wstring NameOf(const std::string& code);
// One of each: places in a country whose clocks always agree are one zone. Most countries have one.
std::vector<Zone> Of(const std::string& code);
int Offset(const std::string& zone, long long utc, bool* summer = nullptr);   // seconds east of UTC at that moment

} // namespace fz::zones
