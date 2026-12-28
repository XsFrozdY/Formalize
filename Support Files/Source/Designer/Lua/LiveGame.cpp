#include "Lua/LiveGame.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include "Doc/Print.h"
#include "Render/StillLayers.h"
#include "Render/Gfx.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <nanosvg.h>
#include <nanosvgrast.h>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

namespace fz::live {

namespace {

constexpr int kStride = 17;            // fields per item in live_list (Data/live_game.lua)
constexpr double kStep = 1.0 / 25;     // seconds between two pictures

// One run: the thread that owns it, and what it has shown. A new Start leaves the old one to end by itself.
struct Run {
    std::atomic<bool> stop{ false };
    std::atomic<int> state{ (int)State::Exporting };
    std::mutex lock;                   // guards everything below
    std::shared_ptr<const Screen> screen;
    std::wstring say;
    std::string errors;
    std::wstring addon;                // the addon's folder
};
std::shared_ptr<Run> g_run;            // UI thread only
std::thread g_thread;
std::atomic<unsigned> g_count{ 0 };
std::atomic<bool> g_manual{ false };
std::atomic<int> g_steps{ 0 };         // steps asked for and not made yet

void Say(Run& r, State s, const std::wstring& text) {
    std::lock_guard<std::mutex> k(r.lock);
    r.say = text;
    r.state = (int)s;
    ++g_count;
}

// ---- the script's helpers

struct Host { Run* run = nullptr; IDWriteTextFormat* format = nullptr; std::map<std::string, std::pair<float, float>> sizes; std::string root; };
Host* HostOf(lua_State* L) { lua_getfield(L, LUA_REGISTRYINDEX, "fz.live"); Host* h = (Host*)lua_touserdata(L, -1); lua_pop(L, 1); return h; }

int LuaRead(lua_State* L) {
    const std::string path = luaL_checkstring(L, 1);
    std::string text;
    if (path.rfind(HostOf(L)->root, 0) != 0 || path.find("..") != std::string::npos || !paths::ReadFile(Widen(path), text)) return 0;
    lua_pushlstring(L, text.data(), text.size());
    return 1;
}

int LuaMeasure(lua_State* L) {
    Host* h = HostOf(L);
    size_t n = 0;
    const char* s = luaL_checklstring(L, 1, &n);
    const float size = (float)luaL_checknumber(L, 2);
    const std::string key = std::to_string((int)(size * 10)) + "|" + std::string(s, n);
    auto it = h->sizes.find(key);
    if (it == h->sizes.end()) {
        float w = (float)n * size * 0.5f, t = size * 1.2f;
        if (h->format) {
            const std::wstring text = Widen(std::string(s, n));
            IDWriteTextLayout* lay = nullptr;
            if (SUCCEEDED(gfx::Write()->CreateTextLayout(text.c_str(), (UINT32)text.size(), h->format, 8192, 8192, &lay)) && lay) {
                const DWRITE_TEXT_RANGE all{ 0, (UINT32)text.size() };
                lay->SetFontSize(size, all);
                DWRITE_TEXT_METRICS m{};
                lay->GetMetrics(&m);
                w = m.widthIncludingTrailingWhitespace; t = m.height;
                lay->Release();
            }
        }
        if (h->sizes.size() > 20000) h->sizes.clear();   // (texts that count up would add for ever)
        it = h->sizes.emplace(key, std::make_pair(w, t)).first;
    }
    lua_pushnumber(L, it->second.first);
    lua_pushnumber(L, it->second.second);
    return 2;
}

std::string Str(lua_State* L, int t, int i) { lua_rawgeti(L, t, i); size_t n = 0; const char* s = lua_tolstring(L, -1, &n); std::string v = s ? std::string(s, n) : std::string(); lua_pop(L, 1); return v; }
float Num(lua_State* L, int t, int i) { lua_rawgeti(L, t, i); const float v = (float)lua_tonumber(L, -1); lua_pop(L, 1); return v; }

bool CallLua(lua_State* L, const char* name, int args, int results, std::string& err) {
    // (the arguments are on the stack already)
    lua_getglobal(L, name);
    lua_insert(L, -1 - args);
    if (lua_pcall(L, args, results, 0) == 0) return true;
    const char* e = lua_tostring(L, -1);
    err = e ? e : "(no message)";
    lua_pop(L, 1);
    return false;
}

// What every frame showed when it was last told (by the frame's number).
using Told = std::unordered_map<int, std::vector<Item>>;

void ReadItems(lua_State* L, int t, int n, std::vector<Item>& out) {
    out.clear();
    out.reserve((size_t)std::max(0, n));
    for (int k = 0; k < n; ++k) {
        const int o = k * kStride;
        Item i;
        const std::string kind = Str(L, t, o + 1);
        i.l = Num(L, t, o + 2); i.t = Num(L, t, o + 3); i.w = Num(L, t, o + 4); i.h = Num(L, t, o + 5); i.a = Num(L, t, o + 6);
        i.r = Num(L, t, o + 7); i.g = Num(L, t, o + 8); i.b = Num(L, t, o + 9);
        i.what = Str(L, t, o + 10);
        i.turn = Num(L, t, o + 11);
        i.cl = Num(L, t, o + 12); i.ct = Num(L, t, o + 13); i.cr = Num(L, t, o + 14); i.cb = Num(L, t, o + 15);
        const std::string more = Str(L, t, o + 16);
        lua_rawgeti(L, t, o + 17); i.id = lua_tonumber(L, -1); lua_pop(L, 1);
        if (kind == "text") {
            i.kind = Item::Text;
            const std::vector<std::string> p = Split(more, ';');
            if (p.size() >= 4) { i.size = (float)std::atof(p[0].c_str()); i.h_ = p[1].empty() ? 'C' : p[1][0]; i.v_ = p[2].empty() ? 'M' : p[2][0]; i.outline = p[3].empty() ? '-' : p[3][0]; }
        } else {
            i.kind = kind == "color" ? Item::Box : Item::Picture;
            if (kind == "icon" || kind == "portrait" || kind == "model") i.what = "#" + kind;
            const size_t at = more.find(';');
            if (at != std::string::npos) { i.add = more.compare(0, at, "add") == 0; i.mask = more.substr(at + 1); }
        }
        out.push_back(std::move(i));
    }
}

// What the addon shows now: the frames there are, and the things of those that changed (the others are kept in told).
bool ReadScreen(lua_State* L, Told& told, Screen& out, std::string& err) {
    if (!CallLua(L, "live_list", 0, 4, err)) return false;
    const int top = lua_gettop(L);
    const int shown = top - 3, frames = (int)lua_tointeger(L, top - 2), fresh = top - 1, news = (int)lua_tointeger(L, top);
    const auto whole = [&](int t, int at) { lua_rawgeti(L, t, at); const int v = (int)lua_tointeger(L, -1); lua_pop(L, 1); return v; };
    for (int k = 1; k + 2 <= news; k += 3) {
        std::vector<Item>& into = told[whole(fresh, k)];
        const int n = whole(fresh, k + 1);
        lua_rawgeti(L, fresh, k + 2);
        ReadItems(L, lua_gettop(L), n, into);
        lua_pop(L, 1);
    }
    out.items.reserve(told.size() * 2);
    for (int k = 1; k <= frames; ++k) {
        const auto it = told.find(whole(shown, k));
        if (it != told.end()) out.items.insert(out.items.end(), it->second.begin(), it->second.end());
    }
    lua_pop(L, 4);
    return true;
}

// The design, exported by a Designer of its own: an export takes a few seconds and the canvas shall stay quick.
bool Export(Run& r, const std::wstring& project, const std::wstring& folder) {
    wchar_t exe[MAX_PATH * 4] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH * 4);
    std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --export-live \"" + project + L"\" \"" + folder + L"\" Live";
    STARTUPINFOW si{ sizeof si };
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi)) {
        Say(r, State::Failed, L"The export for the live preview could not be started.");
        return false;
    }
    while (WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT)
        if (r.stop) { TerminateProcess(pi.hProcess, 9); break; }   // (our own helper, and nobody waits for it any more)
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (r.stop) return false;
    if (code == 0) return true;
    Say(r, State::Failed, code == 6 ? L"This design can't be exported yet: Check design lists why." : L"The design could not be exported for the live preview (" + std::to_wstring(code) + L").");
    return false;
}

