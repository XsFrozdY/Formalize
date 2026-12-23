// The self-test's newest parts: Tutorial Mode taken for real from start to end, the shortcuts, Store Home's
// posts with their code, the UI Builder's list, Presets' order, and an update fetched from a small server.
#include "SelfTestKit.h"
#include "Core/Net.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Shortcuts.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Store/CodeLog.h"
#include "Store/Pages.h"
#include "Store/UiBuilder.h"
#include "Store/Update.h"
#include "Ui/PopupMenu.h"
#include "Ui/Presets.h"
#include "Ui/StorePanel.h"
#include "Ui/Tutorial.h"
#include <algorithm>
#include <filesystem>
#include <set>

namespace fz::selftest::kit {

namespace {
void Draw(Panel& p) { FZ_TRACE(); RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); }
// Clicks the first control whose id begins so; scrolled into view by whoever shows it.
bool Press(Panel& p, const std::string& id) {
    FZ_TRACE();
    Draw(p);
    for (auto& h : p.ui.Hits()) if (h.id.rfind(id, 0) == 0 && h.enabled) { Click(p, { (h.r.l + h.r.r) / 2, (h.r.t + h.r.b) / 2 }); return true; }
    return false;
}
bool PressRow(const std::string& key, const std::string& id) { FZ_TRACE(); Draw(S.win->props); S.win->props.Reveal(key); return Press(S.win->props, id); }
Node* Last(Level level, const std::string& role = "") {
    FZ_TRACE();
    Node* n = nullptr;
    app().doc.Walk([&](Node* k) { if (k->level == level && (role.empty() || k->Prop("role") == role)) n = k; });
    return n;
}

// What a person does for each task of the tutorial, with the real buttons and the real mouse.
bool Do(const std::string& title, int card) {
    FZ_TRACE();
    MainWindow& w = *S.win;
    CanvasPanel& c = w.canvas;
    const Rect a = tutorial::Area();
    auto at = [&](double x, double y) { return W(a.l + a.W() * x, a.t + a.H() * y); };
    Node* comp = Last(Level::Component);
    if (title == "Navigate") { if (!ClickButton(w.toolbar, "navigate")) return false; Drag(c, { 500, 400 }, { 540, 420 }); return true; }
    if (title == "Options") return ClickButton(w.toolbar, "options") || ClickButton(w.top, "options");
    if (title == "Draw" && card == 0) { Click(c, at(0.15, 0.5)); Click(c, at(0.5, 0.15)); return true; }
    if (title == "Draw" && card == 1) { const Vec2 p = W(comp->shape->points[1].p.x, comp->shape->points[1].p.y); Mouse(c, WM_RBUTTONDOWN, p, MK_RBUTTON); Mouse(c, WM_RBUTTONUP, p); return true; }
    if (title == "Draw" && card == 4) {
        Click(c, at(0.85, 0.5)); Click(c, at(0.5, 0.8));
        const Vec2 p = W(comp->shape->points[0].p.x, comp->shape->points[0].p.y);
        Click(c, p);
        return true;
    }
    if (title == "Draw") { g_menuTestPick = "1"; return PressRow("@action", "dd:Kind"); }
    if (title == "Pathing") {
        if (!ClickButton(w.toolbar, "pathing")) return false;
        auto& pts = comp->shape->points;
        Click(c, W(pts[0].p.x, pts[0].p.y)); Click(c, W(pts[2].p.x, pts[2].p.y));
        return true;
    }
    if (title == "Stretch" && card == 0) {
        if (!ClickButton(w.toolbar, "stretch")) return false;
        const Rect b = comp->shape->Bounds();
        Drag(c, W(b.r, (b.t + b.b) / 2), W(b.r + 40, (b.t + b.b) / 2));
        return true;
    }
    if (title == "Stretch") {
        auto& pts = comp->shape->points;
        const Vec2 m = (pts[2].p + pts[3].p) * 0.5;
        g_menuTestPick = "horizontal";
        Click(c, W(m.x, m.y));
        g_menuTestPick.clear();
        return true;
    }
    if (title == "Select") {
        if (!ClickButton(w.toolbar, "select")) return false;
        const Rect b = comp->shape->Bounds();
        const Vec2 m{ (b.l + b.r) / 2 + 12, (b.t + b.b) / 2 + 8 };
        Drag(c, W(m.x, m.y), W(m.x + 30, m.y + 20));
        return true;
    }
    if (title == "Text") {
        if (!ClickButton(w.toolbar, "text")) return false;
        Click(c, at(0.1, 1.15));
        if (HWND e = SelfTestAccess::EditBox(c)) { SetWindowTextW(e, L"My bar"); SendMessageW(e, WM_KEYDOWN, VK_RETURN, 0); }
        return true;
    }
    if (title == "Elements") {
        std::error_code ec;
        std::string file;
        for (auto& f : std::filesystem::recursive_directory_iterator(paths::Support(L"Presets\\Elements"), ec))
            if (f.path().extension() == L".fpf" && f.path().wstring().find(L"Texts") != std::wstring::npos) { file = Narrow(f.path().wstring()); break; }
        g_menuTestPick = file;
        return !file.empty() && ClickButton(w.toolbar, "element");
    }
    if (title == "VFX") { g_menuTestPick = "sparkles"; return ClickButton(w.toolbar, "vfx"); }
    if (title == "Timeline") return PressRow("x", "key:x");
    if (title == "Preview and Live") return Press(c, "mode:preview");
    return false;
}
} // namespace

