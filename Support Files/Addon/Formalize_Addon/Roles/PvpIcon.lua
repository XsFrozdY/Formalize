-- Formalize: pvpicon (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call
local UnitOf = X.UnitOf

local PVP_TEX = {
    Alliance = "Interface\\TargetingFrame\\UI-PVP-Alliance",
    Horde = "Interface\\TargetingFrame\\UI-PVP-Horde",
    FFA = "Interface\\TargetingFrame\\UI-PVP-FFA",
}
-- Formalize's own vector badges (Media\Icons); the game's pictures only without SVG
local PVP_SVG = { Alliance = "pvp_alliance", Horde = "pvp_horde", FFA = "pvp_ffa" }
local function ShowPvp(e, key)
    if S.Style and S.Style.Icon then S.Style.Icon(e.tex, PVP_SVG[key], PVP_TEX[key])
    else e.tex:SetTexture(PVP_TEX[key]) end
end
X.Define("pvpicon", {
    build = function(e)
        e.tex = e.lf:CreateTexture(nil, "ARTWORK")
        e.tex:SetAllPoints(e.lf)
        e.tex:SetTexCoord(0, 0.625, 0, 0.625)   -- the icon sits in the top-left of the game's file
    end,
    preview = function(e) ShowPvp(e, "Alliance"); e.lf:SetAlpha(1) end,
    events = { "UNIT_FACTION", "PLAYER_FLAGS_CHANGED", "PLAYER_TARGET_CHANGED", "PLAYER_FOCUS_CHANGED", "UNIT_TARGET", "GROUP_ROSTER_UPDATE", "PLAYER_ENTERING_WORLD" },
    poll = "slow",
    update = function(e)
        local u = UnitOf(e)
        local key
        if X.Is(UnitExists, u) then
            if X.Is(UnitIsPVPFreeForAll, u) then key = "FFA"
            elseif X.Is(UnitIsPVP, u) then
                local f = Call(UnitFactionGroup, u)
                if not S.Bindings.IsSecret(f) and PVP_TEX[f or ""] then key = f end
            end
        end
        if key then ShowPvp(e, key) end
        e.lf:SetAlpha(key and 1 or 0)
    end,
})
