-- Formalize: diminishing returns (PvP) (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Now = X.Call, X.Now
local CombatLog = X.CombatLog

-- Per category on your target: how far its next crowd control of that kind is cut (full, ½, ¼,
-- immune), resetting 18 s after the last one ended.
local DR_CATEGORY = {   -- spell id = category
    [408] = "stun", [8643] = "stun", [1833] = "stun", [853] = "stun", [10308] = "stun", [5211] = "stun", [8983] = "stun", [20549] = "stun", [12809] = "stun",
    [118] = "incap", [12826] = "incap", [28272] = "incap", [6770] = "incap", [11297] = "incap", [1776] = "incap", [20066] = "incap", [19386] = "incap",
    [5782] = "fear", [6213] = "fear", [6215] = "fear", [8122] = "fear", [10890] = "fear", [5484] = "fear", [5246] = "fear",
    [339] = "root", [1062] = "root", [5195] = "root", [9853] = "root", [122] = "root", [865] = "root", [6131] = "root", [10230] = "root",
    [15487] = "silence", [18469] = "silence", [1330] = "silence", [24259] = "silence",
}
local DR_LEVEL = { [0] = "full", "1/2", "1/4", "immune" }
local drs = {}   -- [guid][category] = { count, until }
X.Define("dr", {
    build = function(e)
        e.rows = X.Rows(e, 5, 12)
        if e.preview then return end
        X.Listen(e, { "COMBAT_LOG_EVENT_UNFILTERED" }, function()
            local _, sub, _, _, _, _, _, guid, _, _, _, spell = CombatLog()
            local hidden = S.Bindings.IsSecret
            if hidden(spell) or hidden(guid) or hidden(sub) or not spell or not guid then return end
            local cat = DR_CATEGORY[spell]
            if not cat then return end
            drs[guid] = drs[guid] or {}
            local d = drs[guid][cat] or { count = 0, untilT = 0 }
            if Now() > d.untilT then d.count = 0 end
            if sub == "SPELL_AURA_APPLIED" or sub == "SPELL_AURA_REFRESH" then
                d.count = math.min(3, d.count + 1); d.untilT = Now() + 18 + 10
            elseif sub == "SPELL_AURA_REMOVED" then
                d.untilT = Now() + 18
            else
                return
            end
            drs[guid][cat] = d
        end)
    end,
    busy = function()
        local guid = Call(UnitGUID, "target")
        if S.Bindings.IsSecret(guid) then return false end
        for _, d in pairs(guid and drs[guid] or {}) do if Now() < d.untilT and d.count > 0 then return true end end
        return false
    end,
    preview = function(e) e.rows.Fill({ "Stun  1/2  12s", "Fear  immune  4s" }) end,
    events = { "PLAYER_TARGET_CHANGED" },
    poll = "slow",
    update = function(e)
        local guid = Call(UnitGUID, "target")
        if S.Bindings.IsSecret(guid) then guid = nil end   -- (whose it is stays hidden in a fight against players)
        local out, now = {}, Now()
        for cat, d in pairs(guid and drs[guid] or {}) do
            if now < d.untilT and d.count > 0 then
                out[#out + 1] = ("%s  %s  %s"):format(cat:sub(1, 1):upper() .. cat:sub(2), DR_LEVEL[d.count] or "immune", X.Clock(d.untilT - now))
            end
        end
        table.sort(out)
        e.rows.Fill(out)
    end,
})
