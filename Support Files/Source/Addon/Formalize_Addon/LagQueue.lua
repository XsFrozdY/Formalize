-- Formalize: a key press in the red lag zone sends the next cast (checklist 4.3, U1 6.2).
-- Needs: a Cast bar Component with Lag Bar on. It can't be fully automatic: the game only lets a
-- key press queue the next spell. The game's spell queue takes a press made within its window
-- before the cast ends, so the window (CVar SpellQueueWindow) is kept at your latency plus a
-- small margin: exactly the red lag zone the cast bar draws. Then pressing the next spell while
-- the bar is in the red sends it on time. Set out of combat only; your own value comes back when
-- the setting is turned off. Setting castbar.lagqueue (on).
local S = Formalize
local Q = {}
S.LagQueue = Q
local C = S.Config

if C then
    C.Define("castbar.lagqueue", { kind = "bool", default = true, label = "A key press in the red lag zone sends the next cast", section = "castbar" })
end
Q.MARGIN, Q.MIN, Q.MAX = 40, 100, 400
local CVAR = "SpellQueueWindow"

local function Call(fn, ...) if type(fn) == "function" then local ok, a, b, c, d = pcall(fn, ...) if ok then return a, b, c, d end end end
local function Combat() return InCombatLockdown and InCombatLockdown() end
local function DB()
    FormalizeDB = FormalizeDB or {}
    FormalizeDB.lagqueue = FormalizeDB.lagqueue or {}
    return FormalizeDB.lagqueue
end

-- the window for the current latency (ms)
function Q.Window()
    local _, _, home, world = Call(GetNetStats)
    local ms = tonumber(world) or 0
    if ms <= 0 then ms = tonumber(home) or 0 end
    if ms <= 0 then return nil end
    return math.max(Q.MIN, math.min(Q.MAX, math.floor(ms + Q.MARGIN + 0.5)))
end

function Q.Apply()
    if Combat() or not (GetCVar and SetCVar) then return false end
    local db = DB()
    local on = not C or C.Get("castbar.lagqueue") ~= false
    if on then
        local want = Q.Window()
        if not want then return false end
        if db.original == nil then db.original = tonumber(Call(GetCVar, CVAR)) or 400 end
        if tonumber(Call(GetCVar, CVAR)) ~= want then Call(SetCVar, CVAR, tostring(want)) end
        db.set = want
        return true
    elseif db.original ~= nil then
        -- give back the player's own value (only if it is still the one we set)
        if tonumber(Call(GetCVar, CVAR)) == db.set then Call(SetCVar, CVAR, tostring(db.original)) end
        db.original, db.set = nil, nil
    end
    return false
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "PLAYER_REGEN_ENABLED" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function() pcall(Q.Apply) end)
-- latency drifts: look again every 30 s (out of combat)
local acc = 0
ev:SetScript("OnUpdate", function(_, dt)
    acc = acc + dt
    if acc < 30 then return end
    acc = 0
    pcall(Q.Apply)
end)
if C and C.OnChange then C.OnChange("castbar.lagqueue", function() pcall(Q.Apply) end) end
