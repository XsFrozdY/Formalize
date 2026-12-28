-- Formalize: the colours of health and power bars. See Render.lua.
local S = Formalize
local R = S.Render
local MakeVector, ParseColor = R.MakeVector, R.ParseColor

---------------------------------------------------------------------------
-- Bar colours (0.6.0): `colorMode` on bars, "auto" (the default for uf.<unit>.power and
-- uf.<unit>.health) or "static". Power bars take the colour of the unit's power type (the
-- PowerBarColor names: mana, rage, energy, focus, runic, lunar, ...); health bars run
-- green -> lime -> yellow -> orange -> red at 100/75/50/25/0 % (two colours cross-faded at a time).
-- The exporter writes each colour as a recoloured copy of the fill picture: `variants` =
-- { mana = "parts/hp_mana.svg", ..., green =, lime =, yellow =, orange =, red = }; sliced bars also
-- `slices.variants[name]` = a pattern with %d like `slices.file`. A colour-only fill (no picture)
-- is tinted instead. colorMode "static", or the settings unitframes.powercolor /
-- unitframes.healthgradient off: the designed picture.
-- Secret values: health uses alpha curves (C_CurveUtil) when the client has them, otherwise the
-- last colour stays; a secret power type keeps the last colour too.
---------------------------------------------------------------------------
local POWER_TOKENS = { [0] = "MANA", [1] = "RAGE", [2] = "FOCUS", [3] = "ENERGY", [4] = "COMBO_POINTS", [5] = "RUNES",
    [6] = "RUNIC_POWER", [7] = "SOUL_SHARDS", [8] = "LUNAR_POWER", [9] = "HOLY_POWER", [11] = "MAELSTROM", [12] = "CHI",
    [13] = "INSANITY", [16] = "ARCANE_CHARGES", [17] = "FURY", [18] = "PAIN" }
-- (for clients without PowerBarColor)
local POWER_RGB = { MANA = { 0, 0, 1 }, RAGE = { 1, 0, 0 }, FOCUS = { 1, 0.5, 0.25 }, ENERGY = { 1, 1, 0 },
    RUNIC_POWER = { 0, 0.82, 1 }, LUNAR_POWER = { 0.3, 0.52, 0.9 }, MAELSTROM = { 0, 0.5, 1 },
    INSANITY = { 0.4, 0, 0.8 }, FURY = { 0.788, 0.259, 0.992 }, PAIN = { 1, 0.612, 0 } }
local HEALTH_RGB = { green = { 0.25, 0.75, 0.25 }, lime = { 0.62, 0.85, 0.23 }, yellow = { 0.9, 0.78, 0.1 },
    orange = { 0.9, 0.54, 0.12 }, red = { 0.85, 0.23, 0.17 } }
-- the colour stops (health left 0-1), lowest first; each colour fades in over the one below it
-- between its stop and the one before. Draw layers inside the fill's clip frame: red lowest.
local HEALTH_STOPS = { { "red", 0, "BACKGROUND", 1 }, { "orange", 0.25, "BORDER", 1 }, { "yellow", 0.5, "ARTWORK", 1 },
    { "lime", 0.75, "ARTWORK", 2 }, { "green", 1, "ARTWORK", 3 } }
-- the opacity of each colour at health fraction f. `stops`: the colours a bar has (designs
-- exported before lime and orange have green, yellow and red only); default all five.
local function HealthAlphas(f, stops)
    stops = stops or HEALTH_STOPS
    local out = { [stops[1][1]] = 1 }
    for i = 2, #stops do
        local lo, hi = stops[i - 1][2], stops[i][2]
        local a = (f - lo) / (hi - lo)
        out[stops[i][1]] = a < 0 and 0 or (a > 1 and 1 or a)
    end
    return out
end
-- the blended colour at health fraction f (for colour-only fills)
local function HealthRGB(f)
    for i = 2, #HEALTH_STOPS do
        local lo, hi = HEALTH_STOPS[i - 1], HEALTH_STOPS[i]
        if f <= hi[2] or i == #HEALTH_STOPS then
            local t = (f - lo[2]) / (hi[2] - lo[2])
            if t < 0 then t = 0 elseif t > 1 then t = 1 end
            local a, b = HEALTH_RGB[lo[1]], HEALTH_RGB[hi[1]]
            return a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t, a[3] + (b[3] - a[3]) * t
        end
    end
