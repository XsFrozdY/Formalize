-- Formalize: status (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call

-- Combat (red), rested (blue) and PvP (orange); hidden when none applies.
X.Define("status", {
    build = function(e) e.text = X.Text(e, 12); e.text:SetPoint("CENTER") end,
    preview = function(e) e.text:SetText("Rested") end,
    events = { "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED", "PLAYER_UPDATE_RESTING", "UNIT_FACTION", "PLAYER_FLAGS_CHANGED", "PLAYER_ENTERING_WORLD" },
    update = function(e)
        local what, r, g, b
        if Call(UnitAffectingCombat, "player") then what, r, g, b = "Combat", 1, 0.25, 0.2
        elseif Call(IsResting) then what, r, g, b = "Rested", 0.35, 0.6, 1
        elseif Call(UnitIsPVP, "player") then what, r, g, b = "PvP", 1, 0.55, 0.15 end
        e.text:SetText(what or "")
        if what then e.text:SetTextColor(r, g, b); X.Tint(e, r, g, b) end
        e.lf:SetAlpha(what and 1 or 0)
    end,
})
