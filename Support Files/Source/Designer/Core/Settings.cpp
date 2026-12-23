#include "Core/Settings.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"

namespace fz::settings {

static Json g_root = Json::Object();
static std::wstring File() { return paths::Support(L"Settings\\settings.json"); }

void Load() {
    FZ_TRACE();
    std::string text;
    if (paths::ReadFile(File(), text)) {
        Json j;
        if (Json::Parse(text, j) && j.IsObject()) { g_root = j; return; }
        // Damaged settings: keep a copy aside and start from defaults (0.4).
        paths::WriteFileAtomic(File() + L".damaged", text);
    }
    g_root = Json::Object();
}

void Save() {
    FZ_TRACE();
    paths::WriteFileAtomic(File(), g_root.Dump());
}

Json& Root() { return g_root; }

std::string Str(const std::string& key, const std::string& def) { return g_root.Get(key).Str(def); }
double Num(const std::string& key, double def) { return g_root.Get(key).AsNumber(def); }
bool Bool(const std::string& key, bool def) { const Json& j = g_root.Get(key); return j.IsNull() ? def : j.AsBool(def); }
void Set(const std::string& key, Json v) { g_root.Set(key, std::move(v)); }

std::vector<std::wstring> RecentFiles() {
    FZ_TRACE();
    std::vector<std::wstring> out;
    for (auto& j : g_root.Get("recent").Items())
        if (j.IsString()) out.push_back(Widen(j.AsString()));
    return out;
}

void AddRecentFile(const std::wstring& path) {
    FZ_TRACE();
    Json list = Json::Array();
    list.Push(Json(Narrow(path)));
    for (auto& p : RecentFiles())
        if (_wcsicmp(p.c_str(), path.c_str()) != 0 && list.size() < 5) list.Push(Json(Narrow(p)));
    g_root.Set("recent", list);
    Save();
}

} // namespace fz::settings
