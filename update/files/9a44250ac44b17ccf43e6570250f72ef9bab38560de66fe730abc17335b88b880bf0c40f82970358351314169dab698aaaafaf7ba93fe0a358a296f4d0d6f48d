-- Formalize: how a bar is put together: one piece, or cut into slices along its path. See Render.lua.
local R = Formalize.Render
local MakeBox, MakeVector, ParseColor, WHITE = R.MakeBox, R.MakeVector, R.ParseColor, R.WHITE

-- direction = which way the bar grows as it fills up
local ORIENT = {
    RIGHT = { "HORIZONTAL", false },
    LEFT  = { "HORIZONTAL", true },
    UP    = { "VERTICAL", false },
    DOWN  = { "VERTICAL", true },
}

-- One StatusBar whose (invisible) fill texture moves a clipping frame that
-- reveals an SVG. The game moves the texture, so this works with secret values.
local function ClipBar(host, layout, file, x, y, w, h, dir, level, minValue)
    local q, aw, ah = host.FormalizeQ, w, h
    if q then
        local l = host.FormalizeLayerDef or {}
        x, y, w, h = R.TurnBox(q, tonumber(l.w) or w, tonumber(l.h) or h, x, y, w, h)
        dir = R.TurnDir(q, dir)
    end
    local bar = CreateFrame("StatusBar", nil, host)
    bar:SetFrameLevel(level)
    bar:SetPoint("TOPLEFT", host, "TOPLEFT", x, -y)
    bar:SetSize(math.max(1, w), math.max(1, h))
    bar:SetStatusBarTexture(WHITE)
    local o = ORIENT[tostring(dir or "RIGHT"):upper()] or ORIENT.RIGHT
    bar:SetOrientation(o[1])
    bar:SetReverseFill(o[2])
    bar.FormalizeRev = o[2]   -- the Lag Bar flips this for casts (Bindings.SetLag)
    -- The minimum sits just below 0, so an empty slice keeps a hair-thin fill texture
    -- (a StatusBar may hide the texture at its minimum and leave the clip frame stale).
    bar:SetMinMaxValues(minValue or 0, 1)
    bar:SetValue(0)
    local tex = bar:GetStatusBarTexture()
    local clip = CreateFrame("Frame", nil, bar)
    clip:SetFrameLevel(level + 1)
    R.Reveal.Clip(clip)
    clip:SetAllPoints(tex)
    clip.FormalizeQ = q
    local art = MakeVector(clip, layout, file, "ARTWORK")
    if art then
        -- (turned about its middle)
        art:SetPoint(q and "CENTER" or "TOPLEFT", bar, q and "CENTER" or "TOPLEFT")
        art:SetSize(math.max(1, aw), math.max(1, ah))
        tex:SetAlpha(0)
    else
        clip:Hide()
        clip = nil
    end
    return bar, clip, art
end

-- A slice whose front doesn't stand straight: a slanted cut runs along it (R.CutSlice). Where the number is secret, or
-- the client can't cut that way, it fades in whole. (Wiped straight across, a notch would run
-- along the front with every slice.) It answers to SetValue like a StatusBar; secret values may set an alpha.
local function FadeBar(host, layout, file, x, y, w, h, level)
    local q, aw, ah = host.FormalizeQ, w, h
    if q then
        local l = host.FormalizeLayerDef or {}
        x, y, w, h = R.TurnBox(q, tonumber(l.w) or w, tonumber(l.h) or h, x, y, w, h)
    end
    local bar = CreateFrame("Frame", nil, host)
    bar:SetFrameLevel(level)
    bar:SetPoint("TOPLEFT", host, "TOPLEFT", x, -y)
    bar:SetSize(math.max(1, w), math.max(1, h))
    bar.SetValue = bar.SetAlpha
    bar.FormalizeFade = true
    bar.SetReverseFill = function() end
    bar:SetAlpha(0)
    local clip = CreateFrame("Frame", nil, bar)
    clip:SetFrameLevel(level + 1)
    clip:SetAllPoints(bar)
    clip.FormalizeQ = q
    R.Reveal.Slanted(clip)
    local art = MakeVector(clip, layout, file, "ARTWORK")
    if art then
        art:SetPoint(q and "CENTER" or "TOPLEFT", bar, q and "CENTER" or "TOPLEFT")
        art:SetSize(math.max(1, aw), math.max(1, ah))
    else
        clip:Hide()
        clip = nil
    end
    return bar, clip, art