end
R.HealthRGB, R.HealthAlphas = HealthRGB, HealthAlphas
R.HEALTH_RGB = HEALTH_RGB   -- (Palette.lua changes it in place for colour-blind palettes)

local function Clamp01(v)
    if v < 0 then return 0 elseif v > 1 then return 1 end
    return v
end

-- "RUNIC_POWER" -> the variant names tried: runic, runic_power, runicpower
local function PowerKeys(token)
    local t = token:lower()
    return { (t:gsub("_power$", "")), t, (t:gsub("_", "")) }
end
R.PowerKeys = PowerKeys

-- The power type of a unit as a PowerBarColor key ("MANA", "RAGE", ...), nil if unknown or secret.
function R.PowerToken(unit)
    if not UnitPowerType or type(unit) ~= "string" then return nil end
    local ok, ptype, token = pcall(UnitPowerType, unit)
    if not ok then return nil end
    local IsSecret = S.Bindings.IsSecret
    if IsSecret(ptype) or IsSecret(token) then return nil end
    if type(token) == "string" and token ~= "" then return token end
    return POWER_TOKENS[tonumber(ptype) or -1]
end

function R.PowerRGB(token)
    local c = type(PowerBarColor) == "table" and PowerBarColor[token] or nil
    if type(c) == "table" and tonumber(c.r) then return c.r, c.g, c.b end
    c = POWER_RGB[token]
    if c then return c[1], c[2], c[3] end
    return nil
end

