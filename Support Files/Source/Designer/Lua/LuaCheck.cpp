#include "Lua/LuaCheck.h"
#include "Core/Text.h"
#include <cctype>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

namespace fz::lua {

namespace {
bool IsIdent(char c) { return std::isalnum((unsigned char)c) || c == '_'; }
// Whole-word search: "debug" matches debug.traceback but not "mydebugflag".
bool HasWord(const std::string& line, const std::string& w) {
    size_t p = 0;
    while ((p = line.find(w, p)) != std::string::npos) {
        bool l = p == 0 || !IsIdent(line[p - 1]);
        bool r = p + w.size() >= line.size() || !IsIdent(line[p + w.size()]);
        if (l && r) return true;
        p += w.size();
    }
    return false;
}
} // namespace

std::string CheckBlocked(const std::string& code) {
    static const char* words[] = { "loadstring", "load", "dofile", "require", "getfenv", "setfenv", "rawset", "rawget", "debug",
                                   "io", "os", "_G", "RunScript", "SendAddonMessage", "SendChatMessage", "ChatThrottleLib" };
    auto lines = Split(code, '\n');
    for (size_t i = 0; i < lines.size(); ++i) {
        std::string ln = lines[i];
        std::string lower = ToLower(ln);
        auto fail = [&](const std::string& what, const char* why) {
            return "Line " + std::to_string(i + 1) + ": '" + what + "' is not allowed (" + why + ").";
        };
        for (const char* w : words) if (HasWord(ln, w)) return fail(w, "it could reach outside the sandbox");
        if (lower.find("http://") != std::string::npos || lower.find("https://") != std::string::npos || lower.find("www.") != std::string::npos)
            return fail("web link", "custom code can't point to websites");
        if (lower.find(".exe") != std::string::npos) return fail(".exe", "custom code can't name programs");
        if (lower.find(".dll") != std::string::npos) return fail(".dll", "custom code can't name libraries");
        for (size_t k = 0; k + 2 < ln.size(); ++k)
            if (std::isalpha((unsigned char)ln[k]) && ln[k + 1] == ':' && (ln[k + 2] == '\\' || ln[k + 2] == '/') && (k == 0 || !IsIdent(ln[k - 1])))
                return fail(ln.substr(k, 3), "custom code can't name drive paths");
    }
    return "";
}

std::string CheckSyntax(const std::string& code, const std::string& chunkName) {
    lua_State* L = luaL_newstate();
    if (!L) return "Lua could not start.";
    std::string out;
    std::string name = "=" + chunkName;
    if (luaL_loadbuffer(L, code.data(), code.size(), name.c_str()) != 0) {
        const char* m = lua_tostring(L, -1);
        out = m ? m : "syntax error";
    }
    lua_close(L);
    return out;
}

} // namespace fz::lua
