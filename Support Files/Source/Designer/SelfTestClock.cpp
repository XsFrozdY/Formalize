// The self-test's part for the time: GitHub's clock carried on by a counter, bans judged by it, the clock in
// the store's window with countries and daylight saving. (FZ_TEST_ONLY=clockonline also asks GitHub itself.)
#include "SelfTestKit.h"
#include "Core/Clock.h"
#include "Core/Json.h"
#include "Core/Net.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Core/Zones.h"
#include "Data/UploadRules.h"
#include "Store/Batch.h"
#include "Store/Client.h"
#include "Store/Protocol.h"
#include "Store/Standing.h"
#include "Ui/ClockFace.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include "Ui/StorePanel.h"
#include "Upload/LocalScan.h"
#include "Upload/identity.h"
#include <atomic>
#include <cstdlib>
#include <ctime>
#include <filesystem>

namespace fz::selftest::kit {

namespace {
void Draw(Panel& p) { FZ_TRACE(); RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); }
const Hit* Find(Panel& p, const std::string& id) { FZ_TRACE(); for (auto& h : p.ui.Hits()) if (h.id == id) return &h; return nullptr; }
long long At(const std::string& iso) { FZ_TRACE(); return store::standing::Seconds(iso); }
void RealAgain() { FZ_TRACE(); clock::SetForTest((long long)std::time(nullptr)); }
} // namespace

