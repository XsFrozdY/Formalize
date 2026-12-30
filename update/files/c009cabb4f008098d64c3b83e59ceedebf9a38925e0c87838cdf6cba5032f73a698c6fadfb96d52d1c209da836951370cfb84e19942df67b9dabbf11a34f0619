-- Formalize: native swing timer, totem timers and a druid's mana (checklist 4.22). A design shows them with its own
-- bars (sources swing.melee / swing.ranged, totem.time, power.mana) or a Totem bar element (kind "totems");
-- without those, these small bars are shown instead.
--   swing.native   (bool, def true)  melee swing and Auto Shot / Shoot, while you attack
--   totem.native   (bool, def true)  one row per active totem with its time left
--   mana.native    (bool, def true)  a druid's mana while a form runs on rage or energy
-- The swings come from the game's own swing event, or the combat log on clients without one. Nothing here is protected, so it works in combat.
local S = Formalize
local N = {}
S.NativeBars = N
local C = S.Config

if C then
    C.Define("swing.native", { kind = "bool", default = true, label = "Swing timer bar when the design has none", section = "general", combat = true })
    C.Define("mana.native", { kind = "bool", default = true, label = "Mana bar in bear and cat form when the design has none", section = "general", combat = true })
    C.Define("totem.native", { kind = "bool", default = true, label = "Totem timers when the design has none", section = "general", combat = true })
end

local function Now() return (GetTime and GetTime()) or 0 end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e = pcall(fn, ...)
    if ok then return a, b, c, d, e end
end
local function Num(v)
    if S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) then return nil end
    return tonumber(v)
end
local function On(key) return not (C and C.Get(key) == false) end

-- Does the design in use show this already? (a bar bound to one of the sources, or an element kind)
function N.DesignHas(sources, kind)
    local B = S.Bindings
    for _, w in ipairs(B and B.all or {}) do
        if w.source and sources[w.source] and not (w.frame and w.frame.FormalizeDisabled)
            and (not w.layout or not S.IsActive or S.IsActive(w.layout)) then
            return true
        end
    end
    if kind then
        for _, e in ipairs(S.Extras and S.Extras.built or {}) do
            if e.kind == kind and not e.preview and (not e.layout or not S.IsActive or S.IsActive(e.layout)) then return true end
        end
    end
    return false
end

-- One thin bar with its label to the left and the time to the right of it.
local function MakeBar(parent, r, g, b)
    local f = CreateFrame("StatusBar", nil, parent)
    f:SetSize(180, 12)
    if f.SetStatusBarTexture then f:SetStatusBarTexture("Interface\\Buttons\\WHITE8X8") end
    if f.SetStatusBarColor then f:SetStatusBarColor(r, g, b, 1) end
    f:SetMinMaxValues(0, 1)
    f.bg = f:CreateTexture(nil, "BACKGROUND")
    f.bg:SetAllPoints(f)
    f.bg:SetColorTexture(0.05, 0.06, 0.09, 0.75)
    f.label = f:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    f.label:SetPoint("RIGHT", f, "LEFT", -4, 0)
    f.time = f:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    f.time:SetPoint("LEFT", f, "RIGHT", 4, 0)
    f:Hide()
    return f
end

local host = CreateFrame("Frame", nil, UIParent)
host:SetSize(180, 120)
host:SetPoint("TOP", UIParent, "CENTER", 0, -150)
host:SetFrameStrata("MEDIUM")
local swingBars = { melee = MakeBar(host, 0.85, 0.85, 0.85), ranged = MakeBar(host, 0.4, 0.8, 1) }
swingBars.melee.label:SetText("Swing")
swingBars.ranged.label:SetText("Shot")
local manaBar = MakeBar(host, 0.25, 0.45, 1)
manaBar.label:SetText(type(MANA) == "string" and MANA or "Mana")
N.manaBar = manaBar
local totemBars = {}
for i = 1, 4 do totemBars[i] = MakeBar(host, 0.35, 0.75, 1) end
N.swingBars, N.totemBars = swingBars, totemBars