void Work(std::shared_ptr<Run> r, std::string project, int w, int h) {
    const std::wstring base = paths::Support(L"Live");
    const std::wstring addons = paths::Join(base, L"Interface\\AddOns");
    paths::EnsureDir(base);
    paths::EnsureDir(paths::Join(base, L"Interface"));
    paths::EnsureDir(addons);
    const std::wstring file = paths::Join(base, L"live.fpf");
    if (!paths::WriteFileAtomic(file, project)) { Say(*r, State::Failed, L"The live preview needs to write into " + base + L"."); return; }
    if (!Export(*r, file, base)) return;
    Say(*r, State::Loading, L"Starting the addon\u2026");
    const std::wstring dir = paths::Join(addons, L"Formalize_Addon");
    { std::lock_guard<std::mutex> k(r->lock); r->addon = dir; }
    std::string script;
    if (!paths::ReadFile(paths::Support(L"Data\\live_game.lua"), script)) { Say(*r, State::Failed, L"Support Files\\Data\\live_game.lua is missing."); return; }
    lua_State* L = luaL_newstate();
    if (!L) { Say(*r, State::Failed, L"Lua could not start."); return; }
    luaL_openlibs(L);
    Host host;
    host.run = r.get();
    std::string from = Narrow(dir);
    std::replace(from.begin(), from.end(), '\\', '/');
    host.root = from + "/";
    gfx::Write()->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12, L"en-us", &host.format);
    lua_pushlightuserdata(L, &host);
    lua_setfield(L, LUA_REGISTRYINDEX, "fz.live");
    lua_pushcfunction(L, LuaRead); lua_setglobal(L, "live_read");
    lua_pushcfunction(L, LuaMeasure); lua_setglobal(L, "live_measure");
    // The addon only gets what the game would give it: no files, no programs.
    for (const char* gone : { "io", "os.execute", "os.remove", "os.rename", "os.exit", "os.getenv", "os.tmpname", "package", "require", "dofile", "loadfile", "debug" }) {
        const std::string g = gone;
        const size_t dot = g.find('.');
        if (dot == std::string::npos) { lua_pushnil(L); lua_setglobal(L, gone); continue; }
        lua_getglobal(L, g.substr(0, dot).c_str());
        lua_pushnil(L);
        lua_setfield(L, -2, g.substr(dot + 1).c_str());
        lua_pop(L, 1);
    }
    std::string err;
    lua_newtable(L);
    lua_pushstring(L, from.c_str()); lua_rawseti(L, -2, 1);
    lua_pushinteger(L, w); lua_rawseti(L, -2, 2);
    lua_pushinteger(L, h); lua_rawseti(L, -2, 3);
    lua_setglobal(L, "arg");
    if (luaL_loadbuffer(L, script.data(), script.size(), "=live_game.lua") != 0 || lua_pcall(L, 0, 0, 0) != 0) {
        const char* e = lua_tostring(L, -1);
        Say(*r, State::Failed, L"The addon did not start: " + Widen(e ? e : "(no message)"));
    } else {
        ULONGLONG last = GetTickCount64();
        double seconds = 0;
        Told told;
        while (!r->stop) {
            if (g_manual) {
                if (g_steps <= 0) { Sleep(1); continue; }
                --g_steps;
            }
            const ULONGLONG t0 = GetTickCount64();
            LARGE_INTEGER f, q0, q1;
            QueryPerformanceFrequency(&f);
            QueryPerformanceCounter(&q0);
            const double dt = g_manual ? kStep : std::clamp((double)(t0 - last) / 1000, 0.001, 0.25);
            last = t0;
            seconds += dt;
            lua_pushnumber(L, dt);
            auto shown = std::make_shared<Screen>();
            if (!CallLua(L, "live_tick", 1, 0, err) || !ReadScreen(L, told, *shown, err)) { Say(*r, State::Failed, L"The live preview stopped: " + Widen(err)); break; }
            shown->seconds = seconds;
            QueryPerformanceCounter(&q1);
            shown->ms = (double)(q1.QuadPart - q0.QuadPart) * 1000 / (double)f.QuadPart;
            std::string errors;
            if (CallLua(L, "live_errors", 0, 1, err)) { errors = lua_tostring(L, -1) ? lua_tostring(L, -1) : ""; lua_pop(L, 1); }
            if (CallLua(L, "live_state", 0, 3, err)) { shown->combat = lua_toboolean(L, -3) != 0; shown->casting = lua_toboolean(L, -2) != 0; shown->health = lua_tonumber(L, -1); lua_pop(L, 3); }
            shown->errors = errors.empty() ? 0 : (int)std::count(errors.begin(), errors.end(), '\n') + 1;
            {
                std::lock_guard<std::mutex> k(r->lock);
                r->screen = shown;
                r->errors = errors;
                r->say = shown->combat ? L"In combat" : L"Out of combat";
                r->state = (int)State::Running;
                ++g_count;
            }
            if (g_manual) continue;
            const double used = (double)(GetTickCount64() - t0) / 1000;
            Sleep((DWORD)std::max(5.0, (kStep - used) * 1000));
        }
    }
    lua_close(L);
    if (host.format) host.format->Release();
}