void AddClockSteps() {
    FZ_TRACE();
    auto& st = S.steps;

    // the clock itself, days played in a moment
    st.push_back([] {
        std::string bad;
        auto want = [&](long long have, long long need, const char* what) { if (have != need) bad += std::string(what) + " " + std::to_string(have) + " not " + std::to_string(need) + "; "; };
        const long long noon = At("2026-12-28T12:00:00Z"), day = 86400000;
        clock::Trusted c;
        want(c.Now(1000), -1, "before the first answer");
        if (!c.Learn(noon, 1000, 1200)) bad += "first answer refused; ";
        want(c.Now(1100), noon, "at once"); want(c.Now(61100), noon + 60, "a minute later");
        if (c.Learn(noon - 3600, 70000, 70100)) bad += "an old answer out of a cache was believed; ";
        want(c.Now(71100), noon + 70, "after the old answer");
        if (c.Learn(noon + 500, 80000, 95000)) bad += "a slow answer was believed; ";
        want(c.Now(9 * 3600000 + 1100), noon + 9 * 3600, "nine hours asleep");
        // the counter ran 20 s too fast in a day: time stands still for that long, it never runs back
        const long long before = c.Now(day + 1100);
        if (!c.Learn(noon + 86380, day + 1000, day + 1200)) bad += "a small correction was refused; ";
        want(c.Now(day + 1100), before, "corrected back"); want(c.Now(day + 11100), before, "ten seconds later"); want(c.Now(day + 31100), before + 10, "caught up");
        if (!c.Learn(noon + 86700, day + 41000, day + 41200)) bad += "a correction forward was refused; ";
        want(c.Now(day + 41100), noon + 86700, "corrected forward");
        want(clock::Parse("Mon, 28 Dec 2026 12:00:00 GMT"), noon, "a date header"); want(clock::Parse("yesterday"), -1, "no date"); want(clock::Parse("Mon, 28 Dec 2026 12:00:00 CET"), -1, "another zone");
        for (const char* t : { "2026-12-28T12:00:00Z", "2028-02-29T23:59:59Z", "2027-01-01T00:00:00Z", "2100-03-01T00:00:01Z" }) if (clock::Iso(At(t)) != t) bad += std::string(t) + " -> " + clock::Iso(At(t)) + "; ";
        if (!clock::Iso(-1).empty() || clock::Slept() < 0) bad += "no time; ";
        Check(bad.empty(), "Time: carried on through sleep, corrected without ever running back; old, slow and odd answers aren't believed", bad);
    });

    // a ban by trusted time only: running, over, ending this very second, and without any time
    st.push_back([] {
        std::string bad;
        auto ban = [](const char* until) { Json b = Json::Object(); b.Set("until", until); return b; };
        auto want = [&](bool have, bool need, const char* what) { if (have != need) bad += std::string(what) + "; "; };
        using store::standing::InForce;
        want(InForce(ban("2026-12-28T12:00:00Z"), "2026-12-28T11:59:59Z"), true, "a second before the end");
        want(InForce(ban("2026-12-28T12:00:00Z"), "2026-12-28T12:00:00Z"), false, "ending exactly now");
        want(InForce(ban("2026-12-28T12:00:00Z"), "2027-12-28T12:00:00Z"), false, "over");
        want(InForce(ban(""), "2100-01-01T00:00:00Z"), true, "for good");
        want(InForce(ban("2020-01-01T00:00:00Z"), ""), true, "without the time nothing has ended");
        // the store's own run: judged by when GitHub says the issue was opened
        const std::wstring root = paths::Join(S.folder, L"Clock"), sd = paths::Join(root, L"store"), ad = paths::Join(root, L"admin");
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        paths::EnsureDir(sd); paths::EnsureDir(ad);
        paths::EnsureDir(paths::Join(sd, L"entries\\e1"));
        paths::WriteFileAtomic(paths::Join(sd, L"entries\\e1\\meta.json"), R"({"id":"e1","login":"alice","name":"One","section":"UI","likes":[],"comments":[]})");
        upload::InstallIdentity me;
        std::string err;
        upload::LoadOrCreateIdentity(Narrow(paths::Join(root, L"id")), me, err);
        const std::string now = TestNow(), end = TestNow(-60), early = TestNow(-61);   // (read once: the steps take a moment)
        int n = 0;
        auto sent = [&](const char* list, const std::string& until, const std::string& created) {
            paths::WriteFileAtomic(paths::Join(ad, L"bans.json"), std::string("{\"") + list + "\":{\"bob\":{\"what\":[\"comments\"],\"reason\":\"spam\",\"until\":\"" + until + "\"}}}");
            store::Action a;
            a.kind = "comment"; a.fields = { { "entry", "e1" }, { "text", "hello " + std::to_string(n) } };
            store::Sign(me, a, err);
            store::Issue is;
            is.number = ++n; is.login = "bob"; is.body = store::IssueBody(a); is.created = created;
            const auto o = store::RunBatch({ is }, Narrow(sd), Narrow(ad), *upload::LocalPolicy(), now).outcomes;
            return o.empty() ? std::string("nothing") : o[0].label + (o[0].accepted ? "" : " " + o[0].comment);
        };
        auto is = [&](const std::string& have, const char* need, const char* what) { if (have.rfind(need, 0) != 0) bad += std::string(what) + " -> " + have + "; "; };
        is(sent("restricted", end, early), "restricted", "sent a second before the end, looked at later");
        is(sent("restricted", end, end), "accepted", "sent as it ended");
        is(sent("restricted", end, TestNow(-5)), "accepted", "sent after the end");
        is(sent("restricted", TestNow(60), TestNow(3600)), "restricted", "a time after the run's own");
        is(sent("logins", end, early), "banned", "a ban, sent before its end");
        is(sent("logins", TestNow(3600), TestNow(-5)), "banned", "a ban that runs");
        Check(bad.empty(), "Bans: running, over, ending this very second and without a known time; the store judges by the time GitHub gives the request", bad);
    });

    // whatever this PC's clock says: the time is the server's; without an answer there is none
    st.push_back([] {
        std::string bad;
        std::atomic<int> mode{ 0 };
        net::TestServer srv([&](const std::string&, const std::string&, const std::string&, int& status, std::string&, std::vector<std::pair<std::string, std::string>>& h) {
            status = mode == 2 ? 403 : 200;
            if (mode == 3) { h.push_back({ "Date", "Tue, 01 Jan 2030 00:00:00 GMT" }); h.push_back({ "Age", "500" }); }
            else if (mode) h.push_back({ "Date", mode == 1 ? "Fri, 04 Jul 2031 06:30:00 GMT" : "Fri, 04 Jul 2031 07:30:00 GMT" });
        });
        clock::SetSourceForTest("http://127.0.0.1:1/");   // nobody is there
        if (clock::Sync() || clock::Synced() || clock::Seconds() != -1 || !clock::Utc().empty()) bad += "a time without a connection; ";
        clock::SetSourceForTest("http://127.0.0.1:" + std::to_string(srv.Port()) + "/");
        if (clock::Sync()) bad += "a time without a date; ";
        mode = 3;
        if (clock::Sync()) bad += "a kept answer was believed; ";
        mode = 1;
        if (!clock::Sync() || clock::Utc().rfind("2031-07-04T06:30:0", 0) != 0) bad += "not the server's time: " + clock::Utc() + "; ";
        mode = 2;
        if (!clock::Sync() || clock::Utc().rfind("2031-07-04T07:30:0", 0) != 0) bad += "a refusal carries the time too: " + clock::Utc() + "; ";
        mode = 3;
        if (clock::Sync() || clock::Utc().rfind("2031-07-04T07:30:0", 0) != 0) bad += "it ran back: " + clock::Utc() + "; ";
        srv.Stop();
        if (clock::Sync() || clock::Utc().rfind("2031-07-04T07:30:0", 0) != 0) bad += "lost with the connection: " + clock::Utc() + "; ";
        clock::SetSourceForTest("");
        RealAgain();
        Check(bad.empty(), "Time: the server's, years away from this PC's clock; none before the first answer, kept when the connection goes", bad);
    });

    // countries, zones, daylight saving
    st.push_back([] {
        std::string bad;
        auto want = [&](const std::string& have, const std::string& need, const char* what) { if (have != need) bad += std::string(what) + " \"" + have + "\" not \"" + need + "\"; "; };
        auto text = [](const char* iso, const char* zone, bool h24 = true) { return Narrow(ClockFace::Text(At(iso), zone, h24)); };
        for (auto& c : { std::pair<const char*, const char*>{ "Japan", "JP" }, { "japan ", "JP" }, { "SE", "SE" }, { "Sverige", "SE" }, { "USA", "US" }, { "uk", "GB" }, { "Deutschland", "DE" }, { "Azeroth", "" }, { "", "" } }) want(zones::CountryFrom(c.first), c.second, c.first);
        const auto jp = zones::Of("JP"), us = zones::Of("US"), se = zones::Of("SE");
        if (jp.size() != 1 || jp[0].id != "Asia/Tokyo" || se.size() != 1 || se[0].id != "Europe/Stockholm") bad += "one zone for Japan and Sweden; ";
        std::string all;
        for (auto& z : us) all += z.id + " ";
        for (const char* z : { "America/New_York", "America/Chicago", "America/Denver", "America/Los_Angeles", "America/Anchorage", "Pacific/Honolulu", "America/Phoenix" }) if (all.find(z) == std::string::npos) bad += std::string("missing ") + z + "; ";
        if (us.size() > 14) bad += std::to_string(us.size()) + " zones in the US: " + all + "; ";
        // the server's moment, as it is in Japan
        want(text("2026-12-28T14:12:49Z", "Asia/Tokyo"), "23:12", "Tokyo"); want(text("2026-12-28T14:12:49Z", "Asia/Tokyo", false), "11:12 PM", "Tokyo AM/PM");
        want(text("2026-12-28T15:05:00Z", "Asia/Tokyo", false), "12:05 AM", "midnight"); want(text("2026-12-28T03:05:00Z", "Asia/Tokyo", false), "12:05 PM", "noon");
        // Sweden: summer from 2026-03-29 01:00 UTC to 2026-10-25 01:00 UTC; New York ends it on 2026-11-01 06:00 UTC
        want(text("2026-03-29T00:59:59Z", "Europe/Stockholm"), "01:59", "before summer time"); want(text("2026-03-29T01:00:00Z", "Europe/Stockholm"), "03:00", "summer time");
        want(text("2026-10-25T00:59:59Z", "Europe/Stockholm"), "02:59", "the end of it"); want(text("2026-10-25T01:00:00Z", "Europe/Stockholm"), "02:00", "after it");
        want(text("2026-11-01T05:59:59Z", "America/New_York"), "01:59", "New York before"); want(text("2026-11-01T06:00:00Z", "America/New_York"), "01:00", "New York after");
        want(Narrow(ClockFace::Text(-1, "Asia/Tokyo", true)), "Syncing", "no time yet");
        Check(zones::Ready() && zones::Countries().size() > 200 && bad.empty(), "Time zones: every country from Windows' own data, one zone or several, daylight saving to the second", bad + std::to_string(zones::Countries().size()) + " countries");
    });

    // in the store's window: Syncing, then the time of the country; a click changes the format, which is kept; without the time nothing is sent that a ban may forbid
    st.push_back([] {
        std::string bad;
        const std::wstring file = paths::Support(L"Settings\\clock.json");
        std::string was;
        const bool had = paths::ReadFile(file, was);
        paths::WriteFileAtomic(file, "{}");
        StorePanel& sp = Store();
        if (!sp.hwnd()) sp.Open(S.win->hwnd());
        ShowWindow(sp.hwnd(), SW_SHOW);
        const Json meWas = sp.me_, bansWas = sp.bans_;
        auto shown = [&] { Draw(sp); return Narrow(sp.clock_.Shown()); };
        clock::SetForTest(-1);
        if (shown() != "Syncing") bad += "not \"Syncing\": " + shown() + "; ";
        Shot("store_clock_syncing", sp.hwnd());
        const std::wstring no = sp.Barred("comment", {});
        if (no.find(L"time isn't known") == std::wstring::npos || !sp.Barred("like", {}).empty()) bad += "sent without the time: " + Narrow(no) + "; ";
        clock::SetForTest(At("2026-12-28T14:12:49Z"));
        if (!sp.Barred("comment", {}).empty()) bad += "blocked with the time; ";
        if (shown() != "14:12") bad += "no country is UTC: " + shown() + "; ";
        Json me = Json::Object(), prof = Json::Object();
        prof.Set("country", "Japan");
        me.Set("profile", prof);
        sp.me_ = me;
        if (shown() != "23:12") bad += "Japan: " + shown() + "; ";
        if (const Hit* h = Find(sp, "clock")) Click(sp, h->r.Center());
        if (shown() != "11:12 PM") bad += "AM/PM: " + shown() + "; ";
        Shot("store_clock", sp.hwnd());
        std::string kept;
        paths::ReadFile(file, kept);
        if (kept.find("\"hours24\": false") == std::string::npos) bad += "not kept: " + kept + "; ";
        // several zones: asked once, chosen from the list, and never again
        prof.Set("country", "United States");
        me.Set("profile", prof);
        sp.me_ = me;
        const auto hook = dialogs::g_testDialog;
        int asked = 0;
        dialogs::g_testDialog = nullptr;
        dialogs::g_testInfo = true;
        dialogs::g_testInfoSeen.clear();
        for (int i = 0; i < 2; ++i) { g_menuTestPick = "US|America/Denver"; sp.clock_.AskOnce(sp, "zed", "United States"); }
        asked = (int)dialogs::g_testInfoSeen.size();
        dialogs::g_testInfo = false;
        dialogs::g_testDialog = hook;
        g_menuTestPick.clear();
        std::string country;
        if (asked != 1 || ClockFace::ZoneFor("zed", "United States", &country) != "America/Denver" || country != "US") bad += "asked " + std::to_string(asked) + " times, " + ClockFace::ZoneFor("zed", "United States") + "; ";
        if (ClockFace::ZoneFor("zed", "Japan") != "Asia/Tokyo") bad += "a new country on the account's page isn't taken; ";
        sp.me_ = meWas; sp.bans_ = bansWas;
        if (had) paths::WriteFileAtomic(file, was); else DeleteFileW(file.c_str());
        RealAgain();
        ShowWindow(sp.hwnd(), SW_HIDE);
        Check(bad.empty(), "Store: the clock says Syncing until GitHub answers, then the time in the account's country; its format is kept, the zone asked for once; without the time nothing goes out that a ban may forbid", bad);
    });

    // only when asked for by name: GitHub itself, and its certificate at other times than this PC's
    if (const char* only = std::getenv("FZ_TEST_ONLY"); only && std::string(only).find("clockonline") != std::string::npos) st.push_back([] {
        std::string bad;
        clock::SetSourceForTest("");
        const long long pc = (long long)std::time(nullptr);
        if (!clock::Sync() || std::abs(clock::Seconds() - pc) > 120) bad += "GitHub: " + clock::Utc() + "; ";
        if (!net::CertificateGood("api.github.com", pc)) bad += "its certificate now; ";
        if (net::CertificateGood("api.github.com", At("2035-01-01T00:00:00Z")) || net::CertificateGood("api.github.com", At("2015-01-01T00:00:00Z"))) bad += "its certificate in other years; ";
        RealAgain();
        Check(bad.empty(), "Time: from GitHub itself; its certificate holds now and not in other years", bad);
    });
}

} // namespace fz::selftest::kit
