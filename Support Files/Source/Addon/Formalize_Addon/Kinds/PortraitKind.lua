-- Formalize: layer kind "portrait". See Render.lua.
local S = Formalize
local R = S.Render
local AddToggle, MakeVector = R.AddToggle, R.MakeVector

-- "portrait": the unit's portrait. Shapes: circle (the game's round mask), circle-square and squircle (the
-- design's own mask picture, l.mask), square. A 3D portrait (l.model) is always a full square in the game, which
-- no mask cuts, so only a square one is 3D: any other shape is the 2D picture, cut to it.
local function BuildPortrait(lf, layout, l, unit, preview)
    local back = MakeVector(lf, layout, l.svg, "BACKGROUND")
    if back then back:SetAllPoints(lf) end
    local tex = lf:CreateTexture(nil, "ARTWORK")
    tex:SetAllPoints(lf)
    local model
    if l.model and (l.shape == nil or l.shape == "square") then
        local ok, m = pcall(CreateFrame, "PlayerModel", nil, lf)
        if ok and m then
            model = m
            model:SetAllPoints(lf)
            model:SetFrameLevel(lf:GetFrameLevel() + 1)
            tex:Hide()
            -- a 3D portrait doesn't fade with the frame it is in: it is told how solid that is
            if model.SetModelAlpha then
                local since, last = 1, nil
                model:HookScript("OnUpdate", function(self, dt)
                    since = since + (dt or 0)
                    if since < 0.1 then return end
                    since = 0
                    local a = lf:GetEffectiveAlpha()
                    if issecretvalue and issecretvalue(a) then return end
                    if a ~= last then last = a self:SetModelAlpha(a) end
                end)
            end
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
    -- (the target of a target is looked at 4 times a second: drawn again only for somebody else, or it flickers)
    local polled = unit == "targettarget" or unit == "focustarget"
    local who, at
    local function draw(w)
        if not UnitExists(w.unit) then
            tex:Hide()
            who = nil
            if model then model:Hide() end
            return
        end
        if polled then
            local guid = UnitGUID and UnitGUID(w.unit) or "?"
            if issecretvalue and issecretvalue(guid) then guid = "secret" end
            if guid == who and GetTime() - at < (guid == "secret" and 1 or 10) then return end
            who, at = guid, GetTime()
        end
        if model then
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
        clear = function() who = nil tex:Hide() if model then model:Hide() end end,
        events = { UNIT_PORTRAIT_UPDATE = true, UNIT_MODEL_CHANGED = true } })
end


-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["portrait"] = function(lf, layout, l, c)
    local unit, preview, remap = c.unit, c.preview, c.remap
    BuildPortrait(lf, layout, l, remap(l.unit or unit or "player"), preview)
    if not preview then AddToggle(lf, "unitframes.portraits", l) end
end
