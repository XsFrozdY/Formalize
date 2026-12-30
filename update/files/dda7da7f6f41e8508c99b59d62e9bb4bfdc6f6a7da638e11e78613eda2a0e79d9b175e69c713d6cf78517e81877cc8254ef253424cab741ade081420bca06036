-- Formalize: session stats and loot history (checklist 4.23). Native: they work without any design.
--   Session stats   gold, XP, kills and deaths since you logged in (/formalize session)
--   Loot history    who got what, and from where; the last 300 kept between sessions in
--                   FormalizeDB.lootHistory (/formalize loot [count])
-- Kills come from the combat log where the client gives it to addons, else from the game's own
-- "X dies, you gain N experience" lines. A chat line the game keeps secret is never read.
local S = Formalize
local J = { session = nil }
S.Journal = J
local KEEP = 300

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c = pcall(fn, ...)
    if ok then return a, b, c end
end
local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local function Num(v) if IsSecret(v) then return nil end return tonumber(v) end
local function Now() return (GetTime and GetTime()) or 0 end

-- A game format string ("%s receives loot: %s.") as a Lua pattern with captures.
function J.Pattern(fmt)
    if type(fmt) ~= "string" then return nil end
    local p = fmt:gsub("%%%d%$", "%%"):gsub("([%(%)%.%+%-%*%?%[%]%^%$])", "%%%1")
    p = p:gsub("%%s", "(.+)"):gsub("%%d", "(%%d+)")
    return "^" .. p .. "$"
end

-------------------------------------------------------------------- session
function J.Start()
    J.session = { started = Now(), money = Num(Call(GetMoney)) or 0, xp = 0, kills = 0, deaths = 0,
                  lastXP = Num(Call(UnitXP, "player")), lastMax = Num(Call(UnitXPMax, "player")),
                  lastLevel = Num(Call(UnitLevel, "player")) }
end

function J.OnXP()
    local s = J.session
    if not s then return end
    local xp, max, lvl = Num(Call(UnitXP, "player")), Num(Call(UnitXPMax, "player")), Num(Call(UnitLevel, "player"))
    if not xp then return end
    if s.lastXP then
        if lvl and s.lastLevel and lvl > s.lastLevel then
            s.xp = s.xp + math.max(0, (s.lastMax or 0) - s.lastXP) + xp     -- the rest of the old level, then the new
        elseif xp > s.lastXP then
            s.xp = s.xp + (xp - s.lastXP)
        end
    end
    s.lastXP, s.lastMax, s.lastLevel = xp, max, lvl
end

function J.Kill() if J.session then J.session.kills = J.session.kills + 1 end end

-- The session in numbers: gold gained (copper, may be negative), XP, kills, deaths, seconds.
function J.Stats()
    local s = J.session
    if not s then return nil end
    local money = Num(Call(GetMoney)) or s.money
    local secs = math.max(1, Now() - s.started)
    return { gold = money - s.money, xp = s.xp, kills = s.kills, deaths = s.deaths, seconds = secs,
             goldPerHour = (money - s.money) / secs * 3600, xpPerHour = s.xp / secs * 3600 }
end

local function MoneyText(c)
    local D = S.Bags and S.Bags.Data
    local sign = c < 0 and "-" or ""
    c = math.abs(math.floor(c))
    if D and D.MoneyString then return sign .. D.MoneyString(c) end
    return ("%s%dg %ds %dc"):format(sign, math.floor(c / 10000), math.floor(c / 100) % 100, c % 100)
end

function J.Report()
    local st = J.Stats()
    if not st then S.Print("No session yet.") return end
    local m = math.floor(st.seconds / 60)
    S.Print(("Session %dh %02dm: gold %s (%s per hour), XP %d (%d per hour), kills %d, deaths %d."):format(
        math.floor(m / 60), m % 60, MoneyText(st.gold), MoneyText(st.goldPerHour), st.xp, math.floor(st.xpPerHour), st.kills, st.deaths))
end

