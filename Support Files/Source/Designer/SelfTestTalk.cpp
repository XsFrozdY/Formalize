// Self-test steps for the store's people side: messages, feature requests (and "the Designer can't do this
// yet"), reports of a comment, a message and a user, the Verified badge, trusted Designers; and in the
// store window: back and forward, the wheel button, Clear all stars, the badge's page and the Inbox's buttons.
#include "SelfTestKit.h"
#include "Core/Net.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/UploadRules.h"
#include "Store/Badge.h"
#include "Store/Standing.h"
#include "Store/Batch.h"
#include "Store/Fetch.h"
#include "Store/Package.h"
#include "Store/Pages.h"
#include "Store/Protocol.h"
#include "Ui/Dialogs.h"
#include "Ui/StorePanel.h"
#include "Upload/LocalScan.h"
#include "Upload/identity.h"
#include "Upload/sha512.h"
#include "Upload/zip.h"
#include <algorithm>
#include <filesystem>

namespace fz::selftest::kit {

namespace {
void Draw(Panel& p) { FZ_TRACE(); RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); }
const Hit* Find(Panel& p, const std::string& id) { FZ_TRACE(); for (auto& h : p.ui.Hits()) if (h.id.rfind(id, 0) == 0) return &h; return nullptr; }
bool Press(Panel& p, const std::string& id) {
    FZ_TRACE();
    Draw(p);
    for (auto& h : p.ui.Hits()) if (h.id.rfind(id, 0) == 0 && h.enabled) { Click(p, { (h.r.l + h.r.r) / 2, (h.r.t + h.r.b) / 2 }); return true; }
    return false;
}
Json Read(const std::wstring& file) { FZ_TRACE(); std::string t; Json j; paths::ReadFile(file, t); return Json::Parse(t, j) ? j : Json::Object(); }
std::string Entry(const std::string& id, const std::string& login, int issue, const std::string& likes) {
    FZ_TRACE();
    return R"({"id":")" + id + R"(","login":")" + login + R"(","name":"Entry )" + id + R"(","section":"UI","created":"2026-01-01T00:00:00Z","issue":)" + std::to_string(issue) +
           R"(,"likes":[)" + likes + R"(],"comments":[{"login":"carl","time":"2026-12-01T00:00:00Z","text":"buy gold at my page","issue":77}]})";
}
} // namespace

