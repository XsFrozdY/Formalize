-- Formalize: raid cooldowns (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Now = X.Call, X.Now
local CombatLog = X.CombatLog

-- The group's big cooldowns, seen in the combat log, with their time left (or "ready").
local RAID_CDS = {   -- spell id = cooldown in seconds
    [20484] = 1200, [20739] = 1200, [20742] = 1200, [20747] = 1200, [20748] = 1200, [26994] = 1200,   -- Rebirth
    [29166] = 360,  -- Innervate
    [871] = 1800,   -- Shield Wall
    [12975] = 600,  -- Last Stand
    [2825] = 600, [32182] = 600,   -- Bloodlust / Heroism
    [19752] = 3600, -- Divine Intervention
    [633] = 3600, [2800] = 3600, [10310] = 3600, [27154] = 3600,   -- Lay on Hands
    [740] = 600, [8918] = 600, [9862] = 600, [9863] = 600, [26983] = 600,   -- Tranquility
    [16190] = 300,  -- Mana Tide Totem
    [20707] = 1800, [20762] = 1800, [20763] = 1800, [20764] = 1800, [20765] = 1800, [27239] = 1800,   -- Soulstone
    [34477] = 120,  -- Misdirection
    [6346] = 180,   -- Fear Ward
    [10060] = 180,  -- Power Infusion
}
local used = {}   -- [name .. spell] = { who, spell, ready, length }
local function Used(who, spell)
    who = who:match("^[^-]+") or who
    used[who .. spell] = { who = who, spell = Call(S.Api("GetSpellInfo"), spell) or tostring(spell), ready = Now() + RAID_CDS[spell], length = RAID_CDS[spell] }
end
X.Define("raidcd", {
    build = function(e)
        e.rows = X.BarRows(e, math.max(1, math.min(40, tonumber(e.opts.rows) or 8)), 11)
        if e.preview then return end
        X.Listen(e, { "COMBAT_LOG_EVENT_UNFILTERED" }, function()
            local _, sub, _, _, who, flags, _, _, _, _, _, spell = CombatLog()
            if sub ~= "SPELL_CAST_SUCCESS" or not RAID_CDS[spell] or not who then return end
            local outside = S.CombatFlag("Outsider")
            local inGroup = outside and flags and bit and bit.band(flags, outside) == 0
            if inGroup == false then return end   -- only your group's
            Used(who, spell)
        end)
        -- a client that keeps its combat log to itself still tells what the group casts
        X.Listen(e, { "UNIT_SPELLCAST_SUCCEEDED" }, function(_, _, unit, _, spell)
            local secret = S.Bindings.IsSecret
            if secret(unit) or secret(spell) or not RAID_CDS[spell] or not tostring(unit):match("^p%a+%d*$") and not tostring(unit):match("^raid%d+$") then return end
            if tostring(unit):find("pet") then return end
            local who = Call(S.Bindings.FullName, unit)
            if who and not secret(who) then Used(who, spell) end
        end)
    end,
    busy = function() return next(used) ~= nil end,
    preview = function(e) e.rows.Fill({ { "Rebirth (Nightpaw)", "ready", 1, true }, { "Shield Wall (Brakka Stonefist)", "4:10", 0.7 } }) end,
    poll = "slow",
    update = function(e)
        local list, now = {}, Now()
        for _, u in pairs(used) do list[#list + 1] = u end
        table.sort(list, function(a, b) return a.ready < b.ready end)
        local out = {}
        for i, u in ipairs(list) do
            local left = u.ready - now
            out[i] = { ("%s (%s)"):format(u.spell, u.who), left > 0 and X.Clock(left) or "ready",
                left > 0 and 1 - left / u.length or 1, left <= 0 }
        end
        e.rows.Fill(out)
    end,
})
