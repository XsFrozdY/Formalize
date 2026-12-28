#include "Export/Export.h"
#include "Export/AddonPlugins.h"
#include "Store/Signing.h"
#include "Upload/PolicyGen.h"
#include "Upload/LocalScan.h"
#include "Core/Installed.h"
#include "Export/GameSupport.h"
#include "App.h"
#include "Core/Paths.h"
#include "Core/Report.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/CheckDesign.h"
#include "Export/Faf.h"
#include "Export/Layout/Model.h"
#include "Plugins/PluginHost.h"
#include "Ui/Dialogs.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <functional>
#include <sstream>

namespace fz::exporter {
// The addon's folder in Interface\AddOns (decided in checklist Part 7).
const wchar_t* const kAddonFolder = L"Formalize_Addon";

namespace {
bool g_diag = false;
void Diag(const std::string& s) {
    FZ_TRACE();
    if (!g_diag) return;
    std::string p;
    std::wstring log = paths::Support(L"Logs\\export.log");
    paths::ReadFile(log, p);
    p += report::TimeStamp() + "  " + s + "\n";
    paths::WriteFileAtomic(log, p);
}

bool SameNoCase(const std::wstring& a, const wchar_t* b) { return _wcsicmp(a.c_str(), b) == 0; }

std::wstring ChildNoCase(const std::wstring& dir, const wchar_t* name) {
    FZ_TRACE();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(dir, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return L"";
    std::wstring out;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && SameNoCase(fd.cFileName, name)) { out = paths::Join(dir, fd.cFileName); break; }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return out;
}

std::string TocVersion(const std::wstring& toc) {
    FZ_TRACE();
    std::string text;
    if (!paths::ReadFile(toc, text)) return "";
    for (auto& line : Split(text, '\n')) {
        std::string l = Trim(line);
        if (StartsWith(ToLower(l), "## version:")) return Trim(l.substr(11));
    }
    return "";
}

// Compares dotted versions: -1, 0, 1.
int CompareVersions(const std::string& a, const std::string& b) {
    FZ_TRACE();
    auto pa = Split(a, '.'), pb = Split(b, '.');
    for (size_t i = 0; i < std::max(pa.size(), pb.size()); ++i) {
        int x = i < pa.size() ? std::atoi(pa[i].c_str()) : 0, y = i < pb.size() ? std::atoi(pb[i].c_str()) : 0;
        if (x != y) return x < y ? -1 : 1;
    }
    return 0;
}

// True when every file under `from` (but the skipped names) is in `to` with the same bytes.
bool SameFiles(const std::wstring& from, const std::wstring& to, const std::vector<std::wstring>& skip) {
    FZ_TRACE();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(from, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return true;
    bool same = true;
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." || n == L"..") continue;
        bool skipIt = false;
        for (auto& s : skip) if (SameNoCase(n, s.c_str())) skipIt = true;
        if (skipIt) continue;
        std::wstring a = paths::Join(from, n), b = paths::Join(to, n);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { same = SameFiles(a, b, {}); continue; }
        std::string x, y;
        same = paths::ReadFile(a, x) && paths::ReadFile(b, y) && x == y;
    } while (same && FindNextFileW(h, &fd));
    FindClose(h);
    return same;
}

// Removes a folder of Formalize's own (staging or backup) with everything in it.
void DeleteTree(const std::wstring& dir) {
    FZ_TRACE();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(dir, L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            std::wstring p = paths::Join(dir, n);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) DeleteTree(p);
            else { SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(p.c_str()); }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir.c_str());
}

// Copies a tree into the staging folder and lists the files by their path inside it
// (.toc files last, so the game never sees a .toc before the files it lists).
bool StageTree(const std::wstring& from, const std::wstring& stage, const std::wstring& rel,
               const std::vector<std::wstring>& skip, std::vector<std::wstring>& files, std::vector<std::wstring>& tocs) {
    FZ_TRACE();
    paths::EnsureDir(rel.empty() ? stage : paths::Join(stage, rel));
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(from, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return true;
    bool ok = true;
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." || n == L"..") continue;
        bool skipIt = false;
        for (auto& s : skip) if (SameNoCase(n, s.c_str())) skipIt = true;
        if (skipIt) continue;
        std::wstring r = rel.empty() ? n : paths::Join(rel, n);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { ok &= StageTree(paths::Join(from, n), stage, r, {}, files, tocs); continue; }
        ok &= CopyFileW(paths::Join(from, n).c_str(), paths::Join(stage, r).c_str(), FALSE) != 0;
        (EndsWith(ToLower(Narrow(n)), ".toc") ? tocs : files).push_back(r);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return ok;
}

std::string LuaStr(const std::string& s) {
    FZ_TRACE();
    std::string o = "\"";
    for (char c : s) {
        if (c == '\\' || c == '"') { o += '\\'; o += c; }
        else if (c == '\n') o += "\\n";
        else if (c == '\r') {}
        else if ((unsigned char)c < 32) { char b[8]; snprintf(b, sizeof b, "\\%03d", (unsigned char)c); o += b; }
        else o += c;
    }
    return o + "\"";
}
std::string Num(double v) { return FormatNumber(v, 3); }

void NodeToLua(const Node* n, std::ostringstream& o, int ind, bool deactivateHidden) {
    FZ_TRACE();
    std::string pad(ind * 2, ' ');
    o << pad << "{ id=" << LuaStr(n->id) << ", level=" << LuaStr(LevelKey(n->level)) << ", name=" << LuaStr(n->name);
    if (n->level == Level::Component) o << ", action=" << (n->action ? "true" : "false");
    if (n->level == Level::Effect) o << ", support=" << (n->support ? "true" : "false");
    o << ", visible=" << (n->visible ? "true" : "false");
    if (!n->visible && deactivateHidden) o << ", off=true";
    o << ", stack=" << n->stack;
    if (!n->frameType.empty()) o << ", frameType=" << LuaStr(n->frameType);
    o << ",\n" << pad << "  props={";
    bool first = true;
    for (auto& kv : n->props) { o << (first ? "" : ", ") << "[" << LuaStr(kv.first) << "]=" << LuaStr(kv.second); first = false; }
    o << "}";
    if (n->shape) {
        const Shape& s = *n->shape;
        o << ",\n" << pad << "  shape={ closed=" << (s.closed ? "true" : "false") << ", fillOn=" << (s.fillOn ? "true" : "false")
          << ", fill=" << LuaStr(s.fill.ToHex(true)) << ", strokeOn=" << (s.strokeOn ? "true" : "false") << ", stroke=" << LuaStr(s.stroke.ToHex(true))
          << ", width=" << Num(s.strokeWidth) << ", cap=" << (int)s.cap << ",\n" << pad << "    points={";
        for (auto& p : s.points)
            o << "{" << Num(p.p.x) << "," << Num(p.p.y) << "," << Num(p.in.x) << "," << Num(p.in.y) << "," << Num(p.out.x) << "," << Num(p.out.y) << "," << (int)p.type << "},";
        o << "}";
        if (s.gradient.type != GradientType::None) {
            o << ", gradient={ type=" << (int)s.gradient.type << ", from={" << Num(s.gradient.from.x) << "," << Num(s.gradient.from.y) << "}, to={"
              << Num(s.gradient.to.x) << "," << Num(s.gradient.to.y) << "}, stops={";
            for (auto& st : s.gradient.stops) o << "{" << Num(st.offset) << "," << LuaStr(st.color.ToHex()) << "," << Num(st.opacity) << "},";
            o << "} }";
        }
        if (!s.barPath.empty()) {
            o << ",\n" << pad << "    path={";
            for (auto& p : s.barPath) o << Num(p.x) << "," << Num(p.y) << ",";
            o << "}";
        }
        Rect b = s.Bounds();
        o << ",\n" << pad << "    box={" << Num(b.l) << "," << Num(b.t) << "," << Num(b.r) << "," << Num(b.b) << "} }";
    }
    if (!n->children.empty()) {
        o << ",\n" << pad << "  children={\n";
        for (auto& c : n->children) { NodeToLua(c.get(), o, ind + 2, deactivateHidden); o << ",\n"; }
        o << pad << "  }";
    }
    o << " }";
}

} // namespace

bool Diagnostics() { return g_diag; }
void SetDiagnostics(bool on) { g_diag = on; }

bool FindAddOns(const std::wstring& root, std::wstring& addons) {
    FZ_TRACE();
    std::deque<std::pair<std::wstring, int>> q{ { root, 0 } };
    while (!q.empty()) {
        auto [dir, depth] = q.front();
        q.pop_front();
        Diag("look in " + Narrow(dir));
        std::wstring iface = ChildNoCase(dir, L"Interface");
        if (!iface.empty()) {
            std::wstring a = ChildNoCase(iface, L"AddOns");
            if (!a.empty()) { addons = a; return true; }
        }
        if (depth >= 7) continue;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(paths::Join(dir, L"*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            std::wstring n = fd.cFileName;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n == L"." || n == L"..") continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
            if (SameNoCase(n, L"Data") || SameNoCase(n, L"Cache") || SameNoCase(n, L"Logs") || SameNoCase(n, L"WTF")) continue;
            q.push_back({ paths::Join(dir, n), depth + 1 });
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return false;
}

namespace { bool g_private = false; }
void SetPrivate(bool on) { FZ_TRACE(); g_private = on; }

namespace {
// The addon in the installed registry (one per WoW folder).
void RegisterAddon(const std::wstring& dst, const std::string& version) {
    FZ_TRACE();
    if (!g_private) {
        installed::Item it;
        it.kind = "addon"; it.id = "Formalize_Addon"; it.name = "Formalize Addon"; it.version = version;
        it.folder = Narrow(dst); it.wow = Narrow(paths::Parent(paths::Parent(paths::Parent(dst))));
        installed::Put(it);
    }
    // the addon follows the live scan policy without a new addon: Policy.lua is rewritten when it changed
    const std::string luaPol = upload::AddonPolicyLua(upload::LocalPolicyText());
    std::string have;
    paths::ReadFile(paths::Join(dst, L"Policy.lua"), have);
    if (!luaPol.empty() && have != luaPol) paths::WriteFileAtomic(paths::Join(dst, L"Policy.lua"), luaPol);
    // addon plugins (.fapi) from Plugins\Addon, unpacked into .lua files the game can load
    bool changed = false;
    const std::wstring plugins = InstallAddonPlugins(dst, changed);
    if (!plugins.empty()) Diag("addon plugins:\n" + Narrow(plugins));
}
} // namespace

bool RemoveFromGame(const std::string& designId, const std::string& addonFolder, std::wstring& report) {
    FZ_TRACE();
    const std::wstring target = Widen(addonFolder);
    if (!sx::RemoveDesign(target, Widen(designId), report)) return false;
    faf::Rebuild(target, paths::Parent(paths::Parent(paths::Parent(target))));
    installed::Remove("design", designId, addonFolder);
    return true;
}

std::wstring InstallAddon(const std::wstring& addons, bool& ok) {
    FZ_TRACE();
    ok = false;
    std::wstring src = paths::Support(L"Addon\\Formalize_Addon");
    std::wstring srcToc = paths::Join(src, L"Formalize_Addon.toc");
    if (!paths::Exists(srcToc)) return L"The addon files are missing from Support Files\\Addon\\Formalize_Addon.";
    std::wstring dst = paths::Join(addons, kAddonFolder);
    std::string have = TocVersion(paths::Join(dst, L"Formalize_Addon.toc")), want = TocVersion(srcToc);
    Diag("addon installed " + have + ", shipped " + want);
    // Up to date = a newer version, or the same version with the very same files (a build
    // with the same version number but changed files still updates).
    if (!have.empty() && CompareVersions(have, want) > 0) { ok = true; RegisterAddon(dst, have); return L"Up to date"; }
    std::string tocHave, tocWant;
    paths::ReadFile(paths::Join(dst, L"Formalize_Addon.toc"), tocHave);
    paths::ReadFile(srcToc, tocWant);
    const bool sameToc = TocWithoutPlugins(tocHave) == TocWithoutPlugins(tocWant);   // plugin lines are ours to add
    if (!have.empty() && CompareVersions(have, want) == 0 && sameToc && SameFiles(src, dst, { L"Export.lua", L"Formalize_Addon.toc" })) {
        ok = true;
        std::wstring slots;
        if (!sx::EnsureSlotPool(dst, slots)) { ok = false; return slots; }
        RegisterAddon(dst, have);
        return L"Up to date";
    }
    // 1. Everything is copied into a staging folder inside the addon first (the game only loads
    //    what the .toc lists, so it never sees it). Exported designs are never touched.
    const std::wstring stage = paths::Join(dst, L"_fzstage"), aside = paths::Join(dst, L"_fzold");
    DeleteTree(stage);
    DeleteTree(aside);
    std::vector<std::wstring> files, tocs;
    bool staged = StageTree(src, stage, L"", { L"Export.lua" }, files, tocs);
    // The shared scan policy's rules for the sandbox (Policy.lua), from the live policy file.
    {
        const std::string luaPol = staged ? upload::AddonPolicyLua(upload::LocalPolicyText()) : "";
        if (!luaPol.empty()) staged &= paths::WriteFileAtomic(paths::Join(stage, L"Policy.lua"), luaPol);
    }
    // The store's public key for Verify.lua (signed Custom Code), from the key the Designer ships.
    {
        upload::Bytes key;
        if (staged && store::sign::StoreKey(key))
            staged &= paths::WriteFileAtomic(paths::Join(stage, L"StoreKey.lua"),
                                             "-- Formalize: the store's public signing key (written by the Designer from store_sign.pub).\r\n"
                                             "Formalize.STORE_KEY = \"" + upload::Hex(key) + "\"\r\n");
    }
    // Addon plugins (.fapi): unpacked into the addon by RegisterAddon below (AddonPlugins.cpp).
    if (!staged) {
        DeleteTree(stage);
        return L"The addon files could not be prepared, so nothing was changed (is the disk full?).";
    }
    // A first install gets the empty Export.lua the .toc lists; an existing one keeps its designs.
    if (!paths::Exists(paths::Join(dst, L"Export.lua")) &&
        !CopyFileW(paths::Join(src, L"Export.lua").c_str(), paths::Join(dst, L"Export.lua").c_str(), TRUE)) {
        DeleteTree(stage);
        return L"Export.lua could not be made, so nothing was changed.";
    }
    // 2. Swap in, .toc last. Each old file is moved aside first, so a failure puts every one back.
    files.insert(files.end(), tocs.begin(), tocs.end());
    std::vector<std::wstring> done;
    bool swapped = true;
    for (auto& r : files) {
        std::wstring target = paths::Join(dst, r), old = paths::Join(aside, r);
        paths::EnsureDir(paths::Parent(target));
        if (paths::Exists(target)) {
            paths::EnsureDir(paths::Parent(old));
            if (!MoveFileExW(target.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) { swapped = false; break; }
        }
        done.push_back(r);
        if (!MoveFileExW(paths::Join(stage, r).c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { swapped = false; break; }
    }
    if (!swapped) {
        for (auto it = done.rbegin(); it != done.rend(); ++it) {
            std::wstring target = paths::Join(dst, *it), old = paths::Join(aside, *it);
            if (paths::Exists(old)) MoveFileExW(old.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING);
            else DeleteFileW(target.c_str());
        }
        DeleteTree(stage);
        DeleteTree(aside);
        Diag("addon update failed while swapping files; the previous version was put back");
        return L"Some addon files are in use (is the game running?), so the addon was left as it was.";
    }
    DeleteTree(stage);
    DeleteTree(aside);
    ok = true;
    std::wstring slots;
    if (!sx::EnsureSlotPool(dst, slots)) { ok = false; return slots; }
    if (!slots.empty()) Diag(Narrow(slots));
    RegisterAddon(dst, want);
    return have.empty() ? L"Installed" : L"Updated";
}

std::string DesignToLua(const Document& doc, const std::string& name, bool deactivateHidden) {
    FZ_TRACE();
    std::ostringstream o;
    o << "FormalizeExport[" << LuaStr(name) << "] = {\n  format=1, name=" << LuaStr(name) << ", exported=" << LuaStr(report::TimeStamp())
      << ",\n  screen={ width=" << doc.screen.width << ", height=" << doc.screen.height << ", aspect=" << LuaStr(doc.screen.aspect) << " },\n  tree={\n";
    for (auto& r : doc.roots) { NodeToLua(r.get(), o, 2, deactivateHidden); o << ",\n"; }
    o << "  },\n}\n";
    return o.str();
}

std::vector<std::wstring> Describe(const Document& doc) {
    FZ_TRACE();
    std::vector<std::wstring> out;
    doc.Walk([&](Node* n) {
        int depth = 0;
        for (Node* p = n->parent; p; p = p->parent) ++depth;
        std::wstring what;
        switch (n->level) {
        case Level::UI: what = L"a UI"; break;
        case Level::Window: what = L"a movable window" + (n->frameType.empty() ? L"" : L" (" + Widen(n->frameType) + L")"); break;
        case Level::Widget: what = n->frameType.empty() ? L"a frame" : Widen(n->frameType); break;
        case Level::Component: what = n->action ? L"a bar (" + Widen(n->Prop("bar.source", "no source")) + L")" : n->Blank() ? L"a place to click, with no picture" : Widen(n->Prop("role", "picture")); break;
        case Level::Effect: what = L"effect " + Widen(n->Prop("effect.kind", "glow")); break;
        }
        out.push_back(std::wstring(depth * 2, L' ') + Widen(n->name) + L"  \u2192  " + what + (n->visible ? L"" : L"  (hidden)"));
    });
    return out;
}

bool Write(const Document& doc, const std::wstring& addons, const std::string& name, bool deactivateHidden, std::wstring& message) {
    FZ_TRACE();
    // The exporter carried over from sUIte (Export\Layout): bars cut along their path,
    // overlays, colour variants, nine-slice pieces, the style kit, packs.
    sx::Doc sd;
    std::wstring err;
    if (!sx::FromDocument(doc, sd, err)) { message = err; return false; }
    sx::Design d = sx::BuildDesign(sd, Widen(name), deactivateHidden);
    for (auto& w : d.warnings) Diag("note: " + Narrow(w));
    if (!d.errors.empty()) {
        message = L"The design can't be exported yet:";
        for (auto& e : d.errors) message += L"\n  \u2022 " + e;
        return false;
    }
    std::wstring target = paths::Join(addons, kAddonFolder);
    if (!sx::WriteDesign(d, target, message)) return false;
    // Formalize.faf: this design's UI, Widgets and Windows join Available (0.5).
    faf::SaveItems(doc, target, d.safe);
    faf::Rebuild(target, paths::Parent(paths::Parent(addons)));
    if (!g_private) {
        installed::Item it;
        it.kind = "design"; it.id = Narrow(d.safe); it.name = name; it.folder = Narrow(target); it.wow = Narrow(paths::Parent(paths::Parent(addons)));
        installed::Put(it);
    }
    Diag("exported " + name + " into " + Narrow(target));
    return true;
}

int Silent(const std::wstring& project, const std::wstring& wow, const std::wstring& name) {
    FZ_TRACE();
    std::string text, err;
    if (!paths::ReadFile(project, text)) return 2;
    Json j;
    if (!Json::Parse(text, j, &err)) return 3;
    Document doc;
    if (!doc.FromJson(j, err)) return 3;
    std::wstring addons;
    if (!FindAddOns(wow, addons)) return 4;
    bool ok;
    InstallAddon(addons, ok);
    if (!ok) return 5;
    bool blocked = false;
    for (auto& f : CheckDesign(doc))
        if (f.severity == Finding::Blocker) { blocked = true; Diag("can't export: " + f.text); }
    if (blocked) return 6;
    std::wstring msg;
    if (Write(doc, addons, Narrow(name.empty() ? paths::Stem(project) : name), true, msg)) return 0;
    Diag("export failed: " + Narrow(msg));
    return 7;
}

} // namespace fz::exporter

namespace fz::dialogs {

void RunExport(HWND owner) {
    FZ_TRACE();
    App& a = app();
    // 1. The WoW Forever folder: remembered, else asked.
    std::wstring wow = Widen(settings::Str("export.wowFolder"));
    std::wstring addons;
    if (wow.empty() || !exporter::FindAddOns(wow, addons)) {
        wow = PickFolder(owner, L"Choose your WoW Forever folder", wow);
        if (wow.empty()) return;
        if (!exporter::FindAddOns(wow, addons)) {
            Info(owner, L"Export", L"No Interface\\AddOns folder was found inside that folder (searched 7 levels deep).");
            return;
        }
        settings::Set("export.wowFolder", Narrow(wow));
        settings::Save();
    }
    // 2. Problems and blockers, and what everything becomes.
    auto findings = CheckDesign(a.doc);
    std::wstring list;
    int blockers = 0;
    for (auto& f : findings) {
        if (f.severity == Finding::Blocker) ++blockers;
        if (f.severity != Finding::Note) list += (f.severity == Finding::Blocker ? L"\u26D4 " : L"\u26A0 ") + Widen(f.text) + L"\n";
    }
    std::wstring describe;
    for (auto& l : exporter::Describe(a.doc)) describe += l + L"\n";
    // Which effects and animations play in game (checklist 1.13), shown before export.
    auto inGame = gamesupport::List(a.doc);
    if (!inGame.empty()) {
        describe += L"\nIn game:\n";
        for (auto& l : inGame) describe += l + L"\n";
    }
    if (blockers) {
        Info(owner, L"Export", L"Export can't run yet:\n\n" + list + L"\nWhat everything becomes:\n" + describe);
        return;
    }
    // 3. Design name: starts as the file's name; the last one per file is remembered.
    std::string key = "export.name." + Narrow(paths::FileName(a.filePath.empty() ? L"untitled" : a.filePath));
    std::wstring name = Widen(settings::Str(key, Narrow(a.ProjectName())));
    name = AskText(owner, L"Export", L"Design name:\n\n" + (list.empty() ? L"" : L"Check these:\n" + list + L"\n") + L"What everything becomes:\n" + describe, name);
    if (name.empty()) return;
    settings::Set(key, Narrow(name));
    // 4. Hidden items.
    std::vector<std::string> hidden;
    a.doc.Walk([&](Node* n) { if (!n->visible) hidden.push_back(n->name); });
    bool deactivate = false;
    if (!hidden.empty()) {
        std::wstring names;
        for (size_t i = 0; i < hidden.size() && i < 6; ++i) names += (i ? L", " : L"") + Widen(hidden[i]);
        if (hidden.size() > 6) names += L" and " + std::to_wstring(hidden.size() - 6) + L" more";
        deactivate = Confirm(owner, L"Export", names + L" " + (hidden.size() == 1 ? L"is" : L"are") + L" hidden here. Deactivate them in game too?\n\n(They can be turned on again in the addon's settings.)");
    }
    // 5. Install or update the addon, then write the design.
    plugins::SendEvent("export.before", Narrow(name).c_str());
    bool ok;
    std::wstring inst = exporter::InstallAddon(addons, ok);
    if (!ok) { Info(owner, L"Export", inst); return; }
    std::wstring msg;
    bool wrote = exporter::Write(a.doc, addons, Narrow(name), deactivate, msg);
    settings::Save();
    plugins::SendEvent("export.after", Narrow(name).c_str());
    Info(owner, L"Export", L"Addon: " + inst + L"\n" + msg);
    if (wrote) a.SetStatus(msg);
}

} // namespace fz::dialogs