void AddTalkSteps() {
    FZ_TRACE();
    auto& st = S.steps;

    st.push_back([] {
        const upload::Policy* pol = upload::LocalPolicy();
        const std::wstring root = paths::Join(S.folder, L"Talk"), sd = paths::Join(root, L"store"), ad = paths::Join(root, L"admin");
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::string likes;
        for (int i = 0; i < 9; ++i) likes += (i ? ",\"fan" : "\"fan") + std::to_string(i) + "\"";
        for (int i = 1; i <= 3; ++i) paths::WriteFileAtomic((paths::EnsureDir(paths::Join(sd, L"entries\\e" + std::to_wstring(i))), paths::Join(sd, L"entries\\e" + std::to_wstring(i) + L"\\meta.json")), Entry("e" + std::to_string(i), "alice", i, likes));
        upload::InstallIdentity A, B;
        std::string err;
        const bool ids = upload::LoadOrCreateIdentity(Narrow(paths::Join(root, L"idA")), A, err) && upload::LoadOrCreateIdentity(Narrow(paths::Join(root, L"idB")), B, err);
        int n = 100;
        auto issue = [&](const upload::InstallIdentity& who, const std::string& login, const std::string& kind, std::map<std::string, std::string> f, const upload::Bytes* zip = nullptr) {
            store::Action a;
            a.kind = kind; a.fields = f;
            if (zip) { a.fields["sha512"] = upload::Sha512Hex(*zip); a.fields["bytes"] = std::to_string(zip->size()); a.fields["gist"] = "g"; }
            std::string e;
            store::Sign(who, a, e);
            store::Issue is;
            is.number = ++n; is.login = is.gistOwner = login; is.body = store::IssueBody(a);
            if (zip) is.packageBase64 = store::Base64(*zip);
            return is;
        };
        std::string wrong;
        auto run = [&](const store::Issue& is, const char* label, const char* says, const char* what) {
            const auto o = store::RunBatch({ is }, Narrow(sd), Narrow(ad), *pol, TestNow()).outcomes;
            if (o.size() != 1 || o[0].label != label || o[0].comment.find(says) == std::string::npos) wrong += std::string(what) + " -> " + (o.empty() ? "nothing" : o[0].label + ": " + o[0].comment) + "; ";
        };
        // a request to an entry's uploader, one the Designer can't do yet, an answer
        run(issue(B, "bob", "report", { { "entry", "e1" }, { "type", "request" }, { "reason", "Please add a stance bar" } }), "accepted", "Sent to the uploader", "request");
        run(issue(A, "alice", "report", { { "message", "101" }, { "type", "cant" }, { "reason", "There is no stance bar widget" } }), "accepted", "once the Designer can", "can't");
        run(issue(A, "alice", "report", { { "message", "101" }, { "type", "cant" }, { "reason", "again" } }), "rejected", "already waiting", "can't twice");
        run(issue(B, "bob", "report", { { "message", "999" }, { "reason", "not mine" } }), "rejected", "isn't one of yours", "someone else's message");
        run(issue(A, "alice", "report", { { "user", "bob" }, { "type", "message" }, { "answers", "101" }, { "reason", "I asked for it" } }), "accepted", "Sent.", "answer");
        run(issue(A, "alice", "report", { { "user", "nobody" }, { "type", "message" }, { "reason", "hello" } }), "rejected", "no such user", "message to nobody");
        run(issue(B, "bob", "report", { { "message", "105" }, { "reason", "rude words" } }), "accepted", "Reported", "message report");
        run(issue(B, "bob", "report", { { "entry", "e1" }, { "comment", "77" }, { "reason", "spam" } }), "accepted", "Reported", "comment report");
        run(issue(B, "bob", "report", { { "entry", "e1" }, { "comment", "78" }, { "reason", "spam" } }), "rejected", "isn't there", "report of no comment");
        run(issue(B, "bob", "report", { { "user", "alice" }, { "reason", "copies others" } }), "accepted", "Reported", "user report");
        const Json a = Read(paths::Join(sd, L"users\\alice.json")), b = Read(paths::Join(sd, L"users\\bob.json"));
        const bool box = a.Get("inbox").size() == 1 && a.Get("inbox")[0].Get("kind").Str() == "feature request" && a.Get("inbox")[0].Get("state").Str() == "waits for the Designer" &&
                         b.Get("sent")[0].Get("state").Str() == "waits for the Designer" && b.Get("inbox").size() == 1 && b.Get("inbox")[0].Get("answers").AsInt() == 101;
        std::string review;
        paths::ReadFile(paths::Join(ad, L"review.jsonl"), review);
        const bool seen = review.find("feature request entry e1") != std::string::npos && review.find("designer request 101 of bob entry e1") != std::string::npos &&
                          review.find("report message 105 of alice") != std::string::npos && review.find("report comment 77 of carl on entry e1") != std::string::npos &&
                          review.find("buy gold") != std::string::npos && review.find("report user alice") != std::string::npos && review.find("\"message ") == std::string::npos;
        Check(ids && wrong.empty() && box && seen, "Store: feature requests, answers, \"the Designer can't do this yet\" and reports of a comment, message and user reach who they should; plain messages don't reach the review list",
              wrong + (box ? "" : "boxes; ") + (seen ? "" : "review: " + review.substr(0, 500)));

        // votes: one takes the other's place, comments have them too; one right taken away; days, news and names
        wrong.clear();
        run(issue(B, "bob", "dislike", { { "entry", "e1" } }), "accepted", "Downvoted.", "downvote");
        run(issue(B, "bob", "like", { { "entry", "e1" } }), "accepted", "Liked.", "like instead");
        run(issue(B, "bob", "like", { { "entry", "e1" }, { "comment", "77" } }), "accepted", "Liked.", "like a comment");
        run(issue(B, "bob", "dislike", { { "entry", "e1" }, { "comment", "78" } }), "rejected", "isn't there", "downvote no comment");
        run(issue(B, "bob", "dislike", { { "entry", "e2,e3" } }), "accepted", "2 like(s) changed", "bundled downvotes");
        const Json m1 = Read(paths::Join(sd, L"entries\\e1\\meta.json")), m2 = Read(paths::Join(sd, L"entries\\e2\\meta.json"));
        const bool votes = m1.Get("likes").size() == 10 && m1.Get("dislikes").size() == 0 && m1.Get("comments")[0].Get("likes").size() == 1 && m2.Get("dislikes").size() == 1 && m2.Get("likes").size() == 9;
        paths::WriteFileAtomic(paths::Join(ad, L"bans.json"), R"({"restricted":{"bob":{"what":["comments","requesting"],"until":""},"alice":{"what":["comments"],"until":"2026-01-01T00:00:00Z"}}})");
        run(issue(B, "bob", "comment", { { "entry", "e1" }, { "text", "hello" } }), "restricted", "Comments is restricted", "comment without the right");
        run(issue(B, "bob", "report", { { "entry", "e1" }, { "type", "request" }, { "reason", "more bars" } }), "restricted", "Requesting", "request without the right");
        run(issue(B, "bob", "report", { { "entry", "e1" }, { "type", "message" }, { "reason", "a few words" } }), "accepted", "Sent", "message with the right");
        run(issue(A, "alice", "comment", { { "entry", "e1" }, { "text", "hello" } }), "accepted", "Comment added", "a restriction that ended");
        run(issue(B, "bob", "appeal", { { "user", "bob" }, { "text", "sorry" } }), "review", "sent", "appeal of a restriction");
        const Json pub = Read(paths::Join(sd, L"bans.json")).Get("restricted");
        const bool shown = pub.Get("bob").Get("what").size() == 2 && !pub.Get("alice").IsObject();
        paths::WriteFileAtomic(paths::Join(ad, L"bans.json"), "{}");
        paths::WriteFileAtomic((paths::EnsureDir(paths::Join(root, L"posts")), paths::Join(root, L"posts\\index.json")), R"({"posts":[{"id":"n1","tree":"News"},{"id":"n2","tree":"News"},{"id":"g1","tree":"Guide"}]})");
        run(issue(B, "bob", "visit", { { "day", TestNow().substr(0, 10) }, { "posts", "n1,g1,nothing" } }), "accepted", "1 News post", "visit");
        run(issue(B, "bob", "visit", { { "posts", "n1,n2" } }), "accepted", "1 News post", "news once");
        run(issue(B, "bob", "rename", { { "name", "Robert" } }), "accepted", "shown as", "rename");
        paths::ReadFile(paths::Join(ad, L"review.jsonl"), review);
        const Json p = Read(paths::Join(ad, L"people.json")).Get("bob"), prog = Read(paths::Join(sd, L"users\\bob.json")).Get("progress");
        const bool counted = p.Get("days").Get("run").AsInt() == 1 && p.Get("news").size() == 2 && prog.Get("news").AsInt() == 2 && prog.Get("points").AsInt() == 2 && prog.Get("days").AsInt() == 1;
        const bool named = review.find("name change user bob") != std::string::npos && review.find("bob\\nRobert") != std::string::npos;
        Check(wrong.empty() && votes && shown && counted && named, "Store: up- and downvotes on entries and comments, single rights taken away and given back, days and News counted once, every new name shown for review",
              wrong + (votes ? "" : "votes; ") + (shown ? "" : "public list; ") + (counted ? "" : "counts " + p.Dump(false) + prog.Dump(false) + "; ") + (named ? "" : "name; "));

        // the badge's list, counted by the store: runs of days, one's own votes, parts of a UI, and the whole of it
        std::string sums;
        auto want = [&](int have, int need, const char* what) { if (have != need) sums += std::string(what) + " " + std::to_string(have) + " not " + std::to_string(need) + "; "; };
        Json walk = Json::Object();
        for (const char* d : { "2026-11-28", "2026-11-29", "2026-11-30", "2026-12-01", "2026-12-01", "2026-11-30", "2026-12-05", "2026-12-06" }) store::standing::Visit(walk, d);
        want(walk.Get("days").Get("best").AsInt(), 4, "best run"); want(walk.Get("days").Get("run").AsInt(), 2, "run");
        const std::wstring bs = paths::Join(root, L"badge\\store"), ba = paths::Join(root, L"badge\\admin");
        auto votesOf = [](int n, const char* first) { std::string s = first; for (int i = 0; i < n; ++i) s += std::string(s.empty() ? "" : ",") + "\"f" + std::to_string(i) + "\""; return s; };
        auto entry = [&](const std::wstring& id, const std::string& section, const std::string& parts, int up, int down, const std::string& comments) {
            paths::EnsureDir(paths::Join(bs, L"entries\\" + id));
            paths::WriteFileAtomic(paths::Join(bs, L"entries\\" + id + L"\\meta.json"), "{\"id\":\"" + Narrow(id) + "\",\"login\":\"zed\",\"section\":\"" + section + "\",\"parts\":[" + parts + "],\"likes\":[" + votesOf(up, "\"zed\"") +
                                       "],\"dislikes\":[" + votesOf(down, "") + "],\"comments\":[" + comments + "]}");
        };
        std::string talk;
        for (int i = 0; i < 25; ++i) talk += std::string(i ? "," : "") + "{\"login\":\"zed\",\"issue\":" + std::to_string(i + 1) + ",\"likes\":[\"f1\",\"f2\",\"f3\",\"zed\"],\"dislikes\":[\"f4\"]}";
        entry(L"e1", "UI", "\"ui:a\",\"widget:in\"", 20, 8, talk);
        entry(L"e2", "Action Bars", "\"widget:in\",\"widget:w1\",\"widget:w2\"", 30, 5, "");
        entry(L"e3", "Bars", "\"widget:w3\",\"widget:w4\",\"widget:w5\"", 20, 10, "");
        paths::WriteFileAtomic(paths::Join(bs, L"keys.json"), R"({"D":{"login":"zed","first_seen":"2026-10-01T00:00:00Z"}})");
        paths::EnsureDir(ba);
        std::string read;
        for (int i = 0; i < 230; ++i) read += std::string(i ? "," : "") + "\"n" + std::to_string(i) + "\"";
        paths::WriteFileAtomic(paths::Join(ba, L"people.json"), "{\"zed\":{\"days\":{\"last\":\"2026-12-01\",\"run\":1,\"best\":7},\"news\":[" + read + "],\"reports\":2}}");
        auto facts = [&] { return store::standing::Gather(Narrow(bs), Narrow(ba), "2026-12-24T00:00:00Z")["zed"]; };
        store::badge::Facts f = facts();
        want(f.uis, 1, "UIs"); want(f.widgets, 5, "Widgets"); want(f.widgetUps, 50, "Widget upvotes"); want(f.widgetDowns, 15, "Widget downvotes"); want(f.ups, 145, "upvotes");
        want(f.comments, 25, "comments"); want(f.commentUps, 75, "comment upvotes"); want(f.member, 84, "days a user"); want(f.points, 250, "points");
        {   // 250 points and not one less, and the News alone doesn't get there
            store::badge::Facts less = f;
            less.points = 249;
            const auto l = store::badge::Check(less, Json::Object());
            if (store::badge::AllMet(l)) sums += "249 points are enough; ";
            if (store::badge::InWords(l).find("[ ] 250 points (249 of 250)") == std::string::npos) sums += "the 250 points aren't shown: " + store::badge::InWords(l) + "; ";
            std::string text;
            Json posts;
            paths::ReadFile(paths::Support(L"Data\\posts\\index.json"), text);
            Json::Parse(text, posts);
            int news = 0;
            for (size_t at = 0; (at = text.find("\"news-", at)) != std::string::npos; ++at) ++news;
            if (!news || news * store::badge::kNewsPoints >= store::badge::kPoints) sums += "opening all " + std::to_string(news) + " News posts is enough; ";
            if (store::badge::PointsFrom(f).find("2 reports") == std::string::npos) sums += "reports give no points; ";
        }
        const auto whole = store::badge::Check(f, Json::Object());
        if (!store::badge::AllMet(whole)) sums += "not the whole list: " + store::badge::InWords(whole) + "; ";
        if (store::badge::Check(store::standing::FromJson(store::standing::ToJson(f)), Json::Object()).size() != whole.size() || store::standing::FromJson(store::standing::ToJson(f)).ups != f.ups) sums += "the numbers don't come back; ";
        entry(L"e1", "UI", "\"ui:a\",\"widget:in\"", 20, 9, talk);   // 68 %
        if (facts().uis != 0 || store::badge::AllMet(store::badge::Check(facts(), Json::Object()))) sums += "68 % passes; ";
        entry(L"e1", "UI", "\"ui:a\",\"widget:in\"", 20, 8, talk);
        paths::WriteFileAtomic(paths::Join(ba, L"bans.json"), R"({"restricted":{"zed":{"what":["issues"],"until":""}}})");
        if (facts().clean) sums += "a restriction passes; ";
        paths::WriteFileAtomic(paths::Join(sd, L"verified.json"), R"({"logins":{"alice":{"since":"2026-12-22T00:00:00Z"}}})");
        run(issue(A, "alice", "visit", { { "posts", "n1" } }), "accepted", "", "visit of the verified");
        const Json idx = Read(paths::Join(sd, L"index.json"));
        bool all = idx.Get("verified").size() == 1 && idx.Get("entries").size() == 3;
        for (auto& e : idx.Get("entries").Items()) all &= e.Get("verified").AsBool(false);
        Check(wrong.empty() && sums.empty() && all, "Store: the Verified badge's list is counted by the store (votes of others only, Widgets outside UIs, runs of days, News, reports), and the badge stands on every entry of who has it",
              wrong + sums + (all ? "" : "not on every entry"));

        // a trusted Designer: its uploads carry the badge and its native plugins don't wait; the signature decides, not the name
        wrong.clear();
        Json relaxed = rules::Rules();
        relaxed.Set("ui", Json::Object());
        relaxed.Set("widgets", Json::Array());
        rules::SetRulesForTest(&relaxed);
        const std::wstring pack = paths::Join(root, L"pack");
        paths::EnsureDir(pack);
        for (const wchar_t* f : { L"design.fpf", L"thumbnail.png", L"info.txt" }) {
            std::string x;
            paths::ReadFile(paths::Join(paths::Support(L"Presets\\Store\\Slant Static"), f), x);
            paths::WriteFileAtomic(paths::Join(pack, f), x);
        }
        paths::WriteFileAtomic(paths::Join(pack, L"Fast.fdpi"), std::string("MZ\x90\0\3\0\0\0", 8) + "a native plugin");
        const upload::Bytes native = store::ZipPackage(pack);
        run(issue(B, "bob", "upload", { { "name", "N" } }, &native), "review", "sent for review", "native plugin from anyone");
        paths::WriteFileAtomic(paths::Join(ad, L"trusted.json"), "{\"ids\":[\"" + B.installId + "\"]}");
        run(issue(B, "bob", "upload", { { "name", "N" } }, &native), "accepted", "Accepted as entry", "native plugin from a trusted Designer");
        const std::string mine = "e" + std::to_string(n);
        bool marked = false;
        const Json idx2 = Read(paths::Join(sd, L"index.json"));
        for (auto& e : idx2.Get("entries").Items()) if (e.Get("id").Str() == mine) marked = e.Get("verified").AsBool(false);
        rules::SetRulesForTest(nullptr);
        Check(wrong.empty() && marked, "Store: a trusted Designer's upload carries the badge and its plugin doesn't wait; anyone else's still does", wrong + (marked ? "" : "no badge on " + mine));
    });

    // The window
    st.push_back([] {
        const std::wstring readFile = paths::Support(L"Settings\\store_read.json"), seenFile = paths::Support(L"Settings\\store_seen.json"), tokenFile = paths::Support(L"Settings\\github.bin"),
                           boxFile = paths::Support(L"Outbox\\outbox.json");
        std::map<std::wstring, std::string> was;
        for (auto& f : { readFile, seenFile, tokenFile, boxFile }) { std::string t; if (paths::ReadFile(f, t)) was[f] = t; DeleteFileW(f.c_str()); }
        std::string sent;
        const std::string pic(2000, 'x');
        std::atomic<bool> offline{ false };
        net::TestServer srv([&](const std::string& method, const std::string& path, const std::string& body, int& status, std::string& reply, std::vector<std::pair<std::string, std::string>>&) {
            status = 200;
            const std::string b = "/S/store/main/";
            if (path == b + "store/index.json") {
                reply = "{\"format\":\"formalize-store-index-1\",\"verified\":[\"alice\"],\"entries\":[";
                for (int i = 1; i <= 40; ++i) reply += (i > 1 ? "," : "") + std::string("{\"id\":\"e") + std::to_string(i) + "\",\"name\":\"Pack " + std::to_string(i) + "\",\"section\":\"UI\",\"login\":\"" + (i % 2 ? "alice" : "bob") +
                    "\",\"verified\":" + (i % 2 ? "true" : "false") + ",\"likes\":3,\"updated\":\"2026-12-21T10:00:00Z\",\"created\":\"2026-11-01T10:00:00Z\",\"package\":\"store/entries/e" + std::to_string(i) + "/package.zip\",\"sha512\":\"x\"}";
                reply += "]}";
            }
            else if (path == b + "store/entries/e1/meta.json") reply = R"({"id":"e1","likes":[],"pardoned":["carl"],"comments":[{"login":"carl","time":"2026-12-22T09:00:00Z","text":"buy gold","issue":77,"likes":["dora"]},{"login":"alice","time":"2026-12-22T09:00:00Z","text":"Lovely","issue":79}]})";
            else if (path == b + "posts/index.json") reply = R"({"posts":[{"id":"zz1","tree":"News","part":"Author Projects","title":"One","time":"2026-12-20T12:00:00Z","file":"posts/zz1.md","hash":"h"},{"id":"zz2","tree":"News","part":"Author Projects","title":"Two","time":"2026-12-20T12:00:00Z","file":"posts/zz2.md","hash":"h"},{"id":"zz3","tree":"News","part":"Author Projects","title":"Three","time":"2026-12-20T12:00:00Z","file":"posts/zz3.md","hash":"h"}]})";
            else if (path == b + "posts/zz1.md") reply = "# One\nWords.\n";
            else if (path == b + "posts/zz2.md" || path == b + "posts/zz3.md") { reply = "# Long\n"; for (int i = 0; i < 200; ++i) reply += "Paragraph " + std::to_string(i) + ", far below the window.\n\n"; }
            else if (offline && path == "/repos/S/store/issues" && method == "POST") { status = 503; reply = "{}"; }
            else if (path == b + "store/files/one.bin") reply = pic;
            else if (path == "/login/device/code") reply = R"({"device_code":"d","user_code":"X","verification_uri":"https://github.com/login/device","interval":1})";
            else if (path == "/login/oauth/access_token") reply = R"({"access_token":"t"})";
            else if (path == "/user") reply = R"({"login":"bob"})";
            else if (path == "/repos/S/store/issues" && method == "POST") { Json j; Json::Parse(body, j); sent += j.Get("body").Str(); status = 201; reply = R"({"number":9})"; }
            else if (path == b + "store/users/bob.json")
                reply = R"({"login":"bob","profile":{"name":"Bob","note":"Bars"},"progress":{"uis":1,"widgets":5,"widget_ups":31,"widget_downs":4,"ups":64,"days":7,"member":41,"news":12,"comments":9,"comment_ups":9,"comment_downs":1,"reports":1,"points":22,"clean":true},"inbox":[{"id":5,"kind":"feature request","from":"dora","to":"bob","entry":"e2","name":"Pack 2","text":"Add a stance bar","time":"2026-12-22T10:00:00Z"}],"sent":[],"mentions":[]})";
            else { status = 404; reply = "{}"; }
        });
        store::Config cfg;
        cfg.repo = "S/store"; cfg.branch = "main"; cfg.clientId = "c";
        const std::string base = cfg.rawBase = cfg.apiBase = cfg.webBase = "http://127.0.0.1:" + std::to_string(srv.Port());
        store::SetConfigForTest(&cfg);
        StorePanel& sp = Store();
        auto wait = [&] {
            const ULONGLONG until = GetTickCount64() + 8000;
            Draw(sp);
            while (store::pages::Busy() && GetTickCount64() < until) { Sleep(5); store::pages::Pump(); }
            Draw(sp);
        };
        // one file through the background script, and nothing that isn't a plain address
        std::string data, err;
        int calls = 0;
        const bool got = store::GetFile(base + "/S/store/main/store/files/one.bin", 2000, 1 << 20, data, err, [&](const net::Progress&) { ++calls; }) && data == pic && calls > 0 && store::LastWay() == "script";
        std::string e2, e3, e4;
        const bool gone = !store::GetFile(base + "/S/store/main/store/files/none.bin", 0, 1 << 20, data, e2) && e2.find("doesn't have") != std::string::npos;
        const bool big = !store::GetFile(base + "/S/store/main/store/files/one.bin", 0, 100, data, e3) && e3.find("larger") != std::string::npos;
        const bool plain = !store::GetFile("https://example.com/a&calc.exe", 0, 100, data, e4) && !store::PlainUrl("https://x.y/%25PATH%25") && !store::PlainUrl("file:///c:/x") && !store::PlainUrl("https://x.y/a\"b");
        int left = 0;
        std::error_code ec;
        for (auto& f : std::filesystem::directory_iterator(paths::Support(L"Downloads"), ec)) left += f.path().extension() == L".part";
        Check(got && gone && big && plain && left == 0, "Store: a download is a background script that fetches one file; a missing, too large or odd address is refused and nothing is left behind",
              "way=" + store::LastWay() + " " + err + "; " + e2 + "; " + e3 + "; left " + std::to_string(left));

        sp.index_.clear();
        sp.trail_.clear(); sp.at_ = -1;
        ShowWindow(sp.hwnd(), SW_SHOW);
        sp.Open(S.win->hwnd());
        wait(); wait();
        store::DeviceCode dc;
        std::string who;
        store::StartLogin(dc, err);
        store::PollLogin(dc, who, err);
        sp.LoadAccount();
        sp.section_ = "All"; sp.sort_ = "A-Z"; sp.search_.clear();
        sp.Go(StorePanel::Page::Generated);
        wait();

        // back and forward with the mouse's side buttons, to the same place on the page
        const Vec2 mid{ sp.Client().W() / 2, sp.Client().H() / 2 };
        auto side = [&](int button) { Mouse(sp, WM_XBUTTONDOWN, mid, MAKEWPARAM(0, button)); Mouse(sp, WM_XBUTTONUP, mid, MAKEWPARAM(0, button)); wait(); Draw(sp); };
        sp.Scroll(500);
        Draw(sp);
        const double down = sp.Here().scroll;
        sp.OpenEntry("e1"); wait();
        sp.OpenUser("alice"); wait();
        sp.Go(StorePanel::Page::Home); sp.tree_ = "News"; sp.part_ = "Author Projects"; sp.ClosePost(); wait();
        sp.OpenPost("zz1"); wait();
        std::string walk;
        auto at = [&](bool ok, const char* what) { if (!ok) walk += std::string(what) + "; "; };
        side(XBUTTON1); at(sp.Current() == StorePanel::Page::Home && sp.postId_.empty(), "post list");
        while (sp.Current() == StorePanel::Page::Home && sp.at_ > 0) side(XBUTTON1);
        at(sp.Current() == StorePanel::Page::User && sp.user_ == "alice", "user");
        side(XBUTTON1); at(sp.Current() == StorePanel::Page::Entry && sp.entryId_ == "e1" && sp.comments_.size() == 2, "entry");
        side(XBUTTON1); at(sp.Current() == StorePanel::Page::Generated && down > 400 && std::fabs(sp.Here().scroll - down) < 1, "list where it was left");
        side(XBUTTON2); at(sp.Current() == StorePanel::Page::Entry, "forward");
        side(XBUTTON2); at(sp.Current() == StorePanel::Page::User, "forward again");
        side(XBUTTON1); sp.Go(StorePanel::Page::MyStuff); Draw(sp);
        at(!sp.Step(1), "somewhere new ends the way ahead");
        Check(walk.empty(), "Store: Mouse Button 4 and 5 go back and forward through pages, entries, users and posts, to where each was left", walk + "scroll " + std::to_string(down) + " / " + std::to_string(sp.Here().scroll));

        // the wheel button on a long page: click, move, it runs; a click ends it; held and dragged, letting go ends it
        sp.Go(StorePanel::Page::Generated); Draw(sp);
        Mouse(sp, WM_MBUTTONDOWN, mid, MK_MBUTTON);
        Mouse(sp, WM_MBUTTONUP, mid);
        const bool on = sp.wheel_.On();
        Mouse(sp, WM_MOUSEMOVE, { mid.x, mid.y + 120 });
        for (int i = 0; i < 6; ++i) { Sleep(20); SendMessageW(sp.hwnd(), WM_TIMER, 0xA5C, 0); }
        const double ran = sp.Here().scroll;
        Draw(sp);
        Shot("store_wheel_button", sp.hwnd());
        Mouse(sp, WM_MOUSEMOVE, { mid.x, mid.y - 200 });
        for (int i = 0; i < 6; ++i) { Sleep(20); SendMessageW(sp.hwnd(), WM_TIMER, 0xA5C, 0); }
        const double back = sp.Here().scroll;
        const auto page = sp.Current();
        Mouse(sp, WM_LBUTTONDOWN, mid, MK_LBUTTON);
        Mouse(sp, WM_LBUTTONUP, mid);
        const bool off = !sp.wheel_.On() && sp.Current() == page;   // the click only ends it
        Mouse(sp, WM_MBUTTONDOWN, mid, MK_MBUTTON);
        Mouse(sp, WM_MOUSEMOVE, { mid.x, mid.y + 60 }, MK_MBUTTON);
        Mouse(sp, WM_MBUTTONUP, { mid.x, mid.y + 60 });
        const bool held = !sp.wheel_.On();
        Check(on && ran > 30 && back < ran && off && held, "Store: the wheel button scrolls every page: faster the further the mouse is from the ring, ended by a click or by letting go",
              "on " + std::to_string(on) + " ran " + std::to_string(ran) + " back " + std::to_string(back) + " off " + std::to_string(off) + " held " + std::to_string(held));

        // every star off with one button
        sp.Go(StorePanel::Page::Home); sp.tree_ = "News"; sp.part_ = "Designer"; sp.ClosePost();
        wait();
        const int before = sp.Stars();
        Shot("store_stars_before", sp.hwnd());
        const bool pressed = Press(sp, "btn:Clear all stars");
        Draw(sp);
        const Hit* again = Find(sp, "btn:Clear all stars");
        Shot("store_stars_after", sp.hwnd());
        Check(before >= (int)sp.posts_.size() && pressed && sp.Stars() == 0 && again && !again->enabled && !store::pages::AnyNew(sp.posts_, "Change Log") && StorePanel::Seen("inbox") == 1,
              "Store: Clear all stars on Home takes every red star off, the account's too", std::to_string(before) + " before, " + std::to_string(sp.Stars()) + " after");

        // the badge beside names, its page, the Inbox's buttons and what they send
        sp.Go(StorePanel::Page::Account); sp.accountTab_ = "Verified Badge";
        wait();
        const bool nothingToAsk = !Find(sp, "btn:Ask for") && sp.me_.Get("progress").Get("points").AsInt() == 22;
        Shot("store_badge", sp.hwnd());
        sp.accountTab_ = "Inbox";
        wait();
        Shot("store_inbox_buttons", sp.hwnd());
        dialogs::g_testTexts = { L"There is no stance bar" };
        const bool cant = Press(sp, "btn:The Designer can't do this yet");
        const bool warned = dialogs::g_testLastPrompt.find(L"anyone can fetch it and read it") != std::wstring::npos;
        wait();
        dialogs::g_testTexts = { L"On its way" };
        const bool answer = Press(sp, "btn:Answer");
        wait();
        sp.OpenEntry("e1"); wait();
        const bool voted = Press(sp, "btn:\u25BD  Downvote") && Press(sp, "up:77") && sp.dislikedBy_.size() == 1 && sp.comments_[0].up.size() == 2;
        wait();
        const bool turned = Press(sp, "like") && sp.dislikedBy_.empty() && sp.likedBy_.size() == 1;
        wait();
        Shot("store_entry_people", sp.hwnd());
        // a right that was taken: said at once, nothing is sent
        Json less = Json::Object(), none = Json::Object(), what = Json::Array();
        what.Push("comments"); none.Set("what", what); less.Set("bob", none);
        const Json before2 = sp.bans_;
        sp.bans_.Set("restricted", less);
        const size_t boxed = store::Outbox().size();
        sp.AddComment(L"hello");
        const bool barred = sp.status_.find("Comments is restricted") != std::string::npos && store::Outbox().size() == boxed;
        sp.bans_ = before2;
        // News counts once it is opened, however long it is and without scrolling: once for each account, right on
        // the account's page and after a restart (all of it is read from the files again), and kept while offline
        {
            std::string bad;
            auto shown = [&] {   // what the account's page says
                sp.Go(StorePanel::Page::Home);
                sp.Go(StorePanel::Page::Account); sp.accountTab_ = "Verified Badge";
                wait();
                const int counted = store::standing::FromJson(sp.me_.Get("progress")).newsAll;
                return counted + store::pages::NotCountedYet("bob", counted);
            };
            auto open = [&](const char* id) { sp.Go(StorePanel::Page::Home); sp.tree_ = "News"; sp.part_ = "Author Projects"; sp.OpenPost(id); wait(); wait(); sp.ClosePost(); };
            auto want = [&](int have, int need, const char* what) { if (have != need) bad += std::string(what) + ": " + std::to_string(have) + " not " + std::to_string(need) + "; "; };
            auto times = [&](const char* id) { int n = 0; for (size_t at = 0; (at = sent.find(id, at)) != std::string::npos; ++at) ++n; return n; };
            offline = true;
            const int start = shown();
            want(start, 13, "at first (12 the store counted, and the one opened above)");
            open("zz2");
            want(shown(), start + 1, "one opened");
            open("zz2");
            want(shown(), start + 1, "opened again");
            wait();
            int waits = 0, tries = 0;
            for (auto& o : store::Outbox()) if (o.kind == "visit" && o.state == "waiting" && o.fields.count("posts") && o.fields.at("posts").find("zz2") != std::string::npos) { ++waits; tries += o.attempts; }
            want(waits, 1, "kept while offline");
            if (!tries) bad += "never tried; ";
            want(times("zz2"), 0, "sent while offline");
            offline = false;
            {   // its time to try again has come
                std::string box;
                paths::ReadFile(boxFile, box);
                Json j;
                Json::Parse(box, j);
                Json again = Json::Array();
                for (Json x : j.Items()) { x.Set("next_try", 0); again.Push(x); }
                paths::WriteFileAtomic(boxFile, again.Dump(true));
            }
            open("zz3");
            want(shown(), start + 2, "two opened");
            wait();
            want(times("zz2"), 1, "sent after all"); want(times("zz3"), 1, "the second sent");
            sp.LoadAccount(); wait(); sp.SendWaiting(true); wait();
            want(times("zz2"), 1, "sent only once");
            store::pages::Post p;
            p.id = "zz2"; p.tree = "News";
            if (!store::pages::Opened(p, "carl") || store::pages::Opened(p, "carl") || store::pages::Opened(p, "bob")) bad += "not once for each account; ";
            Check(bad.empty(), "Store: opening a News post raises the account's count by one, once; offline it waits and is sent later", bad);
        }
        sp.OpenEntry("e1"); wait();
        dialogs::g_testTexts = { L"spam" };
        const bool flag = Press(sp, "flag:77");
        wait();
        dialogs::g_testTexts = { L"A stance bar please" };
        const bool request = Press(sp, "btn:Ask for a feature");
        wait();
        sp.OpenUser("alice"); wait();
        Shot("store_user_people", sp.hwnd());
        dialogs::g_testTexts = { L"copies" };
        const bool report = Press(sp, "btn:Report this user");
        wait();
        dialogs::g_testTexts.clear();
        std::string lacks;
        for (const char* k : { "\"dislike\"", "\"cant\"", "\"answers\": \"5\"", "\"comment\": \"77\"", "\"request\"", "\"user\": \"alice\"" }) if (sent.find(k) == std::string::npos) lacks += std::string(k) + " ";
        Check(nothingToAsk && voted && turned && barred && warned && cant && answer && flag && request && report && lacks.empty() && sp.Verified("alice") && !sp.Verified("bob"),
              "Store: the badge's page, the Inbox's Answer and \"The Designer can't do this yet\", and every report and request button send what they say; each says first that it is public",
              std::string(nothingToAsk ? "" : "badge page; ") + (voted ? "" : "votes; ") + (turned ? "" : "turned vote; ") + (barred ? "" : "barred: " + sp.status_ + "; ") + (warned ? "" : "no warning; ") + (cant ? "" : "can't; ") + (answer ? "" : "answer; ") + (flag ? "" : "flag; ") + (request ? "" : "request; ") +
              (report ? "" : "report; ") + "not sent: " + lacks);

        store::SignOut();
        for (auto& f : { readFile, seenFile, tokenFile, boxFile }) { DeleteFileW(f.c_str()); if (was.count(f)) paths::WriteFileAtomic(f, was[f]); }
        sp.index_.clear(); sp.verified_.clear(); sp.me_ = Json::Object(); sp.badges_ = Json::Object();
        sp.posts_ = store::pages::ShippedPosts();
        sp.trail_.clear(); sp.at_ = -1;
        sp.accountTab_ = "About"; sp.sort_ = "Recent";
        sp.Go(StorePanel::Page::Generated);
        ShowWindow(sp.hwnd(), SW_HIDE);
        store::SetConfigForTest(nullptr);
        srv.Stop();
    });
}

} // namespace fz::selftest::kit
