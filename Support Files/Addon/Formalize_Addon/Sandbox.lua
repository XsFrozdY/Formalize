-- Formalize: runs a design's custom code (layers with role "custom") in a sandbox.
--
-- The code is a Lua chunk written in Formalize Designer. It runs once when the layer
-- is built and sees only a small, safe set of names:
--   frame (or self)  the layer's own frame (a guarded copy, see below)
--   width, height    the layer's size in design pixels
--   unit             the parent's unit ("player", "party2"...) or ""
--   Value(id)        the text of any text_sources id, e.g. Value("uf.player.health.percent")
--   After(sec, fn)   run fn later
--   CreateFrame(type [, parent])   "Frame", "Button" or "StatusBar"; parent defaults to `frame`
--   print(...)       prints to chat, prefixed with the design name
--   plus math, string, table, pairs, ipairs, select, type, tostring, tonumber, date, time,
--   GetTime and read-only game functions such as UnitName, UnitHealth, GetZoneText.
--
-- Not reachable: _G, getfenv, setfenv, loadstring, load, RunScript, SendChatMessage,
-- SendAddonMessage, any secure template or protected action, other addons' frames
-- (GetParent / GetChildren / GetRegions are blocked), attributes, and web links.
-- Errors are caught and shown once. Scripts (OnUpdate, OnEvent...) are timed; a layer
-- whose scripts use more than 30 ms of every second has its OnUpdate scripts stopped.
-- Time limit: the game has no debug hooks, so before it runs, the code gets a tick in
-- every loop and every function body (X.Instrument). Past the deadline (first run 250 ms,
-- each script call 50 ms) every tick fails, the layer is switched off and reported; its
-- own pcall can't keep it going. What it can't stop: one slow built-in call (a huge
-- string.gsub), which still ends by itself.

local S = Formalize
local X = {}
S.Sandbox = X

---------------------------------------------------------------------------
-- The same check the exporter runs: blocked names and web links.
---------------------------------------------------------------------------
local BLOCKED_NAMES = {
    loadstring = true, load = true, dofile = true, require = true, getfenv = true, setfenv = true,
    rawset = true, rawget = true, debug = true, io = true, os = true, _G = true, RunScript = true,
    SendAddonMessage = true, SendChatMessage = true, ChatThrottleLib = true,
    getmetatable = true, hooksecurefunc = true, securecall = true, issecure = true,
    CreateMacro = true, EditMacro = true, SetBinding = true, SetBindingClick = true,
    SetOverrideBinding = true, SetOverrideBindingClick = true, C_ChatInfo = true,
    BNSendWhisper = true, BNSendGameData = true, GuildRoster = true, InviteUnit = true,
    coroutine = true,
}
local BLOCKED_TEXT = { "://", "www%.", "%.exe", "%.dll", "%.%.\\", "[cC]:\\" }

