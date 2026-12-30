-- Formalize: status (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call

-- Combat (red), rested (blue) and PvP (orange); hidden when none applies.
X.Define("status", {
    build = function(e) e.text = X.Text(e, 12); e.text:SetPoint("CENTER") e.mark = X.Mark(e.lf, e.text, "info_rest", e.w, e.h) end,
    preview = function(e) e.text:SetText("Rested") end,
    events = { "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED", "PLAYER_UPDATE_RESTING", "UNIT_FACTION", "PLAYER_FLAGS_CHANGED", "PLAYER_ENTERING_WORLD" },
    update = function(e)
        local what, r, g, b, icon
        if X.Is(UnitAffectingCombat, "player") then what, r, g, b, icon = "Combat", 1, 0.25, 0.2, "info_combat"
        elseif X.Is(IsResting) then what, r, g, b, icon = "Rested", 0.35, 0.6, 1, "info_rest"
        elseif X.Is(UnitIsPVP, "player") then what, r, g, b, icon = "PvP", 1, 0.55, 0.15, "info_pvp" end
        if e.mark and icon then S.Style.Icon(e.mark, icon) end
        e.text:SetText(what or "")
        if what then e.text:SetTextColor(r, g, b); X.Tint(e, r, g, b) end
        e.lf:SetAlpha(what and 1 or 0)
    end,
})
