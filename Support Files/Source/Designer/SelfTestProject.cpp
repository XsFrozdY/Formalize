// Self-test steps (--selftest) for the Project toolbar (checklist 1.4): New asks first when
// there are unsaved changes, Save / Save As, Load Latest / Load From Disk / recent saves, and
// Undo / Redo. Dialogs answer through their self-test hooks; the user's recent list and
// projects folder are put back afterwards.
#include "SelfTestKit.h"
#include "Core/Trace.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include <cwctype>
#include <functional>

namespace fz::selftest::kit {

// Clicks a toolbar button by its icon name; false when it isn't there or is greyed out.
bool ClickButton(Panel& p, const std::string& icon) {
    RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    for (auto& h : p.ui.Hits())
        if (h.id == "icon:" + icon) {
            if (!h.enabled) return false;
            Click(p, { (h.r.l + h.r.r) / 2, (h.r.t + h.r.b) / 2 });
            return true;
        }
    return false;
}

namespace {

std::string FileText(const std::wstring& p) { std::string t; paths::ReadFile(p, t); return t; }

} // namespace

void AddProjectSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;
    CanvasPanel& c = w.canvas;

    st.push_back([&] {
        const std::wstring orig = app().filePath;
        const Json savedRecent = settings::Root().Get("recent");
        const std::string savedFolder = settings::Str("folder.projects");
        const int n0 = CountNodes();
        auto ctrl = [&](UINT vk, bool shift = false) {
            if (shift) WithKeys({ VK_CONTROL, VK_SHIFT }, [&] { Key(c, vk); });
            else WithKeys({ VK_CONTROL }, [&] { Key(c, vk); });
        };
        auto rename = [&](const std::string& from, const std::string& to) {
            if (Node* n = ByName(from)) { n->name = to; app().Changed("Rename"); }
        };

        // New with unsaved changes: Cancel keeps everything.
        rename("Health Bar", "Dirty Name");
        dialogs::g_testUnsaved = (int)dialogs::Unsaved::Cancel;
        ctrl('N');
        bool cancelKept = CountNodes() == n0 && ByName("Dirty Name") && app().hist.Dirty();

        // Undo / Redo (Ctrl+Z, Ctrl+Y, Ctrl+Shift+Z) for a rename.
        ctrl('Z');
        bool undo = ByName("Health Bar") && !ByName("Dirty Name");
        ctrl('Y');
        bool redo = ByName("Dirty Name") != nullptr;
        ctrl('Z'); ctrl('Z', true);
        bool redo2 = ByName("Dirty Name") != nullptr;
        Check(undo && redo && redo2, "Undo / Redo: Ctrl+Z, Ctrl+Y and Ctrl+Shift+Z");

        // New -> Save As: saves to the picked file, then clears.
        const std::wstring p1 = paths::Join(S.folder, L"project_saveas.fpf"), p2 = paths::Join(S.folder, L"project_save.fpf");
        DeleteFileW(p1.c_str()); DeleteFileW(p2.c_str());
        dialogs::g_testUnsaved = (int)dialogs::Unsaved::SaveAs;
        dialogs::g_testFile = p1;
        ctrl('N');
        bool savedAs = paths::Exists(p1) && FileText(p1).find("Dirty Name") != std::string::npos;
        bool cleared = CountNodes() < n0 && app().ProjectName() == L"Untitled" && !app().hist.Dirty();
        Check(cancelKept && savedAs && cleared, "New: asks first when there are unsaved changes (Cancel keeps them, Save As saves, then it clears)",
              std::string(cancelKept ? "" : "cancel ") + (savedAs ? "" : "saveas ") + (cleared ? "" : "cleared"));

        // First Save of an untitled project: asks a name, goes to the projects folder.
        settings::Set("folder.projects", Json(savedFolder));
        dialogs::g_testText = L"selftest_first_save";
        ctrl('S');
        std::wstring first = paths::Join(app().DefaultFolder(), L"selftest_first_save.fpf");
        bool firstSave = paths::Exists(first) && app().filePath == first;
        DeleteFileW(first.c_str());

        // Load Latest from the toolbar's Load menu: p1 is no longer the newest; load it from disk.
        dialogs::g_testFile = p1;
        ctrl('O');
        bool fromDisk = app().filePath == p1 && ByName("Dirty Name") != nullptr && CountNodes() == n0;
        // Save As (Ctrl+Shift+S) then Save (Ctrl+S) writes to that file.
        dialogs::g_testFile = p2;
        ctrl('S', true);
        rename("Dirty Name", "Saved Name");
        ctrl('S');
        bool saveAs = app().filePath == p2 && FileText(p2).find("Saved Name") != std::string::npos && !app().hist.Dirty();
        bool folderMade = settings::Str("folder.projects") == Narrow(paths::Parent(p2));
        // New -> Clear discards without saving.
        rename("Saved Name", "Not Saved");
        dialogs::g_testUnsaved = (int)dialogs::Unsaved::Clear;
        ctrl('N');
        bool clearOk = FileText(p2).find("Not Saved") == std::string::npos && CountNodes() < n0;
        // Load Latest through the toolbar menu: the newest save, p2.
        g_menuTestPick = "#latest";
        bool clicked = ClickButton(w.toolbar, "load");
        bool latest = clicked && app().filePath == p2 && ByName("Saved Name") != nullptr;
        // The recent list: newest first, at most 5; a recent entry loads that file.
        auto recent = settings::RecentFiles();
        bool recentOk = !recent.empty() && recent.size() <= 5 && _wcsicmp(recent[0].c_str(), p2.c_str()) == 0;
        g_menuTestPick = Narrow(p1);
        ClickButton(w.toolbar, "load");
        bool recentLoads = app().filePath == p1;
        Check(firstSave, "Save: an untitled project asks a name and goes to the projects folder");
        Check(fromDisk && saveAs && folderMade, "Save As picks the file and folder (the new default); Save (Ctrl+S) writes there; Load From Disk (Ctrl+O)",
              std::string(fromDisk ? "" : "fromdisk ") + (saveAs ? "" : "saveas ") + (folderMade ? "" : "folder"));
        Check(clearOk, "New: Clear discards the changes without saving");
        Check(latest && recentOk && recentLoads, "Load: Load Latest and the recent saves (newest first, at most 5)",
              std::string(latest ? "" : "latest ") + (recentOk ? "" : "recent ") + (recentLoads ? "" : "recent-load"));

        // 0.4: spaces and non-English letters in every path (folder, file name, remembered settings).
        {
            const std::wstring uni = paths::Join(S.folder, L"Bj\u00F6rn \u00DCn\u00EFc\u00F8d\u00E9 \u540D\u524D");
            paths::EnsureDir(uni);
            const std::wstring p3 = paths::Join(uni, L"Pr\u00F8ject \u00F1ame \u043F\u0440\u043E\u0435\u043A\u0442.fpf");
            DeleteFileW(p3.c_str());
            dialogs::g_testFile = p3;
            ctrl('S', true);
            const bool saved = paths::Exists(p3) && app().filePath == p3;
            rename(ByName("Saved Name") ? "Saved Name" : "Dirty Name", "Bj\xC3\xB6rn's Bar");
            ctrl('S');
            app().Load(orig);
            dialogs::g_testFile = p3;
            ctrl('O');
            const bool loaded = app().filePath == p3 && ByName("Bj\xC3\xB6rn's Bar") != nullptr;
            settings::Save();
            const bool remembered = settings::Str("folder.projects") == Narrow(uni) && Widen(settings::Str("folder.projects")) == uni;
            auto rec = settings::RecentFiles();
            const bool inRecent = !rec.empty() && _wcsicmp(rec[0].c_str(), p3.c_str()) == 0;
            Check(saved && loaded && remembered && inRecent, "Paths: spaces and non-English letters (\xC3\xB6, \xC3\xB1, \xD0\xBF\xD1\x80, \xE5\x90\x8D) save, load and are remembered",
                  std::string(saved ? "" : "save ") + (loaded ? "" : "load ") + (remembered ? "" : "folder ") + (inRecent ? "" : "recent"));
            app().hist.MarkSaved();
            DeleteFileW(p3.c_str());
            RemoveDirectoryW(uni.c_str());
        }

        // Put everything back: the test project, the user's recent list and projects folder.
        g_menuTestPick.clear();
        app().hist.MarkSaved();
        app().Load(orig);
        settings::Set("recent", savedRecent);
        settings::Set("folder.projects", Json(savedFolder));
        settings::Save();
        DeleteFileW(p1.c_str()); DeleteFileW(p2.c_str());
    });

