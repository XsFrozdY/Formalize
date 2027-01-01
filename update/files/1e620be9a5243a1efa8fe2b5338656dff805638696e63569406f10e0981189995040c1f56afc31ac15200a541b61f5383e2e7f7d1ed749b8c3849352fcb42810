-- Formalize: ammo (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num

X.Define("ammo", {
    build = function(e) e.text = X.Text(e, 12); e.text:SetPoint("CENTER") e.mark = X.Mark(e.lf, e.text, "info_ammo", e.w, e.h) end,
    preview = function(e) e.text:SetText("200") end,
    events = { "UNIT_INVENTORY_CHANGED", "BAG_UPDATE", "PLAYER_EQUIPMENT_CHANGED" },
    update = function(e)
        -- the kind you have the fewest of. Who doesn't shoot arrows or bullets sees nothing of it, and nothing is there.
        local AB = S.ActionBars
        local list, count = AB.Ammo()
        local away = not list
        if e.lf.FormalizeAway ~= away then
            e.lf.FormalizeAway = away
            e.lf.FormalizeEmpty = away or nil
            S.Render.LayerAlpha(e.lf)
            if not InCombatLockdown() then pcall(e.lf.EnableMouse, e.lf, not away) end
            local f = e.lf:GetParent()
            if S.InfoStrip and f and f.FormalizeLayerFrames then pcall(S.InfoStrip.Arrange, f) end
        end
        if away then e.text:SetText("") return end
        e.text:SetText(count > 0 and AB.AmmoText(count) or "0")
        if e.mark then S.Style.IconAlpha(e.mark, count > 0 and 1 or 0.45) end   -- (nothing to shoot with: faint)
        if count < 100 then e.text:SetTextColor(1, 0.3, 0.25) else
            e.text:SetTextColor(S.Render.ParseColor(e.opts.color, 1, 1, 1, 1))
        end
    end,
})
