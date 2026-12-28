#include "App.h"
#include "Ui/CanvasPanel.h"
#include "Anim/Keyframes.h"
#include "Core/Paths.h"
#include "Core/Report.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Tools/Modes.h"
#include "Tools/Tool.h"
#include "Ui/Dialogs.h"
#include "Ui/Theme.h"
#include "Lua/LiveGame.h"
#include "Ui/Panel.h"
#include <algorithm>
#include <stdexcept>

namespace fz {

static App* g_app = nullptr;
App& app() { return *g_app; }

const char* ToolName(ToolId t) {
    FZ_TRACE();
    switch (t) {
    case ToolId::Navigate: return "Navigate";
    case ToolId::Select: return "Select";
    case ToolId::Draw: return "Draw";
    case ToolId::Text: return "Text";
    case ToolId::Pathing: return "Pathing";
    case ToolId::Stretch: return "Stretch";
    case ToolId::Element: return "Element";
    case ToolId::Vfx: return "VFX";
    default: return "?";
    }
}

void Options::Load() {
    FZ_TRACE();
    theme = settings::Str("theme", "dark");
    snapOn = settings::Bool("snap.on", true);
    snapW = (int)settings::Num("snap.width", 10);
    snapH = (int)settings::Num("snap.height", 10);
    snapLink = settings::Bool("snap.link", true);
    snapTolerance = (int)settings::Num("snap.tolerance", 3);
    solo = settings::Bool("solo", false);
    guides = settings::Bool("guides", true);
    fitPage = settings::Bool("fit.page", true);
    codeMode = true;   // editing is always the start: Preview is chosen, never remembered
    help = settings::Bool("help", true);
    profiling = settings::Bool("profiling", false);
    trace::SetProfiling(profiling);
    snapW = std::clamp(snapW, 0, 100);
    snapH = std::clamp(snapH, 0, 100);
    snapTolerance = std::clamp(snapTolerance, 0, 20);
}

void Options::Save() const {
    FZ_TRACE();
    settings::Set("theme", theme);
    settings::Set("snap.on", snapOn);
    settings::Set("snap.width", snapW);
    settings::Set("snap.height", snapH);
    settings::Set("snap.link", snapLink);
    settings::Set("snap.tolerance", snapTolerance);
    settings::Set("solo", solo);
    settings::Set("guides", guides);
    settings::Set("fit.page", fitPage);
    settings::Set("help", help);
    settings::Set("profiling", profiling);
    settings::Save();
}

App::App() {
    FZ_TRACE();
    g_app = this;
    for (int i = 0; i < (int)ToolId::Count; ++i) tools_.push_back(MakeTool((ToolId)i));
}

App::~App() { g_app = nullptr; }

// ------------------------------------------------------------- selection

Node* App::Primary() const { return selected.empty() ? nullptr : doc.Find(selected.front()); }

std::vector<Node*> App::Selection() const {
    FZ_TRACE();
    std::vector<Node*> v;
    for (auto& id : selected) if (Node* n = doc.Find(id)) v.push_back(n);
    return v;
}

bool App::IsSelected(const Node* n) const { return n && std::find(selected.begin(), selected.end(), n->id) != selected.end(); }

void App::Select(Node* n, bool add) {
    FZ_TRACE();
    if (!add) { selected.clear(); selPoints.clear(); }
    if (n) {
        if (!IsSelected(n)) selected.push_back(n->id);
        doc.Touch(n);
        // Unfold everything above so its row is in view.
        for (Node* p = n->parent; p; p = p->parent) p->folded = false;
        ShowSelected();
    }
    Refresh();
}

void App::SelectNone() { selected.clear(); selPoints.clear(); Refresh(); }

void App::SetSelection(const std::vector<Node*>& nodes) {
    FZ_TRACE();
    selected.clear();
    selPoints.clear();
    for (Node* n : nodes) if (n) selected.push_back(n->id);
    if (!selected.empty()) ShowSelected();
    Refresh();
}

// ------------------------------------------------------------------ tools

Tool* App::ActiveTool() { return tools_[(size_t)tool].get(); }

void App::SetTool(ToolId t) {
    FZ_TRACE();
    if (!modes::May(modes::IdOf(t))) return;
    if (t == tool) { ActiveTool()->Activate(); Refresh(); return; }
    ActiveTool()->Deactivate();
    tool = t;
    ActiveTool()->Activate();
    hint = ActiveTool()->Hint();
    Refresh();
}

// ----------------------------------------------------------------- changes

void App::EnterMode(modes::Mode m) {
    FZ_TRACE();
    if (onEndEdits) onEndEdits(true);
    opt.codeMode = m == modes::Mode::Edit;
    if (m != modes::Mode::Live) live::Stop();
    if (!modes::Allowed(tool, m) && tool != ToolId::Select) {
        ActiveTool()->Deactivate();
        tool = ToolId::Select;
        ActiveTool()->Activate();
        hint = ActiveTool()->Hint();
    }
    Refresh();
}

void App::Changed(const std::string& label, bool viewOnly) {
    FZ_TRACE();
    if (!viewOnly && !label.empty() && !modes::May("panels")) hist.RollBack();
    // New points get their number; keyframes of points that are gone go with them.
    doc.Walk([](Node* n) {
        if (!n->shape) return;
        for (auto& p : n->shape->points) if (p.id <= 0) { n->shape->EnsureIds(); break; }
        anim::ForgetPoints(n);
    });
    if (hist.Commit(label)) {
        if (onTitle) onTitle();
    }
    // Drop selections of items that no longer exist.
    selected.erase(std::remove_if(selected.begin(), selected.end(), [&](const std::string& id) { return !doc.Find(id); }), selected.end());
    Refresh();
}

void App::Refresh() { if (onRefresh) onRefresh(); }

bool App::Guard(const char* label, const std::function<void()>& fn) {
    FZ_TRACE();
    try {
        fn();
        return true;
    } catch (const std::exception& e) {
        hist.RollBack();
        Changed("");
        report::Error(std::string("\"") + label + "\" failed and was undone: " + e.what());
    } catch (...) {
        hist.RollBack();
        Changed("");
        report::Error(std::string("\"") + label + "\" failed and was undone.");
    }
    return false;
}

// --------------------------------------------------------------- projects

std::wstring App::ProjectName() const { return filePath.empty() ? L"Untitled" : paths::Stem(filePath); }

std::wstring App::DefaultFolder() const {
    FZ_TRACE();
    std::string f = settings::Str("folder.projects");
    if (!f.empty() && paths::IsDir(Widen(f))) return Widen(f);
    return paths::Support(L"Projects");
}

bool App::ConfirmDiscard() {
    FZ_TRACE();
    if (!hist.Dirty()) return true;
    switch (dialogs::UnsavedChanges(mainWnd)) {
    case dialogs::Unsaved::Save: return Save();
    case dialogs::Unsaved::SaveAs: return SaveAs();
    case dialogs::Unsaved::SaveExport: if (!Save()) return false; dialogs::RunExport(mainWnd); return true;
    case dialogs::Unsaved::SaveAsExport: if (!SaveAs()) return false; dialogs::RunExport(mainWnd); return true;
    case dialogs::Unsaved::Clear: return true;
    case dialogs::Unsaved::Cancel: default: return false;
    }
}

bool App::New() {
    FZ_TRACE();
    if (!ConfirmDiscard()) return false;
    doc.Clear();
    filePath.clear();
    selected.clear();
    selPoints.clear();
    hist.Reset();
    opt.codeMode = true;   // an empty page is there to be drawn on
    status = L"New project";
    if (onTitle) onTitle();
    Refresh();
    return true;
}

bool App::SaveTo(const std::wstring& path) {
    FZ_TRACE();
    std::string text = doc.ToJson().Dump(true);
    if (!paths::WriteFileAtomic(path, text)) {
        report::Error("The project could not be saved to " + Narrow(path) + ".");
        return false;
    }
    filePath = path;
    hist.MarkSaved();
    settings::AddRecentFile(path);
    status = L"Saved " + paths::FileName(path);
    if (onTitle) onTitle();
    Refresh();
    return true;
}

bool App::Save() {
    FZ_TRACE();
    if (filePath.empty()) {
        // First save: the project's default folder is Support Files\Projects.
        std::wstring name = dialogs::AskText(mainWnd, L"Save", L"Project name:", L"Untitled");
        if (name.empty()) return false;
        for (auto& c : name) if (wcschr(L"\\/:*?\"<>|", c)) c = L'_';
        return SaveTo(paths::Join(DefaultFolder(), name + L".fpf"));
    }
    return SaveTo(filePath);
}

bool App::SaveAs() {
    FZ_TRACE();
    std::wstring start = filePath.empty() ? paths::Join(DefaultFolder(), L"Untitled.fpf") : filePath;
    std::wstring p = dialogs::SaveFile(mainWnd, start);
    if (p.empty()) return false;
    settings::Set("folder.projects", Narrow(paths::Parent(p)));   // Save As makes it the default
    return SaveTo(p);
}

bool App::Load(const std::wstring& path) {
    FZ_TRACE();
    std::string text;
    if (!paths::ReadFile(path, text)) { report::Error("The file could not be read: " + Narrow(path)); return false; }
    Json j;
    std::string err;
    if (!Json::Parse(text, j, &err)) { report::Error("The project file is damaged (" + err + "): " + Narrow(path)); return false; }
    Document fresh;
    if (!fresh.FromJson(j, err)) { report::Error(err); return false; }
    if (!doc.FromJson(j, err)) { report::Error(err); return false; }
    filePath = path;
    selected.clear();
    selPoints.clear();
    hist.Reset();
    settings::AddRecentFile(path);
    if (canvas) canvas->OpeningView();   // this project's page and its windows, not where the last one was looked at
    status = L"Loaded " + paths::FileName(path);
    if (onTitle) onTitle();
    Refresh();
    return true;
}

bool App::LoadDialog() {
    FZ_TRACE();
    if (!ConfirmDiscard()) return false;
    std::wstring p = dialogs::OpenFile(mainWnd, DefaultFolder());
    if (p.empty()) return false;
    hist.MarkSaved();
    return Load(p);
}

bool App::LoadLatest() {
    FZ_TRACE();
    auto r = settings::RecentFiles();
    for (auto& p : r)
        if (paths::Exists(p)) { if (!ConfirmDiscard()) return false; hist.MarkSaved(); return Load(p); }
    status = L"No saved project yet";
    Refresh();
    return false;
}

std::string App::Autosave() {
    FZ_TRACE();
    std::wstring p = paths::Support(L"Cache\\autosave.fpf");
    paths::WriteFileAtomic(p, doc.ToJson().Dump(true));
    paths::WriteFileAtomic(paths::Support(L"Cache\\autosave.txt"), Narrow(filePath));
    return Narrow(p);
}

// ------------------------------------------------------------ edit commands

void App::Undo() {
    FZ_TRACE();
    if (!modes::May("undo")) return;
    if (onEndEdits) onEndEdits(false);   // an open edit box must not outlive its item
    Tool* t = ActiveTool();
    if (t && t->Undo()) { Refresh(); return; }    // e.g. take back the last point while drawing
    if (hist.Undo()) status = L"Undone: " + Widen(hist.RedoLabel());
    else status = L"Nothing to undo";
    selected.erase(std::remove_if(selected.begin(), selected.end(), [&](const std::string& id) { return !doc.Find(id); }), selected.end());
    selPoints.clear();
    if (onTitle) onTitle();
    Refresh();
}

void App::Redo() {
    FZ_TRACE();
    if (!modes::May("redo")) return;
    if (onEndEdits) onEndEdits(false);
    if (hist.Redo()) status = L"Redone: " + Widen(hist.UndoLabel());
    else status = L"Nothing to redo";
    selected.erase(std::remove_if(selected.begin(), selected.end(), [&](const std::string& id) { return !doc.Find(id); }), selected.end());
    selPoints.clear();
    if (onTitle) onTitle();
    Refresh();
}

void App::Copy() {
    FZ_TRACE();
    clipboard_.clear();
    for (Node* n : Selection()) {
        bool covered = false;   // a selected holder already copies everything inside it
        for (Node* m : Selection()) if (m != n && m->IsAncestorOf(n)) covered = true;
        if (!covered) clipboard_.push_back(n->ToJson().Dump(false));
    }
    status = clipboard_.empty() ? L"Nothing selected to copy" : L"Copied " + std::to_wstring(clipboard_.size()) + L" item(s)";
    Refresh();
}

void App::Paste(bool atPointer, Vec2 pointer) {
    FZ_TRACE();
    if (!modes::May("paste")) return;
    if (clipboard_.empty()) return;
    Guard("Paste", [&] {
        std::vector<Node*> made;
        std::map<std::string, std::string> ids;
        Node* target = Primary();
        for (auto& text : clipboard_) {
            Json j;
            if (!Json::Parse(text, j)) continue;
            auto n = Node::FromJson(j);
            auto fresh = n->Clone(true, &ids);
            // Where it goes: beside the original if it still exists, else into the selection.
            Node* holder = nullptr;
            Node* orig = doc.Find(j.Get("id").Str());
            if (orig) holder = orig->parent;
            else if (target) { holder = target; while (holder && !CanHold(holder->level, fresh->level)) holder = holder->parent; }
            if (!holder && !(fresh->level == Level::UI || fresh->level == Level::Window || fresh->level == Level::Widget)) {
                holder = EnsureComponentHolder();
                while (holder && !CanHold(holder->level, fresh->level)) holder = holder->parent;
                if (!holder) continue;
            }
            int idx = orig ? orig->IndexInParent() + 1 : -1;
            made.push_back(doc.Insert(std::move(fresh), holder, idx));
            doc.Touch(made.back());
        }
        // Button: just below the original. Hotkey: at the pointer (top-left anchor).
        Rect box{};
        bool any = false;
        std::function<void(Node*)> grow = [&](Node* n) {
            if (n->shape && !n->shape->points.empty()) { Rect b = n->shape->Bounds(); if (!any) { box = b; any = true; } else { box.Add({ b.l, b.t }); box.Add({ b.r, b.b }); } }
            for (auto& c : n->children) grow(c.get());
        };
        for (Node* n : made) grow(n);
        Vec2 d = atPointer ? pointer - Vec2{ box.l, box.t } : Vec2{ 0, box.H() + 10 };
        std::function<void(Node*)> move = [&](Node* n) { if (n->shape) n->shape->Translate(d); for (auto& c : n->children) move(c.get()); };
        if (any) for (Node* n : made) move(n);
        for (Node* n : made) n->Follow(ids);   // (particles and the Support Effect that is their shape)
        SetSelection(made);
        Changed("Paste");
    });
}

void App::DeleteSelection() {
    FZ_TRACE();
    if (!modes::May("delete")) return;
    auto sel = Selection();
    if (sel.empty()) return;
    std::wstring what = sel.size() == 1 ? Widen(sel[0]->name) : std::to_wstring(sel.size()) + L" items";
    int inside = 0;
    for (Node* n : sel) inside += n->CountDescendants();
    std::wstring q = L"Remove " + what + (inside ? L" and the " + std::to_wstring(inside) + L" item(s) inside it" : L"") + L"?";
    if (!dialogs::Confirm(mainWnd, L"Remove", q)) return;
    Guard("Remove", [&] {
        for (Node* n : Selection()) doc.Remove(n);
        selected.clear();
        selPoints.clear();
        Changed("Remove");
    });
}

Node* App::NewItem(Level level, Node* holder) {
    FZ_TRACE();
    while (holder && !CanHold(holder->level, level)) holder = holder->parent;
    if (!holder && (level == Level::Component || level == Level::Effect)) {
        holder = EnsureComponentHolder();
        if (level == Level::Effect) {
            Node* c = Primary() && Primary()->level == Level::Component ? Primary() : nullptr;
            holder = c ? c : doc.Create(Level::Component, holder);
        }
    }
    const char* base = level == Level::Component ? "Visual Component" : LevelName(level);
    return doc.Create(level, holder, -1, base);
}

Node* App::EnsureComponentHolder() {
    FZ_TRACE();
    Node* p = Primary();
    for (Node* q = p; q; q = q->parent)
        if (q->level == Level::Widget) return q;
    // Nothing suitable selected: use (or make) a Widget at the top level of the selected UI/Window.
    Node* holder = nullptr;
    for (Node* q = p; q; q = q->parent)
        if (q->level == Level::UI || q->level == Level::Window) { holder = q; break; }
    return doc.Create(Level::Widget, holder, -1, "Widget");
}

} // namespace fz