end

-- The spark of a bar: a bright line at the fill edge (placed by Bindings.PlaceSpark).
local function MakeSpark(lf, level)
    local holder = CreateFrame("Frame", nil, lf)
    holder:SetAllPoints(lf)
    holder:SetFrameLevel(level)
    local glow = holder:CreateTexture(nil, "OVERLAY")
    glow:SetColorTexture(1, 0.86, 0.55, 0.45)
    local core = holder:CreateTexture(nil, "OVERLAY")
    core:SetColorTexture(1, 1, 1, 0.95)
    if glow.SetBlendMode then
        pcall(glow.SetBlendMode, glow, "ADD")
        pcall(core.SetBlendMode, core, "ADD")
    end
    holder:Hide()
    return { holder = holder, glow = glow, core = core }
end

-- The same as two lines that may lie slanted, for a bar that knows where its front lies.
local function LineSpark(spark)
    local holder = spark.holder
    if not holder.CreateLine then return end
    local function Line(sub, thick, ...)
        local ok, line = pcall(holder.CreateLine, holder, nil, "OVERLAY", nil, sub)
        if not ok or not line or not line.SetStartPoint then return nil end
        line:SetColorTexture(...)
        line:SetThickness(thick)
        if line.SetBlendMode then pcall(line.SetBlendMode, line, "ADD") end
        return line
    end
    local glow, core = Line(1, 7, 1, 0.86, 0.55, 0.45), Line(2, 2, 1, 1, 1, 0.95)
    if glow and core then
        spark.lines = { glow, core }
        spark.glow:Hide()
        spark.core:Hide()
    end
end

-- A point of slice i's front, t of the way through it (k = 1: one end of the front, 3: the other), in the layer.
local function EndAt(widget, a, b, t, k)
    local lf, wide = widget.frame, widget.frame.FormalizeWide
    local W, H = widget.dw * (wide and wide[1] or 1), widget.dh * (wide and wide[2] or 1)
    return R.TurnBox(lf.FormalizeQ, W, H, (a[k] + (b[k] - a[k]) * t) * W, (a[k + 1] + (b[k + 1] - a[k + 1]) * t) * H, 0, 0)
end

-- The front of a sliced bar at `frac`: its two ends in the layer (x1, y1, x2, y2), nil when the design doesn't say.
function R.FrontAt(widget, frac)
    local set, last = widget.fill, widget.lastEdge
    if not last or not set then return nil end
    for i, s in ipairs(set) do
        if frac <= s.f1 or i == #set then
            local a, b = s.edge, set[i + 1] and set[i + 1].edge or last
            if not a or not b then return nil end
            local t = math.max(0, math.min(1, (frac - s.f0) / math.max(0.0001, s.f1 - s.f0)))
            local x1, y1 = EndAt(widget, a, b, t, 1)
            local x2, y2 = EndAt(widget, a, b, t, 3)
            return x1, y1, x2, y2
        end
    end
end

