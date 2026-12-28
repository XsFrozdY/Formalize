// People and the store (see Standing.h).
#include "Store/Standing.h"
#include "Core/Trace.h"
#include "Upload/common.h"
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <set>

namespace fz::store::standing {

namespace fs = std::filesystem;

namespace {

Json ReadJson(const fs::path& p) {
    FZ_TRACE();
    upload::Bytes b;
    std::string err;
    Json j;
    if (!upload::ReadFileLimited(p.u8string(), 64ull * 1024 * 1024, b, err) || !Json::Parse(std::string(b.begin(), b.end()), j) || !j.IsObject()) return Json::Object();
    return j;
}

bool Running(const Json& ban, long long now) {   // still in force
    FZ_TRACE();
    if (!ban.IsObject()) return false;
    const std::string until = ban.Get("until").Str();
    return until.empty() || Seconds(until) < 0 || Seconds(until) > now;
}

long long DayNumber(const std::string& day) { FZ_TRACE(); const long long s = Seconds(day.substr(0, 10) + "T00:00:00Z"); return s < 0 ? -1 : s / 86400; }

void Votes(const Json& of, const std::string& owner, int& up, int& down) {   // one's own don't count
    FZ_TRACE();
    for (auto& l : of.Get("likes").Items()) up += l.Str() != owner;
    for (auto& l : of.Get("dislikes").Items()) down += l.Str() != owner;
}

} // namespace

const std::vector<Right>& Rights() {
    FZ_TRACE();
    static const std::vector<Right> r = { { "uploads", "Uploads" }, { "comments", "Comments" }, { "reporting", "Reporting" }, { "requesting", "Requesting" },
                                          { "messaging", "Messaging" }, { "issues", "Issues" }, { "pulls", "Pull Requests" } };
    return r;
}

std::string RightName(const std::string& id) { FZ_TRACE(); for (auto& r : Rights()) if (id == r.id) return r.name; return id; }

std::string RightOf(const std::string& kind, const std::map<std::string, std::string>& fields) {
    FZ_TRACE();
    if (kind == "upload" || kind == "update") return "uploads";
    if (kind == "comment") return "comments";
    if (kind != "report") return "";
    const auto t = fields.find("type");
    const std::string type = t == fields.end() ? "" : t->second;
    return type == "request" || type == "cant" ? "requesting" : type == "message" ? "messaging" : "reporting";
}

bool InForce(const Json& ban, const std::string& now) { FZ_TRACE(); return Running(ban, Seconds(now)); }

std::vector<std::string> Restricted(const Json& bans, const std::string& login, const std::string& now) {
    FZ_TRACE();
    std::vector<std::string> out;
    const Json& r = bans.Get("restricted").Get(login);
    if (Running(r, Seconds(now))) for (auto& w : r.Get("what").Items()) out.push_back(w.Str());
    return out;
}

long long Seconds(const std::string& t) {
    FZ_TRACE();
    std::tm tm{};
    if (t.size() < 19 || std::sscanf(t.c_str(), "%4d-%2d-%2d%*c%2d:%2d:%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec) != 6) return -1;
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    return (long long)_mkgmtime(&tm);
}

std::string AddDays(const std::string& utc, int days) {
    FZ_TRACE();
    const long long s = Seconds(utc);
    if (s < 0) return "";
    const std::time_t t = (std::time_t)(s + (long long)days * 86400);
    std::tm g{};
    gmtime_s(&g, &t);
    char b[32];
    std::strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%SZ", &g);
    return b;
}

void Visit(Json& p, const std::string& dayIn) {
    FZ_TRACE();
    const std::string day = dayIn.substr(0, 10);
    const long long n = DayNumber(day), last = DayNumber(p.Get("days").Get("last").Str());
    if (n < 0 || (last >= 0 && n <= last)) return;
    const int run = last >= 0 && n == last + 1 ? p.Get("days").Get("run").AsInt() + 1 : 1;
    Json d = Json::Object();
    d.Set("last", day);
    d.Set("run", run);
    d.Set("best", std::max(run, p.Get("days").Get("best").AsInt()));
    p.Set("days", d);
}

int ReadNews(Json& p, const std::vector<std::string>& posts) {
    FZ_TRACE();
    Json all = p.Get("news").IsArray() ? p.Get("news") : Json::Array();
    int fresh = 0;
    for (auto& id : posts) {
        const auto& have = all.Items();
        if (std::any_of(have.begin(), have.end(), [&](const Json& x) { return x.Str() == id; })) continue;
        all.Push(id);
        ++fresh;
    }
    if (fresh) p.Set("news", all);
    return fresh;
}

std::map<std::string, badge::Facts> Gather(const std::string& storeDir, const std::string& adminDir, const std::string& now) {
    FZ_TRACE();
    const fs::path store = fs::u8path(storeDir), admin = fs::u8path(adminDir);
    const Json people = ReadJson(admin / "people.json"), bans = ReadJson(admin / "bans.json"), keys = ReadJson(store / "keys.json"), renames = ReadJson(store / "renames.json");
    const long long nowS = Seconds(now);
    std::map<std::string, badge::Facts> out;
    // everybody who registered a Designer, and since when
    std::map<std::string, std::string> since;
    for (auto& kv : keys.Members()) {
        const std::string login = kv.second.Get("login").Str(), first = kv.second.Get("first_seen").Str();
        if (login.empty()) continue;
        out[login];
        if (!first.empty() && (since[login].empty() || first < since[login])) since[login] = first;
    }
    for (auto& kv : people.Members()) out[kv.first];
    // the votes on what they made
    struct Made { std::set<std::string> uiParts; std::vector<Json> others; };
    std::map<std::string, Made> made;
    std::error_code ec;
    for (auto& d : fs::directory_iterator(store / "entries", ec)) {
        const Json m = ReadJson(d.path() / "meta.json");
        const std::string login = m.Get("login").Str();
        for (auto& c : m.Get("comments").Items()) {
            const std::string who = c.Get("login").Str();
            badge::Facts& f = out[who];
            ++f.comments;
            int up = 0, down = 0;
            Votes(c, who, up, down);
            f.commentUps += up; f.commentDowns += down;
            f.ups += up;
        }
        if (login.empty() || m.Get("store_made").AsBool(false) || Running(bans.Get("entries").Get(m.Get("id").Str()), nowS)) continue;   // (put together from others' parts, or taken out)
        badge::Facts& f = out[login];
        int up = 0, down = 0;
        Votes(m, login, up, down);
        f.ups += up;
        bool ui = m.Get("section").Str() == "UI";
        for (auto& p : m.Get("parts").Items()) ui = ui || p.Str().rfind("ui:", 0) == 0;
        if (ui) {
            if (up >= badge::kUiUps && badge::Percent(up, down) >= badge::kPercent) ++f.uis;
            for (auto& p : m.Get("parts").Items()) made[login].uiParts.insert(p.Str());
        } else made[login].others.push_back(m);
    }
    for (auto& kv : made)
        for (auto& m : kv.second.others) {
            int own = 0;
            for (auto& p : m.Get("parts").Items()) own += p.Str().rfind("widget:", 0) == 0 && !kv.second.uiParts.count(p.Str());
            if (!own) continue;
            badge::Facts& f = out[kv.first];
            f.widgets += own;
            Votes(m, kv.first, f.widgetUps, f.widgetDowns);
        }
    // days, news, reports
    for (auto& kv : out) {
        badge::Facts& f = kv.second;
        const Json& p = people.Get(kv.first);
        std::string from = since.count(kv.first) ? since[kv.first] : "";
        if (p.Get("reset").Str() > from) from = p.Get("reset").Str();
        if (Seconds(from) > 0) f.member = (int)std::max(0ll, (nowS - Seconds(from)) / 86400);
        f.days = p.Get("days").Get("best").AsInt();
        f.newsAll = (int)p.Get("news").size();
        f.news = std::max(0, (int)p.Get("news").size() - p.Get("news_from").AsInt());
        f.reports = std::max(0, p.Get("reports").AsInt() - p.Get("reports_from").AsInt());
        f.points = f.news * badge::kNewsPoints + f.reports * badge::kReportPoints;
        f.clean = !Running(bans.Get("logins").Get(kv.first), nowS) && Restricted(bans, kv.first, now).empty() && !renames.Get("logins").Get(kv.first).IsObject();
    }
    out.erase("");
    return out;
}

namespace {
const std::pair<const char*, int badge::Facts::*> kNumbers[] = {
    { "uis", &badge::Facts::uis }, { "widgets", &badge::Facts::widgets }, { "widget_ups", &badge::Facts::widgetUps }, { "widget_downs", &badge::Facts::widgetDowns },
    { "ups", &badge::Facts::ups }, { "days", &badge::Facts::days }, { "member", &badge::Facts::member }, { "news", &badge::Facts::news }, { "news_all", &badge::Facts::newsAll }, { "comments", &badge::Facts::comments },
    { "comment_ups", &badge::Facts::commentUps }, { "comment_downs", &badge::Facts::commentDowns }, { "reports", &badge::Facts::reports }, { "points", &badge::Facts::points } };
}

Json ToJson(const badge::Facts& f) {
    FZ_TRACE();
    Json j = Json::Object();
    for (auto& n : kNumbers) j.Set(n.first, f.*n.second);
    j.Set("clean", f.clean);
    return j;
}

badge::Facts FromJson(const Json& j) {
    FZ_TRACE();
    badge::Facts f;
    for (auto& n : kNumbers) f.*n.second = j.Get(n.first).AsInt();
    f.newsAll = std::max(f.newsAll, f.news);   // (written by an older checker)
    f.clean = j.Get("clean").AsBool(true);
    return f;
}

} // namespace fz::store::standing