// ---- pictures (UI thread)

struct Pixels { int w = 0, h = 0; std::vector<BYTE> bgra; float natW = 0, natH = 0; };   // premultiplied

bool RasterText(const std::string& svg, double scale, Pixels& out) {
    std::vector<char> buf(svg.begin(), svg.end());
    buf.push_back(0);
    NSVGimage* img = nsvgParse(buf.data(), "px", 96.f);
    if (!img) return false;
    out.natW = img->width; out.natH = img->height;
    if (img->width <= 0 || img->height <= 0) { nsvgDelete(img); return false; }
    const double s = std::min(scale, 4096.0 / std::max(img->width, img->height));
    out.w = std::max(1, (int)std::ceil(img->width * s)); out.h = std::max(1, (int)std::ceil(img->height * s));
    std::vector<unsigned char> px((size_t)out.w * out.h * 4);
    NSVGrasterizer* r = nsvgCreateRasterizer();
    nsvgRasterize(r, img, 0, 0, (float)s, px.data(), out.w, out.h, out.w * 4);
    nsvgDeleteRasterizer(r);
    nsvgDelete(img);
    out.bgra.resize(px.size());
    for (size_t k = 0; k + 3 < px.size(); k += 4) {
        const int a = px[k + 3];
        out.bgra[k] = (BYTE)(px[k + 2] * a / 255); out.bgra[k + 1] = (BYTE)(px[k + 1] * a / 255); out.bgra[k + 2] = (BYTE)(px[k] * a / 255); out.bgra[k + 3] = (BYTE)a;
    }
    return true;
}

