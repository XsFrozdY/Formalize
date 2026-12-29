-- Formalize: layer kinds "minimap" and "map". See Render.lua.
local S = Formalize
local R = S.Render
local Label, MakeVector = R.Label, R.MakeVector

-- "minimap": moves the game's Minimap into the layer's box.
local minimapHome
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
        mm:Show()
        mm:ClearAllPoints()
        mm:SetPoint("CENTER", lf, "CENTER")
        mm:SetSize(size, size)
        mm:SetFrameLevel(lf:GetFrameLevel() + 2)
        if mm.SetMaskTexture then
            if l.shape == "circle" then
                mm:SetMaskTexture("Textures\\MinimapMask")
            elseif (l.shape == "rounded" or l.shape == "custom") and l.mask and S.Style and S.Style.AssetPath then
                mm:SetMaskTexture(S.Style.AssetPath(layout, l.mask))   -- the design's own outline
            else
                mm:SetMaskTexture("Interface\\ChatFrame\\ChatFrameBackground")
            end
        end
    end)
    for _, n in ipairs({ "MinimapBorder", "MinimapBorderTop", "MinimapCompassTexture", "MinimapBackdrop" }) do
        local t = _G[n]
        if t and t.Hide then pcall(t.Hide, t) end
    end
    -- the game's own corner of the map (its ring, title and buttons) would show beside or under the design's
    local cluster = _G.MinimapCluster
    if type(cluster) == "table" and cluster ~= mm:GetParent() and cluster.SetAlpha then
        pcall(cluster.SetAlpha, cluster, 0)
        if cluster.EnableMouse then pcall(cluster.EnableMouse, cluster, false) end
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
    if mm:GetParent() == lf and mm:IsShown() and mm:GetFrameStrata() == lf:GetFrameStrata() and mm:GetFrameLevel() > lf:GetFrameLevel()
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
        if mm.SetMaskTexture then mm:SetMaskTexture("Textures\\MinimapMask") end
    end)
    if R.minimapCluster then
        R.minimapCluster = nil
        pcall(MinimapCluster.SetAlpha, MinimapCluster, 1)
        if MinimapCluster.EnableMouse then pcall(MinimapCluster.EnableMouse, MinimapCluster, true) end
    end
    R.minimapLook = nil
    for _, n in ipairs({ "MinimapBorder", "MinimapBorderTop", "MinimapCompassTexture", "MinimapBackdrop" }) do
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
    lf.FormalizeMinimap = l
    lf.FormalizeMinimapLayout = layout   -- (its mask picture is one of the layout's parts)
end


-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["minimap"] = function(lf, layout, l, c)
    local preview = c.preview
    BuildMinimap(lf, layout, l, preview)
end
R.KINDS["map"] = R.KINDS["minimap"]
