-- Formalize: XP per hour (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num, Now = X.Call, X.Num, X.Now

-- XP gained since login per hour, and the time to level at that rate.
local xp = { start = nil, gained = 0, last = nil }
X.Define("xphour", {
    build = function(e) e.rows = X.Rows(e, 2, 12) end,
    preview = function(e) e.rows.Fill({ "12,400 XP/hour", "Level in 1h 20m" }) end,
    events = { "PLAYER_XP_UPDATE", "PLAYER_LEVEL_UP" },
    poll = "slow",
    update = function(e)
        local cur, max = Num(Call(UnitXP, "player")), Num(Call(UnitXPMax, "player"))
        if not cur or not max or max <= 0 then e.rows.Fill({ "" }) return end
        local now = Now()
        xp.start = xp.start or now
        if xp.last then
            if cur >= xp.last then xp.gained = xp.gained + (cur - xp.last) else xp.gained = xp.gained + cur end   -- a level up
        end
        xp.last = cur
        local hours = math.max(1 / 60, (now - xp.start) / 3600)
        local rate = xp.gained / hours
        local toLevel = rate > 0 and ((max - cur) / rate * 3600) or nil
        e.rows.Fill({ ("%d XP/hour"):format(math.floor(rate + 0.5)), toLevel and ("Level in " .. X.Clock(toLevel)) or "Level in -" })
    end,
})