// An uncompressed or run-length 32-bit .tga (the exporter's masks), top row first.
bool ReadTga(const std::string& d, Pixels& out) {
    if (d.size() < 18) return false;
    auto u = [&](size_t i) { return (int)(unsigned char)d[i]; };
    const int type = u(2), w = u(12) | u(13) << 8, h = u(14) | u(15) << 8, bits = u(16);
    if ((type != 2 && type != 10) || bits != 32 || w <= 0 || h <= 0 || w > 4096 || h > 4096) return false;
    size_t at = 18 + (size_t)u(0);
    std::vector<BYTE> px((size_t)w * h * 4);
    size_t n = 0;
    while (n < px.size()) {
        int count = 1; bool same = false;
        if (type == 10) { if (at >= d.size()) return false; const int c = u(at++); same = (c & 128) != 0; count = (c & 127) + 1; }
        for (int k = 0; k < count && n < px.size(); ++k) {
            if (at + 4 > d.size()) return false;
            std::memcpy(&px[n], d.data() + at, 4);
            n += 4;
            if (!same) at += 4;
        }
        if (same) at += 4;
    }
    const bool down = (u(17) & 0x20) != 0;
    out.w = w; out.h = h; out.natW = (float)w; out.natH = (float)h;
    out.bgra.resize(px.size());
    for (int y = 0; y < h; ++y) std::memcpy(&out.bgra[(size_t)y * w * 4], &px[(size_t)(down ? y : h - 1 - y) * w * 4], (size_t)w * 4);
    return true;
}

