// The Verified badge's list (see Badge.h).
#include "Store/Badge.h"
#include "Core/Trace.h"

namespace fz::store::badge {

int Percent(int up, int down) { FZ_TRACE(); return up + down > 0 ? up * 100 / (up + down) : 0; }

std::vector<Criterion> Check(const Facts& f, const Json& v) {
    FZ_TRACE();
    std::vector<Criterion> out;
    const Json& c = v.Get("criteria");
    auto need = [&](const char* id, int usual) { return c.Get(id).AsInt(usual); };
    auto n = [](int x) { return std::to_string(x); };
    auto of = [&](int have, int all) { return n(have) + " of " + n(all); };
    auto count = [&](const char* id, int usual, int have, const std::string& before, const std::string& after) {
        const int all = need(id, usual);
        if (all > 0) out.push_back({ id, before + n(all) + after, of(have, all), have >= all });
    };
    const std::string good = n(kPercent) + "% of its votes up";
    out.push_back({ "ui", "A UI with at least " + n(kUiUps) + " upvotes and " + good, f.uis ? n(f.uis) + (f.uis == 1 ? " UI" : " UIs") : "none yet", f.uis >= 1 });
    const int widgets = need("widgets", 5), ups = need("widget_ups", 50);
    out.push_back({ "more", "A second UI like it, or " + n(widgets) + " Widgets outside your UIs with " + n(ups) + " upvotes together, " + n(kPercent) + "% of the votes up",
                    of(f.widgets, widgets) + " Widgets, " + of(f.widgetUps, ups) + " upvotes, " + n(Percent(f.widgetUps, f.widgetDowns)) + "%",
                    f.uis >= 2 || (f.widgets >= widgets && f.widgetUps >= ups && Percent(f.widgetUps, f.widgetDowns) >= kPercent) });
    count("ups", 100, f.ups, "", " upvotes in all, on entries and comments");
    count("days", 7, f.days, "", " days in a row in the store, at some point");
    count("member", 30, f.member, "A user of the store for ", " days");
    count("news", 20, f.news, "", " News posts read to the end, not cleared with the button");
    const int comments = need("comments", 25);
    out.push_back({ "comments", n(comments) + " comments, more than " + n(kPercent) + "% of the votes on them up", of(f.comments, comments) + ", " + n(Percent(f.commentUps, f.commentDowns)) + "%",
                    f.comments >= comments && f.commentUps * 100 > kPercent * (f.commentUps + f.commentDowns) });
    count("reports", 1, f.reports, "", " report that turned out to be right");
    count("points", 250, f.points, "", " bonus points: 1 for each News post read to the end, 10 for each report that was right");
    out.push_back({ "clean", "No ban, no restriction and no name change waiting", f.clean ? "none" : "there is one", f.clean });
    return out;
}

bool AllMet(const std::vector<Criterion>& c) { FZ_TRACE(); for (auto& x : c) if (!x.met) return false; return true; }

std::string InWords(const std::vector<Criterion>& c) {
    FZ_TRACE();
    std::string s;
    for (auto& x : c) s += std::string(s.empty() ? "" : "\n") + (x.met ? "[x] " : "[ ] ") + x.text + " (" + x.now + ")";
    return s;
}

bool Has(const Json& v, const std::string& login) { FZ_TRACE(); return !login.empty() && v.Get("logins").Get(login).IsObject(); }

} // namespace fz::store::badge