-- Alpha curves of the health colours (input 0..1 = health left), one per colour above red,
-- and a colour curve through all five (for secret values: the game evaluates them).
local healthCurvesBy = {}
function R.ResetHealthCurves() for k in pairs(healthCurvesBy) do healthCurvesBy[k] = nil end end
local function HealthCurves(stops)
    stops = stops or HEALTH_STOPS
    local key = {}
    for _, st in ipairs(stops) do key[#key + 1] = st[1] end
    key = table.concat(key, ",")
    local healthCurves = healthCurvesBy[key]
    if healthCurves == nil then
        healthCurves = false
        if C_CurveUtil and C_CurveUtil.CreateCurve then
            local curves = {}
            local ok = pcall(function()
                for i = 2, #stops do
                    local c = C_CurveUtil.CreateCurve()
                    if stops[i - 1][2] > 0 then c:AddPoint(0, 0) end
                    c:AddPoint(stops[i - 1][2], 0); c:AddPoint(stops[i][2], 1)
                    if stops[i][2] < 1 then c:AddPoint(1, 1) end
                    curves[stops[i][1]] = c
                end
            end)
            if ok then
                if C_CurveUtil.CreateColorCurve and CreateColor then
                    local okC, c = pcall(C_CurveUtil.CreateColorCurve)
                    if okC and c and not pcall(function()
                        for _, st in ipairs(HEALTH_STOPS) do
                            local rgb = HEALTH_RGB[st[1]]
                            c:AddPoint(st[2], CreateColor(rgb[1], rgb[2], rgb[3], 1))
                        end
                    end) then c = nil end
                    curves.color = c
                end
                healthCurves = curves
            end
        end
        healthCurvesBy[key] = healthCurves
    end
    return healthCurves or nil
end

-- The fill pictures of a bar widget: { clip, art, bar, w, h, file(name) = the variant's picture }.
local function FillPieces(widget, l)
    local pieces = {}
    local variants = type(l.variants) == "table" and l.variants or {}
    local function single(name)
        local f = variants[name]
        return type(f) == "string" and f ~= "" and f or nil
    end
    if widget.fill and #widget.fill > 0 then
        local pv = type(l.slices) == "table" and type(l.slices.variants) == "table" and l.slices.variants or {}
        for _, s in ipairs(widget.fill) do
            if s.clip and s.art then
                pieces[#pieces + 1] = { clip = s.clip, art = s.art, bar = s.bar, w = s.aw or s.w, h = s.ah or s.h, file = function(name)
                    if type(pv[name]) ~= "string" then return nil end
                    local ok, f = pcall(string.format, pv[name], s.index or 1)
                    return ok and f or nil
                end }
            end
        end
        local fb = widget.fallback
        if fb and fb.colorClip and fb.colorArt then
            -- (optional: the fallback may have no colour pictures of its own; then it keeps its colour)
            pieces[#pieces + 1] = { clip = fb.colorClip, art = fb.colorArt, bar = fb.bar, w = fb.w, h = fb.h, file = single, optional = true }
        end
    elseif widget.clip and widget.fillArt then
        pieces[1] = { clip = widget.clip, art = widget.fillArt, bar = widget.bar, w = widget.fillW, h = widget.fillH,
            file = single }
    end
    return pieces
end

-- The picture of colour `name` in a fill piece (made the first time), or nil if there is none.
local function VariantArt(piece, layout, name, drawLayer)
    piece.arts = piece.arts or {}
    local a = piece.arts[name]
    if a == nil then
        local file = piece.file(name)
        a = file and MakeVector(piece.clip, layout, file, drawLayer or "ARTWORK") or false
        if a then
            local at = piece.clip.FormalizeQ and "CENTER" or "TOPLEFT"
            a:SetPoint(at, piece.bar, at)
            a:SetSize(math.max(1, piece.w or 1), math.max(1, piece.h or 1))
            a:Hide()
        end
        piece.arts[name] = a
    end
    return a or nil
end

-- Shows a clone (R.CloneBar) in colour variant `name` ("poison", ...); its own colour when the design has none.
-- r, g, b: for a fill without a picture. Answers whether it could.
function R.PaintClone(clone, layout, tl, name, r, g, b)
    if not clone then return false end
    if clone.colorFill then return R.TintClone(clone, r, g, b, 0.95) end
    if clone.shown == name then return true end
    clone.pieces = clone.pieces or FillPieces(clone.widget, tl)
    local all = #clone.pieces > 0
    for _, p in ipairs(clone.pieces) do
        local art = name and VariantArt(p, layout, name) or nil
        if art == nil and not p.optional then all = false end
        p.art:SetShown(art == nil)
        for _, a in pairs(p.arts or {}) do if a then a:SetShown(a == art) end end
        if name and art == nil then p.art:SetVertexColor(r or 1, g or 1, b or 1, 1) else p.art:SetVertexColor(1, 1, 1, 1) end
    end
    clone.shown = name
    return all
end

-- Returns colorize(w, cur, max, pctFn) for a bar layer (called by Bindings after each value
-- update), or nil when the bar keeps its designed colour.
function R.BarColor(widget, layout, l, source)
    if type(source) ~= "string" or type(widget) ~= "table" then return nil end
    local what = source:match("^uf%.[%w]+%.(%a+)$")
    if source == "timer.quest" then what = "timer" end   -- coloured like health, by the time left
    if what ~= "power" and what ~= "health" and what ~= "timer" then return nil end
    if tostring(l.colorMode or "auto"):lower() == "static" then return nil end
    local pieces = FillPieces(widget, l)
    local tint, healthStops
    if #pieces == 0 and widget.bar and not widget.clip and not widget.fill then
        tint = widget.bar:GetStatusBarTexture()   -- a colour-only fill
    end
    if what == "health" or what == "timer" then
        -- the colours every piece has (red and green at least; older exports lack lime and orange)
        local have, required = {}, 0
        for _, p in ipairs(pieces) do if not p.optional then required = required + 1 end end
        for _, st in ipairs(HEALTH_STOPS) do
            local all = required > 0
            for _, p in ipairs(pieces) do if not p.optional and not p.file(st[1]) then all = false break end end
            if all then have[#have + 1] = st end
        end
        -- an optional piece (the fallback) joins only if it has every one of those colours
        local kept = {}
        for _, p in ipairs(pieces) do
            local ok = true
            if p.optional then for _, st in ipairs(have) do if not p.file(st[1]) then ok = false break end end end
            if ok then kept[#kept + 1] = p end
        end
        pieces = kept
        if #have < 2 or have[1][1] ~= "red" or have[#have][1] ~= "green" then pieces = {} end
        healthStops = #have >= 2 and have or nil
    end
    if #pieces == 0 and not tint then return nil end
    local br, bg, bb, ba = ParseColor(l.color, 0.2, 0.75, 0.35, 1)
    local cs = { shown = nil, pieces = pieces, tint = tint }
    widget.colorState = cs

    local stops = healthStops or HEALTH_STOPS
    local function ShowBase()
        if cs.shown == "base" then return end
        cs.shown, cs.g, cs.y = "base", nil, nil
        for _, p in ipairs(pieces) do
            p.art:Show()
            for _, a in pairs(p.arts or {}) do if a then a:Hide() end end
        end
        if tint then tint:SetVertexColor(br, bg, bb, ba) end
    end
    cs.Base = ShowBase

    if what == "power" then
        return function(w)
            if R.Setting("unitframes.powercolor", true) == false then ShowBase() return end
            local token = R.PowerToken(w.unit)
            if not token or cs.shown == token then return end   -- unknown or secret: keep the last colour
            cs.shown = token
            for _, p in ipairs(pieces) do
                local art
                for _, k in ipairs(PowerKeys(token)) do
                    art = VariantArt(p, layout, k)
                    if art then break end
                end
                p.art:SetShown(art == nil)
                for _, a in pairs(p.arts or {}) do if a then a:SetShown(a == art) end end
            end
            if tint then
                local r, g, b = R.PowerRGB(token)
                if r then tint:SetVertexColor(r, g, b, 1) else tint:SetVertexColor(br, bg, bb, ba) end
            end
        end
    end

    -- health
    local function Gradient()
        if cs.shown == "gradient" then return end
        cs.shown, cs.g, cs.y = "gradient", nil, nil
        for _, p in ipairs(pieces) do
            for _, st in ipairs(stops) do
                local a = VariantArt(p, layout, st[1], st[3])
                if a then
                    if a.SetDrawLayer then pcall(a.SetDrawLayer, a, st[3], st[4]) end
                    a:Show()
                end
            end
            p.art:Hide()
        end
    end
    local function SetAlphas(alphas)
        for _, p in ipairs(pieces) do
            local arts = p.arts or {}
            for name, a in pairs(alphas) do
                if arts[name] then arts[name]:SetAlpha(a) end
            end
        end
    end
    return function(w, cur, max, pctFn)
        if R.Setting("unitframes.healthgradient", true) == false then ShowBase() return end
        local IsSecret = S.Bindings.IsSecret
        if not IsSecret(cur) and not IsSecret(max) then
            local c, m = tonumber(cur) or 0, tonumber(max) or 0
            local f = Clamp01(m > 0 and c / m or 0)
            if what == "timer" then f = 1 - f end   -- the time left: green when fresh, red near the end
            -- a colour-blind palette: the designed colour pictures can't change colour, so the bar's
            -- own picture is tinted with the palette's colour instead
            if S.Palette and not S.Palette.IsNormal() then
                ShowBase()
                local r, g, b = HealthRGB(f)
                for _, p in ipairs(pieces) do p.art:SetVertexColor(r, g, b, 1) end
                if tint then tint:SetVertexColor(r, g, b, 1) end
                cs.tinted = true
                return
            end
            if cs.tinted then
                cs.tinted = nil
                for _, p in ipairs(pieces) do p.art:SetVertexColor(1, 1, 1, 1) end
            end
            Gradient()
            if cs.g ~= f then
                cs.g = f
                -- (between two stops only one colour changes: the others are left alone)
                local now, was = HealthAlphas(f, stops), cs.alphas
                if was then
                    local new = {}
                    for name, a in pairs(now) do if was[name] ~= a then new[name] = a end end
                    SetAlphas(new)
                else SetAlphas(now) end
                cs.alphas = now
                if tint then
                    local r, g, b = HealthRGB(f)
                    tint:SetVertexColor(r, g, b, 1)
                end
            end
            return
        end
        -- secret values: the game evaluates the curves; without them the last colour stays
        cs.alphas = nil
        local curves = type(pctFn) == "function" and HealthCurves(stops) or nil
        if not curves then return end
        local alphas, all = { red = 1 }, true
        for i = 2, #stops do
            local name = stops[i][1]
            local ok, a = pcall(pctFn, curves[name])
            if ok and a ~= nil then alphas[name] = a else all = false end
        end
        if all then
            Gradient()
            cs.g = nil
            pcall(SetAlphas, alphas)
        end
        if tint and curves.color then
            local okC, col = pcall(pctFn, curves.color)
            if okC and col ~= nil then
                pcall(function() tint:SetVertexColor(col:GetRGBA()) end)
            end
        end
    end
end