// What only the game has, as plain stand-ins.
const char* kIcon = "<svg width=\"64\" height=\"64\"><rect width=\"64\" height=\"64\" fill=\"#2B3442\"/><path d=\"M0 0H64V64Z\" fill=\"#364256\"/><path d=\"M32 12L38 26L52 32L38 38L32 52L26 38L12 32L26 26Z\" fill=\"#8FA6C4\"/></svg>";
const char* kPortrait = "<svg width=\"128\" height=\"128\"><rect width=\"128\" height=\"128\" fill=\"#39465A\"/><circle cx=\"64\" cy=\"52\" r=\"25\" fill=\"#C9D3E0\"/><path d=\"M14 128C14 96 36 84 64 84C92 84 114 96 114 128Z\" fill=\"#C9D3E0\"/></svg>";

// (a 3D model has nothing behind it)
const char* kModel = "<svg width=\"128\" height=\"128\"><circle cx=\"64\" cy=\"52\" r=\"25\" fill=\"#C9D3E0\"/><path d=\"M22 116C22 94 40 84 64 84C88 84 106 94 106 116C94 124 34 124 22 116Z\" fill=\"#C9D3E0\"/></svg>";

std::wstring FileOf(const std::wstring& addon, const std::string& file) {
    // "Interface\AddOns\Formalize_Addon\..." -> the live folder's
    std::string f = file;
    std::replace(f.begin(), f.end(), '/', '\\');
    std::string low = f;
    for (char& c : low) c = (char)std::tolower((unsigned char)c);
    const std::string head = "interface\\addons\\formalize_addon\\";
    if (low.rfind(head, 0) != 0 || low.find("..") != std::string::npos) return L"";
    std::wstring path = paths::Join(addon, Widen(f.substr(head.size())));
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES && low.size() > 4 && low.find('.', head.size()) == std::string::npos) path += L".svg";
    return path;
}

struct Art { ID2D1Bitmap* bmp = nullptr; float natW = 0, natH = 0; unsigned used = 0; };
struct Store {
    ID2D1RenderTarget* rt = nullptr;
    std::wstring addon;
    std::map<std::string, Art> art;
    std::map<std::string, std::pair<float, float>> natural;
    std::map<std::string, std::string> latest;   // each file's picture made last: shown until the wanted colour or size is ready
    unsigned turn = 0;
    ULONGLONG until = 0;               // new pictures are made until then
    bool missing = false;
    StillLayers layers;                // what doesn't change from one picture to the next
    void Clear() { layers.Clear(); for (auto& a : art) SafeRelease(a.second.bmp); art.clear(); natural.clear(); latest.clear(); }
} g_store;

