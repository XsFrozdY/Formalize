-- Formalize: ammo (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num

X.Define("ammo", {
    build = function(e) e.text = X.Text(e, 12); e.text:SetPoint("CENTER") e.mark = X.Mark(e.lf, e.text, "info_ammo", e.w, e.h) end,
    preview = function(e) e.text:SetText("200") end,
    events = { "UNIT_INVENTORY_CHANGED", "BAG_UPDATE", "PLAYER_EQUIPMENT_CHANGED" },
    update = function(e)
        local count = Num(Call(GetInventoryItemCount, "player", 0))   -- slot 0: the ammo slot
        if not count or count <= 0 then
            local item = Call(GetInventoryItemID, "player", 0)
            count = item and Num(Call(GetItemCount, item)) or nil
        end
        local AB = S.ActionBars
        e.text:SetText(AB and AB.AmmoText and AB.AmmoText(count) or (count and tostring(count) or ""))
        if e.mark then S.Style.IconAlpha(e.mark, count and 1 or 0.45) end   -- (nothing to shoot with: faint)
        if count and count < 100 then e.text:SetTextColor(1, 0.3, 0.25) else
            e.text:SetTextColor(S.Render.ParseColor(e.opts.color, 1, 1, 1, 1))
        end
    end,
})
