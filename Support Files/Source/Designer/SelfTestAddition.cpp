// Self-test steps for Addition.md (upload criteria for Widgets and UIs): the per-Widget lists, the
// UI list, Action Text and status icons supplied by the Designer (stripped before an upload, filled
// back in after a download), the store gate enforcing all of it, the Component section, and
// Store-Made Packages made from other people's Components.
#include "SelfTestKit.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/UploadRules.h"
#include "Export/AddonPlugins.h"
#include "Export/Export.h"
#include "Export/Layout/Model.h"
#include "App.h"
#include "Ui/CanvasPanel.h"
#include "Ui/GameReports.h"
#include "Doc/Document.h"
#include "Store/Batch.h"
#include "Store/Package.h"
#include "Store/Protocol.h"
#include "Store/StoreMade.h"
#include "Upload/identity.h"
#include "Upload/policy.h"
#include "Upload/LocalScan.h"
#include "Upload/sha512.h"
#include "Upload/zip.h"
#include <filesystem>
#include <set>
#include <windows.h>

namespace fz::selftest::kit {

namespace {

Node* Part(Document& d, Node* holder, const std::string& name, const std::string& role, std::vector<std::pair<std::string, std::string>> props,
           bool action = false, double x = 10, double y = 10) {
    Node* c = d.Create(Level::Component, holder, -1, name);
    c->action = action;
    if (!role.empty()) c->PutProp("role", role);
    for (auto& p : props) c->PutProp(p.first, p.second);
    Shape s;
    for (Vec2 p : { Vec2{ x, y }, Vec2{ x + 40, y }, Vec2{ x + 40, y + 12 }, Vec2{ x, y + 12 } }) { PathPoint q; q.p = p; s.points.push_back(q); }
    s.closed = true;
    c->shape = std::make_unique<Shape>(s);
    return c;
}
Node* Text(Document& d, Node* h, const std::string& name, const std::string& src) {
    return Part(d, h, name, "text", { { "text.source", src }, { "text.value", "{" + src + "}" } });
}
Node* Bar(Document& d, Node* h, const std::string& name, const std::string& src) { return Part(d, h, name, "", { { "bar.source", src } }, true); }

// A Player Frame (and Pet Frame) holding everything Addition.md lists, minus `leave` (by name).
void PlayerFrame(Document& d, const std::set<std::string>& leave = {}) {
    Node* w = d.Create(Level::Widget, nullptr, -1, "Player Frame");
    w->frameType = "Player Frame";
    w->PutProp("unit", "player");
    auto t = [&](const char* n, const char* s) { if (!leave.count(n)) Text(d, w, n, s); };
    auto b = [&](const char* n, const char* s) { if (!leave.count(n)) Bar(d, w, n, s); };
    t("Name", "uf.player.name"); t("Guild", "uf.player.guild"); t("Level", "uf.player.level");
    if (!leave.count("PvP")) Part(d, w, "PvP", "pvpicon", {});
    if (!leave.count("Rested")) Part(d, w, "Rested", "restedicon", {});
    b("HP Bar", "uf.player.health"); t("HP Text", "uf.player.health.percent");
    b("Resource Bar", "uf.player.power"); t("Resource Text", "uf.player.power.full");
    b("XP Bar", "uf.player.xp"); t("XP Text", "uf.player.xp.full");
    b("Cast Bar", "uf.player.cast"); t("Cast Time", "uf.player.cast.time"); t("Cast", "uf.player.cast"); t("Cast %", "uf.player.cast.percent");
    Node* p = d.Create(Level::Widget, nullptr, -1, "Pet Frame");
    p->frameType = "Pet Frame";
    auto pt = [&](const char* n, const char* s) { if (!leave.count(n)) Text(d, p, n, s); };
    pt("Pet Name", "uf.pet.name"); pt("Pet Owner", "uf.pet.owner");
    Bar(d, p, "Pet HP Bar", "uf.pet.health"); pt("Pet HP Text", "uf.pet.health.full");
    Bar(d, p, "Pet Resource Bar", "uf.pet.power"); pt("Pet Resource Text", "uf.pet.power.percent");
    Bar(d, p, "Pet XP Bar", "uf.pet.xp"); pt("Pet XP Text", "uf.pet.xp.percent");
    Bar(d, p, "Pet Cast Bar", "uf.pet.cast"); pt("Pet Cast Time", "uf.pet.cast.time"); pt("Pet Cast", "uf.pet.cast"); pt("Pet Cast %", "uf.pet.cast.percent");
}

bool Has(const rules::Result& r, const std::string& label) {
    for (auto& u : r.unmet) for (auto& m : u.missing) if (m == label) return true;
    return false;
}

} // namespace

void AddAdditionSteps() {
    FZ_TRACE();
    auto& st = S.steps;

    // The lists: a Player Frame is only complete with all 27 parts (its pet's may sit in the Pet
    // Frame); a missing one is named; a plain Custom Element needs nothing; a UI needs every
    // stated Widget, every kind of Window and its own settings window look.
    st.push_back([] {
        std::string trail;
        const bool loaded = rules::Rules().Get("widgets").Items().size() >= 12;
        Document full;
        PlayerFrame(full);
        rules::Result a = rules::Check(full);
        if (!a.Ok()) trail += "full: " + a.Text(3);
        Document gaps;
        PlayerFrame(gaps, { "PvP", "Cast %", "Pet Owner", "Guild" });
        rules::Result b = rules::Check(gaps);
        const bool named = Has(b, "Player PvP") && Has(b, "Player Cast %") && Has(b, "Player Pet Owner Name") && Has(b, "Player Guild") &&
                           b.unmet.size() == 1 && b.unmet[0].missing.size() == 4;
        if (!named) trail += "gaps: " + b.Text(3);
        // a target frame: its Target of Target parts in the design's Target of Target Frame
        Document tgt;
        Node* tw = tgt.Create(Level::Widget, nullptr, -1, "Target");
        tw->frameType = "Target Frame";
        for (const char* u : { "target", "targettarget" }) {
            Node* h = std::string(u) == "target" ? tw : tgt.Create(Level::Widget, nullptr, -1, "ToT");
            if (h != tw) { h->frameType = "Target of Target Frame"; h->PutProp("unit", "targettarget"); }
            else h->PutProp("unit", "target");
            std::string U = std::string("uf.") + u;
            for (const char* s : { ".name", ".level", ".health.percent", ".power.percent", ".cast.time", ".cast", ".cast.percent" }) Text(tgt, h, U + s, U + s);
            if (h == tw) Text(tgt, h, "Guild", U + ".guild");
            for (const char* s : { ".health", ".power", ".cast" }) Bar(tgt, h, U + s + " bar", U + s);
            Part(tgt, h, "PvP", "pvpicon", {});
            Part(tgt, h, "Rested", "restedicon", {});
        }
        // the Target of Target's PvP icon without its own unit takes its Widget's (targettarget)
        rules::Result c = rules::Check(tgt);
        if (!c.Ok()) trail += "target: " + c.Text(3);
        Document plain;
        Node* cw = plain.Create(Level::Widget, nullptr, -1, "Mine");
        cw->frameType = "Custom Element";
        Part(plain, cw, "Art", "", {});
        const bool free = rules::Check(plain).Ok();
        Document ui;
        Node* u = ui.Create(Level::UI, nullptr, -1, "My UI");
        Node* chat = ui.Create(Level::Widget, u, -1, "Chat");
        chat->frameType = "Chat Widget";
        Part(ui, chat, "Tab", "button", {});
        rules::Result d = rules::Check(ui);
        const bool uiNeeds = d.ui && !d.unmet.empty() && d.unmet[0].widget == "UI" && Has(d, "Player Frame Widget") && !Has(d, "Chat Widget") &&
                             Has(d, "Character Window") && Has(d, "The Formalize settings window's backgrounds");
        if (!uiNeeds) trail += "ui: " + d.Text(2);
        // Action Bars: each kind (numbered, Pet, Form) needs a design under or over it; a far-off
        // picture doesn't count; the Pet / Form bars may be in their own Widgets
        Document ab;
        Node* aw = ab.Create(Level::Widget, nullptr, -1, "Bars");
        aw->frameType = "Action Bars";
        Part(ab, aw, "Action Bar 1", "actionbar", { { "ab.bar", "1" } }, false, 10, 10);
        Part(ab, aw, "Bar 1 Plate", "", {}, false, 5, 8);
        Part(ab, aw, "Pet Bar", "actionbar", { { "actionbar.bar", "pet" } }, false, 10, 100);
        Part(ab, aw, "Far Art", "", {}, false, 500, 500);
        rules::Result e = rules::Check(ab);
        const bool abNeeds = e.unmet.size() == 1 && e.unmet[0].missing.size() == 2 && Has(e, "Pet Action Bar background and/or overlay design") &&
                             Has(e, "Form Action Bar background and/or overlay design");
        Part(ab, aw, "Pet Overlay", "", {}, false, 20, 104);
        Node* sw = ab.Create(Level::Widget, nullptr, -1, "Forms");
        sw->frameType = "Stance Bar";
        Part(ab, sw, "Stance Bar", "actionbar", { { "ab.bar", "stance" } }, false, 10, 200);
        Part(ab, sw, "Stance Backdrop", "", {}, false, 0, 195);
        rules::Result e2 = rules::Check(ab);
        if (!abNeeds || !e2.Ok()) trail += "action bars: " + e.Text(2) + " / then " + e2.Text(2);
        Check(loaded && a.Ok() && named && c.Ok() && free && uiNeeds && abNeeds && e2.Ok(),
              "Upload lists (Addition.md): a Player or Target Frame needs its whole list, Action, Pet and Form Action Bars need a design under or over them, a missing part is named, a UI needs every Widget and Window", trail);
    });

    // What the Designer supplies: stripped before an upload, the gate can tell, and filled back in.
    st.push_back([] {
        Document d;
        PlayerFrame(d);
        Node* pvp = nullptr;
        Node* name = nullptr;
        d.Walk([&](Node* n) { if (n->name == "PvP") pvp = n; if (n->name == "Name") name = n; });
        pvp->shape->fillOn = true;
        std::string where;
        const bool caught = !rules::IsStripped(d, rules::Rules(), where);
        const int changed = rules::StripSupplied(d);
        const bool stripped = rules::IsStripped(d, rules::Rules(), where) && name->Prop("text.value").empty() && name->Prop("text.source") == "uf.player.name" &&
                              name->Prop("supplied") == "designer" && !pvp->shape->fillOn && pvp->shape->points.size() == 4;
        const bool stillComplete = rules::Check(d).Ok();
        const int again = rules::StripSupplied(d);
        rules::RefillSupplied(d);
        const bool refilled = name->Prop("text.value") == "{uf.player.name}";
        Check(caught && changed > 10 && stripped && stillComplete && again == 0 && refilled,
              "Action Text wording and status icons are supplied by the Designer: stripped before an upload (place and style kept), filled back in after",
              "caught=" + std::to_string(caught) + " changed=" + std::to_string(changed) + " again=" + std::to_string(again) + " " + where);
    });

    // The gate: an incomplete Player Frame and unstripped Action Text are refused; a complete one is
    // taken and its Components listed; another user's package of those Components unchanged is a
    // Store-Made Package (no list needed, the source credited); a plain copy of the entry is refused.
    st.push_back([] {
        namespace fsys = std::filesystem;
        const std::wstring root = paths::Join(S.folder, L"Addition");
        std::error_code ec;
        fsys::remove_all(root, ec);
        const std::string storeDir = Narrow(paths::Join(root, L"store")), adminDir = Narrow(paths::Join(root, L"admin"));
        fsys::create_directories(fsys::u8path(adminDir), ec);
        const upload::Policy* pol = upload::LocalPolicy();
        if (!pol) { Check(false, "Addition gate (no policy)"); return; }
        std::string err, trail;
        upload::InstallIdentity A, B;
        upload::LoadOrCreateIdentity(Narrow(paths::Join(root, L"id_a")), A, err);
        upload::LoadOrCreateIdentity(Narrow(paths::Join(root, L"id_b")), B, err);
        int number = 0;
        auto send = [&](const upload::InstallIdentity& who, const std::string& login, const std::string& entryName, const upload::Bytes& pkg) {
            store::Action a;
            a.kind = "upload";
            a.fields = { { "name", entryName }, { "sha512", upload::Sha512Hex(pkg) }, { "bytes", std::to_string(pkg.size()) }, { "gist", "g" + std::to_string(number) } };
            store::Sign(who, a, err);
            store::Issue is;
            is.number = ++number; is.login = login; is.body = store::IssueBody(a); is.gistOwner = login; is.packageBase64 = store::Base64(pkg);
            auto o = store::RunBatch({ is }, storeDir, adminDir, *pol, TestNow(number * 60)).outcomes;
            return o.empty() ? store::Outcome{} : o[0];
        };
        auto folder = [&](const wchar_t* n, const std::string& design) {
            const std::wstring dir = paths::Join(root, n);
            paths::EnsureDir(dir);
            paths::WriteFileAtomic(paths::Join(dir, L"design.fpf"), design);
            return dir;
        };
        Document gaps;
        PlayerFrame(gaps, { "Rested" });
        store::Outcome o1 = send(A, "alice", "Gaps", store::ZipPackage(folder(L"gaps", gaps.ToJson().Dump(true))));
        const bool incomplete = !o1.accepted && o1.comment.find("UPLOAD_INCOMPLETE") != std::string::npos && o1.comment.find("Player Rested") != std::string::npos;
        if (!incomplete) trail += "gaps: " + o1.comment + "; ";
        // a package zipped without the Designer's stripping (a changed Designer)
        Document full;
        PlayerFrame(full);
        std::vector<std::pair<std::string, upload::Bytes>> raw;
        const std::string fullText = full.ToJson().Dump(true);
        raw.push_back({ "design.fpf", upload::Bytes(fullText.begin(), fullText.end()) });
        store::Outcome o2 = send(A, "alice", "Raw", upload::WriteStoredZip(raw));
        const bool unstripped = !o2.accepted && o2.comment.find("UPLOAD_SUPPLIED_PART") != std::string::npos;
        if (!unstripped) trail += "raw: " + o2.comment + "; ";
        const std::wstring fullDir = folder(L"full", fullText);
        store::Outcome o3 = send(A, "alice", "Full", store::ZipPackage(fullDir));
        if (!o3.accepted) trail += "full: " + o3.comment + "; ";
        Json meta;
        Json::Parse([&] { std::string t; paths::ReadFile(Widen(storeDir) + L"\\entries\\e3\\meta.json", t); return t; }(), meta);
        const bool listed = o3.accepted && meta.Get("components").Items().size() == 27 && !meta.Get("store_made").AsBool(true);
        if (!listed) trail += "components " + std::to_string(meta.Get("components").Items().size()) + "; ";
        // bob takes three of alice's Components, unchanged, into a package of his own
        std::string zipText;
        paths::ReadFile(Widen(storeDir) + L"\\entries\\e3\\package.zip", zipText);
        upload::Bytes zip(zipText.begin(), zipText.end());
        std::vector<upload::ZipEntry> entries;
        upload::Report rep;
        Document stored;
        if (upload::ReadZipDirectory(zip, pol->pack, entries, rep))
            for (auto& z : entries)
                if (z.name == "design.fpf") {
                    upload::Bytes b;
                    upload::ExtractZipEntry(zip, z, b, rep);
                    std::string t(b.begin(), b.end());
                    rules::RefillFile(t);   // as a download leaves it on bob's PC
                    Json j;
                    std::string e2;
                    if (Json::Parse(t, j)) stored.FromJson(j, e2);
                    // the Store-Made Package maker reads it from the Downloads folder
                    paths::EnsureDir(paths::Support(L"Downloads\\zzAddTest"));
                    paths::WriteFileAtomic(paths::Support(L"Downloads\\zzAddTest\\design.fpf"), t);
                }
        std::vector<store::Pick> picks;
        stored.Walk([&](Node* n) {
            if (n->level == Level::Component && (n->name == "HP Bar" || n->name == "Name" || n->name == "PvP")) picks.push_back({ "zzAddTest", n->id, n->name });
        });
        std::wstring madeDir = store::MakeStoreMadePackage(picks, L"zz Store-Made Test", err);
        const bool made = !madeDir.empty() && store::IsStoreMadeFolder(madeDir);
        if (!made) trail += "make: " + err + "; ";
        store::Outcome o4 = made ? send(B, "bob", "Bob's Picks", store::ZipPackage(madeDir)) : store::Outcome{};
        Json m4;
        Json::Parse([&] { std::string t; paths::ReadFile(Widen(storeDir) + L"\\entries\\e4\\meta.json", t); return t; }(), m4);
        const bool storeMade = o4.accepted && m4.Get("store_made").AsBool(false) && m4.Get("made_from").Items().size() == 1 &&
                               m4.Get("made_from").Items()[0].Str() == "e3";
        if (!storeMade) trail += "store-made: " + o4.comment + "; ";
        // a plain copy of alice's entry, sent by bob
        store::Outcome o5 = send(B, "bob", "Copy", store::ZipPackage(fullDir));
        const bool copyRefused = !o5.accepted;
        if (!copyRefused) trail += "copy accepted; ";
        // tidy the user's folders
        fsys::remove_all(paths::Support(L"Downloads\\zzAddTest"), ec);
        if (!madeDir.empty()) fsys::remove_all(madeDir, ec);
        Check(incomplete && unstripped && o3.accepted && listed && made && storeMade && copyRefused,
              "Store gate (Addition.md): an incomplete Widget or unstripped Action Text is refused; Components are listed; a Store-Made Package needs no list and credits its source",
              trail);
    });

    // Addon plugins (4.21): a .fapi is unpacked into .lua files inside the addon and listed in its
    // .toc; one with a blocked name isn't installed; nothing changes on a second Export; a removed
    // plugin's files and .toc lines go again.
    st.push_back([] {
        namespace fsys = std::filesystem;
        std::error_code ec;
        const std::wstring addon = paths::Join(S.folder, L"PluginAddon");
        fsys::remove_all(addon, ec);
        paths::EnsureDir(addon);
        std::string toc;
        paths::ReadFile(paths::Support(L"Addon\\Formalize_Addon\\Formalize_Addon.toc"), toc);
        paths::WriteFileAtomic(paths::Join(addon, L"Formalize_Addon.toc"), toc);
        const std::wstring good = paths::Plugins(L"Addon\\zzFzTestGood.fapi"), bad = paths::Plugins(L"Addon\\zzFzTestBad.fapi");
        paths::EnsureDir(paths::Plugins(L"Addon"));
        paths::WriteFileAtomic(good, "--@file Main.lua\nPlugin.On(\"PLAYER_LOGIN\", function() print(\"hi ]] there\") end)\n--@file Parts.lua\n"
                                     "Plugin.LayerKind(\"glow\", function(frame, opts) frame:SetAlpha(0.5) end)\n");
        paths::WriteFileAtomic(bad, "local f = loadstring(\"return 1\")\n");
        bool changed1 = false, changed2 = false, changed3 = false;
        const std::wstring r1 = exporter::InstallAddonPlugins(addon, changed1);
        std::string t1, main, parts;
        paths::ReadFile(paths::Join(addon, L"Formalize_Addon.toc"), t1);
        paths::ReadFile(paths::Join(addon, L"Plugins\\zzFzTestGood__Main.lua"), main);
        paths::ReadFile(paths::Join(addon, L"Plugins\\zzFzTestGood__Parts.lua"), parts);
        const bool unpacked = main.find("Formalize.Sandbox.Plugin(\"zzFzTestGood\", \"Main.lua\", [=[") != std::string::npos &&
                              main.find("hi ]] there") != std::string::npos && parts.find("LayerKind") != std::string::npos;
        const bool listed = t1.find("Plugins\\zzFzTestGood__Main.lua") != std::string::npos && t1.find("Plugins\\zzFzTestGood__Parts.lua") != std::string::npos &&
                            exporter::TocWithoutPlugins(t1) == exporter::TocWithoutPlugins(toc);
        const bool refused = !paths::Exists(paths::Join(addon, L"Plugins\\zzFzTestBad__zzFzTestBad.lua")) && r1.find(L"zzFzTestBad.fapi: not installed") != std::wstring::npos;
        exporter::InstallAddonPlugins(addon, changed2);
        DeleteFileW(good.c_str());
        DeleteFileW(bad.c_str());
        exporter::InstallAddonPlugins(addon, changed3);
        std::string t3;
        paths::ReadFile(paths::Join(addon, L"Formalize_Addon.toc"), t3);
        const bool removed = changed3 && !paths::Exists(paths::Join(addon, L"Plugins\\zzFzTestGood__Main.lua")) && t3.find("zzFzTestGood") == std::string::npos;
        Check(changed1 && unpacked && listed && refused && !changed2 && removed,
              "Addon plugins: a .fapi is unpacked into .lua files the game loads and listed in the .toc; a blocked name isn't installed; removed ones go",
              Narrow(r1) + " unpacked=" + std::to_string(unpacked) + " listed=" + std::to_string(listed) + " again=" + std::to_string(changed2) +
              " removed=" + std::to_string(removed));
    });

    // Import from game (0.7): the addon's reports in the game's saved settings (any account) are
    // read, new ones logged once, and the element a report names is selected and outlined in red.
    st.push_back([] {
        namespace fsys = std::filesystem;
        std::error_code ec;
        const std::wstring wow = paths::Join(S.folder, L"FakeWow");
        fsys::remove_all(wow, ec);
        App& a = app();
        Node* target = a.doc.Create(Level::Component, nullptr, -1, "Broken Bar");
        Shape sh;
        for (Vec2 p : { Vec2{ 100, 100 }, Vec2{ 160, 100 }, Vec2{ 160, 120 } }) { PathPoint q; q.p = p; sh.points.push_back(q); }
        target->shape = std::make_unique<Shape>(sh);
        const std::string id = target->id;
        const std::wstring sv1 = paths::Join(wow, L"WTF\\Account\\ONE\\SavedVariables"), sv2 = paths::Join(wow, L"WTF\\Account\\TWO\\SavedVariables");
        paths::EnsureDir(sv1);
        paths::EnsureDir(sv2);
        const std::string r1 = "[3] Error in R.Build at 10:00, 22 Dec 2026   (3-Ab12Cd34)\\nbad \\\"value\\\"\\nDesign element: My UI > Broken Bar (" + id + ")";
        const std::string r2 = "[3] Missing in B.Value at 10:01, 22 Dec 2026   (3-Zz99Yy88)\\nUnitFoo doesn't exist.";
        paths::WriteFileAtomic(paths::Join(sv1, L"Formalize_Addon.lua"),
            "\nFormalizeDB = {\n[\"kills\"] = {\n[2007] = 2,\n},\n[\"reports\"] = {\n\"" + r1 + "\", -- [1]\n\"" + r2 + "\", -- [2]\n},\n[\"other\"] = \"x\",\n}\n");
        paths::WriteFileAtomic(paths::Join(sv2, L"Formalize_Addon.lua"), "FormalizeDB = {\n[\"reports\"] = {\n\"" + r2 + "\",\n},\n}\n");
        auto got = gamereports::Read(wow);
        const bool parsed = got.size() == 2 && got[0].code == "3-Ab12Cd34" && got[0].elementId == id && got[0].elementPath == "My UI > Broken Bar" &&
                            got[0].text.find("bad \"value\"\n") != std::string::npos && got[1].elementId.empty();
        DeleteFileW(paths::Support(L"Logs\\game_reports.log").c_str());
        const int first = gamereports::Log(got), second = gamereports::Log(got);
        const bool shown = gamereports::Show(got[0]) && a.canvas && a.canvas->problemId == id && a.Selection().size() == 1 && a.Selection()[0] == target;
        const bool noElement = !gamereports::Show(got[1]) && a.canvas->problemId.empty();
        a.selected.clear();
        a.doc.Remove(target);
        fsys::remove_all(wow, ec);
        Check(parsed && first == 2 && second == 0 && shown && noElement,
              "Import from game: the addon's reports are read from every account's saved settings, logged once, and the failing element is selected and outlined",
              "parsed=" + std::to_string(parsed) + " (" + std::to_string(got.size()) + ") logged " + std::to_string(first) + "/" + std::to_string(second) +
              " shown=" + std::to_string(shown) + " none=" + std::to_string(noElement));
    });

    // Import from game (Part 3): what the player changed in game (moved, resized, opacity, Stack
    // level, shown when, settings) is read from the newest saved settings and applied by ID.
    st.push_back([] {
        namespace fsys = std::filesystem;
        std::error_code ec;
        const std::wstring wow = paths::Join(S.folder, L"FakeWow2");
        fsys::remove_all(wow, ec);
        App& a = app();
        std::vector<std::pair<Node*, std::string>> otherStart;   // (the other UIs get the settings too: put back after)
        for (auto& r : a.doc.roots) if (r->level == Level::UI) otherStart.push_back({ r.get(), r->props["settings.start"] });
        Node* ui = a.doc.Create(Level::UI, nullptr, -1, "Import UI");
        ui->props["settings.start"] = "names.class=1;chat.fade=true";
        Node* w = a.doc.Create(Level::Widget, ui, -1, "Import Widget");
        Node* c = a.doc.Create(Level::Component, w, -1, "Import Look");
        Shape sh;
        sh.closed = true;
        for (Vec2 q : { Vec2{ 100, 100 }, Vec2{ 200, 100 }, Vec2{ 200, 150 }, Vec2{ 100, 150 } }) { PathPoint pp; pp.p = q; sh.points.push_back(pp); }
        c->shape = std::make_unique<Shape>(sh);
        const std::wstring old = paths::Join(wow, L"WTF\\Account\\OLD\\SavedVariables"), now = paths::Join(wow, L"WTF\\Account\\NOW\\SavedVariables");
        paths::EnsureDir(old);
        paths::EnsureDir(now);
        paths::WriteFileAtomic(paths::Join(old, L"Formalize_Addon.lua"), "FormalizeDB = {\n[\"forDesigner\"] = {\n[\"" + w->id + "\"] = \"dx=999\",\n},\n}\n");
        Sleep(30);
        paths::WriteFileAtomic(paths::Join(now, L"Formalize_Addon.lua"),
            "FormalizeDB = {\n[\"reports\"] = {\n},\n[\"forDesigner\"] = {\n[\"" + w->id + "\"] = \"dx=12;dy=-4;scale=2;alpha=0.5;stack=3;shown=combat\",\n[\"NotHere1\"] = \"dx=5\",\n},\n"
            "[\"forDesignerSettings\"] = \"chat.fade=false;xp.segments=false\",\n}\n");
        // the newest file wins (the older one says dx=999)
        {
            FILETIME ft; SYSTEMTIME stt; GetSystemTime(&stt); SystemTimeToFileTime(&stt, &ft);
            ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime; u.QuadPart -= 36000000000ULL;   // an hour ago
            ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart;
            HANDLE h = CreateFileW(paths::Join(old, L"Formalize_Addon.lua").c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE) { SetFileTime(h, nullptr, nullptr, &ft); CloseHandle(h); }
        }
        const gamereports::GameChanges ch = gamereports::ReadChanges(wow);
        const bool read = ch.frames.size() == 2 && ch.frames.count(w->id) && ch.frames.at(w->id).find("dx=12") == 0 && ch.settings == "chat.fade=false;xp.segments=false";
        const int here = gamereports::CountChanges(ch);
        gamereports::ApplyChanges(ch);
        const Rect b = c->shape->Bounds();
        const bool moved = std::fabs(b.l - 112) < 1e-6 && std::fabs(b.t - 96) < 1e-6 && std::fabs(b.W() - 200) < 1e-6 && std::fabs(b.H() - 100) < 1e-6;
        const bool frame = w->props["opacity"] == "50" && w->stack == 3 && w->props["show.when"] == "combat";
        const bool settings = ui->props["settings.start"] == "names.class=1;chat.fade=false;xp.segments=false";
        const std::string trail = "read=" + std::to_string(read) + " here=" + std::to_string(here) + " box " + std::to_string(b.l) + "," + std::to_string(b.t) + " " +
                                  std::to_string(b.W()) + "x" + std::to_string(b.H()) + " opacity=" + w->props["opacity"] + " stack=" + std::to_string(w->stack) +
                                  " shown=" + w->props["show.when"] + " start=" + ui->props["settings.start"];
        for (auto& o : otherStart) { if (o.second.empty()) o.first->props.erase("settings.start"); else o.first->props["settings.start"] = o.second; }
        a.selected.clear();
        a.doc.Remove(ui);
        fsys::remove_all(wow, ec);
        Check(read && here == 1 && moved && frame && settings,
              "Import from game: moves, sizes, opacity, Stack level, shown when and chosen settings from the game come back into the design by ID (newest saved settings)", trail);
    });

    // Starting values and locks (0.8): a Settings Window control's starting value and "Fixed in
    // game", and a Widget's starting / fixed settings, are carried into the addon.
    st.push_back([] {
        Document d;
        Node* w = d.Create(Level::Widget, nullptr, -1, "Panel");
        w->frameType = "Custom Element";
        w->PutProp("settings.start", "names.class=1; xp.segments=off; chat.font=Arial");
        w->PutProp("settings.fixed", "xp.segments; names.class");
        Part(d, w, "Panel Art", "", {}, false, 300, 300);
        Node* sw = d.Create(Level::Widget, nullptr, -1, "Settings");
        sw->frameType = "Settings Window";
        Node* t = Part(d, sw, "Fade toggle", "control", { { "control.kind", "toggle" }, { "control.setting", "chat.fade" },
                                                         { "control.default", "false" }, { "control.locked", "1" } });
        (void)t;
        Part(d, sw, "Art", "", {}, false, 0, 0);
        std::string lua;
        {
            namespace fsys = std::filesystem;
            std::error_code ec;
            const std::wstring addon = paths::Join(S.folder, L"LockAddon");
            fsys::remove_all(addon, ec);
            paths::EnsureDir(addon);
            sx::Doc sd;
            std::wstring err, rep;
            if (sx::FromDocument(d, sd, err)) {
                sx::Design des = sx::BuildDesign(sd, L"LockTest");
                sx::WriteDesign(des, addon, rep);
            }
            for (auto& e : fsys::recursive_directory_iterator(addon, ec))
                if (e.path().extension() == ".lua") { std::string text; paths::ReadFile(e.path().wstring(), text); lua += text; }
            if (lua.empty()) lua = "(nothing written: " + Narrow(err) + " / " + Narrow(rep).substr(0, 300) + ")";
            fsys::remove_all(addon, ec);
        }
        const bool start = lua.find("startValues = { [\"names.class\"] = 1, [\"xp.segments\"] = false, [\"chat.font\"] = \"Arial\", }") != std::string::npos;
        const bool fixed = lua.find("fixed = { \"xp.segments\", \"names.class\", }") != std::string::npos;
        const bool ctl = lua.find("bind = \"chat.fade\"") != std::string::npos && lua.find("default = false, locked = true") != std::string::npos;
        std::string around;
        if (!ctl || !start) { size_t c = lua.find("startValues"); around = c == std::string::npos ? lua.substr(0, 400) : lua.substr(c, 200); }
        Check(start && fixed && ctl, "Starting values and fixed settings: a control's starting value and lock, and a Widget's starting and fixed settings, go into the addon",
              "start=" + std::to_string(start) + " fixed=" + std::to_string(fixed) + " control=" + std::to_string(ctl) + " " + around);
    });
}

} // namespace fz::selftest::kit