// The picture for an item at this scale; masks and colours are worked into it.
Art* ArtOf(ID2D1RenderTarget* rt, const Item& i, double pxPerUnit) {
    Store& st = g_store;
    const std::string file = i.what + "|" + i.mask;
    double scale = pxPerUnit;
    auto nat = st.natural.find(file);
    if (nat != st.natural.end() && nat->second.first > 0) scale = pxPerUnit * std::max({ i.w / nat->second.first, i.h / nat->second.second, 0.05f });
    const int step = (int)std::ceil(std::log2(std::max(0.02, scale)) * 2 - 1e-6);   // (sizes a half-octave apart, never smaller than shown)
    const int tr = (int)std::lround(i.r * 31), tg = (int)std::lround(i.g * 31), tb = (int)std::lround(i.b * 31);
    const std::string key = file + "|" + std::to_string(step) + "|" + std::to_string(tr * 1024 + tg * 32 + tb);
    auto it = st.art.find(key);
    if (it != st.art.end()) { it->second.used = st.turn; return it->second.bmp ? &it->second : nullptr; }
    if (st.until && GetTickCount64() > st.until) {
        // no time left in this picture: the same file in another colour or size, so nothing blinks or stays away
        st.missing = true;
        const auto other = st.latest.find(file);
        const auto had = other == st.latest.end() ? st.art.end() : st.art.find(other->second);
        if (had == st.art.end() || !had->second.bmp) return nullptr;
        had->second.used = st.turn;
        return &had->second;
    }
    Art made;
    Pixels px;
    std::string text;
    const double to = std::pow(2.0, step / 2.0);
    bool ok;
    if (i.what[0] == '#') ok = RasterText(i.what == "#icon" ? kIcon : i.what == "#model" ? kModel : kPortrait, std::max(1.0, to), px);
    else {
        const std::wstring path = FileOf(st.addon, i.what);
        ok = !path.empty() && paths::ReadFile(path, text) && (text.find("<svg") != std::string::npos ? RasterText(text, to, px) : ReadTga(text, px));
    }
    if (ok && !i.mask.empty()) {
        Pixels m;
        const bool round = i.mask.find("PortraitAlphaMask") != std::string::npos;
        const std::wstring path = round ? L"" : FileOf(st.addon, i.mask);
        const bool have = round || (!path.empty() && paths::ReadFile(path, text) && (text.find("<svg") != std::string::npos ? RasterText(text, 1, m) : ReadTga(text, m)));
        if (have) for (int y = 0; y < px.h; ++y) for (int x = 0; x < px.w; ++x) {
            const double u = (x + 0.5) / px.w, v = (y + 0.5) / px.h;
            double a;
            if (round) a = std::clamp((0.5 - std::hypot(u - 0.5, v - 0.5)) * px.w + 0.5, 0.0, 1.0);
            else a = m.bgra[((size_t)std::min(m.h - 1, (int)(v * m.h)) * m.w + std::min(m.w - 1, (int)(u * m.w))) * 4 + 3] / 255.0;
            BYTE* q = &px.bgra[((size_t)y * px.w + x) * 4];
            for (int c = 0; c < 4; ++c) q[c] = (BYTE)std::lround(q[c] * a);
        }
    }
    if (ok && (tr != 31 || tg != 31 || tb != 31))
        for (size_t k = 0; k + 3 < px.bgra.size(); k += 4) { px.bgra[k] = (BYTE)(px.bgra[k] * tb / 31); px.bgra[k + 1] = (BYTE)(px.bgra[k + 1] * tg / 31); px.bgra[k + 2] = (BYTE)(px.bgra[k + 2] * tr / 31); }
    if (ok) {
        const D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        rt->CreateBitmap(D2D1::SizeU((UINT32)px.w, (UINT32)px.h), px.bgra.data(), (UINT32)px.w * 4, bp, &made.bmp);
        made.natW = px.natW; made.natH = px.natH;
        st.natural[file] = { px.natW, px.natH };
    }
    made.used = st.turn;
    Art& kept = st.art[key] = made;
    if (kept.bmp) st.latest[file] = key;
    return kept.bmp ? &kept : nullptr;
}