void AddHomeSteps() {
    FZ_TRACE();
    auto& st = S.steps;

    // Tutorial Mode: every task done by hand, every other card read with Okay; then once more with Skip and Skip Step.
    st.push_back([] {
        MainWindow& w = *S.win;
        app().hist.MarkSaved();
        const bool codeWas = app().opt.codeMode;
        const bool asked = [&] { SelfTestAccess::PropsScroll(w.props) = 0; app().hist.MarkSaved(); return app().New(); }();
        tutorial::Start();
        const std::vector<std::string> titles = { "Navigate", "Options", "Draw", "Pathing", "Stretch", "Select", "Text", "Elements", "VFX", "Timeline", "Structure", "Preview and Live", "Project", "Presets and Store", "Uploading a Widget", "Uploading a UI" };
        std::string wrong;
        std::set<std::string> seen;
        int cards = 0, tasks = 0;
        while (tutorial::Running() && ++cards < 200) {
            const auto now = tutorial::Now();
            const std::string title = now.step < (int)titles.size() ? titles[(size_t)now.step] : "?";
            seen.insert(title);
            Draw(w.canvas); Draw(w.props); Draw(w.props); Draw(w.toolbar); Draw(w.top);
            tutorial::Tick();
            auto same = [&] { const auto n = tutorial::Now(); return tutorial::Running() && n.step == now.step && n.card == now.card; };
            if (title == "Structure" || title == "Presets and Store") {   // a canvas that isn't asked for takes no clicks
                const auto count = [] { int k = 0; app().doc.Walk([&](Node*) { ++k; }); return k; };
                const int had = count();
                app().SetTool(ToolId::Draw);
                const Rect a = tutorial::Area();
                Click(w.canvas, W(a.l + 40, a.t + 40)); Click(w.canvas, W(a.l + 140, a.t + 90));
                if (!tutorial::Locked() || count() != had || app().ActiveTool()->Busy()) wrong += title + " (the canvas isn't locked); ";
            }
            if (tutorial::IsTask()) {
                ++tasks;
                const bool did = Do(title, now.card);
                for (int i = 0; i < 3 && same() && !tutorial::Now().good; ++i) tutorial::Tick();
                if (!did || (same() && !tutorial::Now().good)) wrong += title + " " + std::to_string(now.card + 1) + (did ? " (not noticed); " : " (couldn't be done); ");
                if (title == "Draw" && now.card == 4) Shot("tutorial_draw", tutorial::GuideWindow());
                if (same() && !tutorial::Now().good) { tutorial::Skip(); continue; }
            } else if (!tutorial::TargetShown()) wrong += title + " " + std::to_string(now.card + 1) + " (its place isn't there); ";
            if (cards == 9) Shot("tutorial_window");
            if (same()) tutorial::Okay();
        }
        Shot("tutorial_done");
        Check(asked && wrong.empty() && seen.size() == titles.size() && tasks >= 13 && !tutorial::Running(), "Tutorial: every tool's task can be done as it says and is noticed, and it ends by itself",
              std::to_string(cards) + " cards, " + std::to_string(tasks) + " tasks, " + std::to_string(seen.size()) + " steps; " + wrong);
        // on its own with Skip only: every next task still finds what it needs
        app().hist.MarkSaved(); app().New();
        tutorial::Start();
        int skips = 0;
        std::string left;   // what Skip leaves undone
        while (tutorial::Running() && ++skips < 200) {
            tutorial::Tick();
            const auto now = tutorial::Now();
            if (now.step == 2 && now.card == 0) { const Rect a = tutorial::Area(); Click(w.canvas, W(a.l + 60, a.t + 60)); }   // one point, then Skip
            tutorial::Skip();
            Node* n = Last(Level::Component);
            const Shape* sh = n ? n->shape.get() : nullptr;
            if (now.step == 2 && now.card == 0 && !(sh && !sh->closed && sh->points.size() == 2)) left += "the Stroke, ";
            if (now.step == 2 && now.card == 4 && !(sh && sh->closed && sh->points.size() >= 3)) left += "the Region, ";
            if (now.step == 3 && now.card == 0 && !(sh && n->action && !sh->barPath.empty())) left += "the path, ";
            if (now.step == 6 && now.card == 0 && !Last(Level::Component, "text")) left += "the text, ";
        }
        Check(left.empty(), "Tutorial: Skip draws the Stroke, closes the Region, sets the path and writes the text itself", "left out: " + left);
        app().hist.MarkSaved(); app().New();
        tutorial::Start();
        int jumps = 0;
        tutorial::Wait(45);
        const bool waits = tutorial::Now().waiting && tutorial::Now().left > 40;
        tutorial::Okay();
        while (tutorial::Running() && ++jumps < 50) tutorial::SkipStep();
        app().hist.MarkSaved(); app().New();
        tutorial::Start();
        tutorial::SkipStep(); tutorial::SkipStep();   // Draw: the marked area
        const auto size = [] { RECT r{}; GetWindowRect(tutorial::CircleWindow(), &r); return r; };
        const RECT far_ = size();
        const bool began = IsWindowVisible(tutorial::CircleWindow());
        for (const ULONGLONG until = GetTickCount64() + 800; GetTickCount64() < until;) { Sleep(20); tutorial::Tick(); }
        const RECT near_ = size();
        const Rect area = tutorial::Area();
        const double wide = std::hypot(area.W(), area.H()) * w.canvas.zoom;
        Check(began && far_.right - far_.left > near_.right - near_.left + 300 && near_.right - near_.left >= wide, "Tutorial: a big circle closes in round what a card is about",
              std::to_string(far_.right - far_.left) + " -> " + std::to_string(near_.right - near_.left) + " px, " + std::to_string((int)wide) + " needed");
        tutorial::End();
        Check(skips == cards && jumps == (int)titles.size() - 1 && waits && !tutorial::Running(), "Tutorial: Skip, Skip Step, Wait and End Tutorial",
              std::to_string(skips) + " skips, " + std::to_string(jumps) + " steps" + (waits ? "" : ", no wait"));
        app().opt.codeMode = codeWas;
        app().hist.MarkSaved(); app().New();
        app().Load(L"D:\\WoW Addon Projects\\Formalize\\Build\\Test\\sample.fpf");
    });

    // Shortcuts: another key works at once, the old one doesn't, and a key belongs to one command only.
    st.push_back([] {
        const std::string was = shortcuts::Key("draw"), wasText = shortcuts::Key("text");
        app().SetTool(ToolId::Select);
        shortcuts::Set("draw", "K");
        const bool now = S.win->Shortcut('K', 0) && app().tool == ToolId::Draw;
        app().SetTool(ToolId::Select);
        S.win->Shortcut('P', 0);
        const bool old = app().tool == ToolId::Select;
        shortcuts::Set("text", "K");
        const bool one = shortcuts::Key("draw").empty();
        shortcuts::Set("text", wasText); shortcuts::Set("draw", was);
        app().SetTool(ToolId::Select);
        ClickButton(S.win->top, "options");
        Draw(S.win->props);
        Shot("home_options");
        ClickButton(S.win->top, "options");
        Check(now && old && one && shortcuts::Key("draw") == was, "Options: shortcuts can be changed, and a key is only ever used once", std::string(now ? "" : "new key; ") + (old ? "" : "old key; ") + (one ? "" : "twice"));
    });

    // Store Home: the posts that come with Formalize, and an update's code
    st.push_back([] {
        namespace pg = store::pages;
        const auto posts = pg::ShippedPosts();
        std::string wrong;
        std::map<std::string, int> n;
        for (auto& p : posts) {
            ++n[p.tree + "/" + p.part];
            std::string text, err;
            if (!pg::FetchPostText(p, text, err) || text.empty()) wrong += p.id + " has no text; ";
            if (p.tree != "News" && p.part == "Author Projects") wrong += p.id + " is under Author Projects; ";
            if ((p.tree == "News" || p.tree == "Change Log") && p.time.size() != 20) wrong += p.id + " has no time; ";
            if (p.tree == "Change Log") {
                std::string code;
                if (p.code.empty() || !pg::FetchPostFile(p, p.code, 64u << 20, code, err)) { wrong += p.id + " has no code; "; continue; }
                const auto files = store::codelog::Files(code);
                if (files.empty() || store::codelog::Rows(code, files[0]).empty()) wrong += p.id + "'s code can't be read; ";
            }
            if (!p.banner.empty()) { std::string pic; if (!pg::FetchPostFile(p, p.banner, 8u << 20, pic, err)) wrong += p.id + " has no banner; "; }
            for (size_t at = text.find("(posts/pictures/"); at != std::string::npos; at = text.find("(posts/pictures/", at + 1)) {
                std::string pic;
                if (!pg::FetchPostFile(p, text.substr(at + 1, text.find(')', at) - at - 1), 8u << 20, pic, err)) wrong += p.id + " lacks a picture; ";
            }
        }
        const bool filled = n["News/Designer"] == n["Change Log/Designer"] && n["News/Addon"] == n["Change Log/Addon"] && n["Change Log/Designer"] >= 17 && n["Guide/Designer"] && n["Guide/Addon"] && n["Wiki/Designer"] && n["Wiki/Addon"];
        const bool parts = pg::Parts("News").size() == 3 && pg::Parts("Guide").size() == 2 && pg::Parts("Wiki").size() == 2 && pg::Parts("Change Log").size() == 2;
        // a store that has nothing: only what comes with Formalize shows
        net::TestServer none([](const std::string&, const std::string&, const std::string&, int& status, std::string&, std::vector<std::pair<std::string, std::string>>&) { status = 404; });
        store::Config cfg = store::GetConfig();
        cfg.repo = "S/store"; cfg.branch = "main"; cfg.rawBase = "http://127.0.0.1:" + std::to_string(none.Port());
        store::SetConfigForTest(&cfg);
        StorePanel& sp = Store();
        sp.Open(S.win->hwnd());
        const auto kept = sp.posts_;
        sp.posts_ = posts;
        auto wait = [&](const std::function<bool()>& done) { const ULONGLONG until = GetTickCount64() + 6000; MSG m; while (GetTickCount64() < until) { while (PeekMessageW(&m, sp.hwnd(), 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } store::pages::Pump(); if (done() && !store::pages::Busy()) break; Sleep(5); } Draw(sp); Draw(sp); while (store::pages::Busy() && GetTickCount64() < until) Sleep(5); store::pages::Pump(); Draw(sp); };
        sp.Go(StorePanel::Page::Home);
        sp.tree_ = "News"; sp.part_ = "Designer"; sp.ClosePost();
        wait([] { return true; });
        Shot("home_news", sp.hwnd());
        sp.OpenPost("news-d16"); wait([&] { return !sp.postPieces_.empty(); }); wait([] { return true; });
        Shot("home_news_post", sp.hwnd());
        sp.OpenPost("w-tools"); wait([&] { return sp.postId_ == "w-tools" && !sp.postPieces_.empty(); });
        Shot("home_wiki", sp.hwnd());
        sp.OpenPost("log-d08"); wait([&] { return !sp.postPieces_.empty(); });
        const bool pressed = Press(sp, "btn:Code");
        wait([&] { return !sp.codeFiles_.empty(); });
        Shot("home_code_files", sp.hwnd());
        int changed = -1;
        for (int i = 0; i < (int)sp.codeFiles_.size(); ++i) if (sp.codeFiles_[(size_t)i].path.find("Geometry.cpp") != std::string::npos) changed = i;
        const bool clicked = changed >= 0 && Press(sp, "code:" + sp.codeFiles_[(size_t)changed].path);
        wait([&] { return !sp.codeRows_.empty(); });
        Shot("home_code_open", sp.hwnd());
        Check(filled && parts && wrong.empty() && pressed && clicked && !sp.codeRows_.empty(), "Store Home: News, Guides, Wiki and Change Log are filled for Designer and Addon; Code shows an update's files, a click their lines",
              std::to_string(posts.size()) + " posts; " + (filled ? "" : "not filled; ") + (parts ? "" : "parts; ") + (pressed ? "" : "no Code button; ") + (clicked ? "" : "no file; ") + wrong.substr(0, 400));
        sp.ClosePost();
        sp.posts_ = kept;

        // My Stuff has no list of what is in the game
        sp.Go(StorePanel::Page::MyStuff);
        Draw(sp);
        bool inGame = false;
        for (auto& h : sp.ui.Hits()) inGame |= h.id.find("Remove from game") != std::string::npos;
        Shot("home_my_stuff", sp.hwnd());
        // Presets: the store first
        g_menuTestSeen.clear();
        g_menuTestPick = "#nothing";
        presets::ShowPresetsMenu(S.win->hwnd(), { 10, 10, 60, 40 });
        g_menuTestPick.clear();
        const bool first = !g_menuTestSeen.empty() && g_menuTestSeen[0].value == "#store";
        // UI Builder: empty until something is added on an entry's page
        namespace b = store::builder;
        const std::wstring file = paths::Support(L"Settings\\store_builder.json");
        std::string was;
        const bool had = paths::ReadFile(file, was);
        b::Clear("");
        sp.Go(StorePanel::Page::Builder);
        Draw(sp);
        int rows = 0;
        for (auto& h : sp.ui.Hits()) rows += h.id.find("part:") != std::string::npos || h.id.find("Take off") != std::string::npos;
        Shot("home_builder_empty", sp.hwnd());
        const bool empty = b::Choices().empty() && rows == 0;
        store::Entry e; e.id = "zzE1"; e.name = "Test"; e.author = e.login = "alice"; e.section = "Unit Frames";
        e.frames.push_back({ "part0001", "Alice's Frame", "Player Frame" });
        sp.index_ = { e };
        sp.OpenEntry("zzE1");
        const bool add = Press(sp, "btn:Add to UI Builder");
        sp.Go(StorePanel::Page::Builder);
        Draw(sp);
        const bool added = add && b::Choices().size() == 1;
        Shot("home_builder", sp.hwnd());
        if (had) paths::WriteFileAtomic(file, was); else DeleteFileW(file.c_str());
        sp.index_.clear();
        sp.Go(StorePanel::Page::Generated);
        ShowWindow(sp.hwnd(), SW_HIDE);
        store::SetConfigForTest(nullptr);
        none.Stop();
        Check(!inGame && first && empty && added, "Store: Online Store leads Presets, My Stuff lists nothing from the game, the UI Builder holds only what was added on an entry's page",
              std::string(inGame ? "in game list; " : "") + (first ? "" : "presets; ") + (empty ? "" : "builder not empty; ") + (added ? "" : "add"));
    });

    // Updating: only what changed is found; a file that isn't what the store lists changes nothing
    st.push_back([] {
        const std::wstring repo = paths::Join(S.folder, L"UpdateRepo"), next = paths::Join(S.folder, L"UpdateNew");
        std::error_code ec;
        std::filesystem::remove_all(repo, ec); std::filesystem::remove_all(next, ec);
        const std::wstring sup = paths::Join(next, L"Support Files");
        for (const wchar_t* d : { L"Data", L"Icons", L"Addon" }) { paths::EnsureDir(paths::Join(sup, d)); std::filesystem::copy(paths::Support(d), paths::Join(sup, d), std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec); }
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        CopyFileW(exe, paths::Join(next, L"Formalize Designer.exe").c_str(), FALSE);
        const std::wstring one = paths::Join(sup, L"Addon\\Formalize_Addon\\Extras.lua");
        std::string text, log, err;
        paths::ReadFile(one, text);
        paths::WriteFileAtomic(one, text + "-- new\n");
        const TestKey key;   // (the store signs its updates)
        const bool made = update::Make(next, repo, log);
        bool broken = true;
        net::TestServer srv([&](const std::string&, const std::string& path, const std::string&, int& status, std::string& reply, std::vector<std::pair<std::string, std::string>>&) {
            const size_t at = path.find("/update/");
            status = at != std::string::npos && paths::ReadFile(paths::Join(repo, Widen(path.substr(at + 1))), reply) ? 200 : 404;
            if (broken && path.find("/files/") != std::string::npos) reply = "something else";
        });
        store::Config cfg = store::GetConfig();
        cfg.repo = "S/store"; cfg.branch = "main"; cfg.rawBase = "http://127.0.0.1:" + std::to_string(srv.Port());
        store::SetConfigForTest(&cfg);
        update::Plan plan;
        const bool found = update::Check(plan, err);
        int files = 0; std::string which;
        for (auto& p : plan.parts) for (auto& f : p.files) { ++files; which += p.key + ":" + f.path + " "; }
        const std::wstring mine = paths::Support(L"Addon\\Formalize_Addon\\Extras.lua");
        std::string before, after, why;
        paths::ReadFile(mine, before);
        const bool refused = !update::Apply(plan, [] {}, why);
        paths::ReadFile(mine, after);
        store::SetConfigForTest(nullptr);
        srv.Stop();
        std::filesystem::remove_all(repo, ec); std::filesystem::remove_all(next, ec);
        Check(made && found && files >= 1 && which.find("addon:") != std::string::npos && refused && before == after, "Update: only new files are fetched, by part; one that isn't what the store lists changes nothing",
              log + "; " + err + "; " + std::to_string(files) + " files: " + which.substr(0, 200) + "; " + why);
    });
}

} // namespace fz::selftest::kit
