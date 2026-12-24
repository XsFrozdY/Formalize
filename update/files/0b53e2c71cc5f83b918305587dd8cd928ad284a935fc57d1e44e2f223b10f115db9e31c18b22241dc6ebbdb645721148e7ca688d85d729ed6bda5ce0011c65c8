-- Formalize: party and raid frames grey out of line of sight, red out of range (checklist 4.3, U1 5.2).
-- Needs: a Party or Raid Frames Widget (its cells). Each group cell gets a wash of colour:
--   red   the member is out of range (UnitInRange; out of combat also the 28-yard check)
--   grey  the member is out of sight: a spell cast at them just failed with "not in line of
--         sight" (the game has no line-of-sight query, so the last failure counts for 3 seconds),
--         or they are too far away to be drawn (UnitIsVisible)
-- The washes are our own textures, made out of combat; in combat only their colour and alpha
-- change (both allowed), so nothing secure is touched. Secret values are skipped.
local S = Formalize
local G = {}
S.GroupRange = G
local C = S.Config

if C then
    C.Define("group.range", { kind = "bool", default = true, label = "Party / raid: red when out of range", section = "raid", combat = true })
    C.Define("group.los", { kind = "bool", default = true, label = "Party / raid: grey when out of line of sight", section = "raid", combat = true })
end
local function On(k) return not C or C.Get(k) ~= false end
local function Call(fn, ...) if type(fn) == "function" then local ok, a, b = pcall(fn, ...) if ok then return a, b end end end
local function Secret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end

G.RED = { 0.85, 0.1, 0.1, 0.38 }
G.GREY = { 0.12, 0.12, 0.12, 0.6 }
G.LOS_TIME = 3
G.losUntil = {}        -- unit name -> time the line-of-sight mark ends
G.washes = setmetatable({}, { __mode = "k" })   -- cell -> texture

-- every group cell on screen
function G.Cells()
    local list = {}
    for _, layout in ipairs(S.layouts or {}) do
        for _, f in ipairs(layout.frames or {}) do
            local u = f.FormalizeUnit
            if f.FormalizeCell and type(u) == "string" and (u:match("^party%d") or u:match("^raid%d") or u == "player") then
                list[#list + 1] = f
            end
        end
    end
    for _, f in ipairs(S.NativeGroup and S.NativeGroup.cells or {}) do
        if f.FormalizeUnit then list[#list + 1] = f end
    end
    return list
end

-- "range", "los" or nil for a unit
function G.State(unit)
    if not Call(UnitExists, unit) or unit == "player" then return nil end
    if Call(UnitIsDeadOrGhost, unit) == true and not Call(UnitIsConnected, unit) then return nil end
    if On("group.los") then
        local name = Call(UnitName, unit)
        local now = (GetTime and GetTime()) or 0
        if name and not Secret(name) and G.losUntil[name] and G.losUntil[name] > now then return "los" end
        local vis = Call(UnitIsVisible, unit)
        if vis == false then return "los" end
    end
    if On("group.range") then
        local inRange, checked = Call(UnitInRange, unit)
        if not Secret(inRange) and not Secret(checked) then
            if checked and inRange == false then return "range" end
            if checked == nil and inRange == false then return "range" end
        end
        if not checked and not (InCombatLockdown and InCombatLockdown()) and CheckInteractDistance then
            local near = Call(CheckInteractDistance, unit, 4)
            if near == false then return "range" end
        end
    end
    return nil
end

local function Wash(cell)
    local t = G.washes[cell]
    if t or (InCombatLockdown and InCombatLockdown()) then return t end
    t = cell:CreateTexture(nil, "OVERLAY", nil, 7)
    t:SetAllPoints(cell)
    t:SetColorTexture(1, 1, 1, 1)
    t:SetAlpha(0)
    G.washes[cell] = t
    return t
end

function G.Update()
    local n = 0
    for _, cell in ipairs(G.Cells()) do
        local t = Wash(cell)
        if t then
            local st = G.State(cell.FormalizeUnit)
            local c = st == "los" and G.GREY or st == "range" and G.RED or nil
            if c then t:SetVertexColor(c[1], c[2], c[3]); t:SetAlpha(c[4]); n = n + 1 else t:SetAlpha(0) end
            cell.FormalizeRangeState = st
        end
    end
    return n
end

-- the line-of-sight failure of a spell cast at a group member
local lastTarget
local LOS_TEXT = rawget(_G, "SPELL_FAILED_LINE_OF_SIGHT") or "Target not in line of sight"
function G.OnSent(target) if type(target) == "string" and target ~= "" and not Secret(target) then lastTarget = target end end
function G.OnError(msg)
    if type(msg) ~= "string" or Secret(msg) or not lastTarget then return end
    if msg == LOS_TEXT or msg:find("line of sight", 1, true) then
        G.losUntil[lastTarget:gsub("%-.*$", "")] = ((GetTime and GetTime()) or 0) + G.LOS_TIME
        G.losUntil[lastTarget] = G.losUntil[lastTarget:gsub("%-.*$", "")]
    end
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "GROUP_ROSTER_UPDATE", "PLAYER_REGEN_ENABLED", "UNIT_SPELLCAST_SENT", "UI_ERROR_MESSAGE", "UNIT_SPELLCAST_FAILED" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", function(_, e, a1, a2, a3, a4)
    if e == "UNIT_SPELLCAST_SENT" then
        if a1 == "player" then G.OnSent(type(a2) == "string" and a2 or nil) end
    elseif e == "UI_ERROR_MESSAGE" then
        G.OnError(type(a2) == "string" and a2 or a1)
    elseif e ~= "UNIT_SPELLCAST_FAILED" then
        pcall(G.Update)
    end
end)
local acc = 0
ev:SetScript("OnUpdate", function(_, dt)
    acc = acc + dt
    local gap = S.Motion and S.Motion.Intervals and select(2, S.Motion.Intervals()) or 0.25
    if acc < math.max(0.2, tonumber(gap) or 0.25) then return end
    acc = 0
    pcall(G.Update)
end)
if C and C.OnChange then
    C.OnChange("group.range", function() pcall(G.Update) end)
    C.OnChange("group.los", function() pcall(G.Update) end)
end
