-- The addon tester (checklist 1.15), run by Formalize Designer with its built-in Lua 5.1:
--   "Formalize Designer.exe" --test-addon <addon folder> [Export.lua] [presets]
-- Loads every file of the .toc with stand-in WoW functions, then an Export.lua,
-- fires the login events and runs the slash commands. Any Lua error is reported
-- with its file and line. It can't show what only the real client does (taint,
-- blocked actions, drawing): that is /formalize test in game (checklist 4.20).

local addonDir, exportFile = arg[1], arg[2]
local presetsRun = arg[2] == "presets" or arg[3] == "presets"
if exportFile == "presets" then exportFile = nil end
local errors, calls = {}, {}
local function note(msg) errors[#errors + 1] = msg end

-------------------------------------------------------------------- objects
local frames, eventFrames = {}, {}
local Object
local numeric = { GetWidth = 100, GetHeight = 30, GetScale = 1, GetEffectiveScale = 1, GetAlpha = 1,
    GetLeft = 0, GetRight = 100, GetTop = 100, GetBottom = 0, GetFrameLevel = 1, GetNumPoints = 1,
    GetStringWidth = 40, GetStringHeight = 12, GetLineHeight = 12, GetValue = 0, GetID = 1, GetNumChildren = 0,
    GetNumRegions = 0, GetTextWidth = 40, GetVerticalScroll = 0, GetHorizontalScroll = 0, GetVerticalScrollRange = 0,
    GetHorizontalScrollRange = 0, GetObjectType = "Frame", GetName = nil, GetText = "", GetFrameStrata = "MEDIUM",
    GetDrawLayer = "ARTWORK", GetTexture = nil, IsShown = true, IsVisible = true, IsMouseOver = false,
    IsProtected = false, IsForbidden = false, IsObjectType = false, IsEnabled = true, GetChecked = false,
    HasSVG = true, SetSVG = true, GetCursorPosition = 0, GetFont = "Fonts\\FRIZQT__.TTF", GetNumLines = 0,
    GetMinMaxValues = 0, GetCenter = 50, GetSize = 100, GetStatusBarTexture = "obj", GetRegions = nil,
    GetChildren = nil, GetPoint = "CENTER", GetParent = "parent", CreateTexture = "obj", CreateFontString = "obj",
    CreateVectorGraphics = "obj", CreateAnimationGroup = "obj", CreateAnimation = "obj", CreateMaskTexture = "obj",
    CreateLine = "obj", GetFontString = "obj", GetNormalTexture = "obj", GetHighlightTexture = "obj",
    GetPushedTexture = "obj", GetCheckedTexture = "obj", GetDisabledTexture = "obj", GetScrollChild = "obj",
    GetAttribute = nil, GetTextColor = 1, GetVertexColor = 1, GetStatusBarColor = 1, GetBackdropColor = 1,
    GetMaxLetters = 255, GetNumLetters = 0, GetCursorPosition2 = 0, HasFocus = false, IsDragging = false,
    IsMovable = true, IsResizable = true, IsUserPlaced = false, IsMouseEnabled = true, CanChangeAttribute = true }

local PREFIXES = { "Set", "Get", "Is", "Has", "Can", "Create", "Register", "Unregister", "Hook", "Show", "Hide",
    "Enable", "Disable", "Clear", "Start", "Stop", "Play", "Add", "Remove", "Lock", "Unlock", "Raise", "Lower",
    "Click", "Toggle", "Update", "Refresh", "Scroll", "Insert", "Highlight", "Unhighlight", "Adjust", "Release",
    "Acquire", "Run", "Save", "Load", "Restore", "Reset", "Apply", "Flash", "Pause", "Finish", "Cancel",
    "Stop", "Lock", "EnableMouse", "AdjustPointsOffset", "Do", "Fire", "Execute", "Wrap", "Clamp", "Raise" }
function METHOD(k)
    for _, p in ipairs(PREFIXES) do if k:sub(1, #p) == p then return true end end
    return false
end

function Object(kind, name, parent)
    local o = { __kind = kind, __name = name, __scripts = {}, __parent = parent }
    return setmetatable(o, { __index = function(t, k)
        if type(k) ~= "string" or k:find("^Formalize") or not METHOD(k) then return nil end
        local v = numeric[k]
        return function(self, ...)
            calls[k] = (calls[k] or 0) + 1
            if k == "SetScript" then local w, f = ...; self.__scripts[w] = f; return end
            if k == "HookScript" then local w, f = ...; self.__scripts[w] = self.__scripts[w] or f; return end
            if k == "GetScript" then local w = ...; return self.__scripts[w] end
            if k == "RegisterEvent" or k == "RegisterUnitEvent" then eventFrames[self] = true; return true end
            if k == "GetName" then return self.__name end
            if k == "GetParent" then return self.__parent or UIParent end
            if k == "GetObjectType" then return self.__kind end
            if k == "IsObjectType" then local what = ...; return what == self.__kind end
            if k == "GetPoint" then return "CENTER", UIParent, "CENTER", 0, 0 end
            if k == "GetSize" then return 100, 30 end
            if k == "GetCenter" then return 50, 15 end
            if k == "GetMinMaxValues" then return 0, 1 end
            if k == "GetCursorPosition" then return 0, 0 end
            if k == "GetTextColor" or k == "GetVertexColor" or k == "GetStatusBarColor" or k == "GetBackdropColor" then return 1, 1, 1, 1 end
            if k == "GetFont" then return "Fonts\\FRIZQT__.TTF", 12, "" end
            if k == "GetRegions" or k == "GetChildren" then return end
            if v == "obj" then return Object(k:gsub("^Create", ""):gsub("^Get", ""), nil, self) end
            return v
        end
    end })
end

-------------------------------------------------------------------- globals
local G = _G
UIParent = Object("Frame", "UIParent")
WorldFrame = Object("Frame", "WorldFrame")
function CreateFrame(kind, name, parent, template)
    local f = Object(kind or "Frame", name, parent)
    if name then G[name] = f end
    frames[#frames + 1] = f
    return f
end
function hooksecurefunc(a, b, c)
    if type(a) == "string" then return end
    if type(a) == "table" and type(b) == "string" and type(a[b]) ~= "function" then a[b] = function() end end
end
function InCombatLockdown() return false end
function GetTime() return 1000 end
function time() return os.time() end
function date(f, t) return os.date(f, t) end
function GetScreenWidth() return 1920 end
function GetScreenHeight() return 1080 end
function GetPhysicalScreenSize() return 1920, 1080 end
function UnitName(u) return u == "player" and "Aileena" or nil end
function UnitClass() return "Mage", "MAGE", 8 end
function UnitRace() return "Human", "Human" end
function UnitLevel() return 60 end
function UnitHealth() return 650 end
function UnitHealthMax() return 1000 end
function UnitPower() return 300 end
function UnitXP() return 1200 end
function UnitXPMax() return 4000 end
function GetXPExhaustion() return 800 end
function UnitThreatSituation() return 3 end
function GetQuestTimers() return 300 end
function UnitPowerMax() return 1000 end
powerToken = "MANA"   -- the tester switches it to check the power colours
function UnitPowerType() return 0, powerToken end
function UnitExists(u) return u == "player" end
function UnitIsPlayer(u) return u == "player" end
function UnitGUID(u) return u == "player" and "Player-1-0001" or nil end
function UnitFactionGroup() return "Alliance", "Alliance" end
function GetRealmName() return "Forever" end
function GetLocale() return "enUS" end
function GetBuildInfo() return "1.16.1", "1", "Dec 2026", 11601 end
function GetAddOnMetadata(_, key) return key == "Version" and "1.0.0" or nil end
function IsAddOnLoaded() return false end
function GetCVar() return "1" end
function GetCVarBool() return true end
function SetCVar() end
-- What the addon says in chat; warnings and faults it reports count as errors (except the test fault below).
chatLines = {}
function print(...)
    local t = {}
    for i = 1, select("#", ...) do t[#t + 1] = tostring((select(i, ...))) end
    chatLines[#chatLines + 1] = table.concat(t, " ")
end
function geterrorhandler() return function(e) note("error handler: " .. tostring(e)) end end
function seterrorhandler() end
function wipe(t) for k in pairs(t) do t[k] = nil end return t end
function tinsert(t, ...) return table.insert(t, ...) end
function tremove(t, ...) return table.remove(t, ...) end
function strsplit(sep, s, n)
    local out, from = {}, 1
    while true do
        local a, b = s:find(sep, from, true)
        if not a or (n and #out == n - 1) then out[#out + 1] = s:sub(from); break end
        out[#out + 1] = s:sub(from, a - 1); from = b + 1
    end
    return unpack(out)
end
function strtrim(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end
function strjoin(sep, ...) return table.concat({ ... }, sep) end
strlower, strupper, strfind, strsub, strlen, strrep, strmatch, gsub, format =
    string.lower, string.upper, string.find, string.sub, string.len, string.rep, string.match, string.gsub, string.format
floor, ceil, abs, max, min, sqrt, mod = math.floor, math.ceil, math.abs, math.max, math.min, math.sqrt, math.fmod
function issecurevariable() return true end
function securecall(f, ...) return f(...) end
function C_Timer_After(_, f) end
C_Timer = { After = function() end, NewTicker = function() return Object("Ticker") end, NewTimer = function() return Object("Timer") end }
SlashCmdList = {}
NUM_CHAT_WINDOWS = 10
RAID_CLASS_COLORS = setmetatable({}, { __index = function() return { r = 1, g = 1, b = 1, colorStr = "ffffffff" } end })
STANDARD_TEXT_FONT = "Fonts\\FRIZQT__.TTF"
-- Anything else: a stand-in table whose fields are functions returning nil.
setmetatable(G, { __index = function(_, k)
    if type(k) ~= "string" then return nil end
    if k:match("^[A-Z][A-Z_0-9]+$") then return nil end   -- constants the addon checks for
    return nil
end })

-------------------------------------------------------------------- loading
local function load(path, name, private)
    local f, err = loadfile(path)
    if not f then note("load " .. name .. ": " .. err) return end
    local ok, e = pcall(f, "Formalize_Addon", private)
    if not ok then note("run " .. name .. ": " .. tostring(e)) end
end

local private = {}
local toc = io.open(addonDir .. "/Formalize_Addon.toc")
local files = 0
for line in toc:lines() do
    line = line:gsub("\r", "")
    if line ~= "" and not line:match("^#") then
        files = files + 1
        local path = addonDir .. "/" .. line:gsub("\\", "/")
        if line == "Export.lua" and exportFile then path = exportFile end
        load(path, line, private)
    end
end
toc:close()

local function fire(event, ...)
    for f in pairs(eventFrames) do
        local h = f.__scripts.OnEvent
        if h then
            if ranEvents then ranEvents = ranEvents + 1 end
            local ok, e = pcall(h, f, event, ...)
            if not ok then note(event .. ": " .. tostring(e)) end
        end
    end
end
fire("ADDON_LOADED", "Formalize_Addon")
fire("PLAYER_LOGIN")
fire("PLAYER_ENTERING_WORLD", true, false)

-------------------------------------------------------------------- a short fight and a party
-- Values change as in a real fight; secret values are not faked here (the game fills bars itself).
local hp, power, casting = 650, 300, false
function UnitHealth() return hp end
function UnitPower() return power end
function UnitCastingInfo(u) if u == "player" and casting then return "Frostbolt", "Frostbolt", 135846, 1000, 3500, false, "c1", false, 116 end end
function UnitChannelInfo() return nil end
function GetNumGroupMembers() return 4 end
function IsInGroup() return true end
function IsInRaid() return false end
inParty = { party1 = "Tamsin", party2 = "Orrin", party3 = "Bel" }
local realUnitExists, realUnitName = UnitExists, UnitName
function UnitExists(u) return realUnitExists(u) or inParty[u] ~= nil or u == "target" end
function UnitName(u) return inParty[u] or (u == "target" and "Training Dummy") or realUnitName(u) end
inCombat = false   -- global: the parts below change it
function InCombatLockdown() return inCombat end
function UnitAffectingCombat() return inCombat end

ranUpdates, ranEvents = 0, 0   -- globals: fire() above counts into them
function updates(n)
    for _ = 1, n do
        for _, f in ipairs(frames) do
            local h = f.__scripts.OnUpdate
            if h then
                ranUpdates = ranUpdates + 1
                local ok, e = pcall(h, f, 0.1)
                if not ok then note("OnUpdate: " .. tostring(e)); f.__scripts.OnUpdate = nil end
            end
        end
    end
end
fire("GROUP_ROSTER_UPDATE")
fire("PLAYER_TARGET_CHANGED")
inCombat = true
fire("PLAYER_REGEN_DISABLED")
for step = 1, 6 do
    hp, power = math.max(1, hp - 90), math.max(0, power - 40)
    fire("UNIT_HEALTH", "player"); fire("UNIT_POWER_UPDATE", "player", "MANA"); fire("UNIT_AURA", "player")
    if step == 2 then casting = true; fire("UNIT_SPELLCAST_START", "player", "c1", 116) end
    if step == 4 then casting = false; fire("UNIT_SPELLCAST_STOP", "player", "c1", 116) end
    updates(3)
end
inCombat = false
fire("PLAYER_REGEN_ENABLED")
fire("BAG_UPDATE", 0); fire("BAG_UPDATE_DELAYED"); fire("QUEST_LOG_UPDATE"); fire("UPDATE_BINDINGS")
updates(3)

-------------------------------------------------------------------- auras, bags, quests, secret values
local secretMeta = {}
local function secretError() error("attempt to do maths on a secret value", 2) end
for _, m in ipairs({ "__add", "__sub", "__mul", "__div", "__mod", "__pow", "__unm", "__lt", "__le", "__concat" }) do secretMeta[m] = secretError end
secretMeta.__tostring = function() return "<secret>" end
local function Secret() return setmetatable({}, secretMeta) end
function issecretvalue(v) return getmetatable(v) == secretMeta end
local auras = { { name = "Arcane Intellect", icon = 135932, applications = 0, duration = 1800, expirationTime = 2800, spellId = 1459, isHelpful = true },
                { name = "Frost Armor", icon = 135843, applications = 0, duration = 1800, expirationTime = 2500, spellId = 168, isHelpful = true } }
C_UnitAuras = { GetAuraDataByIndex = function(u, i, filter)
    if u ~= "player" then return nil end
    if filter and filter:find("HARMFUL") then return nil end
    return auras[i]
end, GetBuffDataByIndex = function(u, i) return u == "player" and auras[i] or nil end,
   GetDebuffDataByIndex = function() return nil end }
function UnitBuff(u, i) local a = u == "player" and auras[i]; if a then return a.name, a.icon, 0, nil, a.duration, a.expirationTime end end
function UnitDebuff() return nil end
local bagItems = { [0] = { [1] = { iconFileID = 133784, stackCount = 5, itemID = 2589, hyperlink = "|cffffffff|Hitem:2589|h[Linen Cloth]|h|r", quality = 1 } } }
C_Container = { GetContainerNumSlots = function(b) return b == 0 and 16 or 0 end,
    GetContainerItemInfo = function(b, s) return bagItems[b] and bagItems[b][s] end,
    GetContainerNumFreeSlots = function(b) return b == 0 and 15 or 0 end,
    GetContainerItemLink = function(b, s) local i = bagItems[b] and bagItems[b][s]; return i and i.hyperlink end }
function GetContainerNumSlots(b) return C_Container.GetContainerNumSlots(b) end
function GetMoney() return 1234567 end
function GetNumQuestLogEntries() return 2, 1 end
function GetQuestLogTitle(i)
    if i == 1 then return "The Fargodeep Mine", 7, nil, true, false end
    if i == 2 then return "Kobold Candles", 7, nil, false, false, false, nil, 60 end
end
function GetNumQuestLeaderBoards(i) return i == 2 and 1 or 0 end
function GetQuestLogLeaderBoard() return "Large Candle: 4/8", "item", false end
function GetNumQuestWatches() return 1 end
function GetQuestIndexForWatch() return 2 end
function IsQuestWatched(i) return i == 2 end

-- The fight again with secret values: the game only lets addons pass them on (to bars).
local plainHealth, plainPower = UnitHealth, UnitPower
function UnitHealth(u) if InCombatLockdown() then return Secret() end return plainHealth(u) end
function UnitPower(u) if InCombatLockdown() then return Secret() end return plainPower(u) end
function UnitHealthMax() return 1000 end
inCombat = true
fire("PLAYER_REGEN_DISABLED")
fire("UNIT_HEALTH", "player"); fire("UNIT_POWER_UPDATE", "player", "MANA"); fire("UNIT_AURA", "player")
updates(2)
inCombat = false
fire("PLAYER_REGEN_ENABLED")
fire("BAG_UPDATE", 0); fire("BAG_UPDATE_DELAYED"); fire("QUEST_LOG_UPDATE"); fire("QUEST_WATCH_LIST_CHANGED")
-- A raid of ten
function IsInRaid() return true end
function GetNumGroupMembers() return 10 end
for i = 1, 10 do inParty["raid" .. i] = "Raider" .. i end
fire("GROUP_ROSTER_UPDATE")
updates(2)

local fightNote = ("fight and party: %d OnUpdate runs, %d event handlers reached\n")

-------------------------------------------------------------------- bar extras (BarFx)
-- Low-health glow flashes at or below its percent, the threat glow while a mob is on you,
-- and the tick spark runs inside a resource bar (the 5-second rule after mana is spent).
-- "presets" as the last argument tests the Element catalogue (Build\Test\allpresets.fpf): it has no
-- test-only items, so the checks that look for them (bar extras, power colours) only say what they found.
local kindsOnly = not presetsRun
local fxNote = "bar extras: no bar with extras"
do
    local B, F = Formalize.Bindings, Formalize.BarFx
    local low, threat, tick
    for _, w in ipairs(B and B.all or {}) do
        if w.fx and w.fx.lowGlow then low = w end
        if w.fx and w.fx.threatGlow then threat = w end
        if w.fx and w.fx.tickSpark then tick = w end
    end
    if not F then note("bar extras: BarFx did not load")
    elseif not (low and threat and tick) then (kindsOnly and note or function(s) fxNote = s end)("bar extras: missing a bar with " .. (low and "" or "lowGlow ") .. (threat and "" or "threatGlow ") .. (tick and "" or "tickSpark"))
    else
        local function why(w, k) local g = w.frame.FormalizeGlow return g and g.why and g.why[k] == true end
        hp = 900; B.Update(low)
        local offHigh = not why(low, "low")
        hp = 200; B.Update(low)
        local onLow = why(low, "low")
        hp = 650; B.Update(low)
        local at = F.LowAt(low.fx)
        B.Update(threat)
        local aggro = why(threat, "threat")
        power = 500; B.Update(tick)
        power = 400; B.Update(tick)   -- mana spent
        local st = tick.tickState
        local f1 = st and F.TickFraction(st, (st.spent or 0) + 2.5)
        local f2 = st and F.TickFraction(st, (st.spent or 0) + 6)
        if not offHigh then note("bar extras: the low-health glow was on at 90%") end
        if not onLow then note("bar extras: the low-health glow did not flash at 20% (at " .. tostring(at) .. "%)") end
        if not aggro then note("bar extras: the threat glow did not flash with aggro") end
        if not (f1 and math.abs(f1 - 0.5) < 0.01) then note("bar extras: the tick spark is not halfway through the 5-second rule: " .. tostring(f1)) end
        if not (f2 and math.abs(f2 - 0.5) < 0.01) then note("bar extras: after the 5-second rule the spark does not tick every 2 s: " .. tostring(f2)) end
        fxNote = ("bar extras: low-health glow at %d%%, threat glow, tick spark (5-second rule, then 2 s ticks)"):format(at)
    end
end

-------------------------------------------------------------------- anchors
-- An anchored Widget starts where it was drawn, keeps to its edge when the screen grows, and one
-- hung on another Widget moves with it.
local aNote = "anchors: none in the design"
do
    local R = Formalize.Render
    local anch, hang, base
    for _, layout in ipairs(Formalize.layouts or {}) do
        for _, f in ipairs(layout.frames or {}) do
            local n = f.FormalizeDef and f.FormalizeDef.name
            if n == "Anchored" then anch = f elseif n == "Hangs On" then hang = f elseif n == "Combat Only" then base = f end
        end
    end
    if hang and hang.FormalizeLayout then   -- the Widget it hangs on, in the same layout
        for _, f in ipairs(hang.FormalizeLayout.frames or {}) do
            if f.FormalizeDef and f.FormalizeDef.name == "Combat Only" then base = f end
        end
    end
    if anch and hang and base then
        local function home(f) return R.HomeXY(f, Formalize.FrameScale(f)) end
        local ax, ay = home(anch)
        local root = anch.FormalizeRoot or Formalize.root
        local oldH = root.FormalizeH
        root.FormalizeH = (oldH or Formalize.DESIGN_H) + 200
        local _, ay2 = home(anch)
        root.FormalizeH = oldH
        local hx, hy = home(hang)
        FormalizeDB.offsets[base.FormalizeKey] = { 40, 25 }
        local hx2, hy2 = home(hang)
        FormalizeDB.offsets[base.FormalizeKey] = nil
        local d = anch.FormalizeDef
        local okHome = math.abs(ax - d.x) <= 1 and math.abs(ay - d.y) <= 1 and math.abs(hx - hang.FormalizeDef.x) <= 1 and math.abs(hy - hang.FormalizeDef.y) <= 1
        local okEdge = ay2 - ay == 200
        local okFollow = hx2 - hx == 40 and hy2 - hy == 25
        local okFixed = d.movable == false
        if not (okHome and okEdge and okFollow and okFixed) then
            note(("anchors: home %s (%s,%s vs %s,%s), edge %s, follow %s (%s,%s -> %s,%s; base %s cell %s), not movable %s"):format(tostring(okHome), tostring(ax), tostring(ay),
                tostring(d.x), tostring(d.y), tostring(okEdge), tostring(okFollow), tostring(hx), tostring(hy), tostring(hx2), tostring(hy2), tostring(base.FormalizeKey), tostring(base.FormalizeCell), tostring(okFixed)))
        end
        aNote = "anchors: start where drawn, keep to the bottom edge on a taller screen, follow the Widget they hang on"
    elseif anch or hang then
        note("anchors: the anchored test Widgets were not all built")
    end
end

-- What turns, scales, moves or fades does so alone: every member of a group about its own middle, a Widget that
-- hangs on another not at all; an animation of the whole UI takes them along about one point.
local soloNote
do
    local A, bad = Formalize.Anim, {}
    local function part(cellX, cellY, own, parent, groups)
        local at = {}
        local lf = Object("Frame")
        lf.SetPoint = function(_, _, _, _, x, y) at.x, at.y = x, y end
        lf.SetScale = function(_, s) at.s = s end
        lf.SetAlpha = function(_, a) at.a = a end
        local holder = { FormalizeCellX = cellX, FormalizeCellY = cellY }
        local e = A.Attach(lf, holder, { w = 200, h = 100, anim = parent, groups = groups }, { x = 80, y = 30, w = 40, h = 40, kind = "shape", anim = own }, "player")
        lf.FormalizeAnimStop = true
        if e then at.turned = e.turned else at = { x = 80, y = -30, s = 1, a = 1, turned = 0 } end
        at.cx, at.cy = at.x * at.s + 20 * at.s, -at.y * at.s + 20 * at.s   -- its middle, seen from its own frame
        return at
    end
    local function near(a, b) return math.abs(a - b) < 0.01 end
    for ch, v in pairs({ rotation = 72, scale = 60, x = 22, y = 14, opacity = 45 }) do
        local anim = { mode = "once", start = 0, stop = 0, ch = { [ch] = { 0, v, 0 } } }
        for _, whose in ipairs({ "part", "Widget" }) do
            local own, parent = whose == "part" and anim or nil, whose == "Widget" and anim or nil
            local a, b = part(0, 0, own, parent), part(0, 104, own, parent)
            if not (near(a.cx, b.cx) and near(a.cy, b.cy) and near(a.s, b.s) and near(a.a, b.a) and near(a.turned, b.turned)) then bad[#bad + 1] = whose .. " " .. ch .. ": the second member differs" end
        end
        local hung = part(0, 0)   -- (what it hangs on is animated; nothing of that is on it)
        if not (near(hung.cx, 100) and near(hung.cy, 50) and near(hung.s, 1) and near(hung.a, 1) and near(hung.turned, 0)) then bad[#bad + 1] = "anchored " .. ch end
    end
    -- the UI turned by 90 degrees about (100, 154), the middle of two members
    local g = { { anim = { mode = "once", start = 0, stop = 0, ch = { rotation = { 0, 90, 0 } } }, x = 0, y = 0, w = 200, h = 308 } }
    local a, b = part(0, 0, nil, nil, g), part(0, 104, nil, nil, g)
    if not (near(a.cx, 204) and near(a.cy, 154) and near(b.cx, 100) and near(b.cy + 104, 154)) then
        bad[#bad + 1] = ("whole UI: %.1f,%.1f and %.1f,%.1f"):format(a.cx, a.cy, b.cx, b.cy + 104)
    end
    if #bad > 0 then note("turning alone: " .. table.concat(bad, "; ")) end
    soloNote = "groups and anchors: every part turns, scales, moves and fades alone; the whole UI takes them along"
end

-- The front of a bar along a line: slices whose front is turned fade in whole (no notch from a straight wipe),
-- the others are wiped, secret values go through to both, and the spark lies on the front, also on a turned bar.
local frontNote
do
    local R, bad, was = Formalize.Render, {}, CreateFrame
    CreateFrame = function(...)
        local o = was(...)
        o.SetAlpha = function(self, v) self.FormalizeA = v end
        o.CreateLine = function()
            local line = Object("Line")
            line.SetStartPoint = function(self, _, _, x, y) self.FormalizeP = { x, -y } end
            line.SetEndPoint = function(self, _, _, x, y) self.FormalizeQ2 = { x, -y } end
            return line
        end
        return o
    end
    local function near(a, b) return math.abs((a or 1e9) - b) < 0.01 end
    for _, q in ipairs({ 0, 1 }) do
        local l = { x = 0, y = 0, w = 200, h = 100, svg = "parts/a.svg", spark = true, direction = "RIGHT", slices = { file = "parts/a_s%02d.svg",
            last = { 1, 0, 1, 1 },
            { x = 0, y = 0, w = 60, h = 100, dir = "RIGHT", f0 = 0, f1 = 0.25, fade = true, edge = { 0.1, 0, 0, 1 } },
            { x = 40, y = 0, w = 60, h = 100, dir = "RIGHT", f0 = 0.25, f1 = 0.5, fade = true, edge = { 0.3, 0, 0.2, 1 } },
            { x = 100, y = 0, w = 100, h = 100, dir = "RIGHT", f0 = 0.5, f1 = 1, edge = { 0.5, 0, 0.5, 1 } } } }
        local lf = Object("Frame")
        lf.FormalizeLayerDef, lf.FormalizeQ = l, q > 0 and q or nil
        local ok, w = pcall(R.BuildSlicedBar, lf, { folder = "Test" }, l, 200, 100)
        if not ok or not w then bad[#bad + 1] = "not built: " .. tostring(w)
        else
            Formalize.Bindings.SetSlices(w.fill, 0.375)
            if w.fill[1].bar.FormalizeA ~= 1 or w.fill[2].bar.FormalizeA ~= 0.5 then bad[#bad + 1] = "a turned slice doesn't fade in" end
            if w.fill[3].bar.__kind ~= "StatusBar" or w.fill[1].bar.__kind ~= "Frame" then bad[#bad + 1] = "wiped and faded slices mixed up" end
            local hidden = Secret()
            for _, s in ipairs(w.fill) do if not pcall(s.bar.SetValue, s.bar, hidden) then bad[#bad + 1] = "a secret value stops a slice" end end
            if w.fill[2].bar.FormalizeA ~= hidden then bad[#bad + 1] = "a secret value doesn't reach the slice" end
            local x1, y1, x2, y2 = R.FrontAt(w, 0.375)   -- between (60,0)-(40,100) and (100,0)-(100,100)
            local a = q == 0 and { 80, 0, 70, 100 } or { 150, 30, 50, 20 }   -- (a quarter turn about the middle, 100,50)
            if not (near(x1, a[1]) and near(y1, a[2]) and near(x2, a[3]) and near(y2, a[4])) then bad[#bad + 1] = ("the front lies at %s,%s %s,%s"):format(tostring(x1), tostring(y1), tostring(x2), tostring(y2)) end
            Formalize.Bindings.PlaceSpark(w, 0.375)
            local line = w.spark.lines and w.spark.lines[2]
            if not line or not line.FormalizeP or not near(line.FormalizeP[1], a[1]) or not near(line.FormalizeQ2[2], a[4]) then bad[#bad + 1] = "the spark isn't on the front" end
        end
    end
    CreateFrame = was
    if #bad > 0 then note("bar front: " .. table.concat(bad, "; ")) end
    frontNote = #bad == 0 and "bar fronts: turned slices fade in, straight ones are wiped, the spark lies on the front"
end

-- Buttons: a line is clicked in its own pieces and nowhere else, all of them do the same thing and light up as one;
-- a Blank Action does what any button does and shows nothing.
local clickNote
do
    local W, bad, was, made = Formalize.Widgets, {}, CreateFrame, {}
    CreateFrame = function(kind, name, parent, template)
        local o = was(kind, name, parent, template)
        if kind ~= "Button" then return o end
        made[#made + 1] = o
        o.Secure, o.Seen = template == "SecureActionButtonTemplate", 0
        o.SetPoint = function(self, _, _, _, x, y) self.FormalizeX, self.FormalizeY = x, y end
        o.SetSize = function(self, w, h) self.FormalizeW, self.FormalizeH = w, h end
        o.SetAllPoints = function(self) self.FormalizeAll = true end
        o.CreateTexture = function(self) self.Seen = self.Seen + 1; local t = Object("Texture"); t.SetShown = function(s, on) s.FormalizeOn = on end; self.FormalizeT = self.FormalizeT or t; return t end
        return o
    end
    local ran = {}
    local run = W.RunAction
    W.RunAction = function(a) ran[#ran + 1] = a end
    local function build(l)
        made = {}
        local lf = Object("Frame")
        local ok, art = pcall(W.BuildButton, lf, { folder = "Test" }, l, false)
        if not ok then bad[#bad + 1] = tostring(art) end
        return art, made, lf
    end
    -- (the pretend frame is 100 x 30, half of what the layer was drawn as: the pieces follow)
    local art, b, lf = build({ id = "a", x = 0, y = 0, w = 200, h = 60, svg = "parts/a.svg", action = "settings", clicks = { 0, 0, 40, 8, 40, 8, 10, 20, } })
    if #b ~= 2 or not art then bad[#bad + 1] = #b .. " pieces instead of 2"
    else
        if b[2].FormalizeX ~= 20 or b[2].FormalizeY ~= -4 or b[2].FormalizeW ~= 5 or b[2].FormalizeH ~= 10 or b[1].FormalizeAll then bad[#bad + 1] = "a piece lies elsewhere" end
        for _, p in ipairs(b) do local f = p:GetScript("OnClick"); if f then f(p) end end
        if #ran ~= 2 or ran[1] ~= "settings" or ran[2] ~= "settings" then bad[#bad + 1] = "a piece doesn't act" end
        b[1]:GetScript("OnEnter")(b[1])
        if not (b[1].FormalizeT.FormalizeOn and b[2].FormalizeT.FormalizeOn) then bad[#bad + 1] = "the line doesn't light up as one" end
        if not lf:GetScript("OnSizeChanged") then bad[#bad + 1] = "the pieces don't follow the size" end
    end
    ran = {}
    art, b = build({ id = "b", x = 0, y = 0, w = 100, h = 30, action = "settings", blank = true })
    if art or #b ~= 1 or not b[1].FormalizeAll or b[1].Seen > 0 or b[1]:GetScript("OnEnter") then bad[#bad + 1] = "a Blank Action shows something" end
    if b[1] and b[1]:GetScript("OnClick") then b[1]:GetScript("OnClick")(b[1]) end
    if ran[1] ~= "settings" then bad[#bad + 1] = "a Blank Action doesn't act" end
    art, b = build({ id = "c", x = 0, y = 0, w = 100, h = 30, svg = "parts/c.svg", action = "settings" })
    if not art or #b ~= 1 or not b[1].FormalizeAll or b[1].Seen ~= 2 then bad[#bad + 1] = "a plain button isn't as it was" end
    -- a game window: every piece is a secure button, so it also works in combat
    local micro = CharacterMicroButton
    CharacterMicroButton = Object("Button", "CharacterMicroButton")
    CharacterMicroButton.Click = function() end
    art, b = build({ id = "d", x = 0, y = 0, w = 100, h = 30, action = "character", blank = true, clicks = { 0, 0, 8, 8, 8, 8, 8, 8, } })
    if #b ~= 2 or not (b[1].Secure and b[2].Secure) then bad[#bad + 1] = "a game window's line isn't secure" end
    CharacterMicroButton = micro
    W.RunAction, CreateFrame = run, was
    if #bad > 0 then note("clicked lines: " .. table.concat(bad, "; ")) end
    clickNote = #bad == 0 and "buttons: a line is clicked in its own pieces, which act and light up as one; a Blank Action acts and shows nothing"
end

-------------------------------------------------------------------- Update 1 roles
-- Every role of the "Extras" widget is built, has its update running, and none faulted.
local xNote = "update 1 roles: none in the design"
do
    local X = Formalize.Extras
    local want = { "fps", "status", "mail", "addonbox", "pethappy", "ammo", "leaveflight", "threatmeter", "floattext",
        "nameplate", "procoverlay", "combopips", "totems", "durability", "bagspace", "gold", "reptracker", "xphour",
        "raidcd", "dr", "raidtools", "mounts", "hearth", "lockouts", "notes" }
    local got, bad = {}, {}
    for _, e in ipairs(X and X.built or {}) do
        if not e.preview then
            got[e.kind] = true
            if e.faulted or (e.binding and (e.binding.faulted or e.binding.disabled)) then bad[#bad + 1] = e.kind end
        end
    end
    local missing = {}
    for _, k in ipairs(want) do if not got[k] then missing[#missing + 1] = k end end
    if X and #X.built > 0 then
        if #missing > 0 then note("update 1 roles not built: " .. table.concat(missing, ", ")) end
        if #bad > 0 then note("update 1 roles faulted: " .. table.concat(bad, ", ")) end
        xNote = ("update 1 roles: %d of %d built, %d faulted"):format(#want - #missing, #want, #bad)
    end
end

-------------------------------------------------------------------- health colours
-- Auto health runs green -> lime -> yellow -> orange -> red at 100/75/50/25/0 %.
local hcNote = "health colours: no health bar with the gradient"
local ovNote = "bar overlays: not checked"
local pwNote = "power colours: not checked"
local nNote = "nine-slice: not checked"
do
    local R = Formalize.Render
    local A = R and R.HealthAlphas
    if not A then note("health colours: no HealthAlphas")
    else
        local function near(a, b) return math.abs((a or -1) - b) < 0.01 end
        local a75, a60, a10 = A(0.75), A(0.6), A(0.1)
        if not (near(a75.lime, 1) and near(a75.green, 0) and near(a60.lime, 0.4) and near(a60.yellow, 1) and near(a10.orange, 0.4) and near(a10.yellow, 0) and near(a10.red, 1)) then
            note("health colours: wrong stops (75%: lime " .. tostring(a75.lime) .. ", green " .. tostring(a75.green) .. "; 60%: lime " .. tostring(a60.lime) .. ")")
        end
        local r, g = R.HealthRGB(0.25)
        if not (near(r, 0.9) and near(g, 0.54)) then note("health colours: 25% is not orange") end
        local shown = 0
        for _, w in ipairs(Formalize.Bindings.all or {}) do
            local cs = w.colorState or (w.owner and w.owner.widget and w.owner.widget.colorState)
            if cs and cs.shown == "gradient" then
                for _, p in ipairs(cs.pieces or {}) do
                    local n = 0
                    for _, k in ipairs({ "green", "lime", "yellow", "orange", "red" }) do if p.arts and p.arts[k] then n = n + 1 end end
                    shown = math.max(shown, n)
                end
            end
        end
        local timerOk
        for _, w in ipairs(Formalize.Bindings.all or {}) do
            if w.name == "Quest Timer" and w.colorize ~= nil and w.def ~= nil then timerOk = true end
        end
        if not timerOk then (kindsOnly and note or print)("health colours: the timer bar (timer.quest) is not coloured by the time left" .. (kindsOnly and "" or " (no Quest Timer in this design)")) end
        -- overlays per bar: heal and shield (health), rested (XP), lag and spark (cast), background and outline (all)
        local want = { ["Health Bar"] = { "heal", "absorb", "bg", "line" }, ["XP Bar"] = { "rested", "bg", "line" },
                       ["Cast Bar"] = { "lag", "spark", "bg", "line" } }
        local seen = {}
        for _, w in ipairs(Formalize.Bindings.all or {}) do
            local need = want[w.name]
            if need then
                local has = { heal = w.heal or w.healS, absorb = w.absorb or w.absorbS, rested = w.rested or w.restedS,
                              lag = w.lag or w.lagS, spark = w.spark, bg = w.bgArt, line = w.lineArt }
                for _, k in ipairs(need) do
                    if has[k] then seen[w.name .. "." .. k] = true end
                end
            end
        end
        local missing = {}
        for name, need in pairs(want) do
            for _, k in ipairs(need) do if not seen[name .. "." .. k] then missing[#missing + 1] = name .. " " .. k end end
        end
        table.sort(missing)
        if #missing > 0 then note("bar overlays missing: " .. table.concat(missing, ", ")) end
        ovNote = "bar overlays: heal, shield, rested, lag, spark, background and outline all built"
        -- nine-slice: the Bank Art shapes of the fit window are drawn as nine pieces
        local nineN = 0
        for _, fr in ipairs(frames) do if fr.FormalizeNine then nineN = nineN + 1 end end
        nNote = ("nine-slice: %d shape(s) drawn as nine pieces"):format(nineN)
        if nineN == 0 then note("nine-slice: no shape of a fit window was drawn as nine pieces") end
        -- power colours: the Mana Bar shows its rage picture once the player's power turns to rage
        local pw
        for _, w in ipairs(Formalize.Bindings.all or {}) do if w.name == "Mana Bar" and w.colorize then pw = w end end
        if pw then
            powerToken = "RAGE"
            pcall(pw.colorize, pw, 50, 100)
            local cs = pw.colorState or (pw.owner and pw.owner.widget and pw.owner.widget.colorState)
            local rageShown = false
            for _, p in ipairs(cs and cs.pieces or {}) do
                local a = p.arts and p.arts.rage
                if a and a:IsShown() then rageShown = true end
            end
            powerToken = "MANA"
            pcall(pw.colorize, pw, 50, 100)
            if not rageShown then note("power colours: the Mana Bar did not show its rage picture when the power turned to rage") end
            pwNote = "power colours: the Mana Bar turns to its rage picture when the power is rage"
        else
            (kindsOnly and note or function(s) pwNote = s end)("power colours: no Mana Bar with power colours")
        end
        hcNote = ("health colours: stops 100/75/50/25/0 %%, %d of 5 colour pictures on a health bar"):format(shown)
        if shown ~= 5 then
            local seen = {}
            for _, w in ipairs(Formalize.Bindings.all or {}) do
                if w.def and w.def.fn then seen[#seen + 1] = tostring(w.name) .. (w.colorize and "+c" or "") .. (w.faulted and "!f" or "") .. (w.fill and ("#" .. #w.fill) or "") end
            end
            note("health colours: a health bar shows " .. shown .. " of the 5 colour pictures; colourised: " .. table.concat(seen, ", "))
        end
    end
end

-------------------------------------------------------------------- hidden until opened
-- A parent drawn outside the page starts hidden, opens (shown) when asked and closes again.
local offNote = "hidden until opened: no parent outside the page"
do
    local S = Formalize
    local off
    for _, layout in ipairs(S and S.layouts or {}) do
        for _, f in ipairs(layout.frames or {}) do
            if not off and f.FormalizeDef and f.FormalizeDef.offscreen and not f.FormalizeSkin and not f.FormalizeSettings then off = f end
        end
    end
    if off then
        local key = off.FormalizeKey
        local startHidden = not off.FormalizeOn
        S.SetOpened(key, true)
        local opened = off.FormalizeOn == true
        S.SetOpened(key, false)
        local closed = not off.FormalizeOn
        if not startHidden then note("hidden until opened: " .. tostring(key) .. " was shown before it was opened") end
        if not opened then note("hidden until opened: " .. tostring(key) .. " did not show when opened") end
        if not closed then note("hidden until opened: " .. tostring(key) .. " stayed shown after closing") end
        offNote = ("hidden until opened: %s starts hidden%s%s"):format(tostring(key), opened and ", opens" or "", closed and ", closes" or "")
    end
end

local cmds = { "", "designs", "conflicts", "list", "unlock", "lock", "reset", "debug", "debug", "taint", "bags", "bags", "retry", "retry nosuchid", "blizzard", "blizzard", "settings", "layouts" }
local handler = SlashCmdList.FORMALIZE
if not handler then note("no /formalize command") end
for _, c in ipairs(cmds) do
    if handler then
        local ok, e = pcall(handler, c)
        if not ok then note("/formalize " .. c .. ": " .. tostring(e)) end
    end
end

-------------------------------------------------------------------- a failing element
-- Breaks one bar's update on purpose: only it may switch off (with its ID), a Widget that
-- replaces Blizzard frames gives them back, and /formalize retry (queued in combat) fixes it.
local faultNote = "failing element: no bar to break"
local B = Formalize and Formalize.Bindings
local victim
for _, w in ipairs(B and B.all or {}) do
    if w.owner and w.owner.l and tostring(w.owner.l.kind):lower() == "bar" then victim = w break end
end
if victim then
    local good, o = victim.update, victim.owner
    victim.update = function() error("test fault (on purpose)", 0) end
    B.Update(victim)
    local fault
    for _, f in pairs(Formalize.faults or {}) do if f.err and f.err:find("test fault (on purpose)", 1, true) then fault = f end end
    local others = 0
    for _, w in ipairs(B.all) do if w ~= victim and not w.faulted and not w.disabled then others = others + 1 end end
    pcall(B.RefreshAll)   -- the rest keeps running
    if not fault then note("failing element: no fault was recorded")
    elseif not victim.faulted then note("failing element: it was not switched off")
    elseif fault.id ~= o.l.fzid then note("failing element: reported as [" .. tostring(fault.id) .. "], not its ID " .. tostring(o.l.fzid))
    else
        local replaced = #(Formalize.Render.ReplacesOf(o.p) or {}) > 0
        if replaced and not o.p.FormalizeFaulted then note("failing element: its Widget kept Blizzard's frames hidden") end
        victim.update = good
        inCombat = true
        handler("retry " .. fault.id)
        local waited = victim.faulted
        inCombat = false
        fire("PLAYER_REGEN_ENABLED")
        if not waited then note("failing element: retry ran in combat instead of waiting") end
        if victim.faulted or fault.off then note("failing element: retry did not turn it on again") end
        if o.p.FormalizeFaulted then note("failing element: the Widget stayed switched off after retry") end
        local rep = fault.report or ""
        if not rep:find("^%[3%] Error in [%w_%.:]+ .-at %d%d:%d%d, .-   %(3%-%w%w%w%w%w%w%w%w%)") then note("failing element: report head is not in the shared format: " .. rep:match("^[^\n]*")) end
        if not rep:find("\nLines: ", 1, true) or not rep:find("\nDesign element: [^\n]- > ") then note("failing element: report lacks Lines or Design element:\n" .. rep) end
        if not (FormalizeDB and FormalizeDB.reports and #FormalizeDB.reports > 0) then note("failing element: report was not saved in FormalizeDB") end
        if not rep:find("Error in B.Update", 1, true) then note("failing element: report names the wrong function: " .. rep:match("^[^\n]*")) end
        reportHead = rep:match("^[^\n]*")
        faultNote = ("failing element: [%s] switched off alone (%d others kept running)%s, retried after combat: works")
            :format(fault.id, others, replaced and ", Blizzard frames given back" or "")
    end
end

-------------------------------------------------------------------- /way
local pin
C_Map = { GetBestMapForUnit = function() return 1429 end, CanSetUserWaypointOnMap = function() return true end,
    SetUserWaypoint = function(p) pin = p end, ClearUserWaypoint = function() pin = nil end,
    GetMapInfo = function() return { name = "Elwynn Forest" } end }
UiMapPoint = { CreateFromCoordinates = function(m, x, y) return { m = m, x = x, y = y } end }
local wayNote = "/way: not registered"
if SlashCmdList.FORMALIZEWAY then
    SlashCmdList.FORMALIZEWAY("40.5 62.1 Goldshire")
    local a = pin and pin.m == 1429 and math.abs(pin.x - 0.405) < 1e-6 and math.abs(pin.y - 0.621) < 1e-6
    SlashCmdList.FORMALIZEWAY("#1453 40,5 62,1")
    local b = pin and pin.m == 1453 and math.abs(pin.x - 0.405) < 1e-6
    SlashCmdList.FORMALIZEWAY("clear")
    local c = pin == nil
    if a and b and c then wayNote = ("/way %s %s %s: pin placed, other map, comma decimals and clear work")
        :format(SLASH_FORMALIZEWAY1, SLASH_FORMALIZEWAY2, SLASH_FORMALIZEWAY3)
    else note("/way: pin " .. tostring(a) .. ", other map " .. tostring(b) .. ", clear " .. tostring(c)) end
end

local missingNote = "missing names: no Missing report"
for _, line in ipairs(chatLines) do
    if line:find("Missing in", 1, true) and line:find("{uf.player.bogus}", 1, true) then
        if line:find("github.com/XsFrozdY/Formalize", 1, true) and line:find("Design element: ", 1, true) then
            missingNote = "missing names: {uf.player.bogus} reported as Missing, with the element and the GitHub link"
        else note("missing names: report lacks the element or the link:\n" .. line) end
    end
end

-------------------------------------------------------------------- animation (Anim.lua)
local animNote = "animation: none in the design"
do
    local A = Formalize and Formalize.Anim
    if not A then note("animation: Anim.lua is not loaded")
    else
        -- the Designer's keyframe maths (Anim/Keyframes.cpp), checked against known values
        local lin, easeIn, hold = { 0, 0, 0, 1000, 100, 0 }, { 0, 0, 1, 1000, 100, 0 }, { 0, 0, 4, 1000, 100, 0 }
        local function near(a, b) return math.abs(a - b) < 1e-6 end
        local loop = { mode = "loop", start = 200, stop = 1200 }
        if not (near(A.Evaluate(lin, 500, 0), 50) and near(A.Evaluate(easeIn, 500, 0), 25) and near(A.Evaluate(hold, 500, 0), 0)
            and near(A.Evaluate(lin, -5, 7), 0) and near(A.Evaluate(lin, 5000, 7), 100) and near(A.Evaluate(nil, 5, 7), 7)
            and near(A.LocalTime(loop, 1700), 700) and near(A.LocalTime(loop, 100), 100) and near(A.LocalTime({ mode = "once" }, 1700), 1700)) then
            note("animation: keyframe maths differs from the Designer's")
        end
        -- an animated layer really moves: record where the player puts it at two moments
        local found, moved, faded
        for _, layout in ipairs(Formalize.layouts or {}) do
            for _, f in ipairs(layout.frames or {}) do
                for _, lf in pairs(f.FormalizeLayerFrames or {}) do
                    if type(lf) == "table" and lf.FormalizeAnim and not found then found = lf end
                end
            end
        end
        if found then
            local pts, alphas = {}, {}
            found.SetPoint = function(self, a, b, c, x, y) pts[#pts + 1] = (x or 0) .. "," .. (y or 0) end
            found.SetAlpha = function(self, a) alphas[#alphas + 1] = a end
            A.StepTo(0)
            A.StepTo(400)
            moved = pts[1] and pts[2] and pts[1] ~= pts[2]
            faded = alphas[1] and alphas[2] and alphas[1] ~= alphas[2]
            animNote = ("animation: %d playing; a layer moves (%s -> %s)%s"):format(A.Count(), tostring(pts[1]), tostring(pts[2]),
                faded and ", fades" or "")
            if not moved then note("animation: an animated layer did not move between 0 and 400 ms") end
        end
        -- an effect that plays in game (Pulse): the layer's size changes over time
        local pulsing
        for _, layout in ipairs(Formalize.layouts or {}) do
            for _, f in ipairs(layout.frames or {}) do
                for _, lf in pairs(f.FormalizeLayerFrames or {}) do
                    local e = type(lf) == "table" and lf.FormalizeAnim
                    if e and e.fx and not pulsing then
                        for _, fx in ipairs(e.fx) do if fx.kind == "pulse" then pulsing = lf end end
                    end
                end
            end
        end
        if pulsing then
            local scales = {}
            pulsing.SetScale = function(self, v) scales[#scales + 1] = v end
            A.StepTo(0)
            A.StepTo(250)
            if not (scales[1] and scales[2] and math.abs(scales[2] - scales[1]) > 0.01) then
                note("animation: a Pulse effect did not change its layer's size")
            else
                animNote = animNote .. ("; a Pulse effect plays (scale %.2f -> %.2f)"):format(scales[1], scales[2])
            end
        end
        -- an event-triggered timeline waits, ignores other spells and plays when its spell is cast
        local waitingAt = A.Waiting and A.Waiting() or 0
        if waitingAt > 0 then
            A.Fire("casting", "Frostbolt")
            local still = A.Waiting()
            A.Fire("casting", "Fireball")
            local after = A.Waiting()
            if not (still == waitingAt and after < waitingAt) then note(("animation: event trigger: %d waiting, %d after another spell, %d after its spell"):format(waitingAt, still, after))
            else animNote = animNote .. "; a timeline waits for its spell (Fireball) and plays when it is cast" end
        end
        -- a command-triggered timeline waits for /flz play <name>
        do
            local before = A.Waiting()
            SlashCmdList.FORMALIZE("play nothing")
            local still = A.Waiting()
            SlashCmdList.FORMALIZE("play WAVE")
            local after = A.Waiting()
            if before > 0 and still == before and after < before then animNote = animNote .. "; /flz play wave starts its timeline"
            elseif before > 0 then note(("animation: command trigger: %d waiting, %d after another name, %d after /flz play wave"):format(before, still, after)) end
        end
        -- an Unbound Flash tints the whole screen: its overlay's opacity changes over time
        local unbound
        for _, layout in ipairs(Formalize.layouts or {}) do
            for _, f in ipairs(layout.frames or {}) do
                for _, lf in pairs(f.FormalizeLayerFrames or {}) do
                    local e = type(lf) == "table" and lf.FormalizeAnim
                    for _, fx in ipairs(e and e.fx or {}) do if fx.unbound and not unbound then unbound = fx end end
                end
            end
        end
        if unbound then
            A.StepTo(0)
            local o, seen = unbound.overlay, {}
            if o then
                o.SetAlpha = function(self, v) seen[#seen + 1] = v end
                A.StepTo(0)
                A.StepTo(300)
            end
            if not (seen[1] and seen[2] and math.abs(seen[1] - seen[2]) > 0.01) then note("animation: an Unbound Flash did not tint the screen")
            else animNote = animNote .. ("; an Unbound Flash tints the screen (%.2f -> %.2f)"):format(seen[1], seen[2]) end
        end
    end
end

-------------------------------------------------------------------- profiling
local profNote = "profiling: no timing report"
do
    local clock = 0
    local realStop = debugprofilestop
    debugprofilestop = function() clock = clock + 1.5; return clock end   -- every update "takes" 1.5 ms
    local before = FormalizeDB and FormalizeDB.reports and #FormalizeDB.reports or 0
    handler("profile")
    pcall(Formalize.Bindings.RefreshAll)
    handler("profile")
    debugprofilestop = realStop
    local r = FormalizeDB and FormalizeDB.reports or {}
    for i = before + 1, #r do
        if r[i]:find("^%[3%] B%.Update at .-: 1%.5 ms   %(3%-%w%w%w%w%w%w%w%w%)") then
            profNote = "profiling: " .. r[i]:match("^[^\n]*"); break
        end
    end
    if profNote:find("no timing") then note("profiling: no timing report in the shared format") end
end

local customFault
for _, f in pairs(Formalize and Formalize.faults or {}) do
    if f.what and f.what:find("Broken Code", 1, true) then customFault = f end
end
if customFault then faultNote = faultNote .. "; broken custom code [" .. customFault.id .. "] switched off alone"
elseif Formalize and Formalize.layouts and #Formalize.layouts > 2 then faultNote = faultNote .. "; broken custom code: not reported" end

local designs = 0
if Formalize and Formalize.layouts then designs = #Formalize.layouts end
print = io.write
io.write(("%d files loaded, %d frames made, %d designs registered, /formalize %s, /fmlz %s, /flz %s\n"):format(
    files, #frames, designs, tostring(SLASH_FORMALIZE1), tostring(SLASH_FORMALIZE2), tostring(SLASH_FORMALIZE3)))
-- Which layer kinds the loaded designs use, so the report shows what was exercised.
local kinds, kindList = {}, {}
for _, layout in ipairs(Formalize and Formalize.layouts or {}) do
    for _, p in ipairs(layout.parents or {}) do
        for _, l in ipairs(p.layers or {}) do
            local k = l.kind or "picture"
            if not kinds[k] then kinds[k] = 0; kindList[#kindList + 1] = k end
            kinds[k] = kinds[k] + 1
        end
    end
end
table.sort(kindList)
local kindText = {}
for _, k in ipairs(kindList) do kindText[#kindText + 1] = k .. " " .. kinds[k] end
io.write("layer kinds: " .. table.concat(kindText, ", ") .. "\n")
io.write(fightNote:format(ranUpdates, ranEvents))
io.write(offNote .. "\n")
io.write(fxNote .. "\n")
io.write(hcNote .. "\n")
io.write(ovNote .. "\n")
io.write(pwNote .. "\n")
io.write(nNote .. "\n")
io.write(xNote .. "\n")
io.write(aNote .. "\n")
if soloNote then io.write(soloNote .. "\n") end
if frontNote then io.write(frontNote .. "\n") end
if clickNote then io.write(clickNote .. "\n") end
io.write(faultNote .. "\n")
io.write(wayNote .. "\n")
io.write(missingNote .. "\n")
io.write(profNote .. "\n")
io.write(animNote .. "\n")
if reportHead then io.write("report: " .. reportHead .. "\n") end
for _, line in ipairs(chatLines) do
    local plain = line:gsub("\124c%x%x%x%x%x%x%x%x", ""):gsub("\124r", "")
    if (plain:find("failed and was switched off", 1, true) or plain:find("Could not", 1, true) or plain:find("has a mistake", 1, true))
        and not plain:find("test fault", 1, true) then note("addon reported: " .. plain) end
end
for _, e in ipairs(errors) do io.write("ERROR " .. e .. "\n") end
io.write(#errors .. " errors\n")
os.exit(#errors == 0 and 0 or 1)
