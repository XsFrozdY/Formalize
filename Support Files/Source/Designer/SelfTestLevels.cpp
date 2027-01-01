// Self-test steps (--selftest) for the five levels (checklist 0.8): Components come in two kinds
// (Visual / Action), Effects too (Effect / Support Effect); only Components (and Support Effects)
// hold a drawn shape, one each, and a file that puts one elsewhere is mended on load; and a level
// can be skipped (a Widget straight in a UI) through export into the addon.
#include "SelfTestKit.h"
#include "Core/Trace.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Export/Layout/Model.h"
#include "Core/Ids.h"
#include "Export/Export.h"
#include <filesystem>
#include <set>

namespace fz::selftest::kit {

void AddLevelSteps() {
    FZ_TRACE();
    auto& st = S.steps;
    // The .fpf format (Part 2): versioned, unknown keys kept and saved again, a newer version still
    // read, and everything new from the start (stack levels, anchors, per-line stretch, Effects and
    // Support Effects, timelines and keyframes, triggers, pack info, author) comes back as it was.
    st.push_back([] {
        const char* file = R"({ "format": "Formalize Project File", "version": 7, "fromTheFuture": { "a": 1 },
          "screen": { "res": 1440, "aspect": "21:9", "width": 3360, "height": 1440 },
          "props": { "pack": "ui" },
          "tree": [
            { "id": "Ui0000F1", "level": "ui", "name": "Round Trip", "frameType": "UI", "nodeFuture": "kept", "stack": 3,
              "props": { "author": "Ann Example", "pack": "ui", "anchor.point": "BOTTOMRIGHT", "anchor.x": "-12" },
              "children": [
                { "id": "Wd0000F1", "level": "widget", "name": "W", "frameType": "Player Unit Frame",
                  "props": { "anim.mode": "loop", "anim.start": "0", "anim.stop": "1500", "anim.key.opacity": "0:100:ease;750:20:bezier;1500:100:hold",
                             "trigger.kind": "event", "trigger.event": "casting", "logic.stack.1": "if|self|casting|run once" },
                  "children": [
                    { "id": "Cp0000F1", "level": "component", "name": "C", "frameType": "Health Bar",
                      "props": { "stretch.line.0": "fit", "stretch.line.1": "fixed" },
                      "shape": { "closed": true, "points": [ {"p":[0,0]}, {"p":[40,0]}, {"p":[40,10]} ] },
                      "children": [
                        { "id": "Fx0000F1", "level": "effect", "name": "Glow", "props": { "effect.kind": "glow", "effect.region": "bound", "glow.size": "6" } },
                        { "id": "Fx0000F2", "level": "effect", "name": "Particles", "kind": "support", "props": { "effect.kind": "particles" },
                          "shape": { "closed": true, "points": [ {"p":[0,0]}, {"p":[2,0]}, {"p":[2,2]} ] } }
                      ] }
                  ] }
              ] }
          ] })";
        Json in;
        std::string why;
        const bool parsed = Json::Parse(file, in, &why);
        Document d;
        const bool loaded = parsed && d.FromJson(in, why);
        Json out = d.ToJson();
        Document d2;
        std::string why2;
        const bool again = d2.FromJson(out, why2);
        const std::string text = d2.ToJson().Dump();
        auto has = [&](const char* needle) { return text.find(needle) != std::string::npos; };
        Check(loaded && again && out.Get("version").AsInt(0) >= 1, "File format: .fpf is versioned, and a newer version is still read", why + why2);
        Check(has("\"fromTheFuture\"") && has("\"nodeFuture\""), "File format: unknown keys (file and element) are kept and saved again");
        Check(has("\"stack\": 3") && has("\"anchor.point\": \"BOTTOMRIGHT\"") && has("\"stretch.line.1\": \"fixed\""),
              "File format: stack levels, anchors and per-line stretch survive save and load");
        Check(has("\"effect.kind\": \"glow\"") && has("\"kind\": \"support\"") && has("\"anim.key.opacity\"") && has("\"trigger.event\": \"casting\"") && has("\"logic.stack.1\""),
              "File format: Effects, Support Effects, timelines, keyframes, triggers and logic stacks survive save and load");
        Check(has("\"author\": \"Ann Example\"") && has("\"pack\": \"ui\"") && has("\"res\": 1440") && has("\"aspect\": \"21:9\""),
              "File format: pack info, author and the document's resolution and aspect survive save and load");
    });
    st.push_back([] {
        App& ap = app();
        const Json keep = ap.doc.ToJson();
        std::string trail;
        // 1. The kinds, as the file keeps them.
        const char* file = R"({ "format": "Formalize Project File", "version": 1,
          "screen": { "res": 1080, "aspect": "16:9", "width": 1920, "height": 1080 },
          "tree": [
            { "id": "Ui00000A", "level": "ui", "name": "Levels", "frameType": "UI", "props": { "author": "Ann Example" },
              "shape": { "closed": true, "points": [ {"p":[0,0]}, {"p":[10,0]}, {"p":[10,10]} ] },
              "children": [
              { "id": "Wd00000A", "level": "widget", "name": "Straight In The UI", "frameType": "Player Frame",
                "shape": { "closed": true, "points": [ {"p":[20,20]}, {"p":[60,20]}, {"p":[60,40]}, {"p":[20,40]} ] },
                "children": [
                { "id": "Cp00000A", "level": "component", "kind": "visual", "name": "Look", "props": { "role": "picture" },
                  "shape": { "closed": true, "points": [ {"p":[100,100]}, {"p":[200,100]}, {"p":[200,140]}, {"p":[100,140]} ] },
                  "children": [
                    { "id": "Fx00000A", "level": "effect", "kind": "effect", "name": "Glow",
                      "shape": { "closed": true, "points": [ {"p":[0,0]}, {"p":[5,0]}, {"p":[5,5]} ] } },
                    { "id": "Fx00000B", "level": "effect", "kind": "support", "name": "Spark",
                      "shape": { "closed": true, "points": [ {"p":[0,0]}, {"p":[3,0]}, {"p":[3,3]} ] } } ] },
                { "id": "Cp00000B", "level": "component", "kind": "action", "name": "Health", "props": { "role": "bar", "bar.source": "uf.player.health" },
                  "shape": { "closed": true, "points": [ {"p":[100,150]}, {"p":[300,150]}, {"p":[300,170]}, {"p":[100,170]} ] } } ] },
              { "id": "Wn00000A", "level": "window", "name": "A Window", "frameType": "Window", "children": [
                { "id": "Wd00000B", "level": "widget", "name": "In The Window", "frameType": "Target Frame", "children": [
                  { "id": "Cp00000C", "level": "component", "kind": "action", "name": "Target Health", "props": { "role": "bar", "bar.source": "uf.target.health" },
                    "shape": { "closed": true, "points": [ {"p":[400,150]}, {"p":[600,150]}, {"p":[600,170]}, {"p":[400,170]} ] } } ] } ] } ] } ] })";
        std::string why;
        Json j;
        const bool parsed = Json::Parse(file, j, &why);
        const bool loaded = parsed && ap.doc.FromJson(j, why);
        auto find = [&](const std::string& name) { Node* r = nullptr; ap.doc.Walk([&](Node* n) { if (!r && n->name == name) r = n; }); return r; };
        Node* look = find("Look"); Node* health = find("Health"); Node* glow = find("Glow"); Node* spark = find("Spark");
        const bool kinds = look && health && glow && spark && !look->action && health->action && !glow->support && spark->support &&
                           look->KindLabel() == "Visual Component" && health->KindLabel() == "Action Component" &&
                           glow->KindLabel() == "Effect" && spark->KindLabel() == "Support Effect";
        // the kinds survive a save and load
        Json again = ap.doc.ToJson();
        const std::string text = again.Dump(true);
        const bool kept = text.find("\"kind\": \"visual\"") != std::string::npos && text.find("\"kind\": \"action\"") != std::string::npos &&
                          text.find("\"kind\": \"support\"") != std::string::npos && text.find("\"kind\": \"effect\"") != std::string::npos;
        trail += std::string(loaded ? "" : "not loaded: " + why + " ") + (kinds ? "" : "kinds ") + (kept ? "" : "kinds not saved ");
        Check(loaded && kinds && kept, "Levels: Components are Visual or Action, Effects are Effects or Support Effects, kept in the file", trail);

        // 2. Only Components (and Support Effects) hold a shape: the shapes on the UI, the Widget
        // and the plain Effect were moved into Components / a Support Effect, none was lost.
        int onContainers = 0, comps = 0;
        ap.doc.Walk([&](Node* n) {
            if (n->shape && n->level != Level::Component && !(n->level == Level::Effect && n->support)) ++onContainers;
            if (n->shape) ++comps;
        });
        Node* w = find("Straight In The UI");
        bool widgetShapeIn = false;
        if (w)
            for (auto& c : w->children)
                if (c->level == Level::Component && c->shape && !c->action && c->shape->points.size() == 4 && c->shape->points[0].p.x == 20) widgetShapeIn = true;
        const bool glowMoved = glow && !glow->shape;
        Check(onContainers == 0 && comps == 7 && widgetShapeIn && glowMoved,
              "Levels: only Components hold a shape, one each; a file's shape on a UI, Widget or Effect moves into a new Visual Component / Support Effect, none lost",
              "on containers " + std::to_string(onContainers) + ", shapes " + std::to_string(comps) + (widgetShapeIn ? "" : " widget shape not in a Visual Component") + (glowMoved ? "" : " glow kept its shape"));

        // 3. A level can be skipped: the Widget straight in the UI and the one in a Window both reach the addon.
        ap.doc.FromJson(j, why);
        std::string lua;
        {
            namespace fsys = std::filesystem;
            std::error_code ec;
            const std::wstring addon = paths::Join(S.folder, L"LevelsAddon");
            fsys::remove_all(addon, ec);
            paths::EnsureDir(addon);
            sx::Doc sd;
            std::wstring err, rep;
            if (sx::FromDocument(ap.doc, sd, err)) {
                sx::Design des = sx::BuildDesign(sd, L"LevelsTest");
                sx::WriteDesign(des, addon, rep);
            }
            for (auto& e : fsys::recursive_directory_iterator(addon, ec))
                if (e.path().extension() == ".lua") { std::string t; paths::ReadFile(e.path().wstring(), t); lua += t; }
            if (lua.empty()) lua = "(nothing written: " + Narrow(err) + " / " + Narrow(rep).substr(0, 300) + ")";
            fsys::remove_all(addon, ec);
        }
        const bool skipped = lua.find("Straight In The UI") != std::string::npos && lua.find("In The Window") != std::string::npos;
        // 4. IDs (0.7): kept through a rename, carried into the addon, one of a kind.
        {
            Node* h = find("Health");
            const std::string before = h ? h->id : "";
            if (h) h->name = "Renamed Health";   // (no undo step: the test project never enters the history)
            Node* h2 = find("Renamed Health");
            const bool renameKeeps = h2 && h2->id == before && before == "Cp00000B";
            const bool exported = lua.find("fzid = \"Cp00000B\"") != std::string::npos && lua.find("fzid = \"Wd00000A\"") != std::string::npos;
            int fresh = 0;
            bool allValid = true;
            std::set<std::string> ids;
            ap.doc.Walk([&](Node* n) { if (!IsValidId(n->id)) allValid = false; ids.insert(n->id); ++fresh; });
            const bool unique = (int)ids.size() == fresh;
            // a file with the same ID twice: the second gets a new one
            std::string dupFile = file;
            const size_t at = dupFile.find("\"Cp00000C\"");
            if (at != std::string::npos) dupFile.replace(at, 10, "\"Cp00000B\"");
            Json dj;
            Json::Parse(dupFile, dj);
            ap.doc.FromJson(dj, why);
            Node* first = find("Health"); Node* second = find("Target Health");
            const bool dupFixed = first && second && first->id == "Cp00000B" && second->id != "Cp00000B" && IsValidId(second->id);
            Check(renameKeeps && exported && allValid && unique && dupFixed,
                  "IDs: 8 characters of 0-9 a-z A-Z, kept through a rename, carried into the addon (fzid), one of a kind (a repeated ID in a file is made new)",
                  std::string(renameKeeps ? "" : "rename changed it ") + (exported ? "" : "not in the addon ") + (allValid ? "" : "invalid ") + (unique ? "" : "repeated ") + (dupFixed ? "" : "duplicate kept"));
        }
        Check(skipped, "Levels: a Widget can sit straight in a UI (no Window); it is exported like one in a Window",
              skipped ? "" : lua.substr(0, 300));
        const bool author = lua.find("author = \"Ann Example\"") != std::string::npos;
        Check(author, "Export: a UI's \"Made by\" goes into the addon (author), for \"Everything by ...\"", author ? "" : lua.substr(0, 300));
        ap.doc.FromJson(keep, why);
        ap.Refresh();
    });
}

