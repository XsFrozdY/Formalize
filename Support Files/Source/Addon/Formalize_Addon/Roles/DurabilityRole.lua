-- Formalize: durability (a role; see Extras.lua).
local S = Formalize
local X = S.Extras

-- One small bar per gear slot that has durability, coloured green to red as it wears. A worn part has its item's
-- icon beside its bar, never on it (Durability.lua, D.Arrange: the same for every size).
local function Draw(e, fr, picture)
    local list = S.Durability.Arrange(fr, e.w, e.h)
    for i, b in ipairs(e.bars) do
        local p = list[i]
        local x, y, w, h = unpack(p and p.bar or {})
        b.back:SetShown(p ~= nil); b.fill:SetShown(p ~= nil)
        local icon = p and p.icon and picture(p.slot)
        b.icon:SetShown(icon and true or false)
        if p then
            b.back:ClearAllPoints()
            b.back:SetPoint("BOTTOMLEFT", e.lf, "BOTTOMLEFT", x, y)
            b.back:SetSize(w, h)
            b.fill:SetSize(w, math.max(1, h * p.frac))
            b.fill:SetVertexColor(S.Render.HealthRGB(p.frac))
        end
        if icon then
            b.icon:SetTexture(icon)
            b.icon:ClearAllPoints()
            b.icon:SetPoint("BOTTOMLEFT", e.lf, "BOTTOMLEFT", p.icon[1], p.icon[2])
            b.icon:SetSize(p.icon[3], p.icon[3])
        end
    end
end

X.Define("durability", {
    build = function(e)
        e.bars = {}
        for i = 1, #S.Durability.SLOTS do
            local back = e.lf:CreateTexture(nil, "BACKGROUND")
            back:SetColorTexture(0, 0, 0, 0.5)
            local fill = e.lf:CreateTexture(nil, "ARTWORK")
            fill:SetColorTexture(1, 1, 1, 1)
            fill:SetPoint("BOTTOM", back, "BOTTOM")
            local icon = e.lf:CreateTexture(nil, "ARTWORK")
            icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
            local holder = CreateFrame("Frame", nil, e.lf)
            holder:SetAllPoints(back)
            if S.Style and S.Style.MaskShape then
                local kit = S.Style.Kit and S.Style.Kit(e.layout)
                S.Style.MaskShape(back, holder, kit)
                S.Style.MaskShape(fill, holder, kit)
            end
            e.bars[i] = { back = back, fill = fill, icon = icon }
        end
    end,
    preview = function(e)
        local fr = {}
        for i, s in ipairs(S.Durability.SLOTS) do fr[s[1]] = i % 3 == 1 and 1 - i / 14 or 1 end
        Draw(e, fr, function(slot) return S.Durability.Icon(slot) or 134400 end)
    end,
    events = { "UPDATE_INVENTORY_DURABILITY", "PLAYER_EQUIPMENT_CHANGED", "PLAYER_ENTERING_WORLD" },
    update = function(e) Draw(e, (S.Durability.Read()), S.Durability.Icon) end,
})
