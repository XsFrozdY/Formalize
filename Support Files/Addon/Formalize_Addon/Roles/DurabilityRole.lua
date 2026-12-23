-- Formalize: durability (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num

-- One small bar per gear slot that has durability, coloured green to red as it wears.
local DUR_SLOTS = { 1, 3, 5, 6, 7, 8, 9, 10, 16, 17, 18 }   -- head .. ranged
X.Define("durability", {
    build = function(e)
        e.bars = {}
        local n = #DUR_SLOTS
        local bw = (e.w - 2 * (n - 1)) / n
        for i = 1, n do
            local back = e.lf:CreateTexture(nil, "BACKGROUND")
            back:SetColorTexture(0, 0, 0, 0.5)
            back:SetSize(bw, e.h)
            back:SetPoint("BOTTOMLEFT", e.lf, "BOTTOMLEFT", (i - 1) * (bw + 2), 0)
            local fill = e.lf:CreateTexture(nil, "ARTWORK")
            fill:SetColorTexture(1, 1, 1, 1)
            fill:SetWidth(bw)
            fill:SetPoint("BOTTOM", back, "BOTTOM")
            local holder = CreateFrame("Frame", nil, e.lf)
            holder:SetAllPoints(back)
            if S.Style and S.Style.MaskShape then
                local kit = S.Style.Kit and S.Style.Kit(e.layout)
                S.Style.MaskShape(back, holder, kit)
                S.Style.MaskShape(fill, holder, kit)
            end
            e.bars[i] = { back = back, fill = fill }
        end
    end,
    preview = function(e) for i, b in ipairs(e.bars) do b.fill:SetHeight(e.h * (1 - i / 14)); b.fill:SetVertexColor(S.Render.HealthRGB(1 - i / 14)) end end,
    events = { "UPDATE_INVENTORY_DURABILITY", "PLAYER_EQUIPMENT_CHANGED", "PLAYER_ENTERING_WORLD" },
    update = function(e)
        for i, slot in ipairs(DUR_SLOTS) do
            local cur, max = Call(GetInventoryItemDurability, slot)
            cur, max = Num(cur), Num(max)
            local b = e.bars[i]
            if cur and max and max > 0 then
                local f = cur / max
                b.back:Show(); b.fill:Show()
                b.fill:SetHeight(math.max(1, e.h * f))
                b.fill:SetVertexColor(S.Render.HealthRGB(f))
            else
                b.back:Hide(); b.fill:Hide()
            end
        end
    end,
})
