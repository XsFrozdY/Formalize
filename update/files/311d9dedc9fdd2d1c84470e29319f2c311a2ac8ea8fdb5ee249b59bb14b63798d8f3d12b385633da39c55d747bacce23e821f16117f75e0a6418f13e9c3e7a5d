-- Formalize: the segments of XP bars. See Render.lua.
local R = Formalize.Render

---------------------------------------------------------------------------
-- Bar segments: the 20 "bars" of a level. The exporter draws their marks as one picture of the bar's own
-- shape (marks = { svg, pad }): white lines, every fifth thicker and golden, never in the bar's own colour.
-- They lie above everything else the bar shows.
-- Only XP bars (the player's and the pet's) have them, and only 20 or none (Addition.md): the
-- layer's choice (none written: 20) unless the player has switched the setting xp.segments.
-- Designs exported before the marks were pictures get plain lines along the bar.
---------------------------------------------------------------------------
R.ticks = {}

-- Where the fill edge of a bar layer is at `frac`: x, y (layer coordinates), the bar's thickness
-- there, and whether the bar runs vertically.
local function EdgeAt(widget, frac)
    local box, t
    if widget.fill and #widget.fill > 0 then
        for _, s in ipairs(widget.fill) do
            if frac >= (s.f0 or 0) and frac <= (s.f1 or 1) then box = s break end
        end
        if not box then return nil end
        t = (frac - (box.f0 or 0)) / math.max(0.0001, (box.f1 or 1) - (box.f0 or 0))
    else
        box, t = widget.sparkBox, frac
        if not box then return nil end
    end
    local x, y, bw, bh, dir = box.x or 0, box.y or 0, box.w or 1, box.h or 1, tostring(box.dir or "RIGHT"):upper()
    if dir == "UP" or dir == "DOWN" then
        return x + bw / 2, (dir == "DOWN") and (y + t * bh) or (y + (1 - t) * bh), bw, true
    end
    return (dir == "LEFT") and (x + (1 - t) * bw) or (x + t * bw), y + bh / 2, bh, false
end
R.EdgeAt = EdgeAt

function R.DrawTicks(t)
    if R.scope ~= t.lf then return R.For(t.lf, R.DrawTicks, t) end
    local n = 0
    if t.xp then
        local on
        if R.SettingChosen("xp.segments") then
            local v = R.Setting("xp.segments", true)
            on = v == true or (tonumber(v) or 0) > 0
        else
            on = t.l.segments == nil or (tonumber(t.l.segments) or 0) > 0
        end
        n = on and 20 or 0
    end
    if t.pic then t.pic:SetShown(n > 0) t.n = n return end
    local r, g, b = 1, 1, 1
    for i = 1, math.max(n - 1, #t.tex) do
        local line = t.tex[i]
        local cx, cy, across, vertical
        if i <= n - 1 then cx, cy, across, vertical = EdgeAt(t.widget, i / n) end
        if cx then
            if not line then
                line = t.holder:CreateTexture(nil, "OVERLAY")
                t.tex[i] = line
            end
            if i % 5 == 0 then r, g, b = 1, 0.79, 0.24 else r, g, b = 1, 1, 1 end
            line:SetColorTexture(r, g, b, 1)
            line:ClearAllPoints()
            line:SetPoint("CENTER", t.lf, "TOPLEFT", cx, -cy)
            if vertical then line:SetSize(across, 1) else line:SetSize(1, across) end
            line:Show()
        elseif line then
            line:Hide()
        end
    end
    t.n = n
end

-- A picture of a layer's own shape with some room around it ({ svg, pad }) over the layer, whatever its size or turn.
function R.OwnShape(host, over, layout, pic, l)
    local pad, q = tonumber(pic.pad) or 0, over.FormalizeQ
    host.FormalizeQ = q
    local t = R.MakeVector(host, layout, pic.svg, "OVERLAY", true)
    if not t then return nil end
    if q and l then
        t:SetPoint("CENTER", over, "CENTER")
        t:SetSize((tonumber(l.w) or 100) + pad * 2, (tonumber(l.h) or 100) + pad * 2)
    else
        t:SetPoint("TOPLEFT", over, "TOPLEFT", -pad, pad)
        t:SetPoint("BOTTOMRIGHT", over, "BOTTOMRIGHT", pad, -pad)
    end
    return t
end

local function AddTicks(lf, layout, l, widget, source)
    local xp = source == "uf.player.xp" or source == "uf.pet.xp" or source == "pet.xp"
    if not xp then return end
    local holder = CreateFrame("Frame", nil, lf)
    holder:SetAllPoints(lf)
    holder:SetAlpha(0.75)   -- (the bar shows through its segments)
    holder:SetFrameLevel(lf:GetFrameLevel() + 11)   -- (above the fill, rested XP, Effects, outline and spark)
    local t = { lf = lf, l = l, layout = layout, widget = widget, holder = holder, tex = {}, xp = xp }
    if type(l.marks) == "table" then t.pic = R.OwnShape(holder, lf, layout, l.marks, l) end
    R.ticks[#R.ticks + 1] = t
    R.DrawTicks(t)
end

-- (used by other files)
R.AddTicks = AddTicks