-- cur, max of a swing (0 when it isn't running)
local function SwingOf(last, speed)
    speed = Num(speed)
    if not speed or speed <= 0 or not last or last <= 0 then return nil end
    local t = Now() - last
    if t > speed + 0.5 then return nil end   -- you stopped attacking
    return math.min(t, speed), speed
end

local SWING = { ["swing.melee"] = true, ["swing.ranged"] = true }
local TOTEM = { ["totem.time"] = true }
local MANABAR = { ["power.mana"] = true }

-- A totem whose times the game keeps secret: the game runs the bar itself.
local function RunClock(bar, clock)
    local t = bar.clock
    if not clock then if t then t:Hide() end return end
    if not t then
        t = CreateFrame("StatusBar", nil, bar)
        t:SetAllPoints(bar)
        t:SetStatusBarTexture("Interface\\Buttons\\WHITE8X8")
        t:SetStatusBarColor(0.35, 0.75, 1, 1)
        bar.clock = t
    end
    local E = type(Enum) == "table" and Enum or {}
    if t.SetTimerDuration then
        pcall(t.SetTimerDuration, t, clock, E.StatusBarInterpolation and E.StatusBarInterpolation.Immediate,
            E.StatusBarTimerDirection and E.StatusBarTimerDirection.RemainingTime)
    end
    t:Show()
end

function N.Update()
    local y = 0
    local function place(bar)
        bar:ClearAllPoints()
        bar:SetPoint("TOP", host, "TOP", 0, -y)
        y = y + 15
        bar:Show()
    end
    local shown = {}
    -- mana
    local B = S.Bindings
    if On("mana.native") and B.ManaAside() and not N.DesignHas(MANABAR) then
        local c, m = B.BAR_GLOBAL["power.mana"].fn()
        manaBar:SetMinMaxValues(0, m)
        manaBar:SetValue(c)
        manaBar.time:SetText(B.Short(c))
        place(manaBar)
        shown.mana = true
    else
        manaBar:Hide()
    end
    -- swing
    local sw = S.Bindings and S.Bindings.Swing
    local swingOn = On("swing.native") and sw and not N.DesignHas(SWING)
    if swingOn then
        local c, m = SwingOf(sw.melee, sw.meleeSpeed or (Call(UnitAttackSpeed, "player")))
        if c then swingBars.melee:SetMinMaxValues(0, m); swingBars.melee:SetValue(c)
            swingBars.melee.time:SetText(("%.1f"):format(m - c)); place(swingBars.melee); shown.melee = true end
        c, m = SwingOf(sw.ranged, sw.rangedSpeed or (Call(UnitRangedDamage, "player")))
        if c then swingBars.ranged:SetMinMaxValues(0, m); swingBars.ranged:SetValue(c)
            swingBars.ranged.time:SetText(("%.1f"):format(m - c)); place(swingBars.ranged); shown.ranged = true end
    end
    if not shown.melee then swingBars.melee:Hide() end
    if not shown.ranged then swingBars.ranged:Hide() end
    -- totems
    local totemOn = On("totem.native") and not N.DesignHas(TOTEM, "totems")
    local count = 0
    for i = 1, 4 do
        local bar = totemBars[i]
        local left, dur, name, _, have, clock
        if totemOn then left, dur, name, _, have, clock = B.Totem(i) end
        RunClock(bar, clock)
        B.ClockText(bar.time, clock)
        if clock then
            bar:SetMinMaxValues(0, 1); bar:SetValue(0)
            bar.label:SetText(name)
            place(bar)
            if bar.SetAlphaFromBoolean then bar:SetAlphaFromBoolean(have, 1, 0) end
            count = count + 1
        elseif left then
            bar:SetAlpha(1)
            bar:SetMinMaxValues(0, dur); bar:SetValue(left)
            if type(name) == "string" and not (S.Bindings.IsSecret and S.Bindings.IsSecret(name)) then bar.label:SetText(name) else bar.label:SetText("Totem " .. i) end
            bar.time:SetText(S.Extras and S.Extras.Clock and S.Extras.Clock(left) or tostring(math.floor(left)))
            place(bar)
            count = count + 1
        else
            bar:Hide()
        end
    end
    N.shown = { mana = shown.mana or false, melee = shown.melee or false, ranged = shown.ranged or false, totems = count }
end

local acc = 0
host:SetScript("OnUpdate", function(_, dt)
    acc = acc + (dt or 0)
    if acc < 0.05 then return end
    acc = 0
    pcall(N.Update)
end)