-- Fills slice i of a set up to v (0..1) with a front that lies as the design's does. false: it can't be (fade it).
function R.CutSlice(set, i, v)
    local s, widget = set[i], set.widget
    if not (widget and s.clip and s.edge) then return false end
    local b = set[i + 1] and set[i + 1].edge or widget.lastEdge
    if not b or not b[4] or not s.edge[4] then return false end
    local x1, y1 = EndAt(widget, s.edge, b, v, 1)
    local x2, y2 = EndAt(widget, s.edge, b, v, 3)
    -- the bar runs across its front, towards the next one
    local px, py = (x1 + x2) / 2, (y1 + y2) / 2
    local ax, ay = EndAt(widget, s.edge, b, 0, 1)
    local bx, by = EndAt(widget, s.edge, b, 1, 1)
    local cx, cy = EndAt(widget, s.edge, b, 0, 3)
    local ex, ey = EndAt(widget, s.edge, b, 1, 3)
    local wx, wy = bx + ex - ax - cx, by + ey - ay - cy
    local nx, ny = y2 - y1, x1 - x2
    local len = math.sqrt(nx * nx + ny * ny)
    if len < 0.01 then return false end
    nx, ny = nx / len, ny / len
    if nx * wx + ny * wy < 0 then nx, ny = -nx, -ny end
    local _, _, _, fx, fy = s.bar:GetPoint(1)
    return R.Reveal.Front(s.clip, px - (fx or s.x), py + (fy or -s.y), nx, ny, 3 * math.max(s.w, s.h, len))
end
function R.UncutSlice(s) if s.clip then R.Reveal.Front(s.clip) end end

-- Frame levels inside a bar layer (each layer may use 12):
--   +1 shields, +2 rested XP, +3 incoming heals, +5 the fill, +7 the Lag Bar (and the
--   secret-value fallback), +9 the outline, +10 the spark.

function R.SparkBox(lf, w, h, dir)
    local q = lf.FormalizeQ or 0
    local x, y, bw, bh = R.TurnBox(q, w, h, 0, 0, w, h)
    return { x = x, y = y, w = bw, h = bh, dir = R.TurnDir(q, dir) }
end

-- "bar" (format 1, or format 2 without slices): one StatusBar filling in one direction.
local function BuildSingleBar(lf, layout, l, w, h)
    local bg = l.bg and MakeVector(lf, layout, l.bg, "BACKGROUND")
    if not bg and (l.bg or l.bgColor) then
        bg = MakeBox(lf, l.bgColor or "#0000007F", "BACKGROUND")
    end
    if bg then bg:SetAllPoints(lf) end
    local base = lf:GetFrameLevel()
    -- shields lowest, then incoming heals, then the fill, then the outline
    local function Overlay(o, level)
        if type(o) ~= "table" or type(o.svg) ~= "string" then return nil end
        local ob, oc, oart = ClipBar(lf, layout, o.svg, 0, 0, w, h, l.direction, level, 0)
        if not oart then ob:Hide() return nil end
        return { bar = ob, clip = oc, art = oart }
    end
    local absorb = Overlay(l.absorb, base + 1)
    local rested = Overlay(l.rested, base + 2)
    local heal = Overlay(l.heal, base + 3)
    local bar, clip, art = ClipBar(lf, layout, l.svg, 0, 0, w, h, l.direction, base + 5, 0)
    if not art then
        bar:GetStatusBarTexture():SetVertexColor(ParseColor(l.color, 0.2, 0.75, 0.35, 1))
    end
    local lag = Overlay(l.lag, base + 7)
    local lineArt
    if l.line then
        local holder = CreateFrame("Frame", nil, lf)
        holder:SetAllPoints(lf)
        holder:SetFrameLevel(base + 9)
        holder.FormalizeQ = lf.FormalizeQ
        local line = MakeVector(holder, layout, l.line, "OVERLAY")
        if line then line:SetAllPoints(holder) end
        lineArt = line
    end
    return { kind = "bar", lineArt = lineArt, bar = bar, clip = clip, name = l.name or l.id, smooth = l.smooth ~= false, frame = lf,
        healS = heal, absorbS = absorb, restedS = rested, lagS = lag, bgArt = bg, fillArt = art, fillW = w, fillH = h,
        spark = l.spark and MakeSpark(lf, base + 10) or nil,
        sparkBox = R.SparkBox(lf, w, h, l.direction) }
end

