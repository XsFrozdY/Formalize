-- Formalize: Widgets that only matter sometimes (a flight or crafting bar, the swing timer, totems, diminishing
-- returns, combo points, cooldowns) are shown while they have something to show: showWhen = "content". Which
-- Widgets these are is the design's say (the Designer's "Shown" setting) or the player's (the frame's menu).
local S = Formalize
local I = {}
S.Idle = I

local B = S.Bindings
-- bars whose empty value means "nothing is going on"
local BARS = { ["travel.flight"] = true, ["craft.progress"] = true, ["totem.time"] = true, ["swing.melee"] = "swing", ["swing.ranged"] = "swing",
    ["power.mana"] = "mana" }

local function BarBusy(source)
    local how, def = BARS[source], B and B.BAR_GLOBAL and B.BAR_GLOBAL[source]
    if not how or not def then return nil end
    if how == "mana" then return B.ManaAside() end                    -- (otherwise the power bar shows it)
    local ok, cur, max = pcall(def.fn)
    if not ok then return true end                                   -- (better there than gone by mistake)
    if B.IsSecret and (B.IsSecret(cur) or B.IsSecret(max)) then return true end
    cur, max = tonumber(cur) or 0, tonumber(max) or 1
    if how == "swing" and cur >= max then return false end           -- the weapon has been ready for a while
    return cur > 0
end

-- true / false, or nil when the layer says nothing about it (a plate, a text, an icon)
local function LayerBusy(lf, l)
    local kind = type(l.kind) == "string" and l.kind:lower() or ""
    if kind == "bar" then return BarBusy(l.source) end
    local e = lf and lf.FormalizeExtra
    local spec = e and S.Extras and S.Extras.kinds and S.Extras.kinds[e.kind]
    if spec and spec.busy then
        local ok, v = pcall(spec.busy, e)
        return not ok or v == true
    end
    local cd = lf and lf.FormalizeCooldowns
    if cd then return (S.Cooldowns and S.Cooldowns.entries and #S.Cooldowns.entries or cd.shown or 0) > 0 end
end

-- Has this frame something to show? One that can't tell is always shown.
function I.Busy(f)
    local p = f.FormalizeDef
    if type(p) ~= "table" then return true end
    local knows = false
    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
        local lf
        for _, o in ipairs(f.FormalizeLayerFrames or {}) do if o.FormalizeLayerDef == l then lf = o break end end
        local v = LayerBusy(lf, l)
        if v then return true elseif v == false then knows = true end
    end
    return not knows
end

local driver = CreateFrame("Frame")
local since = 0
driver:SetScript("OnUpdate", function(_, dt)
    since = since + dt
    if since < 0.15 then return end
    since = 0
    for _, f in ipairs(S.Render.conditional) do
        if f.FormalizeOn and S.Render.ShowWhenOf(f.FormalizeDef) == "content" then S.Render.ApplyShowWhen(f) end
    end
end)