-------------------------------------------------------------------- loot history
local lootFrom   -- where the loot window was opened (the mob's name or the zone)

function J.History()
    if type(FormalizeDB) ~= "table" then return {} end
    FormalizeDB.lootHistory = FormalizeDB.lootHistory or {}
    return FormalizeDB.lootHistory
end

function J.AddLoot(who, item, count, from)
    local h = J.History()
    h[#h + 1] = { who = who, item = item, count = count or 1, from = from or "", at = (time and time()) or 0 }
    while #h > KEEP do table.remove(h, 1) end
    return h[#h]
end

-- Reads one loot line; returns who, item, count or nil.
function J.ParseLoot(msg)
    if type(msg) ~= "string" then return nil end
    local me = (Call(UnitName, "player")) or "You"
    local tries = {
        { LOOT_ITEM_SELF_MULTIPLE, "self", true }, { LOOT_ITEM_SELF, "self" },
        { LOOT_ITEM_PUSHED_SELF_MULTIPLE, "self", true }, { LOOT_ITEM_PUSHED_SELF, "self" },
        { LOOT_ITEM_MULTIPLE, "other", true }, { LOOT_ITEM, "other" },
    }
    for _, t in ipairs(tries) do
        local p = J.Pattern(t[1])
        if p then
            local a, b, c = msg:match(p)
            if a then
                if t[2] == "self" then return me, a, tonumber(b) or 1 end
                return a, b, tonumber(c) or 1
            end
        end
    end
    return nil
end

function J.OnLoot(msg)
    if IsSecret(msg) then return end
    local who, item, count = J.ParseLoot(msg)
    if who then return J.AddLoot(who, item, count, lootFrom or (Call(GetRealZoneText)) or "") end
end

function J.ListLoot(n)
    local h = J.History()
    n = math.max(1, math.min(tonumber(n) or 10, #h))
    if #h == 0 then S.Print("No loot yet.") return end
    S.Print("Last " .. n .. " loot:")
    for i = #h, math.max(1, #h - n + 1), -1 do
        local e = h[i]
        S.Line(("   %s %s%s  (%s)"):format(e.who, e.item, (e.count or 1) > 1 and (" x" .. e.count) or "", e.from ~= "" and e.from or "?"))
    end
end

-------------------------------------------------------------------- events
local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_LOGIN", "PLAYER_XP_UPDATE", "PLAYER_LEVEL_UP", "PLAYER_DEAD", "CHAT_MSG_LOOT",
                     "CHAT_MSG_COMBAT_XP_GAIN", "LOOT_OPENED", "LOOT_CLOSED" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", function(_, event, a1)
    if event == "PLAYER_LOGIN" then J.Start()
    elseif event == "PLAYER_XP_UPDATE" or event == "PLAYER_LEVEL_UP" then pcall(J.OnXP)
    elseif event == "PLAYER_DEAD" then if J.session then J.session.deaths = J.session.deaths + 1 end
    elseif event == "CHAT_MSG_LOOT" then pcall(J.OnLoot, a1)
    elseif event == "CHAT_MSG_COMBAT_XP_GAIN" then
        -- a kill, when the combat log isn't there to count it
        if not (S.CombatLogAllowed and S.CombatLogAllowed()) and not IsSecret(a1) then
            local p = J.Pattern(COMBATLOG_XPGAIN_FIRSTPERSON)
            if p and type(a1) == "string" and a1:match(p) then J.Kill() end
        end
    elseif event == "LOOT_OPENED" then
        local dead = Call(UnitIsDead, "target")
        local name = dead and Call(UnitName, "target")
        lootFrom = (not IsSecret(name) and name) or (Call(GetRealZoneText)) or nil
    elseif event == "LOOT_CLOSED" then
        local t = Now()
        if S.After then S.After(1, function() if Now() - t >= 0.9 then lootFrom = nil end end) end
    end
end)

-- killing blows by you (Kills.lua counts every kill for the guild line; this counts yours)
if S.Bindings and S.Bindings.CountKill then
    local count = S.Bindings.CountKill
    S.Bindings.CountKill = function(src, dst, flags)
        local me = Call(UnitGUID, "player")
        if src and me and not IsSecret(src) and src == me then J.Kill() end
        return count(src, dst, flags)
    end
end

if S.AddCommand then
    S.AddCommand({ "session", "stats" }, "|cff3a86d9/formalize session|r - gold, XP, kills and deaths this session", function() J.Report() end)
    S.AddCommand({ "loot" }, "|cff3a86d9/formalize loot [count]|r - who got what, and from where", function(rest) J.ListLoot(rest) end)
end
