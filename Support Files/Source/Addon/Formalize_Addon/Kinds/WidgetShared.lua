-- Formalize: what the widget kinds share.
local S = Formalize
local W = S.Widgets

local FONT = "Fonts\\FRIZQT__.TTF"
local NUMBER_FONT = "Fonts\\ARIALN.TTF"

local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret(v) end
local function Vector(lf, layout, l)
    local back = S.Render.MakeVector(lf, layout, l.svg, "BACKGROUND")
    lf.FormalizeBackArt = back
    if back then back:SetAllPoints(lf) end
    return back
end

-- "MinimapCluster.BorderTop" -> MinimapCluster.BorderTop
function W.Resolve(name)
    if type(name) ~= "string" or name == "" then return nil end
    local obj
    for part in name:gmatch("[^%.]+") do
        if obj == nil then obj = _G[part] elseif type(obj) == "table" then obj = obj[part] else return nil end
        if obj == nil then return nil end
    end
    if type(obj) ~= "table" then return nil end
    return obj
end

-- Remembers where a frame was, once, so it can be put back.
local homes = setmetatable({}, { __mode = "k" })
local function SaveHome(fr)
    if homes[fr] then return homes[fr] end
    local h = { points = {} }
    pcall(function()
        h.parent = fr:GetParent()
        h.scale = fr.GetScale and fr:GetScale() or 1
        h.strata = fr.GetFrameStrata and fr:GetFrameStrata() or nil
        h.level = fr.GetFrameLevel and fr:GetFrameLevel() or nil
        h.alpha = fr.GetAlpha and fr:GetAlpha() or 1
        for i = 1, (fr:GetNumPoints() or 0) do h.points[i] = { fr:GetPoint(i) } end
    end)
    homes[fr] = h
    return h
end
local function RestoreHome(fr, keepParent)
    local h = homes[fr]
    if not h then return end
    pcall(function()
        if not keepParent and h.parent then fr:SetParent(h.parent) end
        if h.scale and fr.SetScale then fr:SetScale(h.scale) end
        if h.strata and fr.SetFrameStrata then fr:SetFrameStrata(h.strata) end
        if h.level and fr.SetFrameLevel then fr:SetFrameLevel(h.level) end
        fr:ClearAllPoints()
        for _, p in ipairs(h.points) do fr:SetPoint(unpack(p)) end
    end)
    homes[fr] = nil
end
W.SaveHome, W.RestoreHome = SaveHome, RestoreHome

---------------------------------------------------------------------------
-- aura: icons in a row (box height = icon size), duration over the icon's
-- bottom, stack count, cooldown swipe, tooltip, debuff border by type.
-- Right-click cancels a player buff through a secure button ("cancelaura"),
-- which the game only allows out of combat; otherwise nothing happens.
---------------------------------------------------------------------------
-- (debuff type colours: Palette.lua, S.Palette.Debuff)

local function Setting(key, default)
    if S.Render and S.Render.Setting then return S.Render.Setting(key, default) end
    return default
end

-- (used by the files beside this one)
W.FONT = FONT
W.NUMBER_FONT = NUMBER_FONT
W.IsSecret = IsSecret
W.Vector = Vector
W.SaveHome = SaveHome
W.RestoreHome = RestoreHome
W.Setting = Setting
