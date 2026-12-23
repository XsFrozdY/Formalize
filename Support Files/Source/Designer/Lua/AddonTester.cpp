#include "Lua/AddonTester.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <cstdlib>
#include <cstring>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

namespace fz::addontest {

namespace {

const char* kExitMarker = "\x01fz-exit";
std::string* g_out = nullptr;

// io.write and print: into the report instead of a console the Designer doesn't have.
int Write(lua_State* L) {
    int n = lua_gettop(L);
    for (int i = 1; i <= n; ++i) {
        size_t len = 0;
        const char* s = lua_tolstring(L, i, &len);   // io.write takes strings and numbers
        if (s && g_out) g_out->append(s, len);
    }
    return 0;
}

// os.exit must not close the Designer: it ends the script with a marked error instead.
int Exit(lua_State* L) {
    int code = (int)luaL_optinteger(L, 1, 0);
    lua_pushfstring(L, "%s%d", kExitMarker, code);
    return lua_error(L);
}

} // namespace

int Run(const std::wstring& addonFolder, const std::wstring& exportLua, std::string& output) {
    FZ_TRACE();
    output.clear();
    std::string script;
    if (!paths::ReadFile(paths::Support(L"Data\\addon_tester.lua"), script)) {
        output = "The tester script Support Files\\Data\\addon_tester.lua is missing.\n";
        return 2;
    }
    lua_State* L = luaL_newstate();
    if (!L) { output = "Lua could not start.\n"; return 2; }
    luaL_openlibs(L);
    g_out = &output;
    lua_getglobal(L, "io");
    lua_pushcfunction(L, Write);
    lua_setfield(L, -2, "write");
    lua_pop(L, 1);
    lua_getglobal(L, "os");
    lua_pushcfunction(L, Exit);
    lua_setfield(L, -2, "exit");
    lua_pop(L, 1);
    // arg = { [1] = addon folder, [2] = Export.lua }, as the script expects
    lua_newtable(L);
    std::string a1 = Narrow(addonFolder), a2 = Narrow(exportLua);
    for (char& c : a1) if (c == '\\') c = '/';
    for (char& c : a2) if (c == '\\') c = '/';
    lua_pushstring(L, a1.c_str()); lua_rawseti(L, -2, 1);
    if (!a2.empty()) { lua_pushstring(L, a2.c_str()); lua_rawseti(L, -2, 2); }
    lua_setglobal(L, "arg");

    int code = 0;
    if (luaL_loadbuffer(L, script.data(), script.size(), "=addon_tester.lua") != 0) {
        output += std::string("The tester script has an error: ") + lua_tostring(L, -1) + "\n";
        code = 2;
    } else if (lua_pcall(L, 0, 0, 0) != 0) {
        const char* e = lua_tostring(L, -1);
        std::string msg = e ? e : "(no message)";
        size_t at = msg.find(kExitMarker);
        if (at != std::string::npos) code = std::atoi(msg.c_str() + at + std::strlen(kExitMarker)) == 0 ? 0 : 1;
        else { output += "The tester stopped: " + msg + "\n"; code = 2; }
    }
    lua_close(L);
    g_out = nullptr;
    std::wstring log = paths::Support(L"Logs\\addon_test.log");
    paths::WriteFileAtomic(log, output);
    return code;
}

} // namespace fz::addontest