-- "bar" with slices (format 2): fills along the bar's Pathing line.
-- Absorb slices lie lowest, then incoming heal, then the fill; the outline on top.
local function BuildSlicedBar(lf, layout, l, w, h)
    if not lf.CreateVectorGraphics then return nil end
    local bg = l.bg and MakeVector(lf, layout, l.bg, "BACKGROUND")
    if bg then bg:SetAllPoints(lf) end
    local base = lf:GetFrameLevel()
    local lx, ly = l.x or 0, l.y or 0
    local sl = l.slices
    local function Set(pattern, level)
        if type(pattern) ~= "string" then return nil end
        local set = {}
        for i, s in ipairs(sl) do
            local ok, file = pcall(string.format, pattern, i)
            if ok then
                local sx, sy = (s.x or 0) - lx, (s.y or 0) - ly
                local bar, clip, art
                if s.fade then bar, clip, art = FadeBar(lf, layout, file, sx, sy, s.w or 1, s.h or 1, level)
                else bar, clip, art = ClipBar(lf, layout, file, sx, sy, s.w or 1, s.h or 1, s.dir, level, -0.001) end
                set[#set + 1] = { bar = bar, f0 = tonumber(s.f0) or 0, f1 = tonumber(s.f1) or 1,
                    x = sx, y = sy, w = s.w or 1, h = s.h or 1, dir = s.dir, clip = clip, art = art, index = i,
                    edge = type(s.edge) == "table" and s.edge or nil }
                local q = lf.FormalizeQ
                if q then
                    local e = set[#set]
                    e.box = { sx, sy, e.w, e.h }   -- as drawn (Parts.lua stretches this one)
                    e.aw, e.ah = e.w, e.h
                    e.x, e.y, e.w, e.h = R.TurnBox(q, w, h, sx, sy, e.w, e.h)
                    e.dir = R.TurnDir(q, s.dir)
                end
            end
        end
        return set
    end
    local widget = { kind = "bar", name = l.name or l.id, frame = lf, bgArt = bg }
    widget.absorb = l.absorb and Set(sl.absorb, base + 1) or nil
    widget.rested = l.rested and Set(sl.rested, base + 2) or nil
    widget.heal = l.heal and Set(sl.heal, base + 3) or nil
    widget.fill = Set(sl.file, base + 5) or {}
    widget.lag = l.lag and Set(sl.lag, base + 7) or nil
    widget.spark = l.spark and MakeSpark(lf, base + 10) or nil
    widget.lastEdge, widget.dw, widget.dh = type(sl.last) == "table" and sl.last or nil, w, h
    -- which way each slice that fades runs (BarChain.lua cuts it there)
    for _, set in ipairs({ widget.heal or {}, widget.absorb or {} }) do
        for i, s in ipairs(set) do
            local a, b = s.edge, set[i + 1] and set[i + 1].edge or widget.lastEdge
            if a and b and a[4] and b[4] then
                local dx, dy = (b[1] + b[3] - a[1] - a[3]) * w, (b[2] + b[4] - a[2] - a[4]) * h
                s.run = R.TurnDir(lf.FormalizeQ, math.abs(dx) >= math.abs(dy) and (dx < 0 and "LEFT" or "RIGHT") or (dy < 0 and "UP" or "DOWN"))
            end
        end
    end
    for _, set in ipairs({ widget.fill, widget.heal or {}, widget.absorb or {}, widget.rested or {} }) do set.widget = widget end
    if widget.spark and widget.lastEdge then LineSpark(widget.spark) end
    -- used when values are secret and the client has no curves
    local fb, fbClip, fbArt = ClipBar(lf, layout, l.svg, 0, 0, w, h, l.direction, base + 7, 0)
    fb:Hide()
    widget.fallback = { bar = fb, smooth = false, colorClip = fbClip, colorArt = fbArt, w = w, h = h }
    if l.line then
        local holder = CreateFrame("Frame", nil, lf)
        holder:SetAllPoints(lf)
        holder:SetFrameLevel(base + 9)
        holder.FormalizeQ = lf.FormalizeQ
        local line = MakeVector(holder, layout, l.line, "OVERLAY")
        if line then line:SetAllPoints(holder) end
        widget.lineArt = line
    end
    return widget
end

-- (used by other files)
R.BuildSingleBar = BuildSingleBar
R.BuildSlicedBar = BuildSlicedBar
