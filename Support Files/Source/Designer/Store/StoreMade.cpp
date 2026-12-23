// Store-Made Packages (see StoreMade.h).
#include "Store/StoreMade.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include "Store/Client.h"
#include "Store/Meta.h"
#include <algorithm>
#include <map>
#include <set>

namespace fz::store {

namespace {
std::wstring PicksFile() { FZ_TRACE(); return paths::Support(L"Settings\\store_picks.json"); }

bool SafeName(const std::wstring& n) {
    FZ_TRACE();
    if (n.empty() || n.size() > 80) return false;
    for (wchar_t c : n) if (c < 32 || wcschr(L"<>:\"/\\|?*", c)) return false;
    return n != L"." && n != L"..";
}
} // namespace

std::vector<Pick> Picks() {
    FZ_TRACE();
    std::vector<Pick> out;
    std::string text;
    Json j;
    if (!paths::ReadFile(PicksFile(), text) || !Json::Parse(text, j)) return out;
    for (auto& p : j.Get("picks").Items()) {
        Pick k{ p.Get("entry").Str(), p.Get("component").Str(), p.Get("name").Str() };
        if (!k.entry.empty() && !k.component.empty()) out.push_back(k);
    }
    return out;
}

void SetPicks(const std::vector<Pick>& picks) {
    FZ_TRACE();
    Json list = Json::Array();
    for (auto& p : picks) {
        Json x = Json::Object();
        x.Set("entry", p.entry);
        x.Set("component", p.component);
        x.Set("name", p.name);
        list.Push(x);
    }
    Json j = Json::Object();
    j.Set("picks", list);
    paths::EnsureDir(paths::Support(L"Settings"));
    paths::WriteFileAtomic(PicksFile(), j.Dump(true));
}

bool IsPicked(const std::string& entry, const std::string& component) {
    FZ_TRACE();
    for (auto& p : Picks()) if (p.entry == entry && p.component == component) return true;
    return false;
}

void TogglePick(const Pick& k) {
    FZ_TRACE();
    auto all = Picks();
    auto it = std::find_if(all.begin(), all.end(), [&](const Pick& p) { return p.entry == k.entry && p.component == k.component; });
    if (it != all.end()) all.erase(it); else all.push_back(k);
    SetPicks(all);
}

std::wstring MakeStoreMadePackage(const std::vector<Pick>& picks, const std::wstring& name, std::string& error) {
    FZ_TRACE();
    if (picks.empty()) { error = "pick at least one Component first"; return L""; }
    if (!SafeName(name)) { error = "the package name can't be used as a folder name"; return L""; }
    // the picked Components, unchanged (same IDs and settings, so the store recognises them)
    Document out;
    Node* holder = out.Create(Level::Widget, nullptr, -1, Narrow(name));
    holder->frameType = "Custom Element";
    std::map<std::string, Document> docs;
    std::set<std::string> from, seen;
    for (auto& p : picks) {
        if (!seen.insert(p.component).second) continue;
        auto d = docs.find(p.entry);
        if (d == docs.end()) {
            std::string text, err;
            Json j;
            Document doc;
            if (!paths::ReadFile(paths::Support(L"Downloads\\" + Widen(p.entry) + L"\\design.fpf"), text)) {
                error = "download entry " + p.entry + " first";
                return L"";
            }
            if (!Json::Parse(text, j) || !doc.FromJson(j, err)) { error = "entry " + p.entry + "'s design couldn't be read"; return L""; }
            d = docs.emplace(p.entry, std::move(doc)).first;
        }
        Node* n = d->second.Find(p.component);
        if (!n || n->level != Level::Component) { error = "entry " + p.entry + " has no Component " + p.component + " (any more)"; return L""; }
        // added as they are (Insert would rename a clashing name, and the store would see a changed part)
        auto c = n->Clone(false);
        c->parent = holder;
        holder->children.push_back(std::move(c));
        from.insert(p.entry);
    }
    const std::wstring dir = paths::Support(L"Shared\\" + name);
    paths::EnsureDir(dir);
    if (!paths::WriteFileAtomic(paths::Join(dir, L"design.fpf"), out.ToJson().Dump(true))) { error = "the package couldn't be written"; return L""; }
    Meta m;
    m.name = Narrow(name);
    m.section = "Components";
    m.author = SignedInAs();
    std::string parents;
    for (auto& e : from) parents += (parents.empty() ? "" : ", ") + e;
    m.parents = parents;
    m.description = "A Store-Made Package of Components from " + parents + ".";
    m.created = m.updated = NowUtc();
    paths::WriteFileAtomic(paths::Join(dir, L"info.txt"), ToInfo(m));
    // local note only (never packed): tells the Designer not to ask for the upload requirements
    Json note = Json::Object();
    note.Set("format", "formalize-store-made-1");
    Json list = Json::Array();
    for (auto& p : picks) { Json x = Json::Object(); x.Set("entry", p.entry); x.Set("component", p.component); list.Push(x); }
    note.Set("picks", list);
    paths::WriteFileAtomic(paths::Join(dir, L"store_made.json"), note.Dump(true));
    return dir;
}

bool IsStoreMadeFolder(const std::wstring& folder) {
    FZ_TRACE();
    std::string text;
    Json j;
    return paths::ReadFile(paths::Join(folder, L"store_made.json"), text) && Json::Parse(text, j) && j.Get("format").Str() == "formalize-store-made-1";
}

} // namespace fz::store
