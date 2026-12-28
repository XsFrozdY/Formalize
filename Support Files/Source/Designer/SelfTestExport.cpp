// Self-test: the Export button and window (checklist 1.11), run against a fake WoW folder inside the
// test folder (never the real game): the folder is asked for and remembered, Interface\AddOns is
// found in any letter case while Data, Cache, Logs and WTF are skipped, the design name starts as the
// file's name and is remembered per file, hidden items are asked about, and Export is greyed out while
// the design has a blocker.
#include "Tools/Layouts.h"
#include "SelfTestKit.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include "Core/Json.h"
#include "Data/CheckDesign.h"
#include "Export/Export.h"
#include "Lua/PresetGen.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include <string>

namespace fz::selftest::kit {

namespace {
// The text of every file in a folder (one level) joined, for "was it written" checks.
std::string ReadAll(const std::wstring& dir) {
    std::string all;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(dir, L"*.lua").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return all;
    do {
        std::string t;
        if (paths::ReadFile(paths::Join(dir, fd.cFileName), t)) all += t;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return all;
}
} // namespace

void AddExportSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;

    st.push_back([&] {
        // A fake WoW folder: a decoy Cache\Interface\AddOns (sorted first, must be skipped) and the
        // real one two levels down in other letter case.
        const std::wstring wow = paths::Join(S.folder, L"FakeWoW Björn");
        const std::wstring decoy = paths::Join(wow, L"Cache\\Interface\\AddOns");
        const std::wstring real = paths::Join(wow, L"Game\\interface\\ADDONS");
        paths::EnsureDir(decoy);
        paths::EnsureDir(real);
        std::wstring found;
        bool finds = exporter::FindAddOns(wow, found) && paths::FileName(paths::Parent(paths::Parent(found))) == L"Game";

        // The whole Export window: folder asked (nothing remembered yet), name typed, hidden question.
        const std::string keepFolder = settings::Str("export.wowFolder");
        settings::Set("export.wowFolder", "");
        Node* hide = ByName("Name Text");
        if (!hide) hide = ByName("Health Bar");
        std::string hideId = hide ? hide->id : "";
        if (hide) hide->visible = false;
        dialogs::g_testFolder = wow;
        dialogs::g_testText = L"Self Test Export";
        dialogs::g_testConfirm = 1;
        dialogs::g_testLastQuestion.clear();
        dialogs::g_testInfo = true;
        dialogs::g_testInfoSeen.clear();
        dialogs::RunExport(w.hwnd());
        dialogs::g_testInfo = false;
        dialogs::g_testFolder.clear();
        if (Node* back = app().doc.Find(hideId)) back->visible = true;

        bool remembered = Widen(settings::Str("export.wowFolder")) == wow;
        const std::string file = Narrow(paths::FileName(app().filePath.empty() ? L"untitled" : app().filePath));
        bool nameKept = settings::Str("export.name." + file) == "Self Test Export";
        std::string written = ReadAll(paths::Join(real, L"Formalize_Addon\\Slots\\designs"));
        bool wrote = written.find("Self Test Export") != std::string::npos;
        bool off = written.find("disabled = true") != std::string::npos;
        bool asked = dialogs::g_testLastQuestion.find(L"hidden here. Deactivate them in game too?") != std::wstring::npos;
        bool decoyClean = !paths::Exists(paths::Join(decoy, L"Formalize_Addon"));
        std::wstring said = dialogs::g_testInfoSeen.empty() ? L"" : dialogs::g_testInfoSeen.back();
        bool reported = said.find(L"Addon: ") != std::wstring::npos;
        settings::Set("export.wowFolder", keepFolder);
        settings::Save();

        Check(finds && decoyClean, "Export: finds Interface\\AddOns in any letter case, skipping Data, Cache, Logs and WTF",
              Narrow(found));
        Check(remembered, "Export: asks for the WoW Forever folder once and remembers it in Support Files\\Settings");
        Check(nameKept && wrote, "Export: the design name is remembered per file", std::string(wrote ? "" : "not written ") + (nameKept ? "" : "name not kept"));
        Check(asked && off, "Export: hidden items are asked about; Yes exports them switched off",
              std::string(asked ? "" : "not asked ") + (off ? "" : "not off"));
        Check(reported, "Export: says what it did (addon installed / updated / up to date, and the design)", Narrow(said.substr(0, 80)));

        // A list before exporting: every item and what it becomes; a blocker greys Export out.
        auto lines = exporter::Describe(app().doc);
        int items = CountNodes();
        bool listed = (int)lines.size() == items;
        Node* bar = ByName("Health Bar");
        std::string barId = bar ? bar->id : "";
        std::vector<PathPoint> keepPts;
        if (bar && bar->shape) { keepPts = bar->shape->points; bar->shape->points.resize(2); bar->shape->closed = false; }
        bool blocked = false;
        for (auto& f : CheckDesign(app().doc)) if (f.severity == Finding::Blocker) blocked = true;
        RedrawWindow(w.toolbar.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        bool greyed = false;
        for (auto& h : w.toolbar.ui.Hits()) if (h.id == "icon:export") greyed = !h.enabled;
        if (Node* b2 = app().doc.Find(barId); b2 && b2->shape) { b2->shape->points = keepPts; b2->shape->closed = true; }
        RedrawWindow(w.toolbar.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        bool backOn = false;
        for (auto& h : w.toolbar.ui.Hits()) if (h.id == "icon:export") backOn = h.enabled;
        Check(listed && blocked && greyed && backOn, "Export: a list of what everything becomes; greyed out while there is a blocker",
              std::to_string(lines.size()) + " lines for " + std::to_string(items) + (blocked ? "" : ", no blocker") +
              (greyed ? "" : ", not greyed") + (backOn ? "" : ", not back on"));
    });

    // The built-in preset generator (1.15): writes the Element catalogue; a second run replaces only its own
    // files (listed in generated_by_formalize.txt) and keeps anything the user put in the folder.
    st.push_back([&] {
        const std::wstring out = paths::Join(S.folder, L"Generated\\Presets\\Elements");
        std::string log;
        int rc = presetgen::Run(out, log);
        std::string list;
        paths::ReadFile(paths::Join(out, L"generated_by_formalize.txt"), list);
        int files = 0;
        for (char c : list) if (c == '\n') ++files;
        const std::wstring mine = paths::Join(out, L"3 Texts\\My Own Text.fpf");
        paths::WriteFileAtomic(mine, "{}");
        const std::wstring blade = paths::Join(out, L"1 Frames\\1 Unit Frames\\001 Player Frame - Plume.fpf");
        paths::WriteFileAtomic(blade, "changed");
        std::string log2;
        int rc2 = presetgen::Run(out, log2);
        std::string back;
        paths::ReadFile(blade, back);
        Check(rc == 0 && rc2 == 0 && files >= 500 && paths::Exists(mine) && back.size() > 100 && back != "changed",
              "Preset generator: writes the Element catalogue (" + std::to_string(files) + " files); a new run replaces its own and keeps yours",
              log.substr(0, 200) + log2.substr(0, 200));
        // ... and the complete UIs, each Static and Animated, as Store packages: one UI with a Pack, six pack groups,
        // the three layouts, read without repairs.
        int good = 0;
        std::string why;
        std::vector<std::wstring> all;
        for (const wchar_t* fam : { L"Slant", L"Crest", L"Halo", L"Plume", L"Facet", L"Vesper", L"Bastion", L"Rift", L"Minimal", L"Healer", L"Tank", L"PvP", L"Refined",
                                    L"Context", L"Ultrawide", L"Superwide", L"Small Screen" })
            for (const wchar_t* v : { L" Static", L" Animated" }) all.push_back(std::wstring(fam) + v);
        for (const std::wstring& fam : all) {
            const std::wstring pkg = paths::Support(L"Presets\\Store\\" + fam);
            std::string text, info;
            Document doc;
            Json j;
            if (!paths::ReadFile(paths::Join(pkg, L"design.fpf"), text) || !Json::Parse(text, j) || !doc.FromJson(j, why)) { why += Narrow(fam) + " unreadable; "; continue; }
            paths::ReadFile(paths::Join(pkg, L"info.txt"), info);
            const Node* ui = doc.roots.size() == 1 ? doc.roots[0].get() : nullptr;
            if (!ui || ui->level != Level::UI || ui->Prop("pack") != "ui" || ui->children.size() != 6) { why += Narrow(fam) + " tree; "; continue; }
            std::string names;
            for (const auto& e : layouts::Of(ui)) names += e.name + ";";
            if (names.rfind("Blizzard;Stacked Narrow;Stacked Wide;", 0) != 0) { why += Narrow(fam) + " layouts; "; continue; }
            if (info.find("Name: ") == std::string::npos || info.find("Packs: ") == std::string::npos) { why += Narrow(fam) + " info.txt; "; continue; }
            ++good;
        }
        Check(good == (int)all.size(), "Full UIs: all 18, each Static and Animated, are Store packages with packs and the three layouts", why);
        // ... and the data catalogues, the same as the ones shipped in Support Files\Data.
        int same = 0;
        std::string differ;
        for (const wchar_t* c : { L"text_sources.txt", L"bar_sources.txt", L"settings_sections.txt", L"setting_keys.txt", L"frame_types.txt" }) {
            std::string made, shipped;
            paths::ReadFile(paths::Join(paths::Parent(paths::Parent(out)), std::wstring(L"Data\\") + c), made);
            paths::ReadFile(paths::Support(std::wstring(L"Data\\") + c), shipped);
            if (!made.empty() && made == shipped) ++same; else differ += Narrow(c) + " ";
        }
        Check(same == 5, "Preset generator: writes the five data catalogues (texts, bars, settings sections, setting keys, frame types)", differ);
    });

    // Presets and Share (1.4, 1.12): the Presets button lists the Store packages and your own, and opens one as a new
    // project; Share is refused while a UI has no Pack, then writes design.fpf, a 960 x 540 thumbnail and info.txt.
    st.push_back([&] {
        const std::wstring keep = paths::Join(S.folder, L"before_presets.fpf"), keepPath = app().filePath;
        paths::WriteFileAtomic(keep, app().doc.ToJson().Dump());
        dialogs::g_testNoOpen = true;
        const std::string blade = Narrow(paths::Join(paths::Support(L"Presets\\Store\\Slant Static"), L"design.fpf"));
        dialogs::g_testUnsaved = (int)dialogs::Unsaved::Clear;
        g_menuTestPick = blade;
        ClickButton(w.toolbar, "presets");
        dialogs::g_testUnsaved = -1;
        int store = 0;
        bool ownHeader = false, inStore = false;
        std::vector<std::wstring> titles;
        for (const MenuItem& m : g_menuTestSeen) {
            if (m.header) titles.push_back(m.label);
            if (m.header) { inStore = m.label == L"Shipped with Formalize"; ownHeader |= m.label == L"Your own"; continue; }
            if (inStore && m.value.size() > 10 && m.value.rfind("design.fpf") == m.value.size() - 10) ++store;
        }
        Node* ui = app().doc.roots.size() == 1 ? app().doc.roots[0].get() : nullptr;
        const bool opened = ui && ui->name == "Slant Static" && app().filePath.empty();
        int shipped = 0;   // (as many as there are)
        WIN32_FIND_DATAW f;
        const HANDLE h = FindFirstFileW(paths::Support(L"Presets\\Store\\*").c_str(), &f);
        if (h != INVALID_HANDLE_VALUE) {
            do shipped += f.cFileName[0] != L'.' && paths::Exists(paths::Join(paths::Support(L"Presets\\Store"), std::wstring(f.cFileName) + L"\\design.fpf")); while (FindNextFileW(h, &f));
            FindClose(h);
        }
        Check(store > 0 && store == shipped && ownHeader && opened, "Presets: lists the Store packages and your own; a pick opens as a new, unsaved project",
              std::to_string(store) + " in the Store" + (ownHeader ? "" : ", no Your own") + (opened ? "" : ", not opened"));

        const std::vector<std::wstring> wanted = { L"Downloaded from the store", L"Your own", L"Shipped with Formalize" };
        Check(titles == wanted, "Presets: downloads from the store stand on top, then your own, then what Formalize ships", std::to_string(titles.size()) + " groups");

        // Share gate: a UI without a Pack is named and nothing is written
        const std::wstring dir = paths::Join(paths::Support(L"Shared"), L"Self Test Package");
        bool refused = false;
        if (ui) {
            ui->props["pack"] = "none";
            dialogs::g_testTexts = { L"Self Test Package", L"Self Test", L"Made by the self-test." };
            ClickButton(w.toolbar, "share");
            refused = app().status.find(L"Slant Static") != std::wstring::npos && !paths::Exists(dir);
            ui->props["pack"] = "ui";
        }
        dialogs::g_testTexts = { L"Self Test Package", L"Self Test", L"Made by the self-test." };
        ClickButton(w.toolbar, "share");
        dialogs::g_testTexts.clear();
        std::string png, info, design;
        paths::ReadFile(paths::Join(dir, L"thumbnail.png"), png);
        paths::ReadFile(paths::Join(dir, L"info.txt"), info);
        paths::ReadFile(paths::Join(dir, L"design.fpf"), design);
        auto be32 = [&](size_t at) { return png.size() >= at + 4 ? ((unsigned char)png[at] << 24 | (unsigned char)png[at + 1] << 16 | (unsigned char)png[at + 2] << 8 | (unsigned char)png[at + 3]) : 0; };
        const bool sized = png.size() > 1000 && be32(16) == 960 && be32(20) == 540;
        Json j;
        Document back;
        std::string err;
        const bool reads = Json::Parse(design, j) && back.FromJson(j, err) && back.roots.size() == 1;
        bool fields = true;
        for (const char* f : { "Name: Self Test Package", "Format: ", "Date: ", "Author: Self Test", "Description: Made by the self-test.",
                               "Player Frame (Player Frame)", "Packs: Slant Static (UI); UF Pack (UF Pack)" })
            if (info.find(f) == std::string::npos) fields = false;
        g_menuTestPick = "#open";
        ClickButton(w.toolbar, "presets");
        bool listed = false;
        for (const MenuItem& m : g_menuTestSeen) listed |= m.label == L"Self Test Package";
        Check(refused && sized && reads && fields && listed, "Share: refused until every UI has a Pack, then writes design.fpf, thumbnail.png (960 x 540) and info.txt, listed under Your own",
              std::string(refused ? "" : "not refused; ") + (sized ? "" : "thumbnail size; ") + (reads ? "" : "design; ") + (fields ? "" : "info: " + info.substr(0, 160) + "; ") + (listed ? "" : "not listed"));
        for (const wchar_t* f : { L"design.fpf", L"thumbnail.png", L"info.txt" }) DeleteFileW(paths::Join(dir, f).c_str());
        RemoveDirectoryW(dir.c_str());
        dialogs::g_testNoOpen = false;
        app().Load(keep);
        app().filePath = keepPath;
        app().hist.Reset();
    });
}

} // namespace fz::selftest::kit
