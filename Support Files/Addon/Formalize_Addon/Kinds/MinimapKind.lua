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
    pcall(function()
        mm:SetParent(lf)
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
    R.minimapOwner = lf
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
