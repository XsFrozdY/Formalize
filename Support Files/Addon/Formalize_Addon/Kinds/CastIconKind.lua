-- Formalize: layer kind "casticon". See Render.lua.
local S = Formalize
local R = S.Render
local AddToggle, MakeVector = R.AddToggle, R.MakeVector

-- "casticon": the icon of the spell the unit is casting, clipped to the region.
-- The whole layer is hidden while the unit isn't casting.
local function BuildCastIcon(lf, layout, l, unit, preview)
    local back = MakeVector(lf, layout, l.svg, "BACKGROUND")
    if back then back:SetAllPoints(lf) end
    local tex = lf:CreateTexture(nil, "ARTWORK")
    tex:SetAllPoints(lf)
    if tex.SetTexCoord then tex:SetTexCoord(0.08, 0.92, 0.08, 0.92) end
    if l.shape == "circle" and lf.CreateMaskTexture and tex.AddMaskTexture then
        pcall(function()
            local mask = lf:CreateMaskTexture()
            mask:SetTexture("Interface\\CharacterFrame\\TempPortraitAlphaMask", "CLAMPTOBLACKADDITIVE", "CLAMPTOBLACKADDITIVE")
            mask:SetAllPoints(tex)
            tex:AddMaskTexture(mask)
        end)
    end
    if l.line then
        local holder = CreateFrame("Frame", nil, lf)
        holder:SetAllPoints(lf)
        holder:SetFrameLevel(lf:GetFrameLevel() + 2)
        local line = MakeVector(holder, layout, l.line, "OVERLAY")
        if line then line:SetAllPoints(holder) end
    end
    if preview then
        tex:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark")
        return
    end
    lf:Hide()
    S.Bindings.Register({ name = l.name, unit = unit, units = { [unit] = true }, frame = lf, poll = "fast", always = true,
        events = S.Bindings.CAST_EVENTS,
        clear = function() lf:Hide() end,
        update = function(w)
            local name, _, _, _, icon = S.Bindings.CastInfo(w.unit)
            if type(name) ~= "nil" or S.unlocked then
                tex:SetTexture(icon or "Interface\\Icons\\INV_Misc_QuestionMark")
                lf:Show()
            else
                lf:Hide()
            end
        end })
end


-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["casticon"] = function(lf, layout, l, c)
    local unit, preview, remap = c.unit, c.preview, c.remap
    BuildCastIcon(lf, layout, l, remap(l.unit or unit or "player"), preview)
    if not preview then AddToggle(lf, "castbar.icon", l) end
end
