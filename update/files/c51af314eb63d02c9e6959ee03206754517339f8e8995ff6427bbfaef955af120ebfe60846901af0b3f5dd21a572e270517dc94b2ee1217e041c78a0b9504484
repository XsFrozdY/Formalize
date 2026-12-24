-- Formalize: layer kind "portrait". See Render.lua.
local S = Formalize
local R = S.Render
local AddToggle, MakeVector = R.AddToggle, R.MakeVector

-- "portrait": the unit's portrait, 2D (a picture) or animated 3D (l.model). Shapes: circle
-- (the game's round mask), circle-square and squircle (the design's own mask picture,
-- l.mask), square. Without masks on the client the portrait is a square in the region's box.
local function BuildPortrait(lf, layout, l, unit, preview)
    local back = MakeVector(lf, layout, l.svg, "BACKGROUND")
    if back then back:SetAllPoints(lf) end
    local tex = lf:CreateTexture(nil, "ARTWORK")
    tex:SetAllPoints(lf)
    local model
    if l.model then
        local ok, m = pcall(CreateFrame, "PlayerModel", nil, lf)
        if ok and m then
            model = m
            model:SetAllPoints(lf)
            model:SetFrameLevel(lf:GetFrameLevel() + 1)
            tex:Hide()
        end
    end
    local maskFile
    if l.shape == "circle" then
        maskFile = "Interface\\CharacterFrame\\TempPortraitAlphaMask"
    elseif (l.shape == "circlesquare" or l.shape == "squircle") and l.mask and S.Style and S.Style.AssetPath then
        maskFile = S.Style.AssetPath(layout, l.mask)
    end
    if maskFile and lf.CreateMaskTexture and tex.AddMaskTexture then
        local ok = pcall(function()
            local mask = lf:CreateMaskTexture()
            mask:SetTexture(maskFile, "CLAMPTOBLACKADDITIVE", "CLAMPTOBLACKADDITIVE")
            mask:SetAllPoints(tex)
            tex:AddMaskTexture(mask)
        end)
        if not ok then S.Debug("Portrait masks are not available; showing a square portrait.") end
    end
    if l.line then
        local holder = CreateFrame("Frame", nil, lf)
        holder:SetAllPoints(lf)
        holder:SetFrameLevel(lf:GetFrameLevel() + 2)
        local line = MakeVector(holder, layout, l.line, "OVERLAY")
        if line then line:SetAllPoints(holder) end
    end
    local function draw(w)
        if not UnitExists(w.unit) then
            tex:Hide()
            if model then model:Hide() end
        elseif model then
            model:SetUnit(w.unit)
            if model.SetPortraitZoom then model:SetPortraitZoom(1) end
            model:Show()
        elseif SetPortraitTexture then
            SetPortraitTexture(tex, w.unit)
            tex:Show()
        end
    end
    if preview then
        if model then pcall(model.SetUnit, model, "player") else pcall(SetPortraitTexture, tex, "player") end
        return
    end
    S.Bindings.Register({ name = l.name, unit = unit, units = { [unit] = true }, frame = lf, update = draw,
        clear = function() tex:Hide() if model then model:Hide() end end,
        events = { UNIT_PORTRAIT_UPDATE = true, UNIT_MODEL_CHANGED = true } })
end


-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["portrait"] = function(lf, layout, l, c)
    local unit, preview, remap = c.unit, c.preview, c.remap
    BuildPortrait(lf, layout, l, remap(l.unit or unit or "player"), preview)
    if not preview then AddToggle(lf, "unitframes.portraits", l) end
end
