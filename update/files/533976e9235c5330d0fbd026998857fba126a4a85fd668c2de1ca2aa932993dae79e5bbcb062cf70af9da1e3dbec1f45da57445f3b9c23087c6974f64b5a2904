-- Formalize: the native combat / rested / PvP indicator (checklist 4.3, U1 5.9). A design shows it
-- with a Status indicator Component (ExtrasInfo.lua, kind "status"). When a design replaces the
-- game's player frame (and with it the game's own combat and rest icons) but has no status
-- Component, this small badge is shown instead, beside the design's player frame: "Combat" (red),
-- "Rested" (blue) or "PvP" (orange), hidden when none applies.
--   status.native  (bool, def true)
local S = Formalize
local N = {}
S.NativeStatus = N
local C = S.Config

if C then
    C.Define("status.native", { kind = "bool", default = true, label = "Show a combat / rested / PvP badge when the design has none",
        section = "general", combat = true })
end

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a = pcall(fn, ...)
    if ok and not (issecretvalue and issecretvalue(a)) then return a end
end

-- What applies now: text and colour, or nil.
function N.State()
    if Call(UnitAffectingCombat, "player") then return "Combat", 1, 0.25, 0.2 end
    if Call(IsResting) then return "Rested", 0.35, 0.6, 1 end
    if Call(UnitIsPVP, "player") then return "PvP", 1, 0.55, 0.15 end
    return nil
end

-- Does the design in use show its own status Component?
function N.DesignHasOne()
    local X = S.Extras
    for _, e in ipairs(X and X.built or {}) do
        if e.kind == "status" and not e.preview and not (e.lf and e.lf.FormalizeDisabled)
            and (not e.layout or not S.IsActive or S.IsActive(e.layout)) then
            return true
        end
    end
    return false
end

-- Is the game's player frame (with its own icons) hidden by a design?
function N.PlayerFrameReplaced()
    local h = S.Render and S.Render.hidden
    return type(h) == "table" and h.PlayerFrame ~= nil
end

function N.Wanted()
    if C and C.Get("status.native") == false then return false end
    return N.PlayerFrameReplaced() and not N.DesignHasOne()
end

-- The design's player frame (to sit beside), or nil.
local function PlayerFrameOfDesign()
    for _, l in ipairs(S.layouts or {}) do
        if not S.IsActive or S.IsActive(l) then
            for _, f in ipairs(l.frames or {}) do
                local t = f.FormalizeDef and tostring(f.FormalizeDef.type or ""):lower()
                if t == "player unit frame" and f.FormalizeOn ~= false then return f end
            end
        end
    end
end

local badge
local function Badge()
    if badge then return badge end
    badge = CreateFrame("Frame", nil, UIParent)
    badge:SetSize(64, 18)
    badge:SetFrameStrata("MEDIUM")
    badge.bg = badge:CreateTexture(nil, "BACKGROUND")
    badge.bg:SetAllPoints(badge)
    badge.bg:SetColorTexture(0.05, 0.06, 0.09, 0.8)
    badge.text = badge:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    badge.text:SetPoint("CENTER", badge, "CENTER", 0, 0)
    badge:Hide()
    return badge
end

function N.Update()
    local b = Badge()
    if not N.Wanted() then b:Hide(); N.shown = nil; return end
    local what, r, g, bl = N.State()
    if not what then b:Hide(); N.shown = nil; return end
    -- (placing it moves nothing of Blizzard's: it is Formalize's own frame)
    if not InCombatLockdown() or not b:IsShown() then
        b:ClearAllPoints()
        local pf = PlayerFrameOfDesign()
        if pf then b:SetPoint("BOTTOMLEFT", pf, "TOPLEFT", 0, 4)
        else b:SetPoint("TOPLEFT", UIParent, "TOPLEFT", 20, -20) end
    end
    if S.Style and S.Style.Active and S.Style.Apply then
        local kit = S.Style.Active()
        if kit then pcall(S.Style.Apply, b, "tooltip", kit, { scope = "own" }) end
    end
    b.text:SetText(what)
    b.text:SetTextColor(r, g, bl)
    b:Show()
    N.shown = what
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED", "PLAYER_UPDATE_RESTING", "UNIT_FACTION",
                     "PLAYER_FLAGS_CHANGED", "PLAYER_ENTERING_WORLD", "PLAYER_LOGIN" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", function(_, event, unit)
    if event == "UNIT_FACTION" and unit ~= "player" then return end
    pcall(N.Update)
end)
if hooksecurefunc and type(S.ApplyActive) == "function" then
    hooksecurefunc(S, "ApplyActive", function() pcall(N.Update) end)
end
if C and C.OnChange then C.OnChange("status.native", function() pcall(N.Update) end) end
