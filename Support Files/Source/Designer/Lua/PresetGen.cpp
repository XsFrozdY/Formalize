#include "Lua/PresetGen.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include "Doc/Node.h"
#include "Doc/ShapeGen.h"
#include "Tools/BarPath.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

namespace fz::presetgen {

namespace {

const char* kExitMarker = "\x01fz-exit";
const wchar_t* kManifest = L"generated_by_formalize.txt";
std::string* g_log = nullptr;
std::vector<std::pair<std::string, std::string>>* g_files = nullptr;   // (path inside the folder, project JSON)

int Write(lua_State* L) {
    int n = lua_gettop(L);
    for (int i = 1; i <= n; ++i) {
        size_t len = 0;
        const char* s = lua_tolstring(L, i, &len);
        if (s && g_log) g_log->append(s, len);
    }
    return 0;
}

int Print(lua_State* L) {
    Write(L);
    if (g_log) g_log->push_back('\n');
    return 0;
}

int Exit(lua_State* L) {
    int code = (int)luaL_optinteger(L, 1, 0);
    lua_pushfstring(L, "%s%d", kExitMarker, code);
    return lua_error(L);
}

// emit(path, json): one Element ("1 Frames/1 Unit Frames/01 Player Frame - Orbit.fpf").
int Emit(lua_State* L) {
    size_t pl = 0, jl = 0;
    const char* p = luaL_checklstring(L, 1, &pl);
    const char* j = luaL_checklstring(L, 2, &jl);
    if (g_files) g_files->push_back({ std::string(p, pl), std::string(j, jl) });
    return 0;
}

// shape(kind, l, t, r, b [, params]) -> { {x, y, inx, iny, outx, outy, type}, ... }, closed: the Designer's own
// parametric outline (shapegen::Make), handles as offsets from their point, exactly what the Shape menu makes.
int MakeShape(lua_State* L) {
    std::string kind = luaL_checkstring(L, 1);
    Rect box{ luaL_checknumber(L, 2), luaL_checknumber(L, 3), luaL_checknumber(L, 4), luaL_checknumber(L, 5) };
    if (box.r < box.l) std::swap(box.l, box.r);
    if (box.b < box.t) std::swap(box.t, box.b);
    shapegen::Params p;
    if (lua_istable(L, 6)) {
        auto num = [&](const char* k, double d) {
            lua_getfield(L, 6, k);
            double v = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : d;
            lua_pop(L, 1);
            return v;
        };
        p.radius = num("radius", p.radius);
        p.points = (int)num("points", p.points);
        p.inner = num("inner", p.inner);
        p.thickness = num("thickness", p.thickness);
        p.sweep = num("sweep", p.sweep);
        p.slant = num("slant", p.slant);
        p.sides = (int)num("sides", p.sides);
        p.bend = num("bend", p.bend);
    }
    Shape s;
    if (!shapegen::Make(s, kind, box, p)) return luaL_error(L, "unknown shape kind '%s'", kind.c_str());
    lua_newtable(L);
    int i = 0;
    for (auto& q : s.points) {
        lua_newtable(L);
        const double v[7] = { q.p.x, q.p.y, q.in.x, q.in.y, q.out.x, q.out.y, (double)(int)q.type };
        for (int k = 0; k < 7; ++k) { lua_pushnumber(L, v[k]); lua_rawseti(L, -2, k + 1); }
        lua_rawseti(L, -2, ++i);
    }
    lua_pushboolean(L, s.closed);
    return 2;
}

// The outline position nearest to `p` (sampled: 256 steps per segment).
OutlinePos Nearest(const Shape& s, Vec2 p) {
    OutlinePos best;
    double bd = 1e300;
    for (int seg = 0; seg < s.SegmentCount(); ++seg) {
        for (int k = 0; k <= 256; ++k) {
            double t = k / 256.0;
            Vec2 q = s.SegmentPoint(seg, t);
            double d = (q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y);
            if (d < bd) { bd = d; best = { seg, t }; }
        }
    }
    return best;
}

Vec2 JVec(const Json& j) { return { j[0].AsNumber(), j[1].AsNumber() }; }

// Bars: "barEnds": [sx, sy, ex, ey] (points on the outline, START = 0 %, END = 100 %) and an optional
// "barLine" (a line of its own, for bars the automatic line can't follow) become the Designer's barPath.
bool FixNode(Json& node, std::string& err) {
    if (node.Has("shape")) {
        Json& js = const_cast<Json&>(node.Get("shape"));
        if (js.Has("barEnds")) {
            const Json& e = js.Get("barEnds");
            Shape s = Shape::FromJson(js);
            s.pathStart = Nearest(s, { e[0].AsNumber(), e[1].AsNumber() });
            s.pathEnd = Nearest(s, { e[2].AsNumber(), e[3].AsNumber() });
            if (!s.pathStart.Valid() || !s.pathEnd.Valid()) { err = "a bar without an outline: " + node.Get("name").Str(); return false; }
            s.barPath.clear();
            if (js.Has("barLine")) for (auto& p : js.Get("barLine").Items()) s.barPath.push_back(JVec(p));
            else s.barPath = MakeBarPath(s, s.pathStart, s.pathEnd);
            if (s.barPath.size() < 2) { err = "no Pathing line could be made for " + node.Get("name").Str(); return false; }
            js = s.ToJson();
        }
    }
    if (node.Has("children")) {
        for (auto& c : const_cast<Json&>(node.Get("children")).Items()) if (!FixNode(c, err)) return false;
    }
    return true;
}

std::wstring Local(const std::wstring& folder, const std::string& rel) {
    std::wstring w = Widen(rel);
    std::replace(w.begin(), w.end(), L'/', L'\\');
    return paths::Join(folder, w);
}

// Removes what the generator wrote last time and the folders that leaves empty.
void Clean(const std::wstring& folder) {
    std::string list;
    if (!paths::ReadFile(paths::Join(folder, kManifest), list)) return;
    size_t a = 0;
    std::vector<std::wstring> dirs;
    while (a < list.size()) {
        size_t b = list.find('\n', a);
        if (b == std::string::npos) b = list.size();
        std::string rel = list.substr(a, b - a);
        a = b + 1;
        if (!rel.empty() && rel.back() == '\r') rel.pop_back();
        if (rel.size() < 5 || rel.compare(rel.size() - 4, 4, ".fpf") != 0) continue;
        std::wstring f = Local(folder, rel);
        DeleteFileW(f.c_str());
        for (std::wstring d = paths::Parent(f); d.size() > folder.size(); d = paths::Parent(d)) dirs.push_back(d);
    }
    std::sort(dirs.begin(), dirs.end(), [](const std::wstring& x, const std::wstring& y) { return x.size() > y.size(); });
    for (auto& d : dirs) RemoveDirectoryW(d.c_str());   // only succeeds when empty
}

// piece "Widgets/Minimap": runs Support Files\\Data\\presets\\Widgets\\Minimap.lua
int Piece(lua_State* L) {
    const std::string name = luaL_checkstring(L, 1);
    std::string text;
    if (name.find("..") != std::string::npos || !paths::ReadFile(paths::Support(L"Data\\presets\\" + Widen(name) + L".lua"), text))
        return luaL_error(L, "Support Files\\Data\\presets\\%s.lua is missing", name.c_str());
    if (luaL_loadbuffer(L, text.data(), text.size(), ("=" + name + ".lua").c_str()) != 0) return lua_error(L);
    lua_call(L, 0, 0);
    return 0;
}

} // namespace

int Run(const std::wstring& outFolder, std::string& log, std::vector<UiPlan>* uiPlans, const std::wstring& plansFolder) {
    FZ_TRACE();
    log.clear();
    std::string script;
    if (!paths::ReadFile(paths::Support(L"Data\\preset_gen.lua"), script)) {
        log = "The generator script Support Files\\Data\\preset_gen.lua is missing.\n";
        return 2;
    }
    std::vector<std::pair<std::string, std::string>> files;
    lua_State* L = luaL_newstate();
    if (!L) { log = "Lua could not start.\n"; return 2; }
    luaL_openlibs(L);
    g_log = &log;
    g_files = &files;
    lua_getglobal(L, "io");
    lua_pushcfunction(L, Write);
    lua_setfield(L, -2, "write");
    lua_pop(L, 1);
    lua_getglobal(L, "os");
    lua_pushcfunction(L, Exit);
    lua_setfield(L, -2, "exit");
    lua_pop(L, 1);
    lua_register(L, "print", Print);
    lua_register(L, "emit", Emit);
    lua_register(L, "make_shape", MakeShape);
    lua_register(L, "piece", Piece);

    int code = 0;
    if (luaL_loadbuffer(L, script.data(), script.size(), "=preset_gen.lua") != 0) {
        log += std::string("The generator script has an error: ") + lua_tostring(L, -1) + "\n";
        code = 2;
    } else if (lua_pcall(L, 0, 0, 0) != 0) {
        const char* e = lua_tostring(L, -1);
        std::string msg = e ? e : "(no message)";
        size_t at = msg.find(kExitMarker);
        if (at == std::string::npos) { log += "The generator stopped: " + msg + "\n"; code = 2; }
    }
    lua_close(L);
    g_log = nullptr;
    g_files = nullptr;

    if (code == 0) {
        paths::EnsureDir(outFolder);
        Clean(outFolder);
        std::string manifest;
        int written = 0, failed = 0;
        int uis = 0, catalogues = 0;
        for (auto& [rel, text] : files) {
            // Complete UIs (Store/<Name>/...) go next to Elements (Presets\Store); the data catalogues (Data/*.txt)
            // to the Data folder beside Presets (Support\Files\Data in the source tree).
            const bool store = rel.rfind("Store/", 0) == 0, data = rel.rfind("Data/", 0) == 0;
            const std::wstring target = store ? Local(paths::Parent(outFolder), rel)
                                      : data ? Local(paths::Parent(paths::Parent(outFolder)), rel) : Local(outFolder, rel);
            if (data) ++catalogues;
            if ((store || data) && (rel.size() < 4 || rel.compare(rel.size() - 4, 4, ".fpf") != 0)) {
                paths::EnsureDir(paths::Parent(target));
                if (!paths::WriteFileAtomic(target, text)) { ++failed; log += "FAILED " + rel + ": could not be written\n"; }
                continue;
            }
            Json j;
            std::string err;
            bool ok = Json::Parse(text, j, &err);
            if (ok && j.Has("tree")) {
                for (auto& n : const_cast<Json&>(j.Get("tree")).Items()) if (!(ok = FixNode(n, err))) break;
            }
            // Each top item goes through the Designer's own reader and writer, but not through a Document:
            // a file of bare Components must stay bare (Insert puts them into the selected Widget).
            if (ok && j.Has("tree")) {
                for (auto& n : const_cast<Json&>(j.Get("tree")).Items()) {
                    auto node = Node::FromJson(n);
                    if (!node) { ok = false; err = "an item the Designer can't read"; break; }
                    n = node->ToJson();
                }
            }
            if (ok) {
                // A complete UI isn't written as it is: this is the plan the Designer's tools build it from.
                const std::wstring plan = store ? Local(plansFolder.empty() ? paths::Support(L"Cache\\UI plans") : plansFolder, rel.substr(6)) : target;
                paths::EnsureDir(paths::Parent(plan));
                ok = paths::WriteFileAtomic(plan, j.Dump(!store));
                if (ok && store && uiPlans) uiPlans->push_back({ plan, target });
                if (!ok) err = "could not be written";
            }
            if (ok && store) ++uis;
            else if (ok) { ++written; manifest += rel + "\n"; }
            else { ++failed; log += "FAILED " + rel + ": " + err + "\n"; }
        }
        paths::WriteFileAtomic(paths::Join(outFolder, kManifest), manifest);
        log += "wrote " + std::to_string(written) + " elements and " + std::to_string(uis) + " complete UIs, " + std::to_string(catalogues) + " data catalogues" + (failed ? ", " + std::to_string(failed) + " failed" : std::string()) + "\n";
        if (failed) code = 1;
    }
    paths::WriteFileAtomic(paths::Support(L"Logs\\preset_gen.log"), log);
    return code;
}

} // namespace fz::presetgen
