-- Formalize: layer kind "elite". See Render.lua.
local S = Formalize
local R = S.Render
local AddToggle, MakeVector = R.AddToggle, R.MakeVector

-- "elite": the layer's picture, shown only when the unit is elite, rare or a boss.
local ELITE = { elite = true, rareelite = true, worldboss = true, rare = true }
local function BuildElite(lf, layout, l, unit, preview)
    local art = MakeVector(lf, layout, l.svg, "ARTWORK")
    if not art then
        art = lf:CreateTexture(nil, "ARTWORK")
        if not (art.SetAtlas and pcall(art.SetAtlas, art, "nameplates-icon-elite-gold")) then
            art:SetColorTexture(0.9, 0.75, 0.2, 0.9)
        end
    end
    art:SetAllPoints(lf)
    if preview then return end
    art:Hide()
    S.Bindings.Register({ name = l.name, unit = unit, units = { [unit] = true }, frame = lf,
        clear = function() art:Hide() end,
        update = function(w)
            local c = UnitClassification and UnitClassification(w.unit)
            art:SetShown(not S.Bindings.IsSecret(c) and ELITE[c or ""] == true)
        end,
        events = { UNIT_CLASSIFICATION_CHANGED = true } })
end


-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["elite"] = function(lf, layout, l, c)
    local unit, preview, remap = c.unit, c.preview, c.remap
    BuildElite(lf, layout, l, remap(l.unit or unit or "target"), preview)
    if not preview then AddToggle(lf, "unitframes.elite", l) end
end
