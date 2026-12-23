#include "Ui/Presets.h"
#include "Core/Trace.h"
#include "App.h"
#include "Core/Paths.h"
#include "Core/Report.h"
#include "Core/Text.h"
#include "Render/ImageOut.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include "Ui/StorePanel.h"
#include "Store/Meta.h"
#include "Upload/identity.h"
#include "Upload/LocalScan.h"
#include <algorithm>
#include <map>
#include <shellapi.h>

namespace fz::presets {

namespace {
std::string InfoValue(const std::string& info, const std::string& key) {
    FZ_TRACE();
    for (auto& l : Split(info, '\n')) {
        auto c = l.find(':');
        if (c != std::string::npos && ToLower(Trim(l.substr(0, c))) == key) return Trim(l.substr(c + 1));
    }
    return "";
}
} // namespace

std::vector<MenuItem> Packages(const std::wstring& dir) {
    FZ_TRACE();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(dir, L"*").c_str(), &fd);
    std::vector<MenuItem> found;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n == L"." || n == L"..") continue;
            std::wstring pkg = paths::Join(dir, n);
            if (!paths::Exists(paths::Join(pkg, L"design.fpf"))) continue;
            std::string info;
            paths::ReadFile(paths::Join(pkg, L"info.txt"), info);
            MenuItem m;
            std::string name = InfoValue(info, "name");
            m.label = name.empty() ? n : Widen(name);
            std::string author = InfoValue(info, "author"), date = InfoValue(info, "date");
            m.hint = Widen(author.empty() ? date : author);
            m.value = Narrow(paths::Join(pkg, L"design.fpf"));
            found.push_back(m);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(found.begin(), found.end(), [](const MenuItem& a, const MenuItem& b) { return ToLower(Narrow(a.label)) < ToLower(Narrow(b.label)); });
    return found;
}

namespace {
void AddPackages(const std::wstring& dir, std::vector<MenuItem>& into, const wchar_t* title) {
    FZ_TRACE();
    const std::vector<MenuItem> found = Packages(dir);
    into.push_back(MenuItem::Header(title));
    if (found.empty()) { MenuItem e; e.label = L"(none yet)"; e.enabled = false; into.push_back(e); }
    for (auto& m : found) into.push_back(m);
}
} // namespace

void ShowPresetsMenu(HWND owner, const Rect& anchor) {
    FZ_TRACE();
    std::wstring store = paths::Support(L"Presets\\Store"), shared = paths::Support(L"Shared");
    paths::EnsureDir(store);
    paths::EnsureDir(shared);
    std::vector<MenuItem> items;
    // What players made always stands above what Formalize brought along, here and in every other list.
    paths::EnsureDir(paths::Support(L"Downloads"));
    MenuItem web; web.label = L"Online Store\u2026"; web.value = "#store"; items.push_back(web);
    items.push_back(MenuItem::Sep());
    AddPackages(paths::Support(L"Downloads"), items, L"Downloaded from the store");
    items.push_back(MenuItem::Sep());
    AddPackages(shared, items, L"Your own");
    items.push_back(MenuItem::Sep());
    AddPackages(store, items, L"Shipped with Formalize");
    items.push_back(MenuItem::Sep());
    MenuItem open; open.label = L"Open the Presets folder"; open.value = "#open"; items.push_back(open);
    std::string pick;
    if (!ShowMenu(owner, anchor, items, pick)) return;
    if (pick == "#store") { Store().Open(GetAncestor(owner, GA_ROOTOWNER)); return; }
    if (pick == "#open") { if (!dialogs::g_testNoOpen) ShellExecuteW(nullptr, L"open", paths::Support(L"Presets").c_str(), nullptr, nullptr, SW_SHOWNORMAL); return; }
    // The local scan (checklist 0.10, Layer 3): a downloaded package is checked before it opens.
    std::string bytes;
    paths::ReadFile(Widen(pick), bytes);
    auto reasons = upload::ScanFile(bytes);
    if (!reasons.empty() && !dialogs::Confirm(owner, L"Presets", upload::WarningText(reasons, L"Open it anyway?"))) {
        app().SetStatus(L"Not opened: the local check found " + std::to_wstring(reasons.size()) + L" problem(s).");
        return;
    }
    if (!app().ConfirmDiscard()) return;
    // A preset opens as a new, unsaved project so the package itself is never changed.
    if (app().Load(Widen(pick))) {
        app().filePath.clear();
        app().hist.Reset();
        if (app().onTitle) app().onTitle();
    }
}

