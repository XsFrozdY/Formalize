-- Formalize: bar extras (checklist 1.8).
--   lowGlow    health bars: a flashing glow while health is at or below this percent
--              (set in the Designer; the player can change it: unitframes.lowglow).
--              With unitframes.lowsound on, a warning sound plays as health drops below it.
--   threatGlow threat bars: the same glow while a mob is on you (you have aggro); the player
--              can turn it off (threat.aggroglow).
--   tickSpark  resource bars: a spark that runs inside the bar to the next energy or mana
--              tick; after mana is spent it shows the 5-second rule first.
-- Render puts `fx` on a bar's widget; Bindings calls BarFx.Update after each bar update.
local S = Formalize
local F = {}
S.BarFx = F

local GLOW_COLOR = { 1, 0.18, 0.12 }
local TICK = 2          -- seconds between energy / mana ticks
local FIVE = 5          -- the five-second rule
local PULSE = 0.9       -- seconds per flash

local glowing = {}      -- frames whose glow is flashing
local running = {}      -- tick sparks that move
local driver = CreateFrame("Frame")
local NEAR = 0.5        -- seconds between a cast and the mana it took, at most
driver:Hide()

local function Now() return (GetTime and GetTime()) or 0 end

-- The glow has the bar's own shape (the exporter's picture fx.glow). A design without one has no glow.
local function Glow(f, fx)
    if f.FormalizeGlow then return f.FormalizeGlow end
    if not (fx and type(fx.glow) == "table") then return nil end
    local g = CreateFrame("Frame", nil, f)
    g:SetAllPoints(f)
    g:SetFrameLevel((f:GetFrameLevel() or 0) + 12)
    local t = S.Render.OwnShape(g, f, fx.layout or {}, fx.glow, fx.def)
    if not t then g:Hide() return nil end
    t:SetVertexColor(GLOW_COLOR[1], GLOW_COLOR[2], GLOW_COLOR[3])
    if t.SetBlendMode then t:SetBlendMode("ADD") end
    g.tex = t
    g:Hide()
    f.FormalizeGlow = g
    return g
end

local function SetGlow(f, on, why, fx)
    local g = Glow(f, fx)
    if not g then return end
    g.why = g.why or {}
    g.why[why] = on or nil
    local any = next(g.why) ~= nil
    if any and not glowing[f] then
        glowing[f] = Now()
        g:Show()
        driver:Show()
    elseif not any and glowing[f] then
        glowing[f] = nil
        g:Hide()
    end
end

F.SetGlow, F.driver = SetGlow, driver

local function Spark(f)
    if f.FormalizeTick then return f.FormalizeTick end
    local holder = CreateFrame("Frame", nil, f)
    holder:SetFrameLevel((f:GetFrameLevel() or 0) + 11)
    holder:SetSize(2, math.max(2, (f:GetHeight() or 10) - 2))
    local t = holder:CreateTexture(nil, "OVERLAY")
    t:SetAllPoints(holder)
    if not (t.SetSVG and S.Style and S.Style.Icon and S.Style.Icon(t, "spark")) then t:SetColorTexture(1, 1, 1, 0.85) end
    if t.SetBlendMode then t:SetBlendMode("ADD") end
    holder:Hide()
    f.FormalizeTick = holder
    return holder
end

function F.Setting(key, def)
    if S.Render and S.Render.Setting then return S.Render.Setting(key, def) end
    return def
end

