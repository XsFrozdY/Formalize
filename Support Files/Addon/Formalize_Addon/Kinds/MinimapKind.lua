-- Formalize: layer kinds "minimap" and "map". See Render.lua.
local S = Formalize
local R = S.Render
local Label, MakeVector = R.Label, R.MakeVector

-- The cut-outs of the map, by the number of their file. (A name finds only files under Interface\; the round one lies
-- somewhere else, and a cut-out the game doesn't find hides everything: the land, the arrow and the group's dots.)
local ROUND, FULL = 186178, 130937

-- "minimap": moves the game's Minimap into the layer's box.
local minimapHome
-- The parts of the game's own corner that take the mouse. The corner is only made see-through, and neither that nor its
-- own mouse setting reaches them: they would stay behind as places on the screen that answer to a click.
local function CornerParts()
    local c = rawget(_G, "MinimapCluster")
    if type(c) ~= "table" then return {} end
    local function At(t, k) return type(t) == "table" and rawget(t, k) or false end
    local tracking, ind = At(c, "Tracking"), At(c, "IndicatorFrame")
    local list = {}
    for _, f in ipairs({ c, At(c, "ZoneTextButton"), tracking, At(tracking, "Button"), At(ind, "MailFrame"),
        At(ind, "CraftingOrderFrame") }) do
        if f then list[#list + 1] = f end
    end
    return list
end
local cornerMouse
local function CornerMouse(off)
    if off then
        cornerMouse = cornerMouse or {}
        for _, f in ipairs(CornerParts()) do
            if cornerMouse[f] == nil then
                local ok, on = pcall(f.IsMouseEnabled, f)
                cornerMouse[f] = not ok or on ~= false
            end
            pcall(f.EnableMouse, f, false)
        end
    elseif cornerMouse then
        for f, on in pairs(cornerMouse) do pcall(f.EnableMouse, f, on) end
        cornerMouse = nil
    end
    -- the box Edit Mode draws round that corner stays visible when the corner itself is see-through
    local c = rawget(_G, "MinimapCluster")
    local sel = type(c) == "table" and rawget(c, "Selection")
    if sel then
        pcall(sel.SetAlpha, sel, off and 0 or 1)
        pcall(sel.EnableMouse, sel, not off)
    end
end

-- The game's own key for showing and hiding the minimap: what it chose stays, whatever is placed again after it.
if type(rawget(_G, "ToggleMinimap")) == "function" and hooksecurefunc then
    hooksecurefunc("ToggleMinimap", function()
        if R.minimapOwner and Minimap then R.minimapKeyHidden = not Minimap:IsShown() or nil end
    end)
end

function R.PlaceMinimap(lf, l, layout)
    local mm = Minimap
    if not mm or not lf then return end
    if not minimapHome then
        local points = {}
        for i = 1, mm:GetNumPoints() do points[i] = { mm:GetPoint(i) } end
        minimapHome = { parent = mm:GetParent(), points = points, w = mm:GetWidth(), h = mm:GetHeight(),
            strata = mm:GetFrameStrata(), level = mm:GetFrameLevel() }
    end
    local size = math.max(16, math.min(lf:GetWidth(), lf:GetHeight()))
    R.minimapOwner, R.minimapLook = lf, { l, layout, size }
    pcall(function()
        if mm.SetFixedFrameStrata then mm:SetFixedFrameStrata(false) end
        if mm.SetFixedFrameLevel then mm:SetFixedFrameLevel(false) end
        mm:SetParent(lf)
        mm:SetFrameStrata(lf:GetFrameStrata())
        mm:SetScale(1)
        mm:SetAlpha(1)
        if R.minimapKeyHidden then mm:Hide() else mm:Show() end
        mm:ClearAllPoints()
        mm:SetPoint("CENTER", lf, "CENTER")
        mm:SetSize(size, size)
        mm:SetFrameLevel(lf:GetFrameLevel() + 2)
        if mm.SetMaskTexture then
            if l.shape == "circle" then
                mm:SetMaskTexture(ROUND)
            elseif (l.shape == "rounded" or l.shape == "custom") and l.mask and S.Style and S.Style.AssetPath then
                mm:SetMaskTexture(S.Style.AssetPath(layout, l.mask))   -- the design's own outline
            else
                mm:SetMaskTexture(FULL)
            end
        end
        -- the land slides away from under the frame when that reaches over the screen's edge
        if mm.SetClampedToScreen then mm:SetClampedToScreen(true) end
        -- the shaded rings round quest and dig areas are cut round: they would stand over a map of another shape
        if l.shape ~= "circle" then
            for _, n in ipairs({ "SetArchBlobRingScalar", "SetQuestBlobRingScalar", "SetTaskBlobRingScalar" }) do if mm[n] then pcall(mm[n], mm, 0) end end
        end
    end)
    -- (the frame MinimapBackdrop stays: other addons read the way the player looks from the compass in it)
    for _, n in ipairs({ "MinimapBorder", "MinimapBorderTop", "MinimapCompassTexture", "MinimapNorthTag" }) do
        local t = _G[n]
        if t and t.Hide then pcall(t.Hide, t) end
    end
    -- (a map that turns has a ring under the compass; the game shows it again at every change, so it is made see-through)
    local under = rawget(_G, "MinimapCompassTextureUnderlay")
    if under and under.SetAlpha then pcall(under.SetAlpha, under, 0) end
    -- the game's own corner of the map (its ring, title and buttons) would show beside or under the design's
    local cluster = _G.MinimapCluster
    if type(cluster) == "table" and cluster ~= mm:GetParent() and cluster.SetAlpha then
        pcall(cluster.SetAlpha, cluster, 0)
        CornerMouse(true)
        R.minimapCluster = true
    end
    -- other addons set their buttons round the map by its shape
    if GetMinimapShape == nil or GetMinimapShape == R.MinimapShape then
        R.minimapShape = l.shape == "circle" and "ROUND" or "SQUARE"
        GetMinimapShape = R.MinimapShape
    end
end
function R.MinimapShape() return R.minimapShape or "ROUND" end

-- The game takes the minimap back at some changes of place (a city, a building, a battleground): then the design's
-- circle is empty and the map stands under it, without the player's arrow. Looked at twice a second.
function R.KeepMinimap()
    local mm, lf, look = Minimap, R.minimapOwner, R.minimapLook
    if not mm or not lf or not look or not lf:IsVisible() then return false end
    local ok, w = pcall(mm.GetWidth, mm)
    if mm:GetParent() == lf and (R.minimapKeyHidden or mm:IsShown()) and mm:GetFrameStrata() == lf:GetFrameStrata() and mm:GetFrameLevel() > lf:GetFrameLevel()
        and ok and math.abs((tonumber(w) or 0) - look[3]) < 1 then return false end
    if InCombatLockdown() and mm.IsProtected and mm:IsProtected() then return false end
    R.PlaceMinimap(lf, look[1], look[2])
    return true
end
do
    local watch, since = CreateFrame("Frame"), 0
    watch:SetScript("OnUpdate", function(_, dt)
        since = since + (dt or 0)
        if since < 0.5 then return end
        since = 0
        if R.minimapOwner then pcall(R.KeepMinimap) end
    end)
end

function R.RestoreMinimap()
    local mm, home = Minimap, minimapHome
    if not mm or not home then return end
    pcall(function()
        mm:SetParent(home.parent)
        mm:ClearAllPoints()
        for _, p in ipairs(home.points) do mm:SetPoint(unpack(p)) end
        mm:SetSize(home.w, home.h)
        mm:SetFrameStrata(home.strata)
        mm:SetFrameLevel(home.level)
        if mm.SetMaskTexture then mm:SetMaskTexture(ROUND) end
        if mm.SetClampedToScreen then mm:SetClampedToScreen(false) end
    end)
    if R.minimapCluster then
        R.minimapCluster = nil
        pcall(MinimapCluster.SetAlpha, MinimapCluster, 1)
        CornerMouse(false)
    end
    local under = rawget(_G, "MinimapCompassTextureUnderlay")
    if under and under.SetAlpha then pcall(under.SetAlpha, under, 1) end
    R.minimapLook = nil
    for _, n in ipairs({ "MinimapBorder", "MinimapBorderTop", "MinimapCompassTexture" }) do
        local t = _G[n]
        if t and t.Show then pcall(t.Show, t) end
    end
    R.minimapOwner = nil
end

local function BuildMinimap(lf, layout, l, preview)
    local back = MakeVector(lf, layout, l.svg, "BACKGROUND")
    if back then back:SetAllPoints(lf) end
    if l.line then
        local holder = CreateFrame("Frame", nil, lf)
        holder:SetAllPoints(lf)
        holder:SetFrameLevel(lf:GetFrameLevel() + 6)
        local line = MakeVector(holder, layout, l.line, "OVERLAY")
        if line then line:SetAllPoints(holder) end
    end
    if preview then
        local fs = Label(lf, "Minimap", 14)
        fs:SetPoint("CENTER")
        return
    end
    -- in the design of the world map's window this box only shows where the big map goes: there is one minimap
    local f = lf:GetParent()
    if f and (f.FormalizeSkin or (type(f.FormalizeDef) == "table" and type(f.FormalizeDef.skin) == "table")) then return end
    lf.FormalizeMinimap = l
    lf.FormalizeMinimapLayout = layout   -- (its mask picture is one of the layout's parts)
end


-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["minimap"] = function(lf, layout, l, c)
    local preview = c.preview
    BuildMinimap(lf, layout, l, preview)
end
R.KINDS["map"] = R.KINDS["minimap"]
