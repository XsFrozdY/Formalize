-- Formalize: more values a text can show, next to the ones in Bindings.lua: ammo, combat status,
-- pet happiness and XP, flights, this session's gold / reputation / XP rate, new mail and your note.
local S = Formalize
local B = S.Bindings
local T, Num = B.TOKENS, B.Num

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e = pcall(fn, ...)
    if ok then return a, b, c, d, e end
end
local function Commas(n)
    local s = tostring(math.floor(math.abs(n) + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse()
    return (s:gsub("^,", ""))
end
local function Coins(c)
    c = math.floor(math.abs(c))
    local g, s = math.floor(c / 10000), math.floor(c / 100) % 100
    if g > 0 then return ("%dg %ds"):format(g, s) end
    if s > 0 then return ("%ds %dc"):format(s, c % 100) end
    return ("%dc"):format(c)
end
local function Stats() return S.Journal and S.Journal.Stats and S.Journal.Stats() or nil end

-------------------------------------------------------------------- the player and the pet
T["player.ammo"] = { events = { "BAG_UPDATE", "UNIT_INVENTORY_CHANGED" }, poll = "slow", fn = function()
    local n = S.ActionBars and Call(S.ActionBars.AmmoCount)
    if not Num(n) then return "" end
    return "%d", n
end }
T["player.status"] = { events = { "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED", "PLAYER_UPDATE_RESTING", "PLAYER_DEAD", "PLAYER_ALIVE", "PLAYER_UNGHOST" }, poll = "slow", fn = function()
    if Call(UnitIsGhost, "player") then return "Ghost" end
    if Call(UnitIsDead, "player") then return "Dead" end
    if Call(UnitAffectingCombat, "player") then return "In combat" end
    if Call(IsResting) then return "Rested" end
    return ""
end }
T["player.combo"] = { events = { "UNIT_POWER_UPDATE", "PLAYER_TARGET_CHANGED" }, poll = "fast", fn = function()
    local def = B.ParseId("uf.player.combo")
    if def then return def.fn("player") end
    return ""
end }
local MOODS = { "Unhappy", "Content", "Happy" }
T["pet.happiness"] = { events = { "UNIT_HAPPINESS", "UNIT_PET", "PLAYER_ENTERING_WORLD" }, poll = "slow", fn = function()
    return MOODS[B.PetMood() or 0] or ""
end }
T["pet.xp"] = { events = { "UNIT_PET_EXPERIENCE", "UNIT_PET" }, poll = "slow", fn = function()
    local cur, max = Call(GetPetExperience)
    cur, max = Num(cur), Num(max)
    if not cur or not max or max <= 0 then return "" end
    return "%d / %d", cur, max
end }

-------------------------------------------------------------------- flights
T["travel.dest"] = { events = { "PLAYER_CONTROL_LOST", "PLAYER_CONTROL_GAINED" }, poll = "fast", fn = function()
    local F = S.Flight
    if not (F and F.Progress() and F.route) then return "" end
    return "%s", tostring(F.route.to or "")
end }
T["travel.left"] = { events = { "PLAYER_CONTROL_LOST", "PLAYER_CONTROL_GAINED" }, poll = "fast", fn = function()
    local cur, total
    if S.Flight then cur, total = S.Flight.Progress() end
    if not cur then return "" end
    local left = math.max(0, math.floor(total - cur + 0.5))
    return "%d:%02d", math.floor(left / 60), left % 60
end }

-------------------------------------------------------------------- this session
T["gold.session"] = { events = { "PLAYER_MONEY" }, poll = "slow", fn = function()
    local st = Stats()
    if not st then return "" end
    return "%s%s", st.gold < 0 and "-" or "+", Coins(st.gold)
end }
local repStart = {}
local function Watched()   -- name, value
    if C_Reputation and C_Reputation.GetWatchedFactionData then
        local d = Call(C_Reputation.GetWatchedFactionData)
        if type(d) == "table" and d.name then return d.name, Num(d.currentStanding) end
        return nil
    end
    local name, _, _, _, value = Call(GetWatchedFactionInfo)
    return name, Num(value)
end
T["rep.session"] = { events = { "UPDATE_FACTION" }, poll = "slow", fn = function()
    local name, value = Watched()
    if not name or not value then return "" end
    repStart[name] = repStart[name] or value
    local d = value - repStart[name]
    return "%s%s", d < 0 and "-" or "+", Commas(d)
end }
T["xp.perhour"] = { events = { "PLAYER_XP_UPDATE" }, poll = "slow", fn = function()
    local st = Stats()
    if not st or st.seconds < 60 then return "" end   -- too early to say
    return "%s", Commas(st.xpPerHour)
end }
T["xp.timetolevel"] = { events = { "PLAYER_XP_UPDATE" }, poll = "slow", fn = function()
    local st = Stats()
    local cur, max = Num(Call(UnitXP, "player")), Num(Call(UnitXPMax, "player"))
    if not st or st.seconds < 60 or st.xpPerHour <= 0 or not cur or not max or max <= cur then return "" end
    local m = math.max(1, math.floor((max - cur) / st.xpPerHour * 60 + 0.5))
    if m >= 60 then return "%dh %dm", math.floor(m / 60), m % 60 end
    return "%dm", m
end }

-------------------------------------------------------------------- mail and notes
T["mail.new"] = { events = { "UPDATE_PENDING_MAIL", "MAIL_INBOX_UPDATE" }, poll = "slow", fn = function()
    local has
    if C_Mail and C_Mail.HasNewMail then has = Call(C_Mail.HasNewMail) else has = Call(HasNewMail) end
    return has and "New mail" or ""
end }
T["notes.text"] = { poll = "slow", fn = function()
    local notes = type(FormalizeDB) == "table" and FormalizeDB.notes
    local text = type(notes) == "table" and S.Extras and S.Extras.CharKey and notes[S.Extras.CharKey()]
    if type(text) ~= "string" or text == "" then return "" end
    return "%s", text
end }
