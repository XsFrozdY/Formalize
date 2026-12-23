#include "Store/UiBuilder.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/UploadRules.h"
#include "Doc/Document.h"
#include "Store/Meta.h"
#include <algorithm>
#include <functional>
#include <map>
#include <set>

namespace fz::store::builder {

namespace {
std::wstring File() { FZ_TRACE(); return paths::Support(L"Settings\\store_builder.json"); }

void Keep(const std::vector<Choice>& all) {
    FZ_TRACE();
    Json list = Json::Array();
    for (auto& c : all) {
        Json x = Json::Object();
        x.Set("slot", c.slot); x.Set("entry", c.entry); x.Set("part", c.part); x.Set("name", c.name); x.Set("by", c.by);
        list.Push(x);
    }
    Json j = Json::Object();
    j.Set("choices", list);
    paths::EnsureDir(paths::Support(L"Settings"));
    paths::WriteFileAtomic(File(), j.Dump(true));
}

std::wstring DesignOf(const std::string& entry) { FZ_TRACE(); return paths::Support(L"Downloads\\" + Widen(entry) + L"\\design.fpf"); }

bool Fits(const Slot& s, const std::string& type) {
    FZ_TRACE();
    return std::any_of(s.types.begin(), s.types.end(), [&](const std::string& t) { return _stricmp(t.c_str(), type.c_str()) == 0; });
}
} // namespace

std::vector<Slot> Slots() {
    FZ_TRACE();
    std::vector<Slot> out;
    const Json& r = rules::Rules();
    const Json& ui = r.Get("ui");
    auto rule = [&](const std::string& name) -> const Json* {
        for (auto& w : r.Get("widgets").Items()) if (w.Get("name").Str() == name) return &w;
        return nullptr;
    };
    for (auto& n : ui.Get("requires_widgets").Items()) {
        const Json* w = rule(n.Str());
        if (!w) continue;
        Slot s;
        s.key = "widget:" + n.Str();
        s.label = n.Str();
        if (s.label.size() > 7 && s.label.compare(s.label.size() - 7, 7, " Widget") == 0) s.label.resize(s.label.size() - 7);
        s.group = "Widgets";
        for (auto& t : w->Get("types").Items()) s.types.push_back(t.Str());
        out.push_back(s);
    }
    if (const Json* w = rule(ui.Get("requires_every_type_of").Str()))
        for (auto& t : w->Get("types").Items()) out.push_back({ "window:" + t.Str(), t.Str(), "Windows", { t.Str() } });
    return out;
}

std::vector<Choice> Choices() {
    FZ_TRACE();
    std::vector<Choice> out;
    std::string text;
    Json j;
    if (!paths::ReadFile(File(), text) || !Json::Parse(text, j)) return out;
    for (auto& x : j.Get("choices").Items()) {
        Choice c{ x.Get("slot").Str(), x.Get("entry").Str(), x.Get("part").Str(), x.Get("name").Str(), x.Get("by").Str() };
        if (!c.slot.empty() && !c.entry.empty() && !c.part.empty() && !Of(out, c.slot)) out.push_back(c);
    }
    return out;
}

const Choice* Of(const std::vector<Choice>& all, const std::string& slot) {
    FZ_TRACE();
    for (auto& c : all) if (c.slot == slot) return &c;
    return nullptr;
}

void Choose(const Choice& c) {
    FZ_TRACE();
    auto all = Choices();
    all.erase(std::remove_if(all.begin(), all.end(), [&](const Choice& o) { return o.slot == c.slot; }), all.end());
    all.push_back(c);
    Keep(all);
}

void Clear(const std::string& slot) {
    FZ_TRACE();
    auto all = Choices();
    all.erase(std::remove_if(all.begin(), all.end(), [&](const Choice& o) { return slot.empty() || o.slot == slot; }), all.end());
    Keep(all);
}

int Add(const Choice& part, const std::string& type, bool component) {
    FZ_TRACE();
    Choice c = part;
    int n = 0;
    if (!component) {
        const auto all = Choices();
        for (auto& s : Slots()) if (Fits(s, type) && !Of(all, s.key)) { c.slot = s.key; Choose(c); ++n; }
    }
    if (!n) { c.slot = (component ? "component:" : "part:") + c.part; Choose(c); n = 1; }
    return n;
}

bool Added(const std::string& entry, const std::string& part) {
    FZ_TRACE();
    const auto all = Choices();
    return std::any_of(all.begin(), all.end(), [&](const Choice& c) { return c.entry == entry && c.part == part; });
}

void Remove(const std::string& entry, const std::string& part) {
    FZ_TRACE();
    auto all = Choices();
    all.erase(std::remove_if(all.begin(), all.end(), [&](const Choice& c) { return c.entry == entry && c.part == part; }), all.end());
    Keep(all);
}

int Filled() {
    FZ_TRACE();
    const auto all = Choices();
    int n = 0;
    for (auto& s : Slots()) n += Of(all, s.key) ? 1 : 0;
    return n;
}

bool Full() { FZ_TRACE(); const int n = (int)Slots().size(); return n > 0 && Filled() == n; }

std::vector<Choice> Offers(const Slot& s, const std::vector<Entry>& index) {
    FZ_TRACE();
    std::vector<Choice> out;
    for (auto& e : index)
        for (auto& f : e.frames)
            if (Fits(s, f.type)) out.push_back({ s.key, e.id, f.id, f.name, e.author });
    return out;
}

std::vector<std::string> Missing() {
    FZ_TRACE();
    std::set<std::string> want;
    for (auto& c : Choices()) if (!paths::Exists(DesignOf(c.entry))) want.insert(c.entry);
    return { want.begin(), want.end() };
}

std::wstring Make(const std::wstring& name, std::string& error) {
    FZ_TRACE();
    const auto slots = Slots();
    const auto all = Choices();
    std::string open;
    for (auto& s : slots) if (!Of(all, s.key)) open += (open.empty() ? "" : ", ") + s.label;
    if (slots.empty()) { error = "the store's list of what a UI needs is missing"; return L""; }
    if (!open.empty()) { error = "the checklist still needs: " + open; return L""; }
    if (name.empty() || name.size() > 80 || name == L"." || name == L".." || std::any_of(name.begin(), name.end(), [](wchar_t c) { return c < 32 || wcschr(L"<>:\"/\\|?*", c); })) {
        error = "the name can't be used as a folder name";
        return L"";
    }
    Document out;
    Node* ui = out.Create(Level::UI, nullptr, -1, Narrow(name));
    ui->PutProp("pack", "ui");
    std::map<std::string, Document> docs;
    std::set<std::string> from, ids, taken;
    // every line of the checklist, then what was added on top of it
    std::vector<std::pair<Choice, const Slot*>> take;
    for (auto& s : slots) take.push_back({ *Of(all, s.key), &s });
    for (auto& c : all) if (c.slot.rfind("part:", 0) == 0 || c.slot.rfind("component:", 0) == 0) take.push_back({ c, nullptr });
    Node* loose = nullptr;   // single Components stand in a Widget of their own
    for (auto& [c, slot] : take) {
        const std::string label = slot ? slot->label : c.name;
        auto d = docs.find(c.entry);
        if (d == docs.end()) {
            std::string text, err;
            Json j;
            Document doc;
            if (!paths::ReadFile(DesignOf(c.entry), text)) { error = "download entry " + c.entry + " first (" + label + ")"; return L""; }
            if (!Json::Parse(text, j) || !doc.FromJson(j, err)) { error = "entry " + c.entry + "'s design couldn't be read"; return L""; }
            d = docs.emplace(c.entry, std::move(doc)).first;
        }
        Node* n = d->second.Find(c.part);
        if (!n || (slot && !Fits(*slot, n->frameType))) { error = c.name + " isn't in entry " + c.entry + " any more: choose another part for " + label; return L""; }
        if (!taken.insert(c.part).second) continue;   // (one part that fills two lines goes in once)
        // As it is, with its own IDs: the store compares it with the one it checked.
        std::unique_ptr<Node> copy = n->Clone(false);
        std::string twice;
        std::function<void(const Node&)> walk = [&](const Node& q) { if (!ids.insert(q.id).second && twice.empty()) twice = q.name; for (auto& k : q.children) walk(*k); };
        walk(*copy);
        if (!twice.empty()) { error = c.name + " holds a part another choice brings already (" + twice + "): choose another one for " + label; return L""; }
        Node* into = ui;
        if (c.slot.rfind("component:", 0) == 0) {
            if (!loose) { loose = out.Create(Level::Widget, ui, -1, "Components"); loose->frameType = "Custom Element"; }
            into = loose;
        }
        copy->parent = into;
        into->children.push_back(std::move(copy));
        from.insert(c.entry);
    }
    if (const rules::Result need = rules::Check(out); !need.Ok()) { error = need.Text(12); return L""; }
    const std::wstring dir = paths::Support(L"Shared\\" + name);
    paths::EnsureDir(dir);
    if (!paths::WriteFileAtomic(paths::Join(dir, L"design.fpf"), out.ToJson().Dump(true))) { error = "the UI couldn't be written"; return L""; }
    Meta m;
    m.name = Narrow(name);
    m.section = GuessSection(out);
    m.author = SignedInAs();
    std::string parents;
    for (auto& e : from) parents += (parents.empty() ? "" : ", ") + e;
    m.parents = parents;
    m.description = "A UI built from parts in the store: " + parents + ".";
    m.contains = PartsOf(out);
    m.packs = Narrow(name) + " (UI)";
    m.created = m.updated = NowUtc();
    paths::WriteFileAtomic(paths::Join(dir, L"info.txt"), ToInfo(m));
    return dir;
}

} // namespace fz::store::builder
