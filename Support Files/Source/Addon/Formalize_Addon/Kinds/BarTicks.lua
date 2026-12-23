-- Formalize: the segments of XP bars. See Render.lua.
local R = Formalize.Render

---------------------------------------------------------------------------
-- Bar segments: 1 px tick lines (kit accent) cutting a bar into n equal parts, drawn over the
-- fill along the bar (sliced bars: at k/n along the path). `segments` on the layer.
-- Only XP bars (the player's and the pet's) have segments, and only 20 or none (Addition.md): the
-- layer's choice (none written: 20) unless the player has switched the setting xp.segments.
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
    local r, g, b = R.KitAccent(R.Kit(t.layout))
    for i = 1, math.max(n - 1, #t.tex) do
        local line = t.tex[i]
        local cx, cy, across, vertical
        if i <= n - 1 then cx, cy, across, vertical = EdgeAt(t.widget, i / n) end
        if cx then
            if not line then
                line = t.holder:CreateTexture(nil, "OVERLAY")
                t.tex[i] = line
            end
            line:SetColorTexture(r, g, b, 0.9)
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

local function AddTicks(lf, layout, l, widget, source)
    local xp = source == "uf.player.xp" or source == "uf.pet.xp" or source == "pet.xp"
    if not xp then return end
    local holder = CreateFrame("Frame", nil, lf)
    holder:SetAllPoints(lf)
    holder:SetFrameLevel(lf:GetFrameLevel() + 8)
    local t = { lf = lf, l = l, layout = layout, widget = widget, holder = holder, tex = {}, xp = xp }
    R.ticks[#R.ticks + 1] = t
    R.DrawTicks(t)
end

-- (used by other files)
R.AddTicks = AddTicks
