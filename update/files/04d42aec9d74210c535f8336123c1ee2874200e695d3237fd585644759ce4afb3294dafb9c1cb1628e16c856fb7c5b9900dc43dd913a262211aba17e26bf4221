-- Formalize: incoming heals and shields on a health bar while the game keeps the numbers secret (always, on WoW Forever).
-- Nobody here may add them up, so the game does it by where things lie: a clear bar as long as the health, one for the
-- heals that starts where the health ends, one for the shields that starts where the heals end. Each picture is shown as
-- far as the last of them reaches. A bar cut into slices does the same for every slice, stretched to the slice's share.
local S = Formalize
local B, R = S.Bindings, S.Render

local function Plain(v) if B.IsSecret(v) then return nil end return tonumber(v) end

-- where a bar that grows this way starts, and the two corners its fill ends in
local WAYS = {
    RIGHT = { "TOPLEFT", "TOPRIGHT", "BOTTOMRIGHT", -1, 0, "HORIZONTAL", false },
    LEFT = { "TOPRIGHT", "TOPLEFT", "BOTTOMLEFT", 1, 0, "HORIZONTAL", true },
    UP = { "BOTTOMLEFT", "TOPLEFT", "TOPRIGHT", 0, -1, "VERTICAL", false },
    DOWN = { "TOPLEFT", "BOTTOMLEFT", "BOTTOMRIGHT", 0, 1, "VERTICAL", true },
}

local function Way(s)
    local bar = s.bar
    if bar.FormalizeFade then return WAYS[s.run or "RIGHT"] or WAYS.RIGHT end
    if bar:GetOrientation() == "VERTICAL" then return bar.FormalizeRev and WAYS.DOWN or WAYS.UP end
    return bar.FormalizeRev and WAYS.LEFT or WAYS.RIGHT
end

local function Ruler(host, way)
    local r = CreateFrame("StatusBar", nil, host)
    r:SetStatusBarTexture(R.WHITE)
    r:SetOrientation(way[6])
    r:SetReverseFill(way[7])
    r:GetStatusBarTexture():SetAlpha(0)
    return r
end

-- The three rulers of one piece, laid out for the size it has now. nil: its size can't be read.
local function Lay(s)
    local w, h = Plain(s.bar:GetWidth()), Plain(s.bar:GetHeight())
    if not w or not h or w <= 0 or h <= 0 then return nil end
    local c = s.chain
    if not c then
        local way = Way(s)
        c = { way = way, Ruler(s.bar, way), Ruler(s.bar, way), Ruler(s.bar, way) }
        s.chain = c
    end
    if c.w == w and c.h == h then return c end
    c.w, c.h = w, h
    local way, f0 = c.way, s.f0 or 0
    local share = math.max(0.0001, (s.f1 or 1) - f0)
    local flat = way[6] == "HORIZONTAL"
    local long = (flat and w or h) / share
    for i = 1, 3 do
        c[i]:SetSize(flat and long or w, flat and h or long)
        c[i]:ClearAllPoints()
    end
    c[1]:SetPoint(way[1], s.bar, way[1], way[4] * f0 * long, way[5] * f0 * long)
    c[2]:SetPoint(way[1], c[1]:GetStatusBarTexture(), way[2])
    c[3]:SetPoint(way[1], c[2]:GetStatusBarTexture(), way[2])
    return c
end

-- (the lowest value lies a hair below 0: the game takes the fill of an empty bar away, and what hangs on it stays behind)
local function Fill(r, v, max, smooth)
    r:SetMinMaxValues(-0.02, max)
    if type(v) == "nil" then v = 0 end
    if not (smooth and B.interp and pcall(r.SetValue, r, v, B.interp)) then r:SetValue(v) end
end

-- One picture, shown up to the end of ruler `last`.
local function Show(s, last, cur, max, heal, absorb, smooth)
    local clip = s.clip
    local c = clip and Lay(s)
    if not c then return end
    Fill(c[1], cur, max, smooth)
    Fill(c[2], heal, max, smooth)
    if last == 3 then Fill(c[3], absorb, max, smooth) end
    if s.chained then return end
    s.chained, s.v = true, nil
    local way = c.way
    if s.bar.FormalizeFade then s.bar:SetAlpha(1) end   -- (a slice that fades in whole: seen now, and cut instead)
    R.Reveal.Clip(clip)
    clip:ClearAllPoints()
    clip:SetPoint(way[1], c[1], way[1])
    clip:SetPoint(way[3], c[last]:GetStatusBarTexture(), way[3])
    clip:Show()
end

local function Free(s)
    if not s.chained then return end
    s.chained, s.v = nil, nil
    local clip, bar = s.clip, s.bar
    clip:ClearAllPoints()
    if bar.FormalizeFade then
        R.Reveal.Clip(clip, false)
        clip:SetAllPoints(bar)
        bar:SetAlpha(0)
    else
        clip:SetAllPoints(bar:GetStatusBarTexture())
        bar:SetValue(0)
    end
end

-- Shows heals and shields of a bar whose numbers are secret. false: nothing here is secret (or there is nothing to
-- show), so they are worked out the plain way.
function B.Chain(w, cur, max, heal, absorb)
    if not (w.heal or w.absorb or w.singleHeal or w.singleAbsorb) then return false end
    local none = type(heal) == "nil" and type(absorb) == "nil"
    local known = not (B.IsSecret(cur) or B.IsSecret(max) or B.IsSecret(heal) or B.IsSecret(absorb))
    if none or known or (not B.IsSecret(max) and (tonumber(max) or 0) <= 0) then
        B.Unchain(w)
        return false
    end
    w.chained = true
    local smooth = w.single and w.single.smooth
    for _, s in ipairs(w.heal or {}) do Show(s, 2, cur, max, heal) end
    for _, s in ipairs(w.absorb or {}) do Show(s, 3, cur, max, heal, absorb) end
    if w.singleHeal then Show(w.singleHeal, 2, cur, max, heal, nil, smooth) end
    if w.singleAbsorb then Show(w.singleAbsorb, 3, cur, max, heal, absorb, smooth) end
    return true
end

function B.Unchain(w)
    if not w.chained then return end
    w.chained = nil
    for _, s in ipairs(w.heal or {}) do Free(s) end
    for _, s in ipairs(w.absorb or {}) do Free(s) end
    if w.singleHeal then Free(w.singleHeal) end
    if w.singleAbsorb then Free(w.singleAbsorb) end
end
