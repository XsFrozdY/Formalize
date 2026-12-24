-- Formalize: native swing timer and totem timers (checklist 4.22). A design shows them with its own
-- bars (sources swing.melee / swing.ranged, totem.time) or a Totem bar element (kind "totems");
-- without those, these small bars are shown instead.
--   swing.native   (bool, def true)  melee swing and Auto Shot / Shoot, while you attack
--   totem.native   (bool, def true)  one row per active totem with its time left
-- The melee swing comes from the combat log, which some clients refuse to addons: there only the
-- ranged bar runs. Nothing here is protected, so it works in combat.
local S = Formalize
local N = {}
S.NativeBars = N
local C = S.Config

if C then
    C.Define("swing.native", { kind = "bool", default = true, label = "Swing timer bar when the design has none", section = "general", combat = true })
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

function N.Update()
    local y = 0
    local function place(bar)
        bar:ClearAllPoints()
        bar:SetPoint("TOP", host, "TOP", 0, -y)
        y = y + 15
        bar:Show()
    end
    -- swing
    local sw = S.Bindings and S.Bindings.Swing
    local swingOn = On("swing.native") and sw and not N.DesignHas(SWING)
    local shown = {}
    if swingOn then
        local c, m = SwingOf(sw.melee, (Call(UnitAttackSpeed, "player")))
        if c then swingBars.melee:SetMinMaxValues(0, m); swingBars.melee:SetValue(c)
            swingBars.melee.time:SetText(("%.1f"):format(m - c)); place(swingBars.melee); shown.melee = true end
        c, m = SwingOf(sw.ranged, (Call(UnitRangedDamage, "player")))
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
        local have, name, start, dur = Call(GetTotemInfo, i)
        start, dur = Num(start), Num(dur)
        local left = (totemOn and have and start and dur and dur > 0) and (start + dur - Now()) or 0
        if left > 0 then
            bar:SetMinMaxValues(0, dur); bar:SetValue(left)
            if type(name) == "string" and not (S.Bindings.IsSecret and S.Bindings.IsSecret(name)) then bar.label:SetText(name) else bar.label:SetText("Totem " .. i) end
            bar.time:SetText(S.Extras and S.Extras.Clock and S.Extras.Clock(left) or tostring(math.floor(left)))
            place(bar)
            count = count + 1
        else
            bar:Hide()
        end
    end
    N.shown = { melee = shown.melee or false, ranged = shown.ranged or false, totems = count }
end

local acc = 0
host:SetScript("OnUpdate", function(_, dt)
    acc = acc + (dt or 0)
    if acc < 0.05 then return end
    acc = 0
    pcall(N.Update)
end)