void DrawItem(Gfx& g, const Item& i, double pxPerUnit, ID2D1DeviceContext* dc) {
    ID2D1RenderTarget* rt = g.rt();
    const float l = std::max(i.l, i.cl), t = std::max(i.t, i.ct), r = std::min(i.l + i.w, i.cr), b = std::min(i.t + i.h, i.cb);
    if (i.kind == Item::Text) {
        const bool cut = i.cl > 0 || i.ct > 0 || l > i.l || t > i.t || r < i.l + i.w || b < i.t + i.h;
        if (r <= l || b <= t || i.size <= 0) return;
        if (cut) g.PushClip({ l, t, r, b });
        const std::wstring s = Widen(i.what);
        const Align a = i.h_ == 'L' ? Align::Left : i.h_ == 'R' ? Align::Right : Align::Center;
        // (the game lets a text stand over a box that is too small for it)
        Rect box{ i.l, i.t, i.l + i.w, i.t + i.h };
        const double need = i.size * 1.45;
        if (box.H() < need) { const double c = i.v_ == 'T' ? box.t + need / 2 : i.v_ == 'B' ? box.b - need / 2 : (box.t + box.b) / 2; box.t = c - need / 2; box.b = c + need / 2; }
        else if (i.v_ == 'T') box.b = box.t + need;
        else if (i.v_ == 'B') box.t = box.b - need;
        if (i.outline != '-') {
            const double o = i.outline == 'T' ? 1.6 : 0.9;
            const Color k = Color::Rgb(0x000000, 0.85f * i.a);
            for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy)
                if (dx || dy) g.Text(s, { box.l + dx * o, box.t + dy * o, box.r + dx * o, box.b + dy * o }, i.size, k, a);
        }
        Color c; c.r = i.r; c.g = i.g; c.b = i.b; c.a = i.a;
        g.Text(s, box, i.size, c, a);
        if (cut) g.PopClip();
        return;
    }
    if (r - l < 0.01f || b - t < 0.01f) return;
    const bool turned = std::fabs(i.turn) > 1e-4f;
    D2D1_MATRIX_3X2_F old;
    if (turned) {
        g.PushClip({ i.cl, i.ct, i.cr, i.cb });
        rt->GetTransform(&old);
        rt->SetTransform(D2D1::Matrix3x2F::Rotation(-i.turn * 57.29578f, D2D1::Point2F(i.l + i.w / 2, i.t + i.h / 2)) * old);
    }
    if (dc && i.add) dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_ADD);
    const D2D1_RECT_F to = turned ? D2D1::RectF(i.l, i.t, i.l + i.w, i.t + i.h) : D2D1::RectF(l, t, r, b);
    if (i.kind == Item::Box) {
        Color c; c.r = i.r; c.g = i.g; c.b = i.b; c.a = i.a;
        rt->FillRectangle(to, g.Brush(c));
    } else if (Art* art = ArtOf(rt, i, pxPerUnit)) {
        const D2D1_SIZE_F size = art->bmp->GetSize();
        const float sx = size.width / i.w, sy = size.height / i.h;
        const D2D1_RECT_F from = D2D1::RectF((to.left - i.l) * sx, (to.top - i.t) * sy, (to.right - i.l) * sx, (to.bottom - i.t) * sy);
        rt->DrawBitmap(art->bmp, to, std::clamp(i.a, 0.f, 1.f), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, from);
    }
    if (dc && i.add) dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
    if (turned) { rt->SetTransform(old); g.PopClip(); }
}

// Everything DrawItem looks at; 0: it shines on what lies below it, so it can't be drawn apart from that.
uint64_t PrintOf(const Item& i) {
    if (i.add) return 0;
    Print p;
    p.Num(i.id);
    for (const float v : { i.l, i.t, i.w, i.h, i.a, i.r, i.g, i.b, i.turn, i.cl, i.ct, i.cr, i.cb, i.size }) p.Num(v);
    p.Str(i.what); p.Str(i.mask);
    p.Word((uint64_t)i.kind | (uint64_t)(unsigned char)i.h_ << 8 | (uint64_t)(unsigned char)i.v_ << 16 | (uint64_t)(unsigned char)i.outline << 24);
    return p.h ? p.h : 1;
}
Rect Covers(const Item& i) {
    Rect r{ i.l, i.t, i.l + i.w, i.t + i.h };
    if (std::fabs(i.turn) > 1e-4f) {
        const Vec2 m = r.Center();
        const double far_ = std::hypot(i.w, i.h) / 2;
        r = { m.x - far_, m.y - far_, m.x + far_, m.y + far_ };
    }
    if (i.kind == Item::Text) r = r.Inset(-(2 + i.size * 1.5));   // (it may stand over a box that is too small)
    return { std::max<double>(r.l, i.cl) - 1, std::max<double>(r.t, i.ct) - 1, std::min<double>(r.r, i.cr) + 1, std::min<double>(r.b, i.cb) + 1 };
}

} // namespace