bool WriteThumbnail(const std::wstring& png, int w, int h) {
    FZ_TRACE();
    if (!app().canvas) return false;
    return imageout::SavePng(png, w, h, [&](ID2D1RenderTarget* rt) {
        Gfx g(rt);
        app().canvas->RenderPreview(g, w, h);
    });
}

bool Share(HWND owner) {
    FZ_TRACE();
    App& a = app();
    // Share gate: every UI needs a Pack.
    std::wstring missing;
    for (auto& r : a.doc.roots)
        if (r->level == Level::UI && (r->Prop("pack").empty() || r->Prop("pack") == "none")) missing += (missing.empty() ? L"" : L", ") + Widen(r->name);
    if (!missing.empty()) {
        a.SetStatus(L"Share needs a Pack on every UI. Missing: " + missing);
        return false;
    }
    if (a.doc.roots.empty()) { a.SetStatus(L"There is nothing to share yet."); return false; }
    // The local scan (checklist 0.10, Layer 3): warn about what the store would refuse.
    auto reasons = upload::ScanFile(a.doc.ToJson().Dump());
    if (!reasons.empty() && !dialogs::Confirm(owner, L"Share", upload::WarningText(reasons, L"Share anyway?"))) {
        a.SetStatus(L"Share stopped: the local check found " + std::to_wstring(reasons.size()) + L" problem(s).");
        return false;
    }
    std::wstring name = dialogs::AskText(owner, L"Share", L"Package name:", a.ProjectName());
    if (name.empty()) return false;
    std::wstring author = dialogs::AskText(owner, L"Share", L"Author (shown with the package):", L"");
    std::wstring desc = dialogs::AskText(owner, L"Share", L"Short description:", L"");
    std::wstring folder = name;   // the package folder: the name without characters Windows can't use
    for (wchar_t& c : folder) if (wcschr(L"<>:\"/\\|?*", c) || c < 32) c = L'_';
    std::wstring dir = paths::Join(paths::Support(L"Shared"), folder);
    paths::EnsureDir(dir);
    bool ok = paths::WriteFileAtomic(paths::Join(dir, L"design.fpf"), a.doc.ToJson().Dump());
    ok &= WriteThumbnail(paths::Join(dir, L"thumbnail.png"));
    // Parents: every frame the package holds (Widgets, and Windows that aren't pack groups);
    // Packs: every container with a Pack, the UIs first.
    static const std::map<std::string, std::string> kPack = { { "ui", "UI" }, { "uf", "UF Pack" }, { "ab", "Action Bar Pack" },
        { "widget", "Widget Pack" }, { "window", "Window Pack" }, { "map", "Map Pack" }, { "chat", "Chat Pack" }, { "bag", "Bag Pack" }, { "other", "Other" } };
    std::string parents, packs;
    a.doc.Walk([&](const Node* n) {
        std::string pk = n->Prop("pack");
        if (!pk.empty() && pk != "none") {
            auto it = kPack.find(pk);
            packs += (packs.empty() ? "" : "; ") + n->name + " (" + (it != kPack.end() ? it->second : pk) + ")";
        }
        const bool group = n->level == Level::Window && (n->frameType == "Group" || !pk.empty());
        if ((n->level == Level::Widget && (!n->parent || n->parent->level != Level::Window || n->parent->frameType == "Group" || !n->parent->Prop("pack").empty())) ||
            (n->level == Level::Window && !group))
            parents += (parents.empty() ? "" : "; ") + n->name + " (" + (n->frameType.empty() ? std::string("Custom") : n->frameType) + ")";
    });
    // Package metadata (Part 6): sharing again keeps Created and raises Version.
    store::Meta meta;
    meta.name = Narrow(name);
    meta.section = store::GuessSection(a.doc);
    meta.author = Narrow(author);
    meta.description = Narrow(desc);
    meta.parents = parents;
    meta.packs = packs;
    meta.contains = store::PartsOf(a.doc);
    upload::InstallIdentity me;
    std::string idErr;
    if (upload::LoadOrCreateIdentity("", me, idErr)) meta.authorId = me.installId;
    std::string before;
    store::Meta previous;
    if (paths::ReadFile(paths::Join(dir, L"info.txt"), before)) previous = store::FromInfo(before);
    store::Bump(meta, previous);
    ok &= paths::WriteFileAtomic(paths::Join(dir, L"info.txt"), store::ToInfo(meta));
    a.SetStatus(ok ? L"Shared as " + dir : L"Could not write the package.");
    if (ok && !dialogs::g_testNoOpen) ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return ok;
}

} // namespace fz::presets