// One Lua check's result: passes when it exited 0, printed its tally and no FAIL line.
void CheckLuaResult(int rc, const std::wstring& out, const std::string& name) {
    std::string text, fails;
    paths::ReadFile(out, text);
    for (auto& l : Split(text, '\n')) if (l.rfind("FAIL", 0) == 0) fails += l + "; ";
    const size_t at = text.find(" passed, ");
    std::string tally = at == std::string::npos ? "" : text.substr(text.rfind('\n', at) + 1, text.find('\n', at) - text.rfind('\n', at) - 1);
    Check(rc == 0 && fails.empty() && at != std::string::npos, name, Trim(tally) + " " + fails + (rc == -2 ? "timed out" : ""));
}

void AddAddonCheckSteps() {
    FZ_TRACE();
    auto& st = S.steps;
    // The addon's own offline checks (Build\Test\lua): starting values the player changes in game
    // (Adjust), Formalize's own icons as vector, and choosing what's active.
    st.push_back([] {
        const std::wstring rootDir = Root();
        const std::wstring lua = paths::Join(rootDir, L"Build\\Tools\\lua.exe");
        if (!paths::Exists(lua)) { Check(false, "Addon checks: Build\\Tools\\lua.exe is missing"); return; }
        const std::wstring addon = paths::Support(L"Addon\\Formalize_Addon");
        // (check_load runs the stub game on the design this self-test exported)
        const std::wstring exported = paths::Join(S.folder, L"FakeWoW Bj\u00F6rn\\Game\\interface\\ADDONS\\Formalize_Addon\\Export.lua");
        std::vector<RunJob> jobs;
        std::vector<std::string> names;
        for (const wchar_t* t : { L"check_controls", L"check_scrolldrag", L"check_questdoor", L"check_banktabs", L"check_aurasealed", L"check_healshield", L"check_threat", L"check_bagspace", L"check_fonts", L"check_sources", L"check_fxplay", L"check_damage", L"check_logic", L"check_tabs", L"check_adjust", L"check_icons", L"check_choose", L"check_menu", L"check_core", L"check_social", L"check_fct", L"check_barfx", L"check_nativebars", L"check_barlayout", L"check_settingkeys", L"check_bags", L"check_recipes", L"check_flightmap", L"check_cdtracker", L"check_mapexplore", L"check_keyaction", L"check_chat", L"check_meter", L"check_auras", L"check_merchant", L"check_nav", L"check_journal", L"check_questauto", L"check_questtip", L"check_reward", L"check_flight", L"check_palette", L"check_motion", L"check_gameanim", L"check_questie", L"check_fade", L"check_keybind", L"check_bugswin", L"check_raid", L"check_groupfinder", L"check_alts", L"check_durability", L"check_profcd", L"check_craftbar", L"check_tippos", L"check_wardrobe", L"check_containers", L"check_questhelper", L"check_questlevels", L"check_rates", L"check_shopping", L"check_gearscore", L"check_questtext", L"check_inspect", L"check_testlist", L"check_windowskin", L"check_cover", L"check_casts", L"check_uiorder", L"check_maplog", L"check_together", L"check_gamewins", L"check_turnin", L"check_hits", L"check_addonbox", L"check_grouprange", L"check_groupmarks", L"check_reveal", L"check_ping", L"check_oldnames", L"check_chatline", L"check_pet", L"check_nameplates", L"check_ask", L"check_castgrow", L"check_lagqueue", L"check_peticons", L"check_load", L"check_secret", L"check_taint", L"check_blizzard", L"check_combat", L"check_status", L"check_guarded", L"check_testmode", L"check_proclaim", L"check_hpdanger", L"check_unitclick", L"check_unittip", L"check_quartz", L"check_frameauras", L"check_nativegroup", L"check_idle", L"check_raidcd", L"check_minimapload" }) {
            const std::wstring out = paths::Join(S.folder, std::wstring(t) + L".txt");
            std::wstring args = L"\"" + paths::Join(rootDir, std::wstring(L"Build\\Test\\lua\\") + t + L".lua") + L"\" \"" + addon + L"\"";
            if (std::wstring(t) == L"check_settingkeys") args += L" \"" + paths::Support(L"Data\\setting_keys.txt") + L"\"";
            if (std::wstring(t) == L"check_windowskin") {   // the Designer's window table and frame types
                args += L" \"" + exported + L"\" \"" + paths::Join(rootDir, L"Formalize Designer\\Support Files\\Source\\Designer\\Export\\Layout\\Parts\\Skins.cpp") +
                        L"\" \"" + paths::Support(L"Data\\frame_types.txt") + L"\"";
            }
            if (std::wstring(t) == L"check_questdoor" || std::wstring(t) == L"check_banktabs" || std::wstring(t) == L"check_gamewins" || std::wstring(t) == L"check_load" || std::wstring(t) == L"check_secret" || std::wstring(t) == L"check_taint" || std::wstring(t) == L"check_blizzard" || std::wstring(t) == L"check_combat" || std::wstring(t) == L"check_status" || std::wstring(t) == L"check_guarded" || std::wstring(t) == L"check_testmode" || std::wstring(t) == L"check_proclaim" || std::wstring(t) == L"check_hpdanger" || std::wstring(t) == L"check_unitclick" || std::wstring(t) == L"check_unittip" || std::wstring(t) == L"check_quartz" || std::wstring(t) == L"check_frameauras" || std::wstring(t) == L"check_nativegroup") {
                if (!paths::Exists(exported)) { Check(false, "Addon checks: " + Narrow(t) + ".lua has the self-test's export", Narrow(exported)); continue; }
                args += L" \"" + exported + L"\"";
            }
            jobs.push_back({ args, out });
            names.push_back("Addon checks: " + Narrow(t) + ".lua passes");
        }
        // the combat log on the three kinds of client: with its own meter, refusing, allowing
        for (const wchar_t* mode : { L"meter", L"refuse", L"allow" }) {
            const std::wstring out = paths::Join(S.folder, std::wstring(L"check_cleu_") + mode + L".txt");
            const std::wstring args = L"\"" + paths::Join(rootDir, L"Build\\Test\\lua\\check_cleu.lua") + L"\" \"" + addon + L"\" " + mode;
            jobs.push_back({ args, out });
            names.push_back("Addon checks: the combat log is never asked for where the client refuses it (" + Narrow(mode) + ")");
        }
        // the meter's sessions, with the numbers from the combat log and from the game's own meter
        for (const wchar_t* from : { L"log", L"game" }) {
            const std::wstring out = paths::Join(S.folder, std::wstring(L"check_sessions_") + from + L".txt");
            jobs.push_back({ L"\"" + paths::Join(rootDir, L"Build\\Test\\lua\\check_sessions.lua") + L"\" \"" + addon + L"\" " + from, out });
            names.push_back("Addon checks: the damage meter's sessions, resets and limits (" + Narrow(from) + ")");
        }
        // all side by side, then each one's result in order
        const std::vector<int> rcs = RunManyToFiles(lua, jobs, L"addon checks");
        for (size_t i = 0; i < jobs.size(); ++i) CheckLuaResult(rcs[i], jobs[i].outFile, names[i]);
    });
    // A whole shipped UI (the preset the tests run on) exported to a fake WoW folder of its own:
    // every button works, and starting a fight hides nothing (checklist 4.1).
    st.push_back([] {
        const std::wstring rootDir = Root();
        const std::wstring lua = paths::Join(rootDir, L"Build\\Tools\\lua.exe");
        const std::wstring preset = S.project;
        if (!paths::Exists(lua) || !paths::Exists(preset)) { Check(false, "Whole UI: the preset and lua.exe are there", Narrow(preset)); return; }
        const std::wstring wow = paths::Join(S.folder, L"FakeWoW Whole");
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(paths::Join(wow, L"Game\\Interface\\AddOns")), ec);
        const int erc = exporter::Silent(preset, wow, L"Whole UI");
        const std::wstring exported = paths::Join(wow, L"Game\\Interface\\AddOns\\Formalize_Addon\\Export.lua");
        Check(erc == 0 && paths::Exists(exported), "Whole UI: the preset exports with no reason it can't (no control that does nothing)");
        if (!paths::Exists(exported)) return;
        const std::wstring addon = paths::Support(L"Addon\\Formalize_Addon");
        const std::wstring build = paths::Join(rootDir, L"Formalize Designer\\Support Files\\Source\\Designer\\Export\\Layout\\Parts\\ButtonActions.cpp");
        std::vector<RunJob> jobs;
        std::vector<std::string> names;
        for (const wchar_t* t : { L"check_render", L"check_ingame", L"check_ingameart", L"check_ingamewindows", L"check_skins", L"check_buttons", L"check_combat", L"check_taint", L"check_secret", L"check_quests", L"check_guarded", L"check_testmode", L"check_proclaim", L"check_pressed", L"check_ammo", L"check_cooldowns", L"check_leftofone" }) {
            const std::wstring out = paths::Join(S.folder, std::wstring(L"whole_") + t + L".txt");
            std::wstring args = L"\"" + paths::Join(rootDir, std::wstring(L"Build\\Test\\lua\\") + t + L".lua") + L"\" \"" + addon + L"\" \"" + exported + L"\"";
            if (std::wstring(t) == L"check_buttons") args += L" \"" + build + L"\"";
            jobs.push_back({ args, out });
            names.push_back("Whole UI: " + Narrow(t) + ".lua passes on the preset");
        }
        const std::vector<int> rcs = RunManyToFiles(lua, jobs, L"whole UI checks");
        for (size_t i = 0; i < jobs.size(); ++i) CheckLuaResult(rcs[i], jobs[i].outFile, names[i]);
    });
}

} // namespace fz::selftest::kit