-- The shared scan policy (Policy.lua, written from upload_policy.json): its lists are blocked too.
local P = S.Policy or {}
X.PolicyNames, X.PolicyFields, X.PolicyFieldParts = {}, {}, {}
for _, n in ipairs(P.denied_names or {}) do X.PolicyNames[n] = true end
for _, n in ipairs(P.denied_fields or {}) do X.PolicyFields[n] = true end
for _, n in ipairs(P.denied_field_substrings or {}) do X.PolicyFieldParts[#X.PolicyFieldParts + 1] = n end
X.PolicyVersion = P.version
function X.PolicyText(s)
    local low = s:lower()
    for _, t in ipairs(P.denied_text or {}) do
        if t ~= "" and low:find(t:lower(), 1, true) then return "has a web link or file path in a text, which is blocked in custom code" end
    end
    for _, n in ipairs(P.denied_names or {}) do
        if s == n then return "names \"" .. n .. "\" in a text, which is blocked in custom code" end
    end
    local esc = P.denied_string_escapes or ""
    local k = 1
    while k < #s do
        if s:sub(k, k) == "|" then
            local d = s:sub(k + 1, k + 1)
            if d == "|" then k = k + 1   -- "||" is a plain bar
            elseif esc:find(d, 1, true) then return "has a game link or texture escape (|" .. d .. ") in a text, which is blocked in custom code" end
        end
        k = k + 1
    end
    return nil
end

-- Returns nil if the code is allowed, else a message naming the line.
function X.Check(code)
    if type(code) ~= "string" then return "the code is not text" end
    local line = 1
    local i, n = 1, #code
    local function report(what) return "line " .. line .. " uses \"" .. what .. "\", which is blocked in custom code" end
    while i <= n do
        local c = code:sub(i, i)
        if c == "\n" then
            line = line + 1
            i = i + 1
        elseif code:sub(i, i + 1) == "--" then
            local long = code:match("^%-%-%[(=*)%[", i)
            if long then
                local close = "]" .. long .. "]"
                local e = code:find(close, i, true) or n
                local body = code:sub(i, e)
                for _ in body:gmatch("\n") do line = line + 1 end
                i = e + #close
            else
                local e = code:find("\n", i, true) or (n + 1)
                i = e
            end
        elseif c == "\"" or c == "'" then
            local j = i + 1
            while j <= n do
                local d = code:sub(j, j)
                if d == "\\" then j = j + 2
                elseif d == c or d == "\n" then break
                else j = j + 1 end
            end
            local s = code:sub(i + 1, j - 1)
            for _, pat in ipairs(BLOCKED_TEXT) do
                if s:find(pat) then return "line " .. line .. " has a web link or file path in a text, which is blocked in custom code" end
            end
            local why = X.PolicyText(s)
            if why then return "line " .. line .. " " .. why end
            if s:lower():find("^https?") then return report(s) end
            i = j + 1
        elseif code:match("^%[=*%[", i) then
            local eq = code:match("^%[(=*)%[", i)
            local close = "]" .. eq .. "]"
            local e = code:find(close, i, true) or n
            local s = code:sub(i, e)
            for _, pat in ipairs(BLOCKED_TEXT) do
                if s:find(pat) then return "line " .. line .. " has a web link or file path in a text, which is blocked in custom code" end
            end
            local why = X.PolicyText(s)
            if why then return "line " .. line .. " " .. why end
            for _ in s:gmatch("\n") do line = line + 1 end
            i = e + #close
        elseif c:match("[%a_]") then
            local word = code:match("^[%w_]+", i)
            if BLOCKED_NAMES[word] then return report(word) end
            if word:sub(1, 4) == "__fz" then return report(word) end   -- the time limit's own names
            if X.PolicyNames[word] then return report(word) end
            local lw = word:lower()
            if lw == "http" or lw == "https" then return report(word) end
            i = i + #word
        else
            i = i + 1
        end
    end
    return nil
end

---------------------------------------------------------------------------
-- The time limit: a tick after every "do", "repeat" and function parameter list.
-- Strings and comments are copied unchanged; lines stay where they are.
---------------------------------------------------------------------------
local TICK = " __fz_tick() "
function X.Instrument(code)
    local out, i, n, last = {}, 1, #code, 1
    local function emit(upto, extra)
        out[#out + 1] = code:sub(last, upto)
        if extra then out[#out + 1] = extra end
        last = upto + 1
    end
    while i <= n do
        local c = code:sub(i, i)
        if code:sub(i, i + 1) == "--" then
            local long = code:match("^%-%-%[(=*)%[", i)
            if long then
                local e = code:find("]" .. long .. "]", i, true)
                i = e and (e + #long + 2) or (n + 1)
            else
                i = code:find("\n", i, true) or (n + 1)
            end
        elseif c == "\"" or c == "'" then
            local j = i + 1
            while j <= n do
                local d = code:sub(j, j)
                if d == "\\" then j = j + 2
                elseif d == c or d == "\n" then break
                else j = j + 1 end
            end
            i = j + 1
        elseif code:match("^%[=*%[", i) then
            local eq = code:match("^%[(=*)%[", i)
            local e = code:find("]" .. eq .. "]", i, true)
            i = e and (e + #eq + 2) or (n + 1)
        elseif c:match("[%a_]") then
            local word = code:match("^[%w_]+", i)
            local e = i + #word - 1
            if word == "do" or word == "repeat" then
                emit(e, TICK)
            elseif word == "function" then
                local close = code:find(")", e, true)
                if close then emit(close, TICK); e = close end
            end
            i = e + 1
        elseif c:match("%d") then
            i = (select(2, code:find("^[%w_%.]+", i)) or i) + 1   -- a number, 0x1F or 1e5
        else
            i = i + 1
        end
    end
    emit(n)
    return table.concat(out)
end

local FIRST_RUN_MS, CALL_MS = 250, 50
local TOO_LONG = "it ran too long and was stopped"
local function MakeTick(state)
    local count = 0
    return function()
        if state.expired then error(TOO_LONG, 0) end
        count = count + 1
        if count >= 128 then
            count = 0
            if state.deadline and debugprofilestop() > state.deadline then
                state.expired = true
                error(TOO_LONG, 0)
            end
        end
    end
end
X.TOO_LONG = TOO_LONG

---------------------------------------------------------------------------
-- Text going to the screen or chat: no links, textures or web addresses.
---------------------------------------------------------------------------
local function Clean(s)
    s = tostring(s)
    s = s:gsub("|", "||")
    s = s:gsub("||(c%x%x%x%x%x%x%x%x)", "|%1"):gsub("||r", "|r")
    s = s:gsub("[%w%.%-]+://%S*", "[link removed]"):gsub("www%.%S+", "[link removed]")
    return s
end
X.Clean = Clean

---------------------------------------------------------------------------
-- Guarded copies of frames, textures and font strings.
---------------------------------------------------------------------------
local realOf = setmetatable({}, { __mode = "k" })    -- proxy -> real object
local proxyOf = setmetatable({}, { __mode = "k" })   -- real object -> proxy
local stateOf = setmetatable({}, { __mode = "k" })   -- real object -> layer state

local BLOCKED_METHODS = {
    GetParent = true, GetChildren = true, GetRegions = true, GetScript = true, Click = true,
    GetAttribute = true, SetAttribute = true, ExecuteAttribute = true, EnableKeyboard = true,
    SetPropagateKeyboardInput = true, SetUserPlaced = true, SetToplevel = true, GetNumChildren = true,
    GetNumRegions = true, CreateAnimationGroup = false, IsProtected = false,
}
local ALLOWED_TYPES = { Frame = true, Button = true, StatusBar = true }

local function IsObject(v)
    return type(v) == "table" and type(rawget(v, 0)) == "userdata" and type(v.GetObjectType) == "function"
end

local Wrap, WrapAll, Unwrap, UnwrapAll, Guard

local proxyMeta = {
    __metatable = false,
    __tostring = function() return "Formalize frame" end,
}

function Wrap(v, state)
    if not IsObject(v) then return v end
    local p = proxyOf[v]
    if p then return p end
    p = setmetatable({}, proxyMeta)
    realOf[p], proxyOf[v], stateOf[v] = v, p, state
    return p
end

function WrapAll(state, ...)
    local n = select("#", ...)
    if n == 0 then return end
    local t = { ... }
    for i = 1, n do t[i] = Wrap(t[i], state) end
    return unpack(t, 1, n)
end

function Unwrap(v, state)
    if type(v) == "table" then
        local r = realOf[v]
        if r then return r end
        if IsObject(v) then error("only frames made by this code can be used here", 3) end
    elseif type(v) == "function" then
        return function(...) return Guard(state, "script", v, WrapAll(state, ...)) end
    end
    return v
end

function UnwrapAll(state, ...)
    local n = select("#", ...)
    if n == 0 then return end
    local t = { ... }
    for i = 1, n do t[i] = Unwrap(t[i], state) end
    return unpack(t, 1, n)
end

-- Runs fn with error catching and timing. Returns fn's results, or nothing on error.
function Guard(state, what, fn, ...)
    if state.dead then return end
    local t0 = debugprofilestop and debugprofilestop()
    local top = (state.depth or 0) == 0
    if top then
        state.deadline = t0 and (t0 + (what == "main" and FIRST_RUN_MS or CALL_MS))
        state.expired = false
    end
    state.depth = (state.depth or 0) + 1
    local res = { pcall(fn, ...) }
    state.depth = state.depth - 1
    if state.expired and res[1] then res = { false, TOO_LONG } end
    if t0 then state.used = state.used + (debugprofilestop() - t0) end
    if not res[1] then
        state.errors = state.errors + 1
        state.dead = true
        for real in pairs(state.scripted) do
            for script in pairs(state.scripted[real]) do pcall(real.SetScript, real, script, nil) end
        end
        S.Fault(state.fzid or state.key, (state.plugin and "The addon plugin '" or "Custom code in '") .. state.name .. "' (" .. state.design .. ")", Clean(res[2]),
            state.rerun and function()
                local again = state.rerun()
                if not again or again.dead then error("it failed again", 0) end
            end)
        return
    end
    return unpack(res, 2, table.maxn(res))
end

local function SetScriptGuarded(state, real, script, fn)
    if type(script) ~= "string" then error("SetScript needs a script name", 3) end
    state.scripted[real] = state.scripted[real] or {}
    if fn == nil then
        state.scripted[real][script] = nil
        return real:SetScript(script, nil)
    end
    if type(fn) ~= "function" then error("SetScript needs a function", 3) end
    state.scripted[real][script] = true
    if script == "OnUpdate" then state.onUpdate[real] = true end
    return real:SetScript(script, function(self, ...)
        return Guard(state, script, fn, Wrap(self, state), WrapAll(state, ...))
    end)
end

local methodCache = setmetatable({}, { __mode = "k" })

proxyMeta.__index = function(p, key)
    local real = realOf[p]
    if not real or type(key) ~= "string" then return nil end
    local m = real[key]
    if type(m) ~= "function" then return nil end
    local state = stateOf[real]
    local policyBlocked = X.PolicyFields[key]
    for _, part in ipairs(X.PolicyFieldParts) do if key:find(part, 1, true) then policyBlocked = true end end
    if BLOCKED_METHODS[key] or policyBlocked or key:find("Secure") or key:find("Attribute") then
        return function() error(key .. " is not allowed in custom code", 2) end
    end
    methodCache[real] = methodCache[real] or {}
    local cached = methodCache[real][key]
    if cached then return cached end
    local f
    if key == "SetScript" then
        f = function(_, script, fn) return SetScriptGuarded(state, real, script, fn) end
    elseif key == "HookScript" then
        f = function(_, script, fn)
            if type(fn) ~= "function" then error("HookScript needs a function", 2) end
            return real:HookScript(script, function(self, ...)
                return Guard(state, script, fn, Wrap(self, state), WrapAll(state, ...))
            end)
        end
    elseif key == "SetText" or key == "AddMessage" then
        f = function(_, text, ...)
            return m(real, text ~= nil and Clean(text) or nil, UnwrapAll(state, ...))
        end
    elseif key == "SetFormattedText" then
        f = function(_, fmt, ...)
            local ok, s = pcall(string.format, tostring(fmt), ...)
            return real:SetText(ok and Clean(s) or "")
        end
    else
        f = function(_, ...)
            return WrapAll(state, m(real, UnwrapAll(state, ...)))
        end
    end
    methodCache[real][key] = f
    return f
end

proxyMeta.__newindex = function(p, key, value)
    rawset(p, key, value)   -- custom fields stay on the copy, never on the real frame
end

---------------------------------------------------------------------------
-- Timing: a layer whose scripts use more than 30 ms per second loses its OnUpdate scripts.
---------------------------------------------------------------------------
local states = {}
local BUDGET_MS = 30
local clock = CreateFrame("Frame")
local acc = 0
clock:SetScript("OnUpdate", function(_, dt)
    acc = acc + dt
    if acc < 1 then return end
    for _, st in ipairs(states) do
        if st.used > BUDGET_MS * acc and not st.dead then
            for real in pairs(st.onUpdate) do
                pcall(real.SetScript, real, "OnUpdate", nil)
                if st.scripted[real] then st.scripted[real].OnUpdate = nil end
            end
            st.onUpdate = {}
            S.Warn("slow:" .. st.key, "Custom code in '" .. st.name .. "' (" .. st.design
                .. ") was too slow, so its OnUpdate scripts were stopped.")
        end
        st.used = 0
    end
    acc = 0
end)

---------------------------------------------------------------------------
-- The environment
---------------------------------------------------------------------------
local function CopyLib(lib, skip)
    local t = {}
    for k, v in pairs(lib or {}) do
        if not (skip and skip[k]) then t[k] = v end
    end
    return t
end

local SAFE_GLOBALS = {
    "pairs", "ipairs", "next", "select", "type", "tostring", "tonumber", "unpack", "error", "assert",
    "pcall", "xpcall", "date", "time", "GetTime", "format", "strsplit", "strjoin", "strtrim", "strlen",
    "strsub", "strlower", "strupper", "strfind", "strmatch", "gsub", "tinsert", "tremove", "wipe", "sort",
    "floor", "ceil", "abs", "min", "max", "random", "issecretvalue", "tostringall",
    -- read-only game information
    "UnitName", "UnitExists", "UnitIsPlayer", "UnitIsDead", "UnitIsGhost", "UnitIsDeadOrGhost",
    "UnitHealth", "UnitHealthMax", "UnitPower", "UnitPowerMax", "UnitPowerType", "UnitLevel",
    "UnitClass", "UnitRace", "UnitClassification", "UnitCreatureType", "UnitReaction", "UnitIsEnemy",
    "UnitIsFriend", "UnitCanAttack", "UnitAffectingCombat", "UnitInParty", "UnitInRaid", "UnitIsUnit",
    "UnitCastingInfo", "UnitChannelInfo", "UnitXP", "UnitXPMax", "UnitGUID", "UnitSex", "UnitFactionGroup",
    "UnitHealthPercent", "UnitPowerPercent", "GetXPExhaustion", "GetMoney", "GetZoneText", "GetSubZoneText",
    "GetMinimapZoneText", "GetRealZoneText", "GetFramerate", "GetNetStats", "InCombatLockdown", "IsInGroup",
    "IsInRaid", "IsInInstance", "GetNumGroupMembers", "GetComboPoints", "GetSpellInfo", "GetItemInfo",
    "GetActionTexture", "GetServerTime", "GetGameTime", "IsResting", "IsMounted", "IsFlying", "IsSwimming",
    "GetSpecialization", "AbbreviateNumbers", "BreakUpLargeNumbers", "RAID_CLASS_COLORS",
    "CreateColor", "C_CurveUtil", "Enum",
}

local function MakeEnv(state, lf, l, unit, w, h)
    local env = {}
    for _, name in ipairs(SAFE_GLOBALS) do
        local v = _G[name]
        if v == nil then v = S.Api(name) end   -- (the game renamed some: a design's code still finds them)
        if v ~= nil then env[name] = v end
    end
    env.math = CopyLib(math)
    env.table = CopyLib(table)
    env.bit = bit and CopyLib(bit) or nil
    local str = CopyLib(string, { dump = true })
    local realRep = string.rep
    str.rep = function(s, n, sep)
        n = tonumber(n) or 0
        if (#tostring(s) + #tostring(sep or "")) * n > 100000 then error("string.rep result is too long", 2) end
        return realRep(s, n, sep)
    end
    env.string = str
    env.strrep = str.rep
    env.setmetatable = function(t, mt)
        if realOf[t] then error("can't change a frame's metatable", 2) end
        return setmetatable(t, mt)
    end
    env.print = function(...)
        local parts = {}
        for i = 1, select("#", ...) do parts[#parts + 1] = Clean(tostring((select(i, ...)))) end
        S.Line("|cff3a86d9" .. Clean(state.design) .. "|r: " .. table.concat(parts, " "), true)
    end
    -- the code's own pcall can't swallow the time limit
    env.pcall = function(f, ...)
        local r = { pcall(f, ...) }
        if state.expired then error(TOO_LONG, 0) end
        return unpack(r, 1, table.maxn(r))
    end
    env.xpcall = function(f, handler, ...)
        local r = { xpcall(f, handler, ...) }
        if state.expired then error(TOO_LONG, 0) end
        return unpack(r, 1, table.maxn(r))
    end
    env.Value = function(id) return S.Bindings.ValueText(id) end
    env.Formalize = { Value = env.Value, version = S.VERSION }
    env.After = function(sec, fn)
        if type(fn) ~= "function" then error("After needs a function", 2) end
        S.After(tonumber(sec) or 0, function() Guard(state, "After", fn) end)
    end
    env.CreateFrame = function(ftype, parent, template, ...)
        ftype = tostring(ftype or "Frame")
        if select("#", ...) > 0 then error("CreateFrame(type, parent): frame names and templates are not allowed", 2) end
        if not ALLOWED_TYPES[ftype] then error("CreateFrame: only Frame, Button and StatusBar are allowed", 2) end
        if type(parent) == "string" or (template ~= nil and template ~= "BackdropTemplate") then
            error("CreateFrame(type, parent): frame names and templates are not allowed", 2)
        end
        local p = parent and realOf[parent] or lf
        if parent and not realOf[parent] then error("CreateFrame: the parent must be a frame made by this code", 2) end
        local f = CreateFrame(ftype, nil, p, template)
        return Wrap(f, state)
    end
    env.frame = Wrap(lf, state)
    env.self = env.frame
    env.width, env.height = w, h
    env.unit = unit or ""
    env.layer = { name = l.name, id = l.id }
    env._ENV = nil
    return env
end

---------------------------------------------------------------------------
-- Runs the code of one layer.
---------------------------------------------------------------------------
function X.Run(lf, l, layout, unit, w, h)
    local code = l.code
    if type(code) ~= "string" or code == "" then return end
    local name = tostring(l.name or l.id or "custom")
    local key = layout.key .. "/" .. tostring(l.id or name) .. "/" .. tostring(unit)
    local problem = X.Check(code)
    if problem then
        S.Warn("customcheck:" .. key, "Custom code in '" .. name .. "' was not run: " .. problem .. ".")
        return
    end
    -- code from the store carries its signature (Verify.lua): if it doesn't check, the code was
    -- changed after the store approved it, and it doesn't run
    if l.sig ~= nil then
        local V, skey = S.Verify, S.STORE_KEY
        local plain = code:gsub("\r\n", "\n")
        local ok = V and type(skey) == "string" and type(l.entry) == "string" and type(l.sig) == "string" and
            V.Ed25519Hex(skey, "fz-code-v1\n" .. l.entry .. "\n" .. V.Sha512Hex(plain), l.sig)
        if not ok then
            S.Warn("customsig:" .. key, "Custom code in '" .. name .. "' (" .. tostring(layout.name) .. ") doesn't match the store's signature, so it was not run.")
            return
        end
    end
    if not (loadstring and setfenv) then
        S.Warn("nosandbox", "This game client can't run custom code safely, so custom code is switched off.")
        return
    end
    -- the tick comes in as the chunk's first argument; the code can't name it (X.Check)
    local fn, err = loadstring("local __fz_tick = ...; " .. X.Instrument(code), "Formalize custom code: " .. name)
    if not fn then
        S.Warn("customsyntax:" .. key, "Custom code in '" .. name .. "' has a mistake: " .. Clean(err))
        return
    end
    local state = { key = key, name = name, design = tostring(layout.name), used = 0, errors = 0,
        scripted = {}, onUpdate = {}, fzid = l.fzid }
    state.rerun = function() return X.Run(lf, l, layout, unit, w, h) end
    states[#states + 1] = state
    setfenv(fn, MakeEnv(state, lf, l, unit, w, h))
    Guard(state, "main", fn, MakeTick(state))
    return state
end

---------------------------------------------------------------------------
-- Addon plugins (.fapi, checklist 4.21). The Designer unpacks each plugin into Plugins\*.lua, each
-- a call to X.Plugin with its code. A plugin gets the same blocked-name check and sandbox as Custom
-- Code, plus a small, stable interface, `Plugin`:
--   Plugin.name                       the plugin's name
--   Plugin.On(event, fn)              fn(event, ...) on a game event
--   Plugin.Setting(key, default)      a setting of its own ("plugin.<name>.<key>")
--   Plugin.DefineSetting(key, spec)   shows it in the settings window: spec = { kind, default, label, min, max, step }
--   Plugin.LayerKind(kind, fn)        a part a design can use (role "Addon plugin part", kind): fn(frame, opts)
--   Plugin.Accent()                   the design's style kit accent colour: r, g, b
--   Plugin.Value(id)                  a live value, as in a text ({uf.player.health.percent} -> "90%")
-- A plugin that errors is switched off with a message (the rest of the UI carries on).
---------------------------------------------------------------------------
X.plugins = {}
local pluginKinds = {}
X.pluginKinds = pluginKinds
X.pendingParts = {}

local function PluginApi(state, plugin, holder)
    local P = { name = plugin }
    local events
    P.On = function(event, fn)
        if type(event) ~= "string" or type(fn) ~= "function" then error("Plugin.On(event, fn)", 2) end
        if not events then
            events = { handlers = {} }
            events.frame = CreateFrame("Frame", nil, holder)
            events.frame:SetScript("OnEvent", function(_, ev, ...)
                if state.dead then events.frame:UnregisterAllEvents() return end
                local h = events.handlers[ev]
                if h then Guard(state, ev, h, ev, ...) end
            end)
        end
        events.handlers[event] = fn
        local ok = pcall(events.frame.RegisterEvent, events.frame, event)
        if not ok then error("Plugin.On: unknown event " .. Clean(event), 2) end
    end
    local function Key(k) return "plugin." .. plugin .. "." .. tostring(k) end
    P.Setting = function(k, default)
        local R = S.Render
        return R and R.Setting(Key(k), default) or default
    end
    P.DefineSetting = function(k, spec)
        local R = S.Render
        if not R or type(spec) ~= "table" then return end
        R.DefineSetting(Key(k), { kind = spec.kind or "bool", default = spec.default, label = Clean(tostring(spec.label or k)),
            min = tonumber(spec.min), max = tonumber(spec.max), step = tonumber(spec.step), section = "plugins" })
    end
    P.LayerKind = function(kind, fn)
        if type(kind) ~= "string" or type(fn) ~= "function" then error("Plugin.LayerKind(kind, fn)", 2) end
        pluginKinds[kind] = { state = state, fn = fn }
        -- parts a design asked for before the plugin was there
        local waiting = X.pendingParts[kind]
        X.pendingParts[kind] = nil
        for _, e in ipairs(waiting or {}) do X.BuildPluginPart(e) end
    end
    P.Accent = function()
        local R = S.Render
        if not R then return 1, 1, 1 end
        local ok, r, g, b = pcall(function() return R.KitAccent(R.Kit(S.layouts and S.layouts[1])) end)
        if ok and r then return r, g, b end
        return 1, 1, 1
    end
    P.Value = function(id) return S.Bindings.ValueText(id) end
    return P
end

-- Builds a design's "Addon plugin part" (Extras role "plugin", opts.kind) with the plugin that made the kind.
function X.BuildPluginPart(e)
    local kind = tostring(e.opts.kind or "")
    local k = pluginKinds[kind]
    if not k then
        X.pendingParts[kind] = X.pendingParts[kind] or {}
        table.insert(X.pendingParts[kind], e)
        return false
    end
    if k.state.dead then return false end
    local opts = {}
    for key, v in pairs(e.opts) do if type(v) ~= "table" and type(v) ~= "function" then opts[key] = v end end
    Guard(k.state, "LayerKind", k.fn, Wrap(e.lf, k.state), opts)
    return true
end

function X.Plugin(plugin, file, code)
    plugin, file = tostring(plugin or "plugin"), tostring(file or "plugin.lua")
    local key = "plugin/" .. plugin .. "/" .. file
    if type(code) ~= "string" or code == "" then return end
    local problem = X.Check(code)
    if problem then
        S.Warn("plugincheck:" .. key, "The addon plugin '" .. plugin .. "' (" .. file .. ") was not run: " .. problem .. ".")
        return
    end
    if not (loadstring and setfenv) then
        S.Warn("nosandbox", "This game client can't run custom code safely, so custom code is switched off.")
        return
    end
    local fn, err = loadstring("local __fz_tick = ...; " .. X.Instrument(code), "Formalize plugin: " .. plugin .. "/" .. file)
    if not fn then
        S.Warn("pluginsyntax:" .. key, "The addon plugin '" .. plugin .. "' (" .. file .. ") has a mistake: " .. Clean(err))
        return
    end
    local holder = CreateFrame("Frame", nil, UIParent)
    holder:SetSize(1, 1)
    holder:SetPoint("CENTER")
    local state = { key = key, name = plugin .. " (" .. file .. ")", design = "addon plugin", used = 0, errors = 0,
        scripted = {}, onUpdate = {}, plugin = plugin }
    states[#states + 1] = state
    X.plugins[#X.plugins + 1] = state
    local env = MakeEnv(state, holder, { name = plugin, id = file }, nil, 1, 1)
    env.Plugin = PluginApi(state, plugin, holder)
    setfenv(fn, env)
    -- run once the addon's own parts are there
    S.After(0, function() Guard(state, "main", fn, MakeTick(state)) end)
    return state
end