void Stop() {
    FZ_TRACE();
    if (g_run) g_run->stop = true;
    if (g_thread.joinable()) g_thread.join();
    g_run.reset();
    g_store.Clear();
    SafeRelease(g_store.rt);
    ++g_count;
}

void Start(const Document& doc) {
    FZ_TRACE();
    Stop();
    g_run = std::make_shared<Run>();
    g_run->say = L"Exporting the design\u2026";
    g_store.addon = paths::Support(L"Live\\Interface\\AddOns\\Formalize_Addon");
    g_thread = std::thread(Work, g_run, doc.ToJson().Dump(), doc.screen.width, doc.screen.height);
    // (a program that ends with the thread still going would stop with an error)
    static const bool ends = [] { std::atexit([] { if (g_run) g_run->stop = true; if (g_thread.joinable()) g_thread.join(); }); return true; }();
    (void)ends;
}

bool On() { return g_run != nullptr; }
State Now() { return g_run ? (State)g_run->state.load() : State::Off; }
unsigned Count() { return g_count; }
void SetManual(bool on) { g_manual = on; g_steps = 0; }
void Step() { ++g_steps; }

std::wstring Say() {
    if (!g_run) return L"";
    std::lock_guard<std::mutex> k(g_run->lock);
    return g_run->say;
}

std::string Errors() {
    if (!g_run) return "";
    std::lock_guard<std::mutex> k(g_run->lock);
    return g_run->errors;
}

std::shared_ptr<const Screen> Latest() {
    if (!g_run) return nullptr;
    std::lock_guard<std::mutex> k(g_run->lock);
    return g_run->screen;
}

bool Draw(Gfx& g, double pxPerUnit, bool all) {
    FZ_TRACE();
    const std::shared_ptr<const Screen> s = Latest();
    if (!s) return false;
    Store& st = g_store;
    // (the target is kept alive: a new one at the same address would be taken for it)
    if (st.rt != g.rt()) { st.Clear(); SafeRelease(st.rt); st.rt = g.rt(); st.rt->AddRef(); }
    st.until = all ? 0 : GetTickCount64() + 40;
    st.missing = false;
    ++st.turn;
    ID2D1DeviceContext* dc = nullptr;
    g.rt()->QueryInterface(__uuidof(ID2D1DeviceContext), (void**)&dc);
    D2D1_MATRIX_3X2_F at;
    g.rt()->GetTransform(&at);
    FLOAT dx = 96, dy = 96;
    g.rt()->GetDpi(&dx, &dy);
    const D2D1_SIZE_F size = g.rt()->GetSize();
    if (at._12 != 0 || at._21 != 0) for (const Item& i : s->items) DrawItem(g, i, pxPerUnit, dc);
    else {
        Print v;
        v.Bytes(&at, sizeof at);
        v.Num(size.width); v.Num(size.height); v.Num(pxPerUnit);
        st.layers.Begin(v.h);
        std::vector<StillLayers::Piece> pieces;
        pieces.reserve(s->items.size());
        for (const Item& i : s->items) pieces.push_back(st.layers.See((uint64_t)i.id, PrintOf(i), [&] {
            const Rect r = Covers(i);
            return Rect{ r.l * at._11 + at._31, r.t * at._22 + at._32, r.r * at._11 + at._31, r.b * at._22 + at._32 };
        }));
        st.layers.Draw(g, { 0, 0, size.width, size.height }, pieces, at, [&](Gfx& to, size_t n, const D2D1_MATRIX_3X2_F& there) {
            const bool was = st.missing;
            st.missing = false;
            to.rt()->SetTransform(there);
            DrawItem(to, s->items[n], pxPerUnit, to.rt() == g.rt() ? dc : nullptr);
            const bool whole = !st.missing;
            st.missing = st.missing || was;
            return whole;
        });
    }
    SafeRelease(dc);
    // Pictures nothing has shown for a while (other sizes, other colours) are let go.
    if (st.art.size() > 6000)
        for (auto it = st.art.begin(); it != st.art.end();) { if (st.turn - it->second.used > 100) { SafeRelease(it->second.bmp); it = st.art.erase(it); } else ++it; }
    return !st.missing;
}

} // namespace fz::live
