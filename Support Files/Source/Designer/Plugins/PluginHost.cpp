#include "Plugins/PluginHost.h"
#include "Core/Trace.h"
#include "Plugins/FormalizePlugin.h"
#include "App.h"
#include "Core/Paths.h"
#include "Core/Report.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Ui/PropertiesPanel.h"
#include <windows.h>

namespace fz::plugins {

namespace {
std::vector<Info> g_list;
std::string g_buf;                       // returned strings live here until the next call
std::vector<std::pair<std::string, std::string>> g_commands;

struct Loaded { FzPluginEventFn event = nullptr; FzPluginShutdownFn shutdown = nullptr; };
std::vector<Loaded> g_fns;               // parallel to g_list

FzHost MakeHost() {
    FZ_TRACE();
    FzHost h{};
    h.api = FZ_PLUGIN_API;
    h.log = [](const char* t) { report::Error(std::string("Plugin: ") + (t ? t : "")); };
    h.document_json = [] { g_buf = app().doc.ToJson().Dump(); return g_buf.c_str(); };
    h.set_document_json = [](const char* j, const char* label) -> int {
        bool ok = false;
        app().Guard("Plugin change", [&] {
            Json v;
            std::string err;
            if (!Json::Parse(j ? j : "", v, &err)) return;
            if (!app().doc.FromJson(v, err)) return;
            app().Changed(label ? label : "Plugin change");
            ok = true;
        });
        return ok ? 1 : 0;
    };
    h.selection = [] { g_buf.clear(); for (auto& s : app().selected) { if (!g_buf.empty()) g_buf += ","; g_buf += s; } return g_buf.c_str(); };
    h.select = [](const char* ids) {
        std::vector<Node*> nodes;
        for (auto& id : Split(ids ? ids : "", ',')) if (Node* n = app().doc.Find(Trim(id))) nodes.push_back(n);
        app().SetSelection(nodes);
    };
    h.set_property = [](const char* id, const char* k, const char* v) -> int {
        Node* n = app().doc.Find(id ? id : "");
        if (!n || !k) return 0;
        PropertiesPanel::Set(n, k, v ? v : "");
        return 1;
    };
    h.get_property = [](const char* id, const char* k) -> const char* {
        Node* n = app().doc.Find(id ? id : "");
        g_buf = n && k ? PropertiesPanel::Get(n, k) : "";
        return g_buf.c_str();
    };
    h.commit = [](const char* l) { app().Changed(l ? l : "Plugin change"); };
    h.undo = [] { app().Undo(); };
    h.redo = [] { app().Redo(); };
    h.refresh = [] { app().Refresh(); };
    h.support_path = [] { g_buf = Narrow(paths::Support()); return g_buf.c_str(); };
    h.add_command = [](const char* id, const char* label) { if (id && label) g_commands.push_back({ id, label }); };
    h.status = [](const char* t) { app().SetStatus(Widen(t ? t : "")); };
    return h;
}
FzHost g_host;

// Calls into a plugin's own code. A crash there (access violation, illegal instruction,
// division by zero) is caught by a vectored handler that resumes at the point saved
// before the call, so the call just returns false and the Designer keeps running.
struct alignas(16) Guarded {
    CONTEXT resume;
    volatile LONG failed = 0;
    DWORD code = 0;
};
thread_local Guarded* t_guard = nullptr;
PVOID g_veh = nullptr;

LONG CALLBACK PluginFault(EXCEPTION_POINTERS* ep) {
    Guarded* g = t_guard;
    if (!g || !ep || !ep->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;
    DWORD c = ep->ExceptionRecord->ExceptionCode;
    if (c != EXCEPTION_ACCESS_VIOLATION && c != EXCEPTION_ILLEGAL_INSTRUCTION && c != EXCEPTION_PRIV_INSTRUCTION &&
        c != EXCEPTION_INT_DIVIDE_BY_ZERO && c != EXCEPTION_ARRAY_BOUNDS_EXCEEDED && c != EXCEPTION_DATATYPE_MISALIGNMENT &&
        c != EXCEPTION_IN_PAGE_ERROR)
        return EXCEPTION_CONTINUE_SEARCH;   // (C++ exceptions and stack overflows are not resumed here)
    g->failed = 1;
    g->code = c;
    t_guard = nullptr;
    *ep->ContextRecord = g->resume;
    return EXCEPTION_CONTINUE_EXECUTION;
}

#ifdef _MSC_VER
#define FZ_NOINLINE __declspec(noinline)
#else
#define FZ_NOINLINE __attribute__((noinline))
#endif
template <class F> FZ_NOINLINE bool SafeCall(F&& f, DWORD& code) {
    if (!g_veh) g_veh = AddVectoredExceptionHandler(1, PluginFault);
    Guarded g;
    Guarded* outer = t_guard;
    size_t depth = trace::Depth();
    RtlCaptureContext(&g.resume);
    if (g.failed) {                      // back here from PluginFault
        t_guard = outer;
        trace::Truncate(depth);          // (the frames inside the plugin call were skipped)
        code = g.code;
        return false;
    }
    t_guard = &g;
    try { f(); } catch (...) { t_guard = outer; code = 0xE06D7363; return false; }
    t_guard = outer;
    return true;
}

// The plugin's 8-character ID (from its file name), for reports and Go to ID.
std::string PluginId(const Info& info) {
    FZ_TRACE();
    std::string n = Narrow(paths::FileName(info.file));
    return detail::MakeFnId(detail::Fnv(n.c_str())).c;
}

void Fail(Info& info, Loaded& fns, const char* during, DWORD code) {
    FZ_TRACE();
    char hex[16];
    snprintf(hex, sizeof hex, "0x%08lX", (unsigned long)code);
    info.error = L"crashed (" + Widen(hex) + L") in " + Widen(during) + L" and was switched off";
    report::Error("A Designer plugin crashed (" + std::string(hex) + ") in " + during +
                  " and was switched off. Everything else keeps running.",
                  "Plugin: " + Narrow(info.name), PluginId(info));
    // Not unloaded: its code may still be referenced (a crash can leave it half done).
    fns = {};
    info.enabled = false;
    settings::Set("plugins.off." + Narrow(paths::FileName(info.file)), true);
    settings::Save();
}

bool Enabled(const std::wstring& file) {
    FZ_TRACE();
    return settings::Bool("plugins.off." + Narrow(paths::FileName(file)), false) == false;
}

void Load(Info& info, Loaded& fns) {
    FZ_TRACE();
    info.error.clear();
    HMODULE m = LoadLibraryExW(info.file.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m) { info.error = L"could not be loaded"; info.enabled = false; return; }
    auto init = (FzPluginInitFn)(void*)GetProcAddress(m, "fz_plugin_init");
    if (!init) { FreeLibrary(m); info.error = L"is not a Formalize plugin"; info.enabled = false; return; }
    FzPluginInfo pi{};
    int ok = 0;
    DWORD code = 0;
    if (!SafeCall([&] { ok = init(&g_host, &pi); }, code)) { Fail(info, fns, "start", code); return; }
    if (!ok) { FreeLibrary(m); info.error = L"failed to start and was switched off"; info.enabled = false; return; }
    pi.name[sizeof pi.name - 1] = 0;
    pi.description[sizeof pi.description - 1] = 0;
    if (pi.name[0]) info.name = Widen(pi.name);
    info.description = Widen(pi.description);
    info.module = m;
    fns.event = (FzPluginEventFn)(void*)GetProcAddress(m, "fz_plugin_event");
    fns.shutdown = (FzPluginShutdownFn)(void*)GetProcAddress(m, "fz_plugin_shutdown");
}

void Unload(Info& info, Loaded& fns) {
    FZ_TRACE();
    if (!info.module) return;
    DWORD code = 0;
    if (fns.shutdown && !SafeCall([&] { fns.shutdown(); }, code)) { Fail(info, fns, "shutdown", code); return; }
    FreeLibrary((HMODULE)info.module);
    info.module = nullptr;
    fns = {};
}
} // namespace

void LoadAll() {
    FZ_TRACE();
    g_host = MakeHost();
    std::wstring dir = paths::Plugins(L"Designer");
    paths::EnsureDir(dir);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(paths::Join(dir, L"*.fdpi").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        Info info;
        info.file = paths::Join(dir, fd.cFileName);
        info.name = paths::Stem(info.file);
        info.enabled = Enabled(info.file);
        g_list.push_back(info);
        g_fns.push_back({});
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    for (size_t i = 0; i < g_list.size(); ++i) if (g_list[i].enabled) Load(g_list[i], g_fns[i]);
    SendEvent("start", "");
}

void UnloadAll() {
    FZ_TRACE();
    for (size_t i = 0; i < g_list.size(); ++i) Unload(g_list[i], g_fns[i]);
}

std::vector<Info>& List() { return g_list; }

void SetEnabled(const std::wstring& file, bool on) {
    FZ_TRACE();
    settings::Set("plugins.off." + Narrow(paths::FileName(file)), !on);
    settings::Save();
    for (size_t i = 0; i < g_list.size(); ++i) {
        if (g_list[i].file != file) continue;
        g_list[i].enabled = on;
        if (on && !g_list[i].module) Load(g_list[i], g_fns[i]);
        if (!on) Unload(g_list[i], g_fns[i]);
    }
}

void SendEvent(const char* name, const char* data) {
    FZ_TRACE();
    for (size_t i = 0; i < g_list.size(); ++i) {
        if (!g_list[i].module || !g_fns[i].event) continue;
        DWORD code = 0;
        auto fn = g_fns[i].event;
        if (!SafeCall([&] { fn(name, data); }, code))
            Fail(g_list[i], g_fns[i], (std::string("the \"") + (name ? name : "") + "\" event").c_str(), code);
    }
}

} // namespace fz::plugins