-- The warning sound (only for the player's own health; at most once every 5 seconds).
local lastWarn = -100
function F.Warn(w)
    if w.unit and w.unit ~= "player" then return end
    if not F.Setting("unitframes.lowsound", false) then return end
    local t = Now()
    if t - lastWarn < 5 then return end
    lastWarn = t
    F.warned = (F.warned or 0) + 1
    local kit = SOUNDKIT and (SOUNDKIT.RAID_WARNING or SOUNDKIT.ALARM_CLOCK_WARNING_3)
    if PlaySound and kit then pcall(PlaySound, kit, "Master") end
end

-- The low-health percent: the player's choice if they made one, else the design's.
function F.LowAt(fx)
    if S.Render and S.Render.SettingChosen and S.Render.SettingChosen("unitframes.lowglow") then
        return tonumber(S.Render.Setting("unitframes.lowglow", 25)) or 0
    end
    return tonumber(fx.lowGlow) or 0
end

local function Number(v)
    if v == nil then return nil end
    if issecretvalue and issecretvalue(v) then return nil end
    return tonumber(v)
end

-- Seen up to `at` percent, gone above it.
local lowCurves = {}
function F.LowCurve(at)
    local c = lowCurves[at]
    if c == nil then
        c = false
        local ok, made = pcall(function() return C_CurveUtil.CreateCurve() end)
        if ok and made then
            local v = math.min(at / 100, 0.998)
            made:AddPoint(0, 1) made:AddPoint(v, 1) made:AddPoint(v + 0.001, 0) made:AddPoint(1, 0)
            c = made
        end
        lowCurves[at] = c
    end
    return c or nil
end

-- pct: the game's own percent function, for a value it keeps secret.
function F.Update(w, cur, max, pct)
    local fx = w.fx
    local f = w.frame
    if not fx or not f then return end
    local c, m = Number(cur), Number(max)
    if fx.lowGlow then
        local at = F.LowAt(fx)
        local low = at > 0 and c and m and m > 0 and c > 0 and c / m * 100 <= at
        local hidden = at > 0 and pct and not (c and m) and F.LowCurve(at)
        if hidden then
            -- (a secret health: the glow always pulses, and the game itself says whether it is seen)
            SetGlow(f, true, "low", fx)
            local g = f.FormalizeGlow
            if g then
                if g.why.threat then g.tex:SetAlpha(1) else pcall(function() g.tex:SetAlpha(pct(hidden)) end) end
            end
            low = w.unit == "player" and S.Anim and S.Anim.LowSensor and S.Anim.LowSensor() or false
        else
            SetGlow(f, low, "low", fx)
            if f.FormalizeGlow then f.FormalizeGlow.tex:SetAlpha(1) end
        end
        if low and not w.wasLow then F.Warn(w) end
        w.wasLow = low and true or nil
    end
    if fx.threatGlow and F.Setting("threat.aggroglow", true) == false then
        SetGlow(f, false, "threat", fx)
    elseif fx.threatGlow then
        local mob = w.unit ~= "player" and w.unit or S.ThreatMeter.Mob()
        local status = mob and S.Extras.Num((S.Extras.Call(UnitThreatSituation, "player", mob))) or 0
        SetGlow(f, status >= 3, "threat", fx)
    end
    if fx.tickSpark and c then
        local st = w.tickState or {}
        w.tickState = st
        local t = Now()
        if st.last and c < st.last then                                      -- mana spent: the 5-second rule
            st.fell = t
            if t - F.castAt <= NEAR then st.spent = t end
        end
        if st.last and c > st.last then st.tick = t end                      -- a tick came in
        st.last = c
        st.full = m and c >= m
        st.frame = f
        running[w] = st
        driver:Show()
    end
end

-- The spark's place (0-1) inside the bar at time t, or nil when it is hidden.
function F.TickFraction(st, t)
    if st.full then return nil end
    if st.spent and t - st.spent < FIVE then return (t - st.spent) / FIVE end
    -- ticks run from the last one that came in, or from the end of the 5-second rule if that's later
    local from = st.tick
    if st.spent and (not from or from < st.spent + FIVE) then from = st.spent + FIVE end
    from = from or st.start or t
    st.start = st.start or t
    return ((t - from) % TICK) / TICK
end

-- Only a cast of one's own that costs mana starts the 5-second rule; mana burned or drained by others does not. The cast
-- and the falling mana come in either order.
F.castAt = -100
function F.CastDone()
    local t = Now()
    F.castAt = t
    for _, st in pairs(running) do
        if st.fell and t - st.fell <= NEAR then st.spent = st.fell end
    end
end
driver:RegisterUnitEvent("UNIT_SPELLCAST_SUCCEEDED", "player")
driver:SetScript("OnEvent", F.CastDone)

driver:SetScript("OnUpdate", function()
    local t = Now()
    local busy = false
    local still = S.Motion and not S.Motion.Effects()
    local sp = S.Motion and S.Motion.Speed() or 1
    for f, since in pairs(glowing) do
        busy = true
        -- reduce motion / performance mode: a steady glow
        local a = still and 0.45 or (0.15 + 0.45 * (0.5 + 0.5 * math.sin((t - since) * sp / PULSE * 2 * math.pi)))
        f.FormalizeGlow:SetAlpha(a)
    end
    for w, st in pairs(running) do
        busy = true
        local f = st.frame
        local sp = Spark(f)
        local frac = F.TickFraction(st, t)
        if frac and f:IsVisible() then
            sp:ClearAllPoints()
            sp:SetPoint("CENTER", f, "LEFT", (f:GetWidth() or 0) * frac, 0)
            sp:Show()
        else
            sp:Hide()
        end
    end
    if not busy then driver:Hide() end
end)

-- Clears a bar's extras (its unit went away or the design was turned off).
function F.Clear(w)
    running[w] = nil
    local f = w.frame
    if not f then return end
    if f.FormalizeGlow then f.FormalizeGlow.why = {} glowing[f] = nil f.FormalizeGlow:Hide() end
    if f.FormalizeTick then f.FormalizeTick:Hide() end
end
