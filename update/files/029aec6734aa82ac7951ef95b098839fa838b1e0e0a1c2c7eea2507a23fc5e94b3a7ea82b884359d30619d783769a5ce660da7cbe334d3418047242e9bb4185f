-- Formalize: fade out of combat (checklist 4.24). Native: works without any design.
-- The parts the player picks (right-click menu "Fade when out of combat", kept in
-- FormalizeDB.fade[frame key]) fade to fade.alpha after fade.delay seconds out of combat, and
-- come back at once in combat, on mouse-over, while you have a target (when fade.target is on), or
-- while frames are unlocked for moving. Only the opacity changes (allowed in combat; nothing
-- secure is touched). Reduce motion: the change is instant instead of a fade.
--   fade.alpha  (0-1, def 0.2)   fade.delay (s, def 4)   fade.target (bool, def true)
local S = Formalize
local F = {}
S.Fade = F
local C = S.Config

if C then
    C.Define("fade.alpha", { kind = "number", default = 0.2, min = 0, max = 1, step = 0.05, label = "Faded parts: opacity when idle", section = "general", combat = true })
    C.Define("fade.delay", { kind = "number", default = 4, min = 0, max = 30, step = 1, label = "Faded parts: seconds before fading", section = "general", combat = true })
    C.Define("fade.target", { kind = "bool", default = true, label = "Faded parts: show while you have a target", section = "general", combat = true })
end

local function Get(k, d) if C then local v = C.Get(k); if v ~= nil then return v end end return d end
local function Now() return (GetTime and GetTime()) or 0 end

function F.IsChosen(key) return type(FormalizeDB) == "table" and type(FormalizeDB.fade) == "table" and FormalizeDB.fade[key] == true end
function F.Set(key, on)
    if not key then return end
    FormalizeDB.fade = FormalizeDB.fade or {}
    FormalizeDB.fade[key] = on and true or nil
    F.lastActive = Now()
    F.Update(0)
end
function F.Toggle(f) if f and f.FormalizeKey then F.Set(f.FormalizeKey, not F.IsChosen(f.FormalizeKey)) end end

-- Whether parts should be shown in full now (combat, a target, unlocked), not counting mouse-over.
function F.Active()
    if (InCombatLockdown and InCombatLockdown()) or (UnitAffectingCombat and UnitAffectingCombat("player")) then return true end
    if S.unlocked then return true end
    if Get("fade.target", true) and UnitExists and UnitExists("target") then return true end
    return false
end

local function MouseOver(f)
    if not f.IsMouseOver then return false end
    local ok, over = pcall(f.IsMouseOver, f)
    return ok and over == true
end

-- A part's opacity in full: what the player set for it, else the design's.
local function Full(f)
    return (S.Adjust and S.Adjust.Value(f, "alpha") or tonumber(f.FormalizeDef and f.FormalizeDef.alpha) or 1) * (S.UiTab and S.UiTab.Alpha(f) or 1)
end

F.lastActive = Now()
-- Moves every chosen part toward its target opacity. dt: seconds since the last step.
function F.Update(dt)
    local now = Now()
    local active = F.Active()
    if active then F.lastActive = now end
    local idle = now - (F.lastActive or now) >= (tonumber(Get("fade.delay", 4)) or 4)
    local low = tonumber(Get("fade.alpha", 0.2)) or 0.2
    local instant = S.Motion and S.Motion.Speed() == 0
    for _, f in ipairs(S.parents or {}) do
        local key = f.FormalizeKey
        local own = S.UiTab and S.UiTab.IdleAlpha(f)   -- the whole UI fades (its own tab)
        if key and (own or F.IsChosen(key)) then
            local full = Full(f)
            local want = ((idle and not MouseOver(f)) and (F.IsChosen(key) and math.min(low, own or 1) or own) or 1) * full
            local cur = f.FormalizeFadeAlpha or 1
            if instant or dt == 0 then cur = want
            else
                local step = (dt or 0.1) * 2.5   -- full fade in about 0.4 s
                if cur < want then cur = math.min(want, cur + step) elseif cur > want then cur = math.max(want, cur - step) end
            end
            if cur ~= f.FormalizeFadeAlpha then
                f.FormalizeFadeAlpha = cur
                f:SetAlpha(cur)
            end
        elseif f.FormalizeFadeAlpha then
            f.FormalizeFadeAlpha = nil
            f:SetAlpha(Full(f))
        end
    end
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED", "PLAYER_TARGET_CHANGED" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    if e == "PLAYER_REGEN_DISABLED" then F.lastActive = Now(); pcall(F.Update, 0) end   -- back at once in combat
end)
local acc = 0
ev:SetScript("OnUpdate", function(_, dt)
    acc = acc + (dt or 0)
    if acc < 0.05 then return end
    local step = acc
    acc = 0
    if type(FormalizeDB) ~= "table" then return end
    local on = (type(FormalizeDB.fade) == "table" and next(FormalizeDB.fade) ~= nil) or (S.UiTab and S.UiTab.AnyFades()) or false
    if on or F.running then pcall(F.Update, step) end   -- (once more after the last one stops: back to full)
    F.running = on
end)
