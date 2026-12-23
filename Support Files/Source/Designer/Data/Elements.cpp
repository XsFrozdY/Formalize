#include "Data/Elements.h"
#include "App.h"
#include "Data/EffectParams.h"
#include "Core/Paths.h"
#include "Core/Report.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include "Ui/Presets.h"
#include <algorithm>
#include <cwctype>
#include <shellapi.h>

namespace fz::elements {

namespace {
// What an entry adds and where, for the menu hint and the top line.
std::wstring WhereText() {
    FZ_TRACE();
    Node* p = app().Primary();
    Node* w = nullptr;
    for (Node* q = p; q; q = q->parent) if (q->level == Level::Widget) { w = q; break; }
    if (w) return L"Components go into \"" + Widen(w->name) + L"\"; Windows and Widgets into its UI.";
    for (Node* q = p; q; q = q->parent) if (q->level == Level::UI || q->level == Level::Window) return L"Into \"" + Widen(q->name) + L"\".";
    return L"Into a new top-level item.";
}

// Digits (and one letter) plus a space at the start of a folder or file name only set the menu order:
// "01 Player Frame - Orbit" shows as "Player Frame - Orbit", "16a Rested XP % Text" as "Rested XP % Text".
std::wstring OrderLabel(const std::wstring& name) {
    size_t i = 0;
    while (i < name.size() && iswdigit(name[i])) ++i;
    if (i == 0) return name;
    if (i < name.size() && iswalpha(name[i]) && i + 1 < name.size() && name[i + 1] == L' ') ++i;
    if (i < name.size() && name[i] == L' ' && i + 1 < name.size()) return name.substr(i + 1);
    return name;
}

void Scan(const std::wstring& dir, std::vector<MenuItem>& into, int depth) {
    FZ_TRACE();
    if (depth > 3) return;
    std::vector<std::wstring> dirs, files;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(dir, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." || n == L"..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) dirs.push_back(n);
        else if (EndsWith(ToLower(Narrow(n)), ".fpf")) files.push_back(n);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(dirs.begin(), dirs.end());
    std::sort(files.begin(), files.end());
    for (auto& d : dirs) {
        MenuItem m; m.label = OrderLabel(d); m.own = depth == 1 && !iswdigit(d[0]);   // (Formalize numbers its folders)
        Scan(paths::Join(dir, d), m.sub, depth + 1);
        if (!m.sub.empty()) into.push_back(m);
    }
    for (auto& f : files) {
        MenuItem m;
        m.label = OrderLabel(paths::Stem(f));
        m.own = depth == 1;
        m.value = Narrow(paths::Join(dir, f));
        // Hint: what it adds (read lightly from the file).
        std::string text;
        if (paths::ReadFile(paths::Join(dir, f), text)) {
            Json j;
            if (Json::Parse(text, j)) {
                const Json& tree = j.Get("tree");
                std::string kind = tree.size() ? tree[0].Get("level").Str() : "";
                m.hint = kind == "component" ? L"Components" : kind == "window" ? L"a Window" : kind == "widget" ? L"a Widget" : kind == "ui" ? L"a UI" : kind == "effect" ? L"Effects" : L"";
            }
        }
        into.push_back(m);
    }
}

// What a design adds, read lightly from its file: the level of its first item.
std::string LevelOf(const std::wstring& file) {
    FZ_TRACE();
    std::string text;
    Json j;
    return paths::ReadFile(file, text) && Json::Parse(text, j) && j.Get("tree").size() ? j.Get("tree")[0].Get("level").Str() : "";
}

// Downloaded from the store, then the user's own: they always stand above what Formalize brought along.
// onlyEffects: those that go onto a Component.
void AddPlayers(std::vector<MenuItem>& items, bool onlyEffects) {
    FZ_TRACE();
    const std::pair<const wchar_t*, const wchar_t*> from[] = { { L"Downloads", L"Downloaded from the store" }, { L"Shared", L"Your own" } };
    for (auto& [folder, title] : from) {
        std::vector<MenuItem> found;
        for (MenuItem m : presets::Packages(paths::Support(folder)))
            if ((LevelOf(Widen(m.value)) == "effect") == onlyEffects) found.push_back(m);
        if (folder == from[1].first && !onlyEffects) {   // the ones saved with "Save the selection as an Element"
            std::vector<MenuItem> all;
            Scan(paths::Support(L"Presets\\Elements"), all, 1);
            for (auto& m : all) if (m.own) found.push_back(m);
        }
        if (found.empty()) continue;
        items.push_back(MenuItem::Header(title));
        for (auto& m : found) items.push_back(m);
        items.push_back(MenuItem::Sep());
    }
}

// The complete UIs (Presets\\Store\\<name>\\design.fpf): every frame, bar and window in one go.
void ScanFullUIs(std::vector<MenuItem>& into) {
    FZ_TRACE();
    const std::wstring store = paths::Support(L"Presets\\Store");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(store, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring n = fd.cFileName, file = paths::Join(paths::Join(store, n), L"design.fpf");
        if (n == L"." || n == L".." || !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !paths::Exists(file)) continue;
        MenuItem m; m.label = n; m.value = Narrow(file); m.hint = L"a UI";
        into.push_back(m);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(into.begin(), into.end(), [](const MenuItem& a, const MenuItem& b) { return a.label < b.label; });
}
} // namespace

void ShowElementMenu(HWND owner, const Rect& anchor) {
    FZ_TRACE();
    std::wstring root = paths::Support(L"Presets\\Elements");
    paths::EnsureDir(root);
    std::vector<MenuItem> items;
    items.push_back(MenuItem::Header(WhereText()));
    AddPlayers(items, false);
    const size_t before = items.size();
    items.push_back(MenuItem::Header(L"Shipped with Formalize"));
    MenuItem full; full.label = L"Full UIs";
    ScanFullUIs(full.sub);
    if (!full.sub.empty()) items.push_back(full);
    std::vector<MenuItem> shipped;
    Scan(root, shipped, 1);
    for (auto& m : shipped) if (!m.own) items.push_back(m);
    if (items.size() == before + 1) { MenuItem e; e.label = L"(no Elements yet)"; e.enabled = false; items.push_back(e); }
    items.push_back(MenuItem::Sep());
    MenuItem save; save.label = L"Save the selection as an Element..."; save.value = "#save"; save.enabled = !app().selected.empty();
    items.push_back(save);
    MenuItem open; open.label = L"Open the Elements folder"; open.value = "#open"; items.push_back(open);
    std::string pick;
    if (!ShowMenu(owner, anchor, items, pick)) return;
    if (pick == "#open") { ShellExecuteW(nullptr, L"open", root.c_str(), nullptr, nullptr, SW_SHOWNORMAL); return; }
    if (pick == "#save") { SaveSelectionAsElement(owner); return; }
    Insert(Widen(pick));
}

bool Insert(const std::wstring& file) {
    FZ_TRACE();
    bool ok = false;
    app().Guard("Insert element", [&] {
        std::string text;
        if (!paths::ReadFile(file, text)) { report::Error("Could not read the Element file " + Narrow(file)); return; }
        Json j;
        std::string err;
        if (!Json::Parse(text, j, &err)) { report::Error("The Element file is damaged: " + err); return; }
        const Json& tree = j.Get("tree");
        std::vector<Node*> added;
        std::map<std::string, std::string> ids;
        Node* p = app().Primary();
        for (size_t i = 0; i < tree.size(); ++i) {
            auto n = Node::FromJson(tree[i]);
            if (!n) continue;
            auto fresh = n->Clone(true, &ids);   // new IDs: an Element can be inserted many times
            Node* holder = nullptr;
            if (fresh->level == Level::Component) holder = app().EnsureComponentHolder();
            else if (fresh->level == Level::Effect) {
                holder = EffectHome();
                if (!holder) continue;
                int top = -1;   // works on what the others made
                for (auto& o : holder->children) if (o->level == Level::Effect) top = std::max(top, o->stack);
                fresh->stack = top + 1;
                holder->folded = false;
            } else if (fresh->level != Level::UI) {
                for (Node* q = p; q; q = q->parent) if (q->level == Level::UI || (q->level == Level::Window && fresh->level == Level::Widget)) { holder = q; break; }
            }
            fresh->name = app().doc.UniqueName(holder, fresh->name);
            added.push_back(app().doc.Insert(std::move(fresh), holder, -1));
            app().doc.Touch(added.back());
        }
        if (added.empty()) { app().SetStatus(j.Get("tree").size() && tree[0].Get("level").Str() == "effect" ? L"Select a Component first: these Effects go onto it." : L"That Element had nothing that fits here."); return; }
        for (Node* n : added) n->Follow(ids);   // (particles and the Support Effect that is their shape)
        app().SetSelection(added);
        app().Changed("Insert " + Narrow(paths::Stem(file)));   // one undo removes all of it
        ok = true;
    });
    return ok;
}

bool SaveSelectionAsElement(HWND owner) {
    FZ_TRACE();
    auto sel = app().Selection();
    if (sel.empty()) return false;
    std::wstring name = dialogs::AskText(owner, L"Save as Element", L"Element name (use / for folders, e.g. My Parts/Bars/Thin bar):", Widen(sel[0]->name));
    if (name.empty()) return false;
    std::wstring rel = name;
    std::replace(rel.begin(), rel.end(), L'/', L'\\');
    std::wstring path = paths::Join(paths::Support(L"Presets\\Elements"), rel + L".fpf");
    paths::EnsureDir(paths::Parent(path));
    Json j = Json::Object();
    j.Set("format", Json("Formalize Project File"));
    j.Set("version", Json(1));
    Json tree = Json::Array();
    for (Node* n : sel) tree.Push(n->ToJson());
    j.Set("tree", tree);
    bool ok = paths::WriteFileAtomic(path, j.Dump());
    app().SetStatus(ok ? L"Saved as an Element: " + name : L"Could not save the Element.");
    return ok;
}

const char* EffectLibrary() { return fxp::Library(); }

Node* EffectHome() {
    Node* p = app().Primary();
    if (p && p->level == Level::Effect) p = p->parent;
    return p && p->level == Level::Component ? p : nullptr;
}

bool PickEffect(HWND owner, const Rect& anchor, const std::wstring& title, const std::string& current, std::string& pick) {
    FZ_TRACE();
    std::vector<MenuItem> items;
    items.push_back(MenuItem::Header(title));
    if (current.empty()) {   // the players' own come first
        const size_t at = items.size();
        AddPlayers(items, true);
        for (size_t i = at; i < items.size(); ++i) if (!items[i].value.empty()) items[i].value = "#file:" + items[i].value;
        if (items.size() > at) items.push_back(MenuItem::Header(L"Shipped with Formalize"));
    }
    const size_t shippedAt = items.size();
    for (auto& e : Split(EffectLibrary(), ',')) {
        auto kv = Split(e, '|');
        if (kv.size() == 2) AddByPath(items, Widen(kv[0]), kv[1]);
    }
    if (current.empty()) {   // the ready-made ones (Presets\Elements\9 VFX), only when adding
        MenuItem ready; ready.label = L"Ready-made";
        Scan(paths::Support(L"Presets\\Elements\\9 VFX"), ready.sub, 1);
        std::function<void(std::vector<MenuItem>&)> mark = [&](std::vector<MenuItem>& v) { for (auto& m : v) { if (!m.value.empty()) m.value = "#file:" + m.value; m.hint.clear(); mark(m.sub); } };
        mark(ready.sub);
        if (!ready.sub.empty()) items.insert(items.begin() + shippedAt, ready);
    }
    std::function<void(std::vector<MenuItem>&)> tick = [&](std::vector<MenuItem>& v) { for (auto& m : v) { m.checked = !m.value.empty() && m.value == current; tick(m.sub); } };
    tick(items);
    if (title.empty() || (current.empty() && !EffectHome())) for (auto& m : items) if (!m.header) m.enabled = false;
    return ShowMenu(owner, anchor, items, pick);
}

Node* AddEffect(const std::string& kind) {
    FZ_TRACE();
    Node* c = EffectHome();
    if (!c) return nullptr;
    int top = -1;
    for (auto& o : c->children) if (o->level == Level::Effect) top = std::max(top, o->stack);
    Node* fx = app().doc.Create(Level::Effect, c, -1, Narrow(fxp::LabelOf(kind)));
    fx->PutProp("effect.kind", kind);
    fx->PutProp("effect.region", "bound");
    fx->stack = top + 1;   // works on what the others made
    c->folded = false;
    app().Select(fx);
    return fx;
}

void ShowVfxMenu(HWND owner, const Rect& anchor) {
    FZ_TRACE();
    const Node* c = EffectHome();
    std::string pick;
    if (!PickEffect(owner, anchor, c ? L"Adds an Effect to \"" + Widen(c->name) + L"\"" : L"Select a Component first", "", pick)) return;
    if (pick.rfind("#file:", 0) == 0) { Insert(Widen(pick.substr(6))); return; }
    app().Guard("Add effect", [&] { if (AddEffect(pick)) app().Changed("Add effect " + pick); });
}

} // namespace fz::elements
