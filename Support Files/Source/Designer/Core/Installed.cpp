// The local "installed" registry (see Installed.h).
#include "Core/Installed.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>
#include <ctime>
#include <mutex>

namespace fz::installed {

namespace {

std::recursive_mutex g_lock;

std::wstring File() { FZ_TRACE(); return paths::Support(L"Settings\\installed.json"); }

std::string Now() {
    FZ_TRACE();
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    gmtime_s(&tm, &t);
    char b[32];
    std::strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return b;
}

Json Load() {
    FZ_TRACE();
    std::string t;
    Json j;
    if (paths::ReadFile(File(), t) && Json::Parse(t, j) && j.IsArray()) return j;
    // the store's own list from before the registry: its downloads move in once
    Json list = Json::Array();
    std::string old;
    Json o;
    if (paths::ReadFile(paths::Support(L"Downloads\\installed.json"), old) && Json::Parse(old, o) && o.IsArray())
        for (auto& x : o.Items()) {
            Json y = x;
            y.Set("kind", "store");
            y.Set("version", std::to_string(x.Get("version").AsInt(1)));
            list.Push(y);
        }
    return list;
}

void Save(const Json& list) {
    FZ_TRACE();
    paths::EnsureDir(paths::Support(L"Settings"));
    paths::WriteFileAtomic(File(), list.Dump(true));
}

bool Same(const Json& x, const std::string& kind, const std::string& id, const std::string& folder) {
    FZ_TRACE();
    return x.Get("kind").Str() == kind && x.Get("id").Str() == id && (folder.empty() || ToLower(x.Get("folder").Str()) == ToLower(folder));
}

} // namespace

std::vector<Item> List(const std::string& kind) {
    FZ_TRACE();
    std::lock_guard<std::recursive_mutex> l(g_lock);
    std::vector<Item> out;
    const Json list = Load();   // kept: Items() refers into it
    for (auto& x : list.Items()) {
        if (!kind.empty() && x.Get("kind").Str() != kind) continue;
        Item i;
        i.kind = x.Get("kind").Str(); i.id = x.Get("id").Str(); i.name = x.Get("name").Str(); i.section = x.Get("section").Str();
        i.version = x.Get("version").IsNumber() ? std::to_string(x.Get("version").AsInt()) : x.Get("version").Str();
        i.sha512 = x.Get("sha512").Str(); i.folder = x.Get("folder").Str(); i.wow = x.Get("wow").Str(); i.when = x.Get("when").Str();
        out.push_back(i);
    }
    return out;
}

void Put(const Item& i) {
    FZ_TRACE();
    std::lock_guard<std::recursive_mutex> l(g_lock);
    Json list = Load();
    auto& it = list.Items();
    // a store entry is in one place; a design or the addon once per WoW folder
    const std::string where = i.kind == "store" ? "" : i.folder;
    it.erase(std::remove_if(it.begin(), it.end(), [&](const Json& x) { return Same(x, i.kind, i.id, where); }), it.end());
    Json x = Json::Object();
    x.Set("kind", i.kind); x.Set("id", i.id); x.Set("name", i.name); x.Set("section", i.section); x.Set("version", i.version);
    x.Set("sha512", i.sha512); x.Set("folder", i.folder); x.Set("wow", i.wow); x.Set("when", i.when.empty() ? Now() : i.when);
    list.Push(x);
    Save(list);
}

bool Remove(const std::string& kind, const std::string& id, const std::string& folder) {
    FZ_TRACE();
    std::lock_guard<std::recursive_mutex> l(g_lock);
    Json list = Load();
    auto& it = list.Items();
    size_t before = it.size();
    it.erase(std::remove_if(it.begin(), it.end(), [&](const Json& x) { return Same(x, kind, id, folder); }), it.end());
    Save(list);
    return it.size() != before;
}

} // namespace fz::installed
