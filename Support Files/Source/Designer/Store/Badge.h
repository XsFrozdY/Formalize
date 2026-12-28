// The Verified badge: what it takes. The store counts all of it on its own (Store/Standing.h); nobody asks for
// the badge. Whoever has the whole list is shown to Formalize's author, who gives it; a badge never lets
// anything into the store unchecked. The store can change the numbers (store/verified.json: "criteria"), and
// lists who has the badge ("logins").
#pragma once
#include "Core/Json.h"
#include <string>
#include <vector>

namespace fz::store::badge {

constexpr int kUiUps = 20, kPercent = 70, kNewsPoints = 1, kReportPoints = 10;
// 250 on purpose: it takes at least a month and real effort. Opening every News post there is comes nowhere near it, it
// takes a store with people in it (who have to be invited), and whoever came early has nothing ahead of the others.
constexpr int kPoints = 250;

// Votes are always other people's: one's own never count.
struct Facts {
    int uis = 0;                                          // UIs with 20 upvotes or more, 70 % of their votes up
    int widgets = 0, widgetUps = 0, widgetDowns = 0;      // Widgets that aren't part of one's UIs
    int ups = 0;                                          // upvotes on everything
    int days = 0, member = 0;                             // the longest run of days in a row; days since registering
    int news = 0;                                         // News posts opened
    int newsAll = 0;                                      // the same, also from before a reset
    int comments = 0, commentUps = 0, commentDowns = 0;
    int reports = 0, points = 0;                          // reports that were right; points
    bool clean = true;                                    // no ban, no restriction, no name change waiting
};
struct Criterion {
    std::string id, text, now;                            // now: "12 of 20 upvotes"
    bool met = false;
};
int Percent(int up, int down);                            // of the votes that are up; 0 without any
// verified: store/verified.json (an empty object: the usual numbers).
std::vector<Criterion> Check(const Facts& f, const Json& verified);
std::string PointsRule();                                  // what gives points
std::string PointsFrom(const Facts& f);                   // the points and where they come from
bool AllMet(const std::vector<Criterion>& c);
std::string InWords(const std::vector<Criterion>& c);     // one line each
bool Has(const Json& verified, const std::string& login);

} // namespace fz::store::badge