    // Element menu (1.10): folder-based (re-read each time), saved selections show up, each entry
    // says what it adds, the top line says where, the inserted part is selected, one undo removes it.
    st.push_back([&] {
        const std::wstring root = paths::Support(L"Presets\\Elements"), mine = paths::Join(root, L"Selftest");
        const int n0 = CountNodes();
        Node* bar = ByName("Health Bar");
        Node* widget = bar ? bar->parent : nullptr;
        if (!bar || !widget || widget->level != Level::Widget) { Check(false, "Element menu: Health Bar in a Widget"); return; }
        const std::string wname = widget->name;
        // Save the selection as an Element (Element menu -> Save the selection as an Element...).
        app().SetSelection({ bar });
        g_menuTestPick = "#save";
        dialogs::g_testText = L"Selftest/Parts/Test Bar";
        ClickButton(w.toolbar, "element");
        app().SetSelection({ widget });
        g_menuTestPick = "#save";
        dialogs::g_testText = L"Selftest/Test Widget";
        ClickButton(w.toolbar, "element");
        const std::wstring barFile = paths::Join(mine, L"Parts\\Test Bar.fpf"), widFile = paths::Join(mine, L"Test Widget.fpf");
        bool saved = paths::Exists(barFile) && paths::Exists(widFile);

        // Insert the bar with the Health Bar selected: Components go into its Widget.
        app().SetSelection({ bar });
        g_menuTestPick = Narrow(barFile);
        ClickButton(w.toolbar, "element");
        auto seen = g_menuTestSeen;
        bool topLine = !seen.empty() && seen[0].header && seen[0].label.find(Widen(wname)) != std::wstring::npos;
        const MenuItem* entry = nullptr;
        for (auto& m : seen) if (m.label == L"Selftest")
            for (auto& s : m.sub) if (s.label == L"Parts") for (auto& e : s.sub) if (e.label == L"Test Bar") entry = &e;
        const MenuItem* wentry = nullptr;
        for (auto& m : seen) if (m.label == L"Selftest") for (auto& s : m.sub) if (s.label == L"Test Widget") wentry = &s;
        bool says = entry && entry->hint == L"Components" && wentry && wentry->hint == L"a Widget";
        bool open = false;
        for (auto& m : seen) if (m.label == L"Open the Elements folder") open = true;
        // The shipped catalogue: "1 Frames/1 Unit Frames/001 Player Frame - Slant.fpf" reads "Frames > Unit Frames >
        // Player Frame - Slant"; the digits only set the order (Frames before Bars), no label keeps them.
        bool blade = false;
        int frames = -1, bars = -1;
        std::wstring numbered;
        std::function<void(const std::vector<MenuItem>&)> walk = [&](const std::vector<MenuItem>& items) {
            for (auto& m : items) {
                if (!m.label.empty() && iswdigit(m.label[0]) && m.label.find(L' ') != std::wstring::npos &&
                    m.label.find_first_not_of(L"0123456789") == m.label.find(L' ')) numbered = m.label;
                walk(m.sub);
            }
        };
        walk(seen);
        for (size_t i = 0; i < seen.size(); ++i) {
            if (seen[i].label == L"Frames") {
                frames = int(i);
                for (auto& s : seen[i].sub) if (s.label == L"Unit Frames") for (auto& e : s.sub) if (e.label == L"Player Frame - Slant") blade = true;
            }
            if (seen[i].label == L"Bars") bars = int(i);
        }
        Check(blade && frames >= 0 && frames < bars && numbered.empty(),
              "Element menu: the shipped catalogue reads \"Frames > Unit Frames > Player Frame - Slant\", ordered by its folder numbers",
              std::string(blade ? "" : "no Player Frame - Slant ") + (frames >= 0 && frames < bars ? "" : "order ") + Narrow(numbered));
        Node* added = app().Primary();
        bool selected = added && added != bar && added->parent && added->parent->name == wname && CountNodes() == n0 + 1 + added->CountDescendants();
        app().Undo();
        bool oneUndo = CountNodes() == n0;
        // A Widget Element goes into the UI, with everything inside it; one undo removes all of it.
        int inside = 0;
        if (Node* wn = ByName(wname)) app().doc.Walk([&](Node* n) { if (wn->IsAncestorOf(n)) ++inside; });
        app().SetSelection({ ByName("Health Bar") });
        g_menuTestPick = Narrow(widFile);
        ClickButton(w.toolbar, "element");
        Node* addedW = app().Primary();
        bool widgetIn = addedW && addedW->level == Level::Widget && addedW->parent && addedW->parent->level != Level::Widget &&
                        CountNodes() == n0 + inside + 1;
        app().Undo();
        bool oneUndoW = CountNodes() == n0;
        Check(saved && entry && wentry && open, "Element menu: folder-based (3 levels), your saved parts show up, \"Open the Elements folder\"",
              std::string(saved ? "" : "not saved ") + (entry ? "" : "no bar entry ") + (wentry ? "" : "no widget entry ") + (open ? "" : "no open"));
        Check(says && topLine, "Element menu: each entry says what it adds; the top line says where it goes",
              seen.empty() ? "no menu" : Narrow(seen[0].label));
        Check(selected && oneUndo && widgetIn && oneUndoW, "Element menu: the inserted part is selected, and one undo removes all of it",
              std::string(selected ? "" : "not selected ") + (oneUndo ? "" : "undo ") + (widgetIn ? "" : "widget ") + (oneUndoW ? "" : "undo-widget"));
        // Remove the test Elements again.
        DeleteFileW(barFile.c_str()); DeleteFileW(widFile.c_str());
        RemoveDirectoryW(paths::Join(mine, L"Parts").c_str()); RemoveDirectoryW(mine.c_str());
    });
}

} // namespace fz::selftest::kit
