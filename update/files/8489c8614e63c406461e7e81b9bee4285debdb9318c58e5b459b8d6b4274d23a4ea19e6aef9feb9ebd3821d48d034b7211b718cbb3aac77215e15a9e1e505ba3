-- Formalize: reputation (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num

-- The watched faction, its standing and value, and what this session gained on it.
local repStart = {}
local function Watched()
    if C_Reputation and C_Reputation.GetWatchedFactionData then
        local d = Call(C_Reputation.GetWatchedFactionData)
        if type(d) == "table" and d.name then
            return d.name, d.currentStanding, d.currentReactionThreshold, d.nextReactionThreshold, d.reaction
        end
    end
    local name, standing, lo, hi, value = Call(GetWatchedFactionInfo)
    if name then return name, value, lo, hi, standing end
end
X.Define("reptracker", {
    build = function(e) e.rows = X.Rows(e, 2, 12) end,
    preview = function(e) e.rows.Fill({ "Faction: Honored", "1200/12000  (+250 this session)" }) end,
    events = { "UPDATE_FACTION", "PLAYER_ENTERING_WORLD" },
    update = function(e)
        local name, value, lo, hi, standing = Watched()
        if not name then e.rows.Fill({ "No faction watched" }) return end
        value, lo, hi = Num(value) or 0, Num(lo) or 0, Num(hi) or 1
        repStart[name] = repStart[name] or value
        local label = standing and _G["FACTION_STANDING_LABEL" .. tostring(standing)] or ""
        local gain = value - repStart[name]
        e.rows.Fill({ name .. (label ~= "" and (": " .. label) or ""),
                      (hi > lo and ("%d/%d"):format(value - lo, hi - lo) or "As high as it goes") .. (gain ~= 0 and ("  (%+d this session)"):format(gain) or "") })
    end,
})
