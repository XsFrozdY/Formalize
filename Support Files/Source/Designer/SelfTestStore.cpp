// Self-test steps (--selftest) for the store (Part 6, 1.12): the network layer against a local
// test server; the store's package metadata, safe text, outbox and the GitHub bridge follow.
#include "SelfTestKit.h"
#include "Data/UploadRules.h"
#include "App.h"
#include "Core/Clock.h"
#include "Core/Net.h"
#include "Core/Paths.h"
#include "Store/Meta.h"
#include "Store/Package.h"
#include "Store/Client.h"
#include "Store/Signing.h"
#include "Upload/manifest.h"
#include "Store/Pages.h"
#include "Ui/StorePanel.h"
#include "Ui/MainWindow.h"
#include "Store/Batch.h"
#include "Core/Installed.h"
#include "Core/Report.h"
#include "Export/Export.h"
#include "Store/Protocol.h"
#include "Upload/sha512.h"
#include "Upload/identity.h"
#include "Core/Json.h"
#include <filesystem>
#include "Store/SafeText.h"
#include "Render/Gfx.h"
#include "Render/ImageOut.h"
#include "Ui/Dialogs.h"
#include "Ui/Presets.h"
#include "Upload/LocalScan.h"
#include "Upload/validate.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <atomic>

namespace fz::selftest::kit {

TestKey::TestKey() {
    FZ_TRACE();
    upload::SigningKey k;
    std::string err;
    upload::GenerateSigningKey(k, err);
    secret = upload::SigningKeyJson(k);
    publicHex = upload::Hex(k.publicKey);
    const std::wstring file = paths::Support(L"Data\\store_sign.pub");
    had = paths::ReadFile(file, before);
    paths::WriteFileAtomic(file, publicHex + "\n");
    SetEnvironmentVariableW(L"FZ_STORE_SIGN_KEY", Widen(secret).c_str());
}

TestKey::~TestKey() {
    FZ_TRACE();
    const std::wstring file = paths::Support(L"Data\\store_sign.pub");
    if (had) paths::WriteFileAtomic(file, before); else DeleteFileW(file.c_str());
    SetEnvironmentVariableW(L"FZ_STORE_SIGN_KEY", nullptr);
}

std::string TestKey::Signature(const std::string& entry, const std::string& sha) const {
    FZ_TRACE();
    upload::SigningKey k;
    std::string err;
    upload::ParseSigningKey(secret, k, err);
    return "{\"format\":\"formalize-store-signature-1\",\"key\":\"" + publicHex + "\",\"package\":\"" + store::sign::SignHex(k.seed, k.publicKey, store::sign::EntryMessage(entry, sha)) + "\"}";
}

void AddStoreSteps() {
    FZ_TRACE();
    auto& st = S.steps;

    // These steps upload the sample UI to test the store itself (signatures, plugins, the client);
    // Addition.md's lists are tested on their own (SelfTestAddition.cpp), so here they're off.
    st.push_back([] {
        static Json relaxed;
        relaxed = rules::Rules();
        relaxed.Set("ui", Json::Object());
        relaxed.Set("widgets", Json::Array());
        rules::SetRulesForTest(&relaxed);
    });

    // The network layer: download with progress, "too many requests" retried after its wait,
    // a body sent, cancel, a reply that's too big, a bad address.
    st.push_back([] {
        std::atomic<int> busy{ 0 };
        net::TestServer srv([&](const std::string& method, const std::string& path, const std::string& body, int& status, std::string& reply,
                                std::vector<std::pair<std::string, std::string>>& headers) {
            if (path == "/file") { status = 200; reply.assign(200000, 'x'); }
            else if (path == "/busy") {
                if (busy++ < 2) { status = 429; headers.push_back({ "Retry-After", "0" }); reply = "slow down"; }
                else { status = 200; reply = "ok"; }
            }
            else if (path == "/echo" && method == "POST") { status = 201; reply = "got:" + body; }
            else if (path == "/big") { status = 200; reply.assign(3000, 'y'); }
            else { status = 404; reply = "no"; }
        });
        const std::string base = "http://127.0.0.1:" + std::to_string(srv.Port());
        int calls = 0;
        net::Progress last;
        net::Response file = net::Get(base + "/file", nullptr, [&](const net::Progress& p) { ++calls; last = p; });
        bool fileOk = file.Ok() && file.body.size() == 200000 && calls > 0 && last.done == 200000 && last.Percent() == 100;

        net::Request rb;
        rb.url = base + "/busy";
        rb.firstWaitMs = 10;
        net::Response busyR = net::Send(rb);
        bool retried = busyR.Ok() && busyR.body == "ok" && busyR.attempts == 3;

        net::Request post;
        post.method = "POST";
        post.url = base + "/echo";
        post.body = "hello";
        post.headers.push_back({ "Content-Type", "text/plain" });
        post.headers.push_back({ "X-Bad", "a\r\nInjected: yes" });   // dropped, never sent
        net::Response echo = net::Send(post);
        bool posted = echo.status == 201 && echo.body == "got:hello";

        std::atomic<bool> cancel{ true };
        net::Response cancelled = net::Get(base + "/file", &cancel);

        net::Request big;
        big.url = base + "/big";
        big.maxBytes = 1000;
        net::Response tooBig = net::Send(big);

        net::Response missing = net::Get(base + "/nothing");
        net::Response bad = net::Get("ftp://example.com/x");
        srv.Stop();
        Check(fileOk && retried && posted && cancelled.error == "cancelled" && tooBig.error == "the reply is too big" &&
              missing.status == 404 && !missing.Ok() && bad.error.rfind("not a web address", 0) == 0,
              "Store: the network layer downloads with progress, retries 429, sends, cancels and refuses",
              (fileOk ? "" : "download; ") + std::string(retried ? "" : "retry (" + std::to_string(busyR.attempts) + "); ") + (posted ? "" : "post; ") +
              "cancel=" + cancelled.error + " big=" + tooBig.error + " 404=" + std::to_string(missing.status) + " bad=" + bad.error);
    });

    // Package metadata: Share writes Section, Version, Created/Updated, AuthorId and Contains;
    // sharing again keeps Created and raises Version; the store accepts the package.
    st.push_back([] {
        std::vector<std::pair<Node*, std::string>> packs;
        for (auto& r : app().doc.roots) if (r->level == Level::UI) { packs.push_back({ r.get(), r->Prop("pack") }); r->PutProp("pack", "ui"); }
        dialogs::g_testNoOpen = true;
        const std::wstring dir = paths::Join(paths::Support(L"Shared"), L"Self Test Meta");
        DeleteFileW(paths::Join(dir, L"info.txt").c_str());
        dialogs::g_testTexts = { L"Self Test Meta", L"Tester", L"first" };
        bool one = presets::Share(S.win->hwnd());
        std::string first;
        paths::ReadFile(paths::Join(dir, L"info.txt"), first);
        Sleep(1100);
        dialogs::g_testTexts = { L"Self Test Meta", L"Tester", L"second" };
        bool two = presets::Share(S.win->hwnd());
        std::string second;
        paths::ReadFile(paths::Join(dir, L"info.txt"), second);
        dialogs::g_testNoOpen = false;
        for (auto& p : packs) p.first->PutProp("pack", p.second);
        store::Meta a = store::FromInfo(first), b = store::FromInfo(second);
        const size_t parts = store::PartsOf(app().doc).size();
        bool meta = a.version == 1 && b.version == 2 && a.created == b.created && b.updated != a.created && b.description == "second" &&
                    a.authorId.size() >= 8 && a.authorId == b.authorId && b.contains.size() == parts && parts > 0 &&
                    std::find(store::Sections().begin(), store::Sections().end(), b.section) != store::Sections().end();
        const upload::Policy* pol = upload::LocalPolicy();
        upload::ValidationResult v;
        if (pol) v = upload::ValidateUpload(store::ZipPackage(dir), *pol);
        Check(one && two && meta && pol && v.Accepted(), "Store: package metadata (section, version, dates, author ID, parts) and the store accepts it",
              "v" + std::to_string(a.version) + "->" + std::to_string(b.version) + " section=" + b.section + " parts=" + std::to_string(b.contains.size()) + "/" +
              std::to_string(parts) + " id=" + b.authorId + (pol && !v.Accepted() && !v.report.Findings().empty() ? " refused: " + v.report.Findings()[0].code + " " + v.report.Findings()[0].detail : ""));
    });

    // The safe text renderer: formatting parses; HTML, scripts, WoW escapes and hidden characters
    // stay inert text; only GitHub https links are clickable; it draws (screenshot 16_safe_text.png).
    st.push_back([] {
        namespace st8 = store::safetext;
        const std::string post =
            "# News\n## Designer 1.2\nSome **bold** words and a [link](https://github.com/XsFrozdY/Formalize).\n"
            "- first\n* second\n3. third\n---\n"
            "<script>alert(1)</script> <img src=x onerror=y> |cffff0000red|r |Hitem:1|h[x]|h\n"
            "[bad](javascript:alert(1)) [http](http://github.com/x) [evil](https://github.com.evil.io/x) [at](https://github.com@evil.io/)\n"
            "hidden\xE2\x80\xAE" "reversed\xE2\x80\x8B" "zero\x07" "bell";
        auto blocks = st8::Parse(post);
        std::wstring plain = st8::PlainText(blocks);
        int links = 0;
        for (auto& b : blocks) for (auto& sp : b.spans) if (!sp.link.empty()) ++links;
        bool kinds = blocks.size() >= 7 && blocks[0].kind == st8::Kind::H1 && blocks[1].kind == st8::Kind::H2 && blocks[3].kind == st8::Kind::Bullet &&
                     blocks[4].kind == st8::Kind::Bullet && blocks[5].kind == st8::Kind::Numbered && blocks[5].number == 3 && blocks[6].kind == st8::Kind::Rule;
        bool bold = blocks.size() > 2 && blocks[2].spans.size() >= 3 && blocks[2].spans[1].bold && blocks[2].spans[1].text == L"bold";
        bool inert = plain.find(L"<script>alert(1)</script>") != std::wstring::npos && plain.find(L"|cffff0000red|r") != std::wstring::npos &&
                     plain.find(L"hiddenreversedzerobell") != std::wstring::npos && plain.find(L"bad (javascript:alert(1))") != std::wstring::npos;
        bool onlyGithub = links == 1 && st8::AllowedLink("https://xsfrozdy.github.io/store/index.json") && !st8::AllowedLink("https://github.com.evil.io/") &&
                          !st8::AllowedLink("https://github.com@evil.io/") && !st8::AllowedLink("http://github.com/") && !st8::AllowedLink("https://github.com:444/");
        std::string huge(200000, 'a');
        bool capped = st8::PlainText(st8::Parse(huge)).size() <= 65536 + 2;
        std::vector<st8::LinkHit> hits;
        double h = 0;
        const std::wstring png = paths::Join(S.folder, L"16_safe_text.png");
        bool drawn = imageout::SavePng(png, 420, 360, [&](ID2D1RenderTarget* rt) {
            Gfx g(rt);
            g.Clear(Color{ 0.1f, 0.1f, 0.12f, 1 });
            h = st8::Draw(&g, blocks, 12, 12, 396, Color{ 0.92f, 0.92f, 0.95f, 1 }, Color{ 0.4f, 0.7f, 1, 1 }, &hits);
        });
        dialogs::g_testNoOpen = true;
        dialogs::g_testConfirm = 1;
        bool opens = !hits.empty() && st8::OpenLink(nullptr, hits[0].url) && dialogs::g_testLastQuestion.find(L"https://github.com/XsFrozdY/Formalize") != std::wstring::npos;
        bool refuses = !st8::OpenLink(nullptr, "javascript:alert(1)");
        dialogs::g_testConfirm = -1;
        dialogs::g_testNoOpen = false;
        Check(kinds && bold && inert && onlyGithub && capped && drawn && h > 100 && opens && refuses,
              "Store: safe text shows formatting, keeps code and escapes inert, links only to GitHub after asking",
              std::string(kinds ? "" : "kinds; ") + (bold ? "" : "bold; ") + (inert ? "" : "inert: " + Narrow(plain).substr(0, 300) + "; ") +
              (onlyGithub ? "" : "links=" + std::to_string(links) + "; ") + (capped ? "" : "cap; ") + (drawn ? "" : "draw; ") + "h=" + std::to_string((int)h) +
              (opens ? "" : " open; ") + (refuses ? "" : " refuse"));
    });

    // The store's gate (what GitHub Actions runs): uploads, replays, own parts, updates, likes,
    // comments, reports, linked bans, a known-malicious file (no appeal), deletes, temporary bans.
    st.push_back([] {
        namespace fsys = std::filesystem;
        const std::wstring root = paths::Join(S.folder, L"StoreGate");
        std::error_code ec;
        fsys::remove_all(root, ec);
        const std::string storeDir = Narrow(paths::Join(root, L"store")), adminDir = Narrow(paths::Join(root, L"admin"));
        fsys::create_directories(fsys::u8path(adminDir), ec);
        const upload::Policy* pol = upload::LocalPolicy();
        if (!pol) { Check(false, "Store: the gate (no policy)"); return; }
        auto ident = [&](const wchar_t* who) {
            upload::InstallIdentity id;
            std::string e;
            upload::LoadOrCreateIdentity(Narrow(paths::Join(root, std::wstring(L"id_") + who)), id, e);
            return id;
        };
        upload::InstallIdentity A = ident(L"alice"), B = ident(L"bob"), C = ident(L"carol"), E = ident(L"eve"), F = ident(L"frank");
        upload::Bytes pkg = store::ZipPackage(paths::Support(L"Presets\\Store\\Slant Static"));
        // the same package with one Widget changed (same IDs)
        upload::Bytes changed;
        {
            std::string d;
            paths::ReadFile(paths::Join(paths::Support(L"Presets\\Store\\Slant Static"), L"design.fpf"), d);
            Json j;
            Document doc;
            std::string err;
            Json::Parse(d, j);
            doc.FromJson(j, err);
            bool done = false;
            doc.Walk([&](Node* n) { if (!done && n->level == Level::Widget) { n->name += " (mine now)"; done = true; } });
            const std::wstring tmp = paths::Join(root, L"changed");
            paths::EnsureDir(tmp);
            paths::WriteFileAtomic(paths::Join(tmp, L"design.fpf"), doc.ToJson().Dump());
            std::string b;
            for (const wchar_t* f : { L"thumbnail.png", L"info.txt" }) {
                paths::ReadFile(paths::Join(paths::Support(L"Presets\\Store\\Slant Static"), f), b);
                paths::WriteFileAtomic(paths::Join(tmp, f), b);
            }
            changed = store::ZipPackage(tmp);
        }
        int n = 0;
        std::vector<store::Issue> batch;
        auto issue = [&](const upload::InstallIdentity& who, const std::string& login, const std::string& kind, std::map<std::string, std::string> fields,
                         const upload::Bytes* package = nullptr, const std::string& gistOwner = "") {
            store::Action a;
            a.kind = kind;
            a.fields = fields;
            if (package) { a.fields["sha512"] = upload::Sha512Hex(*package); a.fields["bytes"] = std::to_string(package->size()); a.fields["gist"] = "g" + std::to_string(n); }
            std::string e;
            store::Sign(who, a, e);
            store::Issue is;
            is.number = ++n;
            is.login = login;
            is.body = store::IssueBody(a);
            is.gistOwner = gistOwner.empty() ? login : gistOwner;
            if (package) is.packageBase64 = store::Base64(*package);
            return is;
        };
        auto run = [&](std::vector<store::Issue> list) { return store::RunBatch(list, storeDir, adminDir, *pol, TestNow()).outcomes; };
        // the clock of the batch is fixed; requests signed now must be "fresh" against it
        auto label = [](const std::vector<store::Outcome>& o, size_t i) { return i < o.size() ? o[i].label + ": " + o[i].comment : std::string("missing"); };
        std::string trail;
        bool ok = true;
        auto expect = [&](const std::vector<store::Outcome>& o, size_t i, const char* lab, const char* text, const char* what) {
            bool good = i < o.size() && o[i].label == lab && o[i].comment.find(text) != std::string::npos;
            if (!good) { ok = false; trail += std::string(what) + " -> " + label(o, i) + "; "; }
        };
        store::Issue up = issue(A, "alice", "upload", { { "name", "Slant Static" } }, &pkg);
        auto o1 = run({ up, up });
        expect(o1, 0, "accepted", "Accepted as entry e1", "upload");
        expect(o1, 1, "rejected", "already used", "replay");
        auto o2 = run({ issue(B, "bob", "upload", { { "name", "Copy" } }, &pkg), issue(B, "bob", "upload", { { "name", "Edit" } }, &changed),
                        issue(B, "bob", "update", { { "entry", "e1" } }, &changed), issue(A, "alice", "update", { { "entry", "e1" } }, &changed),
                        issue(B, "bob", "like", { { "entry", "e1" } }), issue(B, "bob", "comment", { { "entry", "e1" }, { "text", "Nice!\nReally." } }),
                        issue(B, "bob", "report", { { "entry", "e1" }, { "reason", "it's too good" } }), issue(B, "bob", "delete", { { "entry", "e1" } }),
                        issue(B, "bob", "upload", { { "name", "Gist" } }, &pkg, "alice") });
        expect(o2, 0, "rejected", "a UI you upload must be your own", "copy of another's UI");
        expect(o2, 1, "rejected", "was changed", "changed part of another's");
        expect(o2, 2, "rejected", "only the uploader can update", "update by another");
        expect(o2, 3, "accepted", "version 2", "update by owner");
        expect(o2, 4, "accepted", "Liked", "like");
        expect(o2, 5, "accepted", "Comment added", "comment");
        expect(o2, 6, "accepted", "Reported", "report");
        expect(o2, 7, "rejected", "only the uploader can delete", "delete by another");
        expect(o2, 8, "rejected", "gist of your own", "someone else's gist");
        auto o2b = run({ issue(B, "bob", "like", { { "entry", "e1,e999" } }) });
        expect(o2b, 0, "accepted", "1 like(s) changed", "bundled likes");
        // the account pages' files: About, Inbox/Sent (bug reports), Mentions, likes and comments given
        auto o2c0 = run({ issue(B, "bob", "like", { { "entry", "e1" } }) });
        auto o2c = run({ issue(B, "bob", "report", { { "entry", "e1" }, { "type", "bug" }, { "reason", "the cast bar is missing" }, { "element", "Slant Static > Cast Bar" },
                                                     { "element_id", "k3Hq9ZpA" }, { "attached", "[1] Error in Paint at 10:00, 22 Dec 2026   (1-M8h54H5k)\nLines: Paint 40" } }),
                         issue(B, "bob", "comment", { { "entry", "e1" }, { "text", "Thanks @alice and @nobody-x!" } }),
                         issue(A, "alice", "profile", { { "name", "Al" }, { "age", "35" }, { "country", "USA" }, { "languages", "English" }, { "note", "Hi\x01" } }) });
        expect(o2c0, 0, "accepted", "Liked", "like again");
        expect(o2c, 0, "accepted", "Sent to the uploader", "bug report");
        expect(o2c, 1, "accepted", "Comment added", "comment with mentions");
        expect(o2c, 2, "accepted", "About page", "profile");
        auto userFile = [&](const wchar_t* login) {
            std::string t;
            paths::ReadFile(paths::Join(root, std::wstring(L"store\\users\\") + login + L".json"), t);
            Json j;
            Json::Parse(t, j);
            return j;
        };
        Json ua = userFile(L"alice"), ub = userFile(L"bob"), un = userFile(L"nobody-x");
        const Json& bugMsg = ua.Get("inbox")[0];
        const std::string formatted = report::StoreFormat("Bug report", bugMsg.Get("name").Str(), bugMsg.Get("entry").Str(), bugMsg.Get("from").Str(),
                                                          bugMsg.Get("time").Str(), bugMsg.Get("text").Str(), bugMsg.Get("element").Str(),
                                                          bugMsg.Get("element_id").Str(), bugMsg.Get("attached").Str());
        // (the time is the batch's: now)
        const std::string when = report::StoreFormat("Bug report", "x", "e", "b", bugMsg.Get("time").Str(), "", "", "", "");
        const size_t at0 = when.find(" at "), at1 = when.find("   (");
        const std::string stamp = at0 != std::string::npos && at1 != std::string::npos ? when.substr(at0 + 4, at1 - at0 - 4) : "?";
        const bool sameFormat = formatted.rfind("[4] Bug report on Slant Static from bob at " + stamp + "   (4-e1)\nthe cast bar is missing\n"
                                                "Design element: Slant Static > Cast Bar (k3Hq9ZpA)\nAttached report: [1] Error in Paint", 0) == 0 &&
                                stamp.find(" UTC") != std::string::npos && stamp.find(":") == 2 &&
                                formatted.find("\nLines: Paint 40") != std::string::npos;
        if (!sameFormat) { ok = false; trail += "report format: " + formatted + "; "; }
        bool userFiles = ua.Get("inbox").size() == 1 && ua.Get("inbox")[0].Get("text").Str() == "the cast bar is missing" && ua.Get("mentions").size() == 1 &&
                         ua.Get("profile").Get("country").Str() == "USA" && ua.Get("profile").Get("note").Str() == "Hi " && ub.Get("sent").size() == 1 &&
                         ub.Get("likes_given").size() == 1 && ub.Get("comments_given").size() == 2 && un.Get("mentions").size() == 1;
        if (!userFiles) {
            ok = false;
            trail += "user files: inbox=" + std::to_string(ua.Get("inbox").size()) + " amentions=" + std::to_string(ua.Get("mentions").size()) + " country=" +
                     ua.Get("profile").Get("country").Str() + " note=[" + ua.Get("profile").Get("note").Str() + "] sent=" + std::to_string(ub.Get("sent").size()) +
                     " likes=" + std::to_string(ub.Get("likes_given").size()) + " comments=" + std::to_string(ub.Get("comments_given").size()) +
                     " nmentions=" + std::to_string(un.Get("mentions").size()) + "; ";
        }
        auto o2d = run({ issue(B, "bob", "view", { { "entry", "e1,e999" } }), issue(B, "bob", "view", { { "entry", "e1" } }),
                         issue(A, "alice", "download", { { "entry", "e1" } }) });
        expect(o2d, 0, "accepted", "1 view(s) counted", "view");
        expect(o2d, 1, "accepted", "0 view(s) counted", "second view by the same login");
        expect(o2d, 2, "accepted", "1 download(s) counted", "download");
        {
            std::string it;
            paths::ReadFile(paths::Join(root, L"store\\index.json"), it);
            if (it.find("\"views\": 1") == std::string::npos || it.find("\"downloads\": 1") == std::string::npos) {
                ok = false;
                std::string lines;
                for (auto& l : Split(it, '\n')) if (l.find("views") != std::string::npos || l.find("downloads") != std::string::npos || l.find("\"id\"") != std::string::npos) lines += Trim(l) + " ";
                trail += "index counts: " + lines + "; ";
            }
        }
        // a name change the Formalize Manager asked for: nothing else is accepted until it's done
        paths::WriteFileAtomic(paths::Join(root, L"store\\renames.json"), R"({"logins":{"bob":{"reason":"rude"}},"entries":{"e1":{"reason":"misleading","login":"alice"}}})");
        auto o2e = run({ issue(B, "bob", "like", { { "entry", "e1" } }), issue(B, "bob", "rename", { { "name", "<b>" } }),
                         issue(B, "bob", "rename", { { "name", "Robert" } }), issue(B, "bob", "like", { { "entry", "e1" } }),
                         issue(B, "bob", "rename", { { "entry", "e1" }, { "name", "Mine now" } }), issue(A, "alice", "rename", { { "entry", "e1" }, { "name", "Frost Frames" } }) });
        expect(o2e, 0, "rejected", "change your name first", "blocked until renamed");
        expect(o2e, 1, "rejected", "no < or >", "a bad name");
        expect(o2e, 2, "accepted", "shown as", "rename user");
        expect(o2e, 3, "accepted", "", "like after the rename");
        expect(o2e, 4, "rejected", "only the uploader can rename", "rename someone else's entry");
        expect(o2e, 5, "accepted", "now called", "rename own entry");
        {
            std::string it, rn;
            paths::ReadFile(paths::Join(root, L"store\\index.json"), it);
            paths::ReadFile(paths::Join(root, L"store\\renames.json"), rn);
            if (it.find("Frost Frames") == std::string::npos || rn.find("bob") != std::string::npos || rn.find("e1") != std::string::npos)
                { ok = false; trail += "renames: " + rn.substr(0, 200) + " | " + it.substr(0, 200) + "; "; }
        }
        // tampered request: a field changed after signing
        store::Issue bad = issue(B, "bob", "comment", { { "entry", "e1" }, { "text", "kind words" } });
        size_t at = bad.body.find("kind words");
        bad.body.replace(at, 10, "rude words");
        // a Designer registered to carol used by dave: both banned; carol is now banned too
        auto o3 = run({ bad, issue(C, "carol", "like", { { "entry", "e1" } }), issue(C, "dave", "like", { { "entry", "e1" } }),
                        issue(C, "carol", "like", { { "entry", "e1" } }) });
        expect(o3, 0, "rejected", "signature doesn't match", "tampered");
        expect(o3, 1, "accepted", "Liked", "carol likes");
        expect(o3, 2, "banned", "both are now banned", "dave uses carol's Designer");
        expect(o3, 3, "banned", "banned", "carol after the linked ban");
        // a known-malicious file: perma-ban without appeal
        std::string bans;
        paths::WriteFileAtomic(paths::Join(root, L"admin\\malicious.txt"), "# known bad\n" + upload::Sha512Hex(changed) + "\n");
        auto o4 = run({ issue(E, "eve", "upload", { { "name", "Bad" } }, &changed), issue(E, "eve", "appeal", { { "user", "eve" }, { "text", "sorry" } }),
                        issue(A, "alice", "delete", { { "entry", "e1" } }) });
        expect(o4, 0, "banned", "banned for good", "known malicious");
        expect(o4, 1, "rejected", "can't be appealed", "appeal of a perma-ban");
        expect(o4, 2, "accepted", "deleted", "owner deletes");
        {
            std::string pb;
            paths::ReadFile(paths::Join(root, L"store\\bans.json"), pb);
            Json pj;
            Json::Parse(pb, pj);
            bool pub = pj.Get("logins").Get("eve").IsObject() && !pj.Get("logins").Get("eve").Get("appeal").AsBool(true) && pb.find("reason") == std::string::npos &&
                       pj.Get("logins").Get("dave").Get("appeal").AsBool(false);
            if (!pub) { ok = false; trail += "public bans: " + pb.substr(0, 300) + "; "; }
        }
        Json idx;
        std::string idxText;
        paths::ReadFile(paths::Join(root, L"store\\index.json"), idxText);
        Json::Parse(idxText, idx);
        Json parts;
        std::string partsText;
        paths::ReadFile(paths::Join(root, L"store\\parts.json"), partsText);
        Json::Parse(partsText, parts);
        bool emptied = idx.Get("entries").IsArray() && idx.Get("entries").size() == 0 && parts.size() == 0;
        // a temporary ban that has ended lets frank upload (after delete, the UI is free again)
        paths::ReadFile(paths::Join(root, L"admin\\bans.json"), bans);
        Json bj;
        Json::Parse(bans, bj);
        for (auto& kv : bj.Members()) if (kv.first == "logins") {
            Json fb = Json::Object();
            fb.Set("reason", "test"); fb.Set("until", "2026-01-01T00:00:00Z"); fb.Set("appeal", false);
            kv.second.Set("frank", fb);
        }
        paths::WriteFileAtomic(paths::Join(root, L"admin\\bans.json"), bj.Dump(true));
        auto o5 = run({ issue(F, "frank", "upload", { { "name", "Slant Static" } }, &pkg) });
        expect(o5, 0, "accepted", "Accepted as entry e", "after a temporary ban ended");
        std::string idx2;
        paths::ReadFile(paths::Join(root, L"store\\index.json"), idx2);
        bool listed = idx2.find("\"login\": \"frank\"") != std::string::npos && idx2.find("\"section\": \"UI\"") != std::string::npos;
        std::string review;
        paths::ReadFile(paths::Join(root, L"admin\\review.jsonl"), review);
        bool reviewed = review.find("it's too good") != std::string::npos;
        Check(ok && emptied && listed && reviewed, "Store: the gate checks signatures, replays, own parts, owners, linked and malicious bans; files and lists entries",
              trail + (emptied ? "" : "not emptied after delete; ") + (listed ? "" : "index; ") + (reviewed ? "" : "review"));
    });

    // Upload safety (0.10 Layer 1): an addon plugin (.fapi) is scanned like Custom Code; a native
    // plugin (.fdpi) is never approved automatically: it waits in quarantine until the Store
    // Manager approves it; an exact re-upload of content taken out of the store is refused.
    st.push_back([] {
        namespace fsys = std::filesystem;
        const std::wstring root = paths::Join(S.folder, L"StoreSafety");
        std::error_code ec;
        fsys::remove_all(root, ec);
        const std::string storeDir = Narrow(paths::Join(root, L"store")), adminDir = Narrow(paths::Join(root, L"admin"));
        fsys::create_directories(fsys::u8path(adminDir), ec);
        const upload::Policy* pol = upload::LocalPolicy();
        if (!pol) { Check(false, "Store: upload safety (no policy)"); return; }
        upload::InstallIdentity A;
        std::string e;
        upload::LoadOrCreateIdentity(Narrow(paths::Join(root, L"id_alice")), A, e);
        const std::wstring blade = paths::Support(L"Presets\\Store\\Slant Static");
        auto pack = [&](const wchar_t* name, const char* extraName, const std::string& extra) {
            const std::wstring dir = paths::Join(root, name);
            paths::EnsureDir(dir);
            std::string b;
            for (const wchar_t* f : { L"design.fpf", L"thumbnail.png", L"info.txt" }) {
                paths::ReadFile(paths::Join(blade, f), b);
                paths::WriteFileAtomic(paths::Join(dir, f), b);
            }
            if (extraName) paths::WriteFileAtomic(paths::Join(dir, Widen(extraName)), extra);
            return store::ZipPackage(dir);
        };
        upload::Bytes goodPlugin = pack(L"good", "Fade.fapi", "local a = 1\nlocal function f(x) return x + a end\nreturn f(2)\n");
        upload::Bytes badPlugin = pack(L"bad", "Evil.fapi", "local f = loadstring(\"return 1\")\nreturn f()\n");
        upload::Bytes native = pack(L"native", "Fast.fdpi", std::string("MZ\x90\0\3\0\0\0", 8) + "a native plugin");
        upload::Bytes plain = pack(L"plain", nullptr, "");
        int n = 100;
        auto issue = [&](const upload::Bytes& package, const char* name) {
            store::Action a;
            a.kind = "upload";
            a.fields["name"] = name;
            a.fields["sha512"] = upload::Sha512Hex(package);
            a.fields["bytes"] = std::to_string(package.size());
            a.fields["gist"] = "g" + std::to_string(n);
            std::string err;
            store::Sign(A, a, err);
            store::Issue is;
            is.number = ++n;
            is.login = "alice";
            is.body = store::IssueBody(a);
            is.gistOwner = "alice";
            is.packageBase64 = store::Base64(package);
            return is;
        };
        const std::string now = TestNow();
        auto o = store::RunBatch({ issue(goodPlugin, "Good"), issue(badPlugin, "Bad"), issue(native, "Native") }, storeDir, adminDir, *pol, now).outcomes;
        std::string trail;
        auto at = [&](size_t i) { return i < o.size() ? o[i].label + ": " + o[i].comment : std::string("missing"); };
        const bool goodIn = o.size() == 3 && o[0].accepted;
        const bool badOut = o.size() == 3 && !o[1].accepted && o[1].comment.find("loadstring") != std::string::npos;
        const bool nativeHeld = o.size() == 3 && !o[2].accepted && o[2].comment.find("never approved automatically") != std::string::npos &&
                                fsys::exists(fsys::u8path(adminDir) / "quarantine" / "103.json");
        if (!goodIn) trail += "good plugin -> " + at(0) + "; ";
        if (!badOut) trail += "bad plugin -> " + at(1).substr(0, 300) + "; ";
        if (!nativeHeld) trail += "native -> " + at(2) + "; ";
        // the bad plugin's pulled upload can't be approved; the native one can
        std::string msg1, msg2;
        const bool refusesOther = !store::ApproveQuarantined(102, storeDir, adminDir, *pol, now, msg1);
        const bool approved = store::ApproveQuarantined(103, storeDir, adminDir, *pol, TestNow(7 * 86400 - 60), msg2);
        if (!refusesOther) trail += "approved a Lua upload: " + msg1 + "; ";
        if (!approved) trail += "approve: " + msg2 + "; ";
        bool nativeFiled = false;
        for (auto& d : fsys::directory_iterator(fsys::u8path(storeDir) / "entries", ec)) {
            std::string z;
            paths::ReadFile((d.path() / "package.zip").wstring(), z);
            if (z.find("Fast.fdpi") != std::string::npos && z.find("a native plugin") != std::string::npos) nativeFiled = true;
        }
        if (!nativeFiled) trail += "native not filed; ";
        const bool unqueued = !fsys::exists(fsys::u8path(adminDir) / "quarantine" / "103.json");
        // removed content: the Formalize Manager lists its hash; the same bytes come back and are refused
        paths::WriteFileAtomic(Widen(adminDir) + L"\\removed.txt", "# taken out\n" + upload::Sha512Hex(plain) + "\n");
        auto o2 = store::RunBatch({ issue(plain, "Again") }, storeDir, adminDir, *pol, now).outcomes;
        const bool reupload = o2.size() == 1 && !o2[0].accepted && o2[0].comment.find("taken out of the store") != std::string::npos;
        if (!reupload) trail += "re-upload -> " + (o2.empty() ? std::string("missing") : o2[0].comment) + "; ";
        Check(goodIn && badOut && nativeHeld && refusesOther && approved && nativeFiled && unqueued && reupload,
              "Store: plugins are scanned like Custom Code; native plugins wait in quarantine for approval; removed content can't come back", trail);
    });

    // The Designer's store client against a fake GitHub: signing in (device flow; only the login
    // is kept, protected), the outbox (waits on "too many requests", survives as a file), an upload
    // (gist + signed issue) that the store gate accepts, the place in line, the answer, browsing
    // the index and a checked download (a package that doesn't match the index is refused).
    st.push_back([] {
        const upload::Policy* pol = upload::LocalPolicy();
        upload::Bytes pkg = store::ZipPackage(paths::Support(L"Presets\\Store\\Slant Static"));
        std::string gistContent, issueBody, outboxBefore;
        paths::ReadFile(paths::Support(L"Outbox\\outbox.json"), outboxBefore);
        DeleteFileW(paths::Support(L"Outbox\\outbox.json").c_str());
        int polls = 0, gistCalls = 0;
        std::string pkgSha = upload::Sha512Hex(pkg);
        const TestKey key;
        net::TestServer gh([&](const std::string& method, const std::string& path, const std::string& body, int& status, std::string& reply,
                               std::vector<std::pair<std::string, std::string>>& headers) {
            status = 200;
            if (path == "/login/device/code") reply = R"({"device_code":"dev1","user_code":"ABCD-1234","verification_uri":"https://github.com/login/device","interval":1,"expires_in":900})";
            else if (path == "/login/oauth/access_token") reply = polls++ == 0 ? R"({"error":"authorization_pending"})" : R"({"access_token":"tok123","token_type":"bearer"})";
            else if (path == "/user") reply = R"({"login":"tester","email":"secret@example.com","id":5})";
            else if (path == "/gists" && method == "POST") {
                if (gistCalls++ == 0) { status = 403; headers.push_back({ "x-ratelimit-remaining", "0" }); reply = R"({"message":"API rate limit exceeded"})"; return; }
                Json j; Json::Parse(body, j);
                gistContent = j.Get("files").Get("package.zip.b64").Get("content").Str();
                status = 201; reply = R"({"id":"0123456789abcdef0123","owner":{"login":"tester"}})";
            }
            else if (path == "/repos/T/store/issues" && method == "POST") { Json j; Json::Parse(body, j); issueBody = j.Get("body").Str(); status = 201; reply = R"({"number":41})"; }
            else if (path.rfind("/repos/T/store/issues?", 0) == 0)
                reply = R"([{"number":39,"title":"[formalize] like e1"},{"number":40,"title":"a bug"},{"number":41,"title":"[formalize] upload Slant Static"}])";
            else if (path == "/repos/T/store/issues/41") reply = R"({"number":41,"state":"closed","labels":[{"name":"accepted"}]})";
            else if (path.rfind("/repos/T/store/issues/41/comments", 0) == 0) reply = R"([{"body":"Accepted as entry e41 (version 1)."}])";
            else if (path == "/T/store/main/store/index.json")
                reply = "{\"format\":\"formalize-store-index-1\",\"entries\":[{\"id\":\"e41\",\"name\":\"Slant Static\",\"section\":\"UI\",\"login\":\"tester\",\"version\":1,"
                        "\"sha512\":\"" + pkgSha + "\",\"package\":\"store/entries/e41/package.zip\",\"preview\":\"store/entries/e41/thumbnail.png\"},"
                        "{\"id\":\"e42\",\"name\":\"Swapped\",\"sha512\":\"" + pkgSha + "\",\"package\":\"store/entries/e42/package.zip\"},"
                        "{\"id\":\"e43\",\"name\":\"Escape\",\"sha512\":\"x\",\"package\":\"../../secrets\"}]}";
            else if (path == "/T/store/main/store/entries/e41/package.zip") reply.assign(pkg.begin(), pkg.end());
            else if (path == "/T/store/main/store/entries/e41/signature.json") reply = key.Signature("e41", pkgSha);
            else if (path == "/T/store/main/store/entries/e42/package.zip") { reply.assign(pkg.begin(), pkg.end()); reply[reply.size() / 2] ^= 1; }
            else { status = 404; reply = "{}"; }
        });
        const std::string base = "http://127.0.0.1:" + std::to_string(gh.Port());
        store::Config cfg;
        cfg.repo = "T/store"; cfg.branch = "main"; cfg.rawBase = base; cfg.apiBase = base; cfg.webBase = base; cfg.clientId = "test-client";
        store::SetConfigForTest(&cfg);
        std::string tokenKept;
        paths::ReadFile(paths::Support(L"Settings\\github.bin"), tokenKept);   // a real sign-in comes back afterwards
        store::SignOut();
        std::string err, login, log;
        store::DeviceCode dc;
        bool started = store::StartLogin(dc, err) && dc.userCode == "ABCD-1234";
        bool pending = !store::PollLogin(dc, login, err) && err == "pending";
        bool signedIn = store::PollLogin(dc, login, err) && login == "tester" && store::SignedInAs() == "tester";
        std::string tokenFile;
        paths::ReadFile(paths::Support(L"Settings\\github.bin"), tokenFile);
        bool hidden = !tokenFile.empty() && tokenFile.find("tok123") == std::string::npos && tokenFile.find("secret@example.com") == std::string::npos;
        // queue an upload: the first try is rate limited and waits
        store::OutboxItem up;
        up.kind = "upload";
        up.fields["name"] = "Slant Static";
        up.packageFolder = Narrow(paths::Support(L"Presets\\Store\\Slant Static"));
        store::Queue(up);
        int first = store::SendDue(log);
        auto box = store::Outbox();
        bool waited = first == 0 && box.size() == 1 && box[0].state == "waiting" && box[0].nextTry > (long long)std::time(nullptr) &&
                      box[0].note.find("too many requests") != std::string::npos;
        int early = store::SendDue(log);   // not due yet: nothing is sent
        // make it due (as if the wait had passed) and send
        std::string ob;
        paths::ReadFile(paths::Support(L"Outbox\\outbox.json"), ob);
        Json oj; Json::Parse(ob, oj);
        for (auto& it : oj.Items()) it.Set("next_try", 0);
        paths::WriteFileAtomic(paths::Support(L"Outbox\\outbox.json"), oj.Dump(true));
        int sent = store::SendDue(log);
        box = store::Outbox();
        bool queued = early == 0 && sent == 1 && box[0].state == "sent" && box[0].issue == 41;
        std::string place = store::PlaceInLine(41, err);
        // the store gate judges exactly what the client sent
        bool gateOk = false;
        if (pol) {
            const std::wstring root = paths::Join(S.folder, L"StoreClient");
            std::error_code ec;
            std::filesystem::remove_all(root, ec);
            store::Issue is;
            is.number = 41; is.login = "tester"; is.body = issueBody; is.gistOwner = "tester"; is.packageBase64 = gistContent;
            char now[32];
            std::time_t t = std::time(nullptr);
            std::tm g{};
            gmtime_s(&g, &t);
            std::strftime(now, sizeof(now), "%Y-%m-%dT%H:%M:%SZ", &g);
            auto o = store::RunBatch({ is }, Narrow(paths::Join(root, L"store")), Narrow(paths::Join(root, L"admin")), *pol, now).outcomes;
            gateOk = o.size() == 1 && o[0].label == "accepted";
            if (!gateOk && !o.empty()) err = o[0].comment;
        }
        int answered = store::RefreshStatus(log);
        box = store::Outbox();
        bool status = answered == 1 && box[0].state == "accepted" && box[0].note.find("e41") != std::string::npos;
        // browsing and downloading
        std::vector<store::Entry> idx;
        bool fetched = store::FetchIndex(idx, err) && idx.size() == 2 && idx[0].id == "e41";   // the ../ entry is dropped
        int progressCalls = 0;
        bool got = fetched && store::Download(idx[0], err, [&](const net::Progress&) { ++progressCalls; });
        std::string design;
        bool unpacked = paths::ReadFile(paths::Support(L"Downloads\\e41\\design.fpf"), design) && !design.empty();
        std::string swapErr;
        bool swappedRefused = fetched && !store::Download(idx[1], swapErr) && swapErr.find("isn't the package the store lists") != std::string::npos;
        auto inst = store::InstalledList();
        bool listed = std::any_of(inst.begin(), inst.end(), [](const store::Installed& i) { return i.id == "e41" && i.version == 1; }) &&
                      std::none_of(inst.begin(), inst.end(), [](const store::Installed& i) { return i.id == "e42"; });
        bool removed = store::RemoveInstalled("e41") && !paths::Exists(paths::Support(L"Downloads\\e41\\design.fpf"));
        store::SignOut();
        bool signedOut = store::SignedInAs().empty();
        if (!tokenKept.empty()) paths::WriteFileAtomic(paths::Support(L"Settings\\github.bin"), tokenKept);
        store::SetConfigForTest(nullptr);
        gh.Stop();
        DeleteFileW(paths::Support(L"Outbox\\outbox.json").c_str());
        if (!outboxBefore.empty()) paths::WriteFileAtomic(paths::Support(L"Outbox\\outbox.json"), outboxBefore);
        Check(started && pending && signedIn && hidden && waited && queued && place == "Queued as #41, 1 ahead of you" && gateOk && status && fetched &&
              got && progressCalls > 0 && unpacked && swappedRefused && listed && removed && signedOut,
              "Store: the client signs in, queues and sends (waiting on rate limits), the gate accepts it, and downloads are checked",
              std::string(started ? "" : "start; ") + (pending ? "" : "pending; ") + (signedIn ? "" : "signin " + err + "; ") + (hidden ? "" : "token visible; ") +
              (waited ? "" : "no wait; ") + (queued ? "" : "send: " + log + "; ") + "place=" + place + "; " + (gateOk ? "" : "gate: " + err + "; ") +
              (status ? "" : "status; ") + (fetched ? "" : "index " + err + "; ") + (got ? "" : "download " + err + "; ") + (swappedRefused ? "" : "swap: " + swapErr + "; ") +
              (listed ? "" : "installed; ") + (removed ? "" : "remove; ") + (signedOut ? "" : "signout"));
    });

    // The Store window against a fake store: Generated (Section, Sort, Search as plain text),
    // an entry's page (likes, comments as safe text), installing with a progress bar, My Stuff,
    // Home's posts (red star until read, "Read just now"), Users, and sign-in not set up.
    st.push_back([] {
        std::string thumb, pkgSha;
        paths::ReadFile(paths::Join(paths::Support(L"Presets\\Store\\Slant Static"), L"thumbnail.png"), thumb);
        upload::Bytes pkg = store::ZipPackage(paths::Support(L"Presets\\Store\\Slant Static"));
        pkgSha = upload::Sha512Hex(pkg);
        std::string readBefore;
        paths::ReadFile(paths::Support(L"Settings\\store_read.json"), readBefore);
        DeleteFileW(paths::Support(L"Settings\\store_read.json").c_str());
        const TestKey key;
        net::TestServer srv([&](const std::string&, const std::string& path, const std::string&, int& status, std::string& reply,
                                std::vector<std::pair<std::string, std::string>>&) {
            status = 200;
            const std::string b = "/S/store/main/";
            if (path == b + "store/index.json")
                reply = "{\"format\":\"formalize-store-index-1\",\"entries\":["
                        "{\"id\":\"e1\",\"name\":\"Ice Frames\",\"section\":\"Unit Frames\",\"login\":\"alice\",\"likes\":5,\"updated\":\"2026-12-21T10:00:00Z\",\"created\":\"2026-12-01T10:00:00Z\",\"package\":\"store/entries/e1/package.zip\",\"preview\":\"store/entries/e1/thumbnail.png\",\"sha512\":\"x\"},"
                        "{\"id\":\"e2\",\"name\":\"Bar Pack\",\"section\":\"Action Bars\",\"login\":\"bob\",\"likes\":1,\"updated\":\"2025-03-01T10:00:00Z\",\"package\":\"store/entries/e2/package.zip\",\"preview\":\"store/entries/e2/thumbnail.png\",\"sha512\":\"y\"},"
                        "{\"id\":\"e3\",\"name\":\"Slant Static\",\"section\":\"UI\",\"login\":\"alice\",\"likes\":9,\"comments\":1,\"version\":2,\"updated\":\"2026-12-22T08:00:00Z\",\"created\":\"2026-11-02T08:00:00Z\",\"description\":\"Steel **plates** and ice edges.\",\"bytes\":" +
                        std::to_string(pkg.size()) + ",\"package\":\"store/entries/e3/package.zip\",\"preview\":\"store/entries/e3/thumbnail.png\",\"sha512\":\"" + pkgSha + "\"}]}";
            else if (path.size() > 14 && path.compare(path.size() - 14, 14, "/thumbnail.png") == 0) reply = thumb;
            else if (path == b + "store/entries/e3/meta.json") reply = R"({"id":"e3","likes":["bob"],"comments":[{"login":"bob","time":"2026-12-22T09:00:00Z","text":"Great **work**! <script>x</script>"}]})";
            else if (path == b + "store/entries/e3/signature.json") reply = key.Signature("e3", upload::Sha512Hex(pkg));
            else if (path == b + "store/entries/e3/package.zip") reply.assign(pkg.begin(), pkg.end());
            else if (path == b + "posts/index.json")
                reply = R"({"posts":[{"id":"n1","tree":"News","part":"Designer","title":"The store is open","time":"2026-12-20T12:00:00Z","file":"posts/n1.md","hash":"h1"},
                                     {"id":"g1","tree":"Guide","part":"Designer","title":"Getting started","chapter":"1","file":"posts/g1.md","hash":"g1"}]})";
            else if (path == b + "posts/n1.md") reply = "# The store is open\nWelcome! Read the [guide](https://github.com/XsFrozdY/Formalize).\n- Browse\n- Download\n";
            else if (path == "/login/device/code") reply = R"({"device_code":"d","user_code":"X","verification_uri":"https://github.com/login/device","interval":1})";
            else if (path == "/login/oauth/access_token") reply = R"({"access_token":"t"})";
            else if (path == "/user") reply = R"({"login":"alice"})";
            else if (path == b + "store/users/alice.json")
                reply = R"({"login":"alice","profile":{"name":"","age":"35","country":"USA","languages":"English US, Spanish","note":"Just making stuff"},
                            "likes_given":["e2"],"comments_given":[{"entry":"e2","time":"2026-12-21T09:00:00Z","text":"Neat bars"}],
                            "mentions":[{"entry":"e3","by":"bob","time":"2026-12-22T09:00:00Z"}],
                            "inbox":[{"kind":"bug report","from":"bob","to":"alice","entry":"e3","name":"Slant Static","text":"The **cast bar** is missing","time":"2026-12-22T10:00:00Z",
                                       "element":"Slant Static > Player Unit Frame > Cast Bar","element_id":"k3Hq9ZpA","attached":"[1] Error in Paint while running Render at 10:01, 22 Dec 2026   (1-M8h54H5k)\nLines: Paint 40, Render 12"}],"sent":[]})";
            else if (path == b + "store/bans.json") reply = R"({"logins":{},"entries":{"e1":{"until":"","appeal":true}}})";
            else if (path == b + "store/entries/e1/meta.json") reply = R"({"id":"e1","login":"alice"})";
            else { status = 404; reply = "{}"; }
        });
        store::Config cfg;
        cfg.repo = "S/store"; cfg.branch = "main";
        cfg.rawBase = cfg.apiBase = cfg.webBase = "http://127.0.0.1:" + std::to_string(srv.Port());
        store::SetConfigForTest(&cfg);
        StorePanel& sp = Store();
        auto wait = [&] {
            for (int i = 0; i < 1000; ++i) {
                MSG m;
                while (PeekMessageW(&m, sp.hwnd(), 0, 0, PM_REMOVE))   // only the store window's: the test's own timer must not run a step in here
                    { TranslateMessage(&m); DispatchMessageW(&m); }
                if (!store::pages::Busy()) break;
                Sleep(10);
            }
            store::pages::Pump();
            RedrawWindow(sp.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        };
        auto cards = [&] {
            std::vector<std::string> ids;
            for (auto& h : sp.ui.Hits()) if (h.id.rfind("card:", 0) == 0) ids.push_back(h.id.substr(5));
            return ids;
        };
        sp.index_.clear();
        sp.Open(S.win->hwnd());
        wait(); wait();   // the index, then the previews
        bool loaded = sp.index_.size() == 3 && sp.posts_.size() == 2 + store::pages::ShippedPosts().size();
        sp.Go(StorePanel::Page::Generated);
        sp.sort_ = "Allstars";
        wait();
        auto all = cards();
        Shot("store_generated", sp.hwnd());
        bool order = all.size() == 3 && all[0] == "e3" && all[2] == "e2";
        sp.section_ = "Unit Frames"; wait();
        bool bySection = cards() == std::vector<std::string>{ "e1" };
        sp.section_ = "All"; sp.search_ = L"SLANT"; wait();
        bool bySearch = cards() == std::vector<std::string>{ "e3" };
        sp.search_ = L"'); DROP TABLE entries;-- <script>"; wait();
        bool inert = cards().empty() && sp.index_.size() == 3;
        sp.search_.clear();
        clock::SetForTest(1798027200);   // (2026-12-23, the days of the entries above)
        sp.sort_ = "Top Week"; wait();
        bool week = cards().size() == 2;   // e2 was last updated in 2025
        clock::SetForTest((long long)std::time(nullptr));
        sp.sort_ = "Recent";
        sp.OpenEntry("e3");
        wait();
        bool entry = sp.Current() == StorePanel::Page::Entry && sp.comments_.size() == 1 && sp.likedBy_ == std::vector<std::string>{ "bob" } &&
                     !sp.description_.empty() && store::safetext::PlainText(sp.comments_[0].text).find(L"<script>x</script>") != std::wstring::npos;
        Shot("store_entry", sp.hwnd());
        sp.Install("e3");
        wait();
        auto inst = store::InstalledList();
        bool installed = std::any_of(inst.begin(), inst.end(), [](const store::Installed& i) { return i.id == "e3"; }) && sp.progress_["e3"].pct == 100 &&
                         !sp.progress_["e3"].failed;
        sp.Go(StorePanel::Page::MyStuff);
        wait();
        Shot("store_my_stuff", sp.hwnd());
        // Home: the News/Designer branch has a red star until its post is read
        sp.Go(StorePanel::Page::Home);
        bool starBefore = store::pages::AnyNew(sp.posts_, "News", "Designer");
        sp.OpenPost("n1");
        wait();
        const auto n1 = std::find_if(sp.posts_.begin(), sp.posts_.end(), [](const store::pages::Post& p) { return p.id == "n1"; });
        bool read = !sp.postBlocks_.empty() && n1 != sp.posts_.end() && !store::pages::IsNew(*n1) && store::pages::AnyNew(sp.posts_, "Guide") &&
                    store::pages::ReadAgo(*n1, (long long)std::time(nullptr)) == L"Read just now";
        std::string readFile;
        paths::ReadFile(paths::Support(L"Settings\\store_read.json"), readFile);
        const std::string readWhy = "blocks=" + std::to_string(sp.postBlocks_.size()) + " newsNew=" + std::to_string(store::pages::AnyNew(sp.posts_, "News", "Designer")) +
            " guideNew=" + std::to_string(store::pages::AnyNew(sp.posts_, "Guide")) + " ago=" +
            Narrow(n1 == sp.posts_.end() ? L"" : store::pages::ReadAgo(*n1, (long long)std::time(nullptr))) + " file=[" + readFile.substr(0, 160) + "]";
        Shot("store_home", sp.hwnd());
        auto users = store::pages::Users(sp.index_, L"");
        bool usersOk = users.size() == 2 && users[0].login == "alice" && users[0].entries == 2 && users[0].likes == 14;
        auto barUsers = store::pages::Users(sp.index_, L"", "Action Bars", "A-Z", "2026-12-22T12:00:00Z");
        auto topUsers = store::pages::Users(sp.index_, L"", "All", "Allstars", "2026-12-22T12:00:00Z");
        usersOk = usersOk && barUsers.size() == 1 && barUsers[0].login == "bob" && topUsers.size() == 2 && topUsers[0].login == "alice";
        sp.Go(StorePanel::Page::Users);
        wait();
        Shot("store_users", sp.hwnd());
        // signing in isn't set up in the fake config (no GitHub app)
        sp.StartSignIn();
        wait();
        bool notSetUp = sp.loginStatus_.find(L"isn't set up") != std::wstring::npos;
        sp.loggingIn_ = false;
        // the account pages (signed in as alice against the fake GitHub)
        std::string tokenBefore, seenBefore, err, who;
        paths::ReadFile(paths::Support(L"Settings\\github.bin"), tokenBefore);
        paths::ReadFile(paths::Support(L"Settings\\store_seen.json"), seenBefore);
        DeleteFileW(paths::Support(L"Settings\\store_seen.json").c_str());
        cfg.clientId = "c";
        store::DeviceCode dc;
        store::StartLogin(dc, err);
        store::PollLogin(dc, who, err);
        sp.LoadAccount();
        wait();
        sp.Go(StorePanel::Page::Account);
        sp.accountTab_ = "About";
        wait();
        Shot("store_account", sp.hwnd());
        bool starred = std::any_of(sp.ui.Hits().begin(), sp.ui.Hits().end(), [](const Hit& h) { return h.id == "acct:Inbox"; }) &&
                       StorePanel::Seen("inbox") == 0;
        sp.accountTab_ = "Inbox";
        wait();
        Shot("store_inbox", sp.hwnd());
        bool account = who == "alice" && sp.me_.Get("inbox").size() == 1 && sp.myBannedEntries_ == std::vector<std::string>{ "e1" } && starred &&
                       StorePanel::Seen("inbox") == 1;
        const std::string accountWhy = "who=" + who + " " + err + " inbox=" + std::to_string(sp.me_.Get("inbox").size()) + " banned=" +
                                       std::to_string(sp.myBannedEntries_.size()) + " seen=" + std::to_string(StorePanel::Seen("inbox"));
        store::SignOut();
        if (!tokenBefore.empty()) paths::WriteFileAtomic(paths::Support(L"Settings\\github.bin"), tokenBefore);
        DeleteFileW(paths::Support(L"Settings\\store_seen.json").c_str());
        if (!seenBefore.empty()) paths::WriteFileAtomic(paths::Support(L"Settings\\store_seen.json"), seenBefore);
        store::RemoveInstalled("e3");
        ShowWindow(sp.hwnd(), SW_HIDE);
        store::SetConfigForTest(nullptr);
        srv.Stop();
        DeleteFileW(paths::Support(L"Settings\\store_read.json").c_str());
        if (!readBefore.empty()) paths::WriteFileAtomic(paths::Support(L"Settings\\store_read.json"), readBefore);
        Check(loaded && order && bySection && bySearch && inert && week && entry && installed && starBefore && read && usersOk && notSetUp && account,
              "Store: the window browses, searches (text only), shows an entry, installs, lists My Stuff, Home posts with read state and the account pages",
              std::string(loaded ? "" : "load " + sp.status_ + "; ") + (order ? "" : "order; ") + (bySection ? "" : "section; ") + (bySearch ? "" : "search; ") +
              (inert ? "" : "injection; ") + (week ? "" : "week; ") + (entry ? "" : "entry; ") + (installed ? "" : "install " + Narrow(sp.progress_["e3"].status) + "; ") +
              (starBefore ? "" : "star; ") + (read ? "" : "read: " + readWhy + "; ") + (usersOk ? "" : "users; ") + (notSetUp ? "" : "signin " + Narrow(sp.loginStatus_) + "; ") + (account ? "" : "account " + accountWhy));
    });

    // The installed registry: store downloads, exported designs and the addon in one list; a design
    // removed from the game leaves the folder, Export.lua, Available (.faf) and the registry.
    st.push_back([] {
        const std::wstring wow = paths::Join(S.folder, L"RegistryWoW");
        std::error_code ec;
        std::filesystem::remove_all(wow, ec);
        paths::EnsureDir(paths::Join(wow, L"Interface\\AddOns"));
        std::string before;
        paths::ReadFile(paths::Support(L"Settings\\installed.json"), before);
        const std::wstring sample = S.project;
        int a = exporter::Silent(sample, wow, L"Registry One"), b = exporter::Silent(sample, wow, L"Registry Two");
        const std::wstring addon = paths::Join(wow, L"Interface\\AddOns\\Formalize_Addon");
        auto designs = installed::List("design");
        auto addons = installed::List("addon");
        auto mine = [&](const std::string& name) {
            return std::find_if(designs.begin(), designs.end(), [&](const installed::Item& i) { return i.name == name && ToLower(i.folder) == ToLower(Narrow(addon)); });
        };
        bool listed = a == 0 && b == 0 && mine("Registry One") != designs.end() && mine("Registry Two") != designs.end() &&
                      std::any_of(addons.begin(), addons.end(), [&](const installed::Item& i) { return ToLower(i.folder) == ToLower(Narrow(addon)) && !i.version.empty(); });
        std::string fafBefore, fafAfter, exportLua;
        paths::ReadFile(paths::Join(addon, L"Formalize.faf"), fafBefore);
        std::wstring report;
        std::string oneId = listed ? mine("Registry One")->id : "";
        bool removed = listed && exporter::RemoveFromGame(oneId, Narrow(addon), report);
        paths::ReadFile(paths::Join(addon, L"Formalize.faf"), fafAfter);
        paths::ReadFile(paths::Join(addon, L"Export.lua"), exportLua);
        designs = installed::List("design");
        bool gone = removed && !paths::Exists(paths::Join(addon, L"Slots\\designs\\" + Widen(oneId) + L".lua")) && mine("Registry One") == designs.end() &&
                    mine("Registry Two") != designs.end() && exportLua.find("Registry One") == std::string::npos && exportLua.find("Registry Two") != std::string::npos &&
                    fafBefore.find("design Registry_One") != std::string::npos && fafAfter.find("Registry_One") == std::string::npos &&
                    fafAfter.find("design Registry_Two") != std::string::npos;
        // back as it was
        paths::WriteFileAtomic(paths::Support(L"Settings\\installed.json"), before.empty() ? "[]" : before);
        Check(listed && gone, "Installed registry: exports and the addon are listed; Remove from game clears the design, Export.lua and Available",
              "rc=" + std::to_string(a) + "," + std::to_string(b) + " listed=" + std::to_string(listed) + " removed=" + std::to_string(removed) + " " + Narrow(report));
    });

    // Small actions are bundled: three waiting likes go out as one issue.
    st.push_back([] {
        std::string outboxBefore, issueBody, tokenBefore;
        paths::ReadFile(paths::Support(L"Outbox\\outbox.json"), outboxBefore);
        paths::ReadFile(paths::Support(L"Settings\\github.bin"), tokenBefore);
        DeleteFileW(paths::Support(L"Outbox\\outbox.json").c_str());
        int issues = 0, polls = 0;
        net::TestServer gh([&](const std::string& method, const std::string& path, const std::string& body, int& status, std::string& reply,
                               std::vector<std::pair<std::string, std::string>>&) {
            status = 200;
            if (path == "/login/device/code") reply = R"({"device_code":"d","user_code":"X","verification_uri":"https://github.com/login/device","interval":1})";
            else if (path == "/login/oauth/access_token") reply = polls++ ? R"({"access_token":"t"})" : R"({"error":"authorization_pending"})";
            else if (path == "/user") reply = R"({"login":"liker"})";
            else if (path == "/repos/T/s/issues" && method == "POST") { ++issues; Json j; Json::Parse(body, j); issueBody = j.Get("body").Str(); status = 201; reply = R"({"number":7})"; }
            else { status = 404; reply = "{}"; }
        });
        store::Config cfg;
        cfg.repo = "T/s"; cfg.clientId = "c";
        cfg.rawBase = cfg.apiBase = cfg.webBase = "http://127.0.0.1:" + std::to_string(gh.Port());
        store::SetConfigForTest(&cfg);
        std::string err, login, log;
        store::DeviceCode dc;
        store::StartLogin(dc, err);
        store::PollLogin(dc, login, err);
        store::PollLogin(dc, login, err);
        for (const char* e : { "e1", "e2", "e3" }) { store::OutboxItem o; o.kind = "like"; o.fields["entry"] = e; store::Queue(o); }
        for (const char* e : { "e1", "e2", "e2" }) { store::OutboxItem o; o.kind = "view"; o.fields["entry"] = e; store::Queue(o); }
        int sent = store::SendDue(log);
        auto box = store::Outbox();
        int likesSent = 0, viewsWaiting = 0;
        for (auto& o : box) {
            if (o.kind == "like" && o.state == "sent" && o.issue == 7) ++likesSent;
            if (o.kind == "view" && o.state == "waiting") ++viewsWaiting;
        }
        bool allSent = likesSent == 3 && viewsWaiting == 2;   // the repeated view of e2 isn't queued twice
        store::Action a;
        bool signedBundle = store::ParseAndVerify(issueBody, a, err) && a.fields["entry"] == "e1,e2,e3";
        store::SignOut();
        if (!tokenBefore.empty()) paths::WriteFileAtomic(paths::Support(L"Settings\\github.bin"), tokenBefore);
        store::SetConfigForTest(nullptr);
        gh.Stop();
        DeleteFileW(paths::Support(L"Outbox\\outbox.json").c_str());
        if (!outboxBefore.empty()) paths::WriteFileAtomic(paths::Support(L"Outbox\\outbox.json"), outboxBefore);
        Check(sent == 1 && issues == 1 && allSent && signedBundle, "Store: the outbox bundles waiting likes into one signed issue; views wait for 10 or a day",
              "sent=" + std::to_string(sent) + " issues=" + std::to_string(issues) + " entry=" + a.fields["entry"] + " likes=" + std::to_string(likesSent) +
              " views=" + std::to_string(viewsWaiting) + " " + err);
    });

    // Dev state skips the Designer ID on start; User state makes it once and keeps it.
    st.push_back([] {
        const std::wstring dev = paths::Support(L"Settings\\dev.state"), idDir = paths::Support(L"Identity"), keep = paths::Support(L"Identity.selftest");
        bool wasDev = store::DevState();
        MoveFileExW(idDir.c_str(), keep.c_str(), MOVEFILE_REPLACE_EXISTING);
        store::IdentityOnStart();          // Dev: nothing is made
        Sleep(300);
        bool skipped = !paths::Exists(paths::Join(idDir, L"identity.json"));
        DeleteFileW(dev.c_str());
        bool user = !store::DevState();
        store::IdentityOnStart();          // User: made once, in the background
        std::string first, second;
        for (int i = 0; i < 100 && !paths::ReadFile(paths::Join(idDir, L"identity.json"), first); ++i) Sleep(30);
        store::IdentityOnStart();          // the next start keeps it
        Sleep(300);
        paths::ReadFile(paths::Join(idDir, L"identity.json"), second);
        bool made = !first.empty() && first == second && first.find("\"install_id\"") != std::string::npos;
        // back as it was
        paths::WriteFileAtomic(dev, "dev\r\n");
        std::error_code ec;
        std::filesystem::remove_all(idDir, ec);
        MoveFileExW(keep.c_str(), idDir.c_str(), MOVEFILE_REPLACE_EXISTING);
        Check(wasDev && skipped && user && made, "Store: Dev state skips the Designer ID; User state makes it once on start and keeps it",
              std::string(wasDev ? "" : "not a dev build; ") + (skipped ? "" : "made in Dev; ") + (made ? "" : "not made/kept: " + first.substr(0, 80)));
    });
    st.push_back([] { rules::SetRulesForTest(nullptr); });
}

} // namespace fz::selftest::kit
