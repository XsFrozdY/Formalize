-- Formalize: live values for texts, bars and other widgets.
--
-- Texts (format 2) are templates with {id} tokens, for example
--     "{uf.player.health.current} / {uf.player.health.max}"
-- The ids are the ones in Formalize Designer's objects/data/text_sources.txt. Every id
-- the client can provide is filled in live; an unknown or unsupported id shows
-- nothing. Bars (format 2) track an id from bar_sources.txt ("uf.target.health").
-- Format 1 bindings ("unit.health.percent") are turned into the same ids.
--
-- WoW Forever has "secret values": in some situations (combat, PvP) addon code
-- may not do math on health/power. Secrets can still be passed straight to
-- StatusBar:SetValue / SetMinMaxValues and FontString:SetFormattedText, so this
-- file never compares or calculates with a value that might be secret. Texts are
-- built as one format string plus arguments for that reason. Sliced bars use one
-- curve per slice (C_CurveUtil) with UnitHealthPercent / UnitPowerPercent, so the
-- game itself works out how full each slice is.

local S = Formalize
local B = {}
S.Bindings = B

B.pctIs100 = nil        -- does UnitHealthPercent return 0-100 (true) or 0-1 (false/nil)?
B.lastChat = ""

local function IsSecret(v)
    return type(v) ~= "nil" and issecretvalue ~= nil and issecretvalue(v) == true
end
B.IsSecret = IsSecret

---------------------------------------------------------------------------
-- Units
---------------------------------------------------------------------------
local VALID_UNIT = {
    player = true, target = true, focus = true, pet = true, vehicle = true,
    targettarget = true, focustarget = true,
}
for i = 1, 4 do VALID_UNIT["party" .. i] = true; VALID_UNIT["party" .. i .. "pet"] = true end
for i = 1, 40 do VALID_UNIT["raid" .. i] = true end
for i = 1, 8 do VALID_UNIT["boss" .. i] = true end
for i = 1, 5 do VALID_UNIT["arena" .. i] = true end

-- These units get no events of their own, so they are checked a few times a second.
local POLLED = { targettarget = true, focustarget = true }

function B.IsUnit(unit)
    return VALID_UNIT[unit] == true
end

---------------------------------------------------------------------------
-- Helpers that are safe with secret values
---------------------------------------------------------------------------
local function Short(v)
    if AbbreviateNumbers then
        local ok, s = pcall(AbbreviateNumbers, v)
        if ok and s ~= nil then return s end
    end
    return v
end
B.Short = Short

-- A curve that turns 0-1 into 0-100, for the *Percent functions.
local curve100
local function PercentCurve()
    if curve100 == nil then
        curve100 = false
        if C_CurveUtil and C_CurveUtil.CreateCurve then
            local ok, c = pcall(C_CurveUtil.CreateCurve)
            if ok and c then
                c:AddPoint(0, 0)
                c:AddPoint(1, 100)
                curve100 = c
            end
        end
    end
    return curve100 or nil
end

-- One curve per bar slice: 0 before the slice, 1 after it, linear inside it.
local sliceCurves = {}
local curvesOk = C_CurveUtil ~= nil and C_CurveUtil.CreateCurve ~= nil
local function SliceCurve(f0, f1)
    if not curvesOk then return nil end
    local key = f0 .. ":" .. f1
    local c = sliceCurves[key]
    if c == nil then
        local ok, made = pcall(C_CurveUtil.CreateCurve)
        if ok and made then
            made:AddPoint(0, 0)
            if f0 > 0 then made:AddPoint(f0, 0) end
            made:AddPoint(f1, 1)
            if f1 < 1 then made:AddPoint(1, 1) end
            c = made
        else
            c = false
            curvesOk = false
        end
        sliceCurves[key] = c
    end
    return c or nil
end

-- Returns a 0-100 percent (possibly secret), or nil if it can't be worked out.
local function Percent(pctCall, cur, max)
    if pctCall then
        if B.pctIs100 then return pctCall(nil) end
        local c = PercentCurve()
        if c then return pctCall(c) end
    end
    if IsSecret(cur) or IsSecret(max) then return nil end
    cur, max = tonumber(cur) or 0, tonumber(max) or 0
    if max <= 0 then return 0 end
    return cur / max * 100
end

-- Works out the scale of UnitHealthPercent once, while values aren't secret.
function B.DetectPercentScale()
    if B.pctIs100 ~= nil or not UnitHealthPercent then return end
    local ok, p = pcall(UnitHealthPercent, "player", true)
    if not ok or IsSecret(p) then return end
    local cur, max = UnitHealth("player"), UnitHealthMax("player")
    if IsSecret(cur) or IsSecret(max) or not max or max <= 0 or not p then return end
    local frac = cur / max
    if frac < 0.05 then return end
    B.pctIs100 = math.abs(p - frac * 100) < math.abs(p - frac)
    S.Debug("UnitHealthPercent scale: " .. (B.pctIs100 and "0-100" or "0-1"))
end

local function Num(v)   -- a plain number that is known not to be secret, else nil
    if IsSecret(v) then return nil end
    return tonumber(v)
end

-- Known to be dead (not a ghost, which has its health): a corpse gets no more health news, so nothing may wait for it.
local function IsDead(u)
    if not UnitIsDead then return false end
    local ok, dead = pcall(UnitIsDead, u)
    return ok and not IsSecret(dead) and dead == true
end

-- Known to be offline: the game no longer knows their health, so the bar stays full (as its own frames do).
local function IsAway(u)
    if not UnitIsConnected then return false end
    local ok, on = pcall(UnitIsConnected, u)
    return ok and not IsSecret(on) and on == false and UnitExists ~= nil and UnitExists(u) == true
end

local function HealthPctFn(u)
    return UnitHealthPercent and function(c) return UnitHealthPercent(u, true, c) end or nil
end
local function PowerPctFn(u)
    return UnitPowerPercent and function(c) return UnitPowerPercent(u, nil, false, c) end or nil
end

-- A setting (S.Config through Render.lua's helper), or its default.
local function Setting(key, default)
    local R = S.Render
    if R and R.Setting then return R.Setting(key, default) end
    return default
end
B.Setting = Setting

-- The two names of a unit. WoW Forever's characters have a first and a second name (the game gives them as
-- UnitName's two answers); everything else has one. second: nil when there is none.
function B.Names(u)
    if not UnitName or u == nil then return nil end
    local ok, first, second = pcall(UnitName, u)
    if not ok then return nil end
    if IsSecret(first) then
        if not IsSecret(second) and (second == nil or second == "") then second = nil end
        return first, second
    end
    if first == nil then return nil end
    local isPlayer = UnitIsPlayer and UnitIsPlayer(u)
    if not IsSecret(isPlayer) and not isPlayer then return first end
    if IsSecret(second) then return first, second end
    if type(second) ~= "string" or second == "" then
        local a, b = tostring(first):match("^%s*(%S+)%s+(%S.-)%s*$")   -- both in one answer
        if a then return a, b end
        return first
    end
    if #first > #second and first:sub(-#second) == second then return (first:sub(1, #first - #second):gsub("%s+$", "")), second end
    return first, second
end
local function Between()
    local c = Constants and Constants.CharacterNameSeparatorConsts
    local s = c and c.CHARACTERNAME_SURNAME_SEPARATOR
    return type(s) == "string" and s ~= "" and s or " "
end
-- A unit's name as a format and its values (secret names can't be joined, but can be shown).
function B.NameText(u, fmt)
    local first, second = B.Names(u)
    if not IsSecret(first) and first == nil then return "" end
    if not IsSecret(second) and second == nil then return "%s", first end
    local own = S.Render and S.Render.scope and S.Render.scope.FormalizeOwn
    if fmt == nil or fmt == "setting" or (own and own["names.format"]) then fmt = Setting("names.format", "full") end
    if fmt == "first" then return "%s", first end
    if fmt == "last" then return "%s", second end
    return "%s" .. Between():gsub("%%", "%%%%") .. "%s", first, second
end
-- The same as one plain text; a secret name: its first name as it is.
function B.NameOf(u, fmt)
    local f, a, b = B.NameText(u, fmt)
    if f == "" then return nil end
    if IsSecret(a) or IsSecret(b) then return a end
    return f:format(a, b)
end
-- Both names always, whatever the setting says (what is remembered of a player).
function B.FullName(u) return B.NameOf(u, "full") end

-- A player's name cut by names.format (or `fmt`: full / first / last). Forever names are
-- always "First Last". Secret names are passed through untouched.
function B.FormatName(name, fmt)
    if type(name) ~= "string" or IsSecret(name) then return name end
    local own = S.Render and S.Render.scope and S.Render.scope.FormalizeOwn
    if fmt == nil or fmt == "setting" or (own and own["names.format"]) then fmt = Setting("names.format", "full") end
    if fmt == "first" then return name:match("^%s*(%S+)") or name end
    if fmt == "last" then return name:match("^%s*%S+%s+(%S.-)%s*$") or name end
    return name
end

-- (unitframes.incomingheal / unitframes.shield off: no heals / shields on bars and texts)
local function IncomingHeal(u)
    if Setting("unitframes.incomingheal", true) == false then return nil end
    if UnitGetIncomingHeals then
        local ok, v = pcall(UnitGetIncomingHeals, u)
        if ok then return v end
    end
    return nil
end
-- Rested XP (nil when the setting xp.rested is off).
function B.Rested()
    if Setting("xp.rested", true) == false or not GetXPExhaustion then return nil end
    return Num(GetXPExhaustion())
end

-- The XP your finished quests give when you turn them in, nil when there is none. Looked up again only after the quest
-- log changed.
local turnin, looked = nil, false
local asked = {}
function B.TurnIn()
    if looked then return turnin end
    looked, turnin = true, nil
    local Q, sum = C_QuestLog, 0
    local function xp(id, index)
        if type(GetQuestLogRewardXP) ~= "function" then return 0 end
        local ok, v = pcall(GetQuestLogRewardXP, id)
        v = ok and Num(v) or nil
        -- (the game may not have the quest's rewards at hand yet: asked for once, the log tells when they are there)
        if (not v or v <= 0) and Q and Q.RequestLoadQuestByID and not asked[id] then asked[id] = true pcall(Q.RequestLoadQuestByID, id) end
        return v or 0
    end
    if Q and Q.GetNumQuestLogEntries and Q.GetInfo then
        for i = 1, Num(Q.GetNumQuestLogEntries()) or 0 do
            local q = Q.GetInfo(i)
            local id = type(q) == "table" and not q.isHeader and Num(q.questID)
            if id and id > 0 then
                local done = Q.ReadyForTurnIn and Q.ReadyForTurnIn(id) or Q.IsComplete and Q.IsComplete(id)
                if done and not (Q.IsFailed and Q.IsFailed(id)) then sum = sum + xp(id, i) end
            end
        end
    elseif GetNumQuestLogEntries and GetQuestLogTitle then
        for i = 1, Num(GetNumQuestLogEntries()) or 0 do
            local _, _, _, header, _, done, _, id = GetQuestLogTitle(i)
            id = Num(id)
            if not header and id and (done == 1 or done == true) then sum = sum + xp(id, i) end
        end
    end
    local cap = Num(GetMaxLevelForPlayerExpansion and GetMaxLevelForPlayerExpansion()) or Num(GetMaxPlayerLevel and GetMaxPlayerLevel())
    local level = Num(UnitLevel("player"))
    if sum > 0 and not (cap and level and cap > 0 and level >= cap) then turnin = sum end
    return turnin
end
B.XP_EVENTS = { "PLAYER_XP_UPDATE", "UPDATE_EXHAUSTION", "PLAYER_LEVEL_UP", "QUEST_LOG_UPDATE", "QUEST_TURNED_IN", "QUEST_REMOVED", "QUEST_DATA_LOAD_RESULT" }
do
    local ev = CreateFrame("Frame")   -- (made before every bar and text: it hears of it first)
    for _, e in ipairs(B.XP_EVENTS) do pcall(ev.RegisterEvent, ev, e) end
    ev:SetScript("OnEvent", function() looked = false end)
end
-- "  +1.2K (4%)" in green, "" when nothing waits.
function B.TurnInText()
    local xp, max = B.TurnIn(), Num(UnitXPMax("player"))
    if not xp or not max or max <= 0 then return "" end
    return ("|cff33d65a+%s (%.0f%%)|r"):format(B.Short and B.Short(xp) or tostring(xp), xp / max * 100)
end

local function Absorbs(u)
    if Setting("unitframes.shield", true) == false then return nil end
    if UnitGetTotalAbsorbs then
        local ok, v = pcall(UnitGetTotalAbsorbs, u)
        if ok then return v end
    end
    return nil
end

-- Classic-style clients may only have CastingInfo() / ChannelInfo() for the player.
local function Casting(u)
    if UnitCastingInfo then return UnitCastingInfo(u) end
    if CastingInfo and u == "player" then return CastingInfo() end
    return nil
end
local function Channeling(u)
    if UnitChannelInfo then return UnitChannelInfo(u) end
    if ChannelInfo and u == "player" then return ChannelInfo() end
    return nil
end

-- What you are busy with although the game calls it no cast: the minutes on a sleeping bag (one for each of its three
-- layers) and the minute at a camp fire. And a cast the game only announces, without telling more about it.
local doing, told = nil, nil
local BAG, BAG_BUFF, BAG_LAYERS, FIRE, FIRE_DONE = 1331671, 429959, 3, 1229739, 1229741
local function Plain(v) if type(v) ~= "nil" and not IsSecret(v) then return v end return nil end
local function Mine(id)
    local fn = C_UnitAuras and C_UnitAuras.GetPlayerAuraBySpellID
    if type(fn) ~= "function" then return nil end
    local ok, a = pcall(fn, id)
    return ok and type(a) == "table" and not IsSecret(a) and a or nil
end
local function SpellLook(id, name)
    local n = C_Spell and C_Spell.GetSpellName and Plain(C_Spell.GetSpellName(id)) or name
    return n, C_Spell and C_Spell.GetSpellTexture and Plain((C_Spell.GetSpellTexture(id))) or nil
end
local function LookAround()
    local now = GetTime() * 1000
    local bag = Mine(BAG)
    if bag then
        local buff = Mine(BAG_BUFF)
        local n = buff and tonumber(Plain(buff.applications)) or (buff and 1 or 0)
        if n >= BAG_LAYERS then doing = nil return end
        if not doing or doing.id ~= BAG then
            local name, icon = SpellLook(BAG, "Sleeping Bag")
            doing = { id = BAG, name = name, icon = icon, from = now, to = now + (BAG_LAYERS - n) * 60000 }
        end
        return
    end
    local fire, done = Mine(FIRE), Mine(FIRE_DONE)
    local ends, long = fire and tonumber(Plain(fire.expirationTime)), fire and tonumber(Plain(fire.duration))
    if ends and long and long > 0 and ends * 1000 > now then
        local got = done and tonumber(Plain(done.expirationTime)) and tonumber(Plain(done.duration)) and Plain(done.expirationTime) - Plain(done.duration) or nil
        if not got or got < ends - long then
            local name, icon = SpellLook(FIRE, Plain(fire.name) or "Camp Fire")
            doing = { id = FIRE, name = name, icon = Plain(fire.icon) or icon, from = (ends - long) * 1000, to = ends * 1000 }
            return
        end
    end
    doing = nil
end
B.LookAround = LookAround
do
    local ev = CreateFrame("Frame")
    for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "PLAYER_REGEN_DISABLED" }) do pcall(ev.RegisterEvent, ev, e) end
    local unit = ev.RegisterUnitEvent and function(e) pcall(ev.RegisterUnitEvent, ev, e, "player") end or function(e) pcall(ev.RegisterEvent, ev, e) end
    for _, e in ipairs({ "UNIT_AURA", "UNIT_SPELLCAST_START", "UNIT_SPELLCAST_CHANNEL_START", "UNIT_SPELLCAST_EMPOWER_START", "UNIT_SPELLCAST_STOP",
        "UNIT_SPELLCAST_CHANNEL_STOP", "UNIT_SPELLCAST_EMPOWER_STOP", "UNIT_SPELLCAST_FAILED", "UNIT_SPELLCAST_INTERRUPTED" }) do unit(e) end
    ev:SetScript("OnEvent", function(_, e, u, _, id)
        if e == "UNIT_AURA" then
            if u == "player" and not InCombatLockdown() then LookAround() end
        elseif e == "PLAYER_ENTERING_WORLD" then doing, told = nil, nil LookAround()
        elseif e == "PLAYER_REGEN_DISABLED" then doing = nil
        elseif u == "player" then
            told = nil
            id = tonumber(Plain(id))
            if e:sub(-6) == "_START" and id then
                local name, icon = SpellLook(id, nil)
                local info = C_Spell and C_Spell.GetSpellInfo and C_Spell.GetSpellInfo(id)
                local long = type(info) == "table" and tonumber(Plain(info.castTime)) or 0
                local now = GetTime() * 1000
                if name then told = { name = name, icon = icon, from = now, to = now + long, channel = e ~= "UNIT_SPELLCAST_START" } end
            end
        end
    end)
end

-- name, startMS, endMS, isChannel, icon of what the unit is casting, or nil.
-- (type() is used instead of a truth test, so a secret name still counts as casting.)
local function CastInfo(u)
    local name, _, icon, startMS, endMS = Casting(u)
    if type(name) ~= "nil" then return name, startMS, endMS, false, icon end
    name, _, icon, startMS, endMS = Channeling(u)
    if type(name) ~= "nil" then return name, startMS, endMS, true, icon end
    if u == "player" then
        local d = told or doing
        -- (an announced cast that never said it ended is over when its time is; one without a time waits for the word)
        if d and d == told and d.to > d.from and GetTime() * 1000 > d.to + 250 then told, d = nil, doing end
        if d and d ~= told and GetTime() * 1000 > d.to + 1000 then doing, d = nil, nil end
        if d then return d.name, d.from, d.to, d.channel == true, d.icon end
    end
    return nil
end
B.CastInfo = CastInfo

-- The game's own clock of a cast (its times are secret while others cast in a fight): it tells how far the cast is
-- without the addon ever reading it. A channel runs backwards.
local function CastClock(u, channel)
    local fn = channel and UnitChannelDuration or UnitCastingDuration
    if type(fn) ~= "function" then return nil end
    local ok, d = pcall(fn, u)
    return ok and type(d) ~= "nil" and d or nil
end
local function ClockShare(d, channel)
    local ok, v = pcall(channel and d.GetRemainingPercent or d.GetElapsedPercent, d)
    if ok then return v end
end
local function ClockFn(d, channel)
    local fn = channel and d.EvaluateRemainingPercent or d.EvaluateElapsedPercent
    if type(fn) ~= "function" then return nil end
    return function(curve) return fn(d, curve) end
end
B.ClockShare, B.ClockFn = ClockShare, ClockFn

-- The game's own clock of a buff or debuff whose times it keeps secret, or nil.
function B.AuraClock(u, auraID)
    local fn = C_UnitAuras and C_UnitAuras.GetAuraDuration
    if type(fn) ~= "function" or type(auraID) == "nil" then return nil end
    local ok, d = pcall(fn, u, auraID)
    return ok and type(d) ~= "nil" and d or nil
end

-- Lets the game write a clock's time left into a text (which nobody here may read). d = nil: the text is ours again.
-- Returns whether the game writes it.
local clockTexts, clockFormat = setmetatable({}, { __mode = "k" }), nil
local function ClockFormat()
    if clockFormat ~= nil then return clockFormat or nil end
    clockFormat = false
    local near = Enum and Enum.NumericRuleFormatRounding and Enum.NumericRuleFormatRounding.Nearest
    if near == nil or not (C_StringUtil and C_StringUtil.CreateNumericRuleFormatter) then return nil end
    local ok, f = pcall(C_StringUtil.CreateNumericRuleFormatter)
    if ok and f and pcall(f.SetBreakpoints, f, {
        { threshold = 0, format = "%.1f", rounding = near },
        { threshold = 10, format = "%d", step = 1, rounding = near },
        { threshold = 60, format = "%dm", step = 60, rounding = near, components = { { div = 60 } } },
        { threshold = 3600, format = "%dh", step = 3600, rounding = near, components = { { div = 3600 } } },
    }) then clockFormat = f end
    return clockFormat or nil
end
B.ClockFormat = ClockFormat
function B.ClockText(fs, d)
    local t = clockTexts[fs]
    if not d then
        if t and t.on then t.on = false pcall(t.bind.SetEnabled, t.bind, false) end
        return false
    end
    if t == nil then
        t = {}
        clockTexts[fs] = t
        local fmt = C_DurationUtil and C_DurationUtil.CreateDurationTextBinding and ClockFormat()
        if fmt then
            local ok, b = pcall(C_DurationUtil.CreateDurationTextBinding)
            if ok and b and pcall(b.SetFontString, b, fs) and pcall(b.SetFormatter, b, fmt) then
                pcall(b.SetUpdateInterval, b, 0.1)
                pcall(b.SetExpiredText, b, "")
                pcall(b.SetZeroDurationText, b, "")
                t.bind = b
            end
        end
    end
    if not t.bind then return false end
    t.on = pcall(t.bind.SetDuration, t.bind, d) and pcall(t.bind.SetEnabled, t.bind, true)
    return t.on
end

-- Combo points on the target (maybe secret). The game's own count changes with the target at once; the power of that
-- name follows later, so it is only asked where the count is missing.
local COMBO = Enum and Enum.PowerType and Enum.PowerType.ComboPoints or 4
function B.ComboPoints()
    if GetComboPoints then
        local ok, c = pcall(GetComboPoints, "player", "target")
        if ok and type(c) ~= "nil" then return c end
    end
    local ok, c = pcall(UnitPower, "player", COMBO)
    return ok and c or 0
end
B.COMBO_EVENTS = { "UNIT_POWER_UPDATE", "UNIT_POWER_FREQUENT", "UNIT_MAXPOWER", "PLAYER_TARGET_CHANGED", "COMBO_TARGET_CHANGED", "UNIT_COMBO_POINTS" }
-- How bright pip i of n is, worked out by the game: `on` with that many points, else `off`. nil = can't say.
local comboCurves = {}
function B.ComboAlpha(i, n, on, off)
    if not (UnitPowerPercent and C_CurveUtil and C_CurveUtil.CreateCurve) then return nil end
    local key = i .. ":" .. n .. ":" .. on .. ":" .. off
    local c = comboCurves[key]
    if c == nil then
        local ok, made = pcall(C_CurveUtil.CreateCurve)
        c = ok and made or false
        if c then
            c:AddPoint(0, off)
            c:AddPoint((i - 0.6) / n, off)
            c:AddPoint((i - 0.4) / n, on)
            c:AddPoint(1, on)
        end
        comboCurves[key] = c
    end
    if not c then return nil end
    local ok, v = pcall(UnitPowerPercent, "player", COMBO, false, c)
    if ok then return v end
end

-- The hunter pet's mood: 1 unhappy, 2 content, 3 happy; nil without such a pet.
function B.PetMood()
    if HasPetUI then
        local ok, _, hunters = pcall(HasPetUI)
        if ok and not IsSecret(hunters) and not hunters then return nil end
    end
    local fn = C_PetInfo and C_PetInfo.GetPetHappiness or GetPetHappiness
    if not fn then return nil end
    local ok, h = pcall(fn)
    return ok and Num(h) or nil
end

-- The part of a cast that latency eats (the Lag Bar), as a share of the cast, 0..1.
local function LagFraction(durationMS)
    if not durationMS or durationMS <= 0 or not GetNetStats then return 0 end
    local _, _, home, world = GetNetStats()
    local ms = Num(world)
    if not ms or ms <= 0 then ms = Num(home) or 0 end
    local f = ms / durationMS
    if f < 0 then f = 0 elseif f > 1 then f = 1 end
    return f
end

local function Threat(u)
    if not UnitDetailedThreatSituation then return nil end
    -- an enemy: your threat on it; a friend: theirs on the enemy you fight (a targeted friend: yours)
    local T = S.ThreatMeter
    if S.Extras.Is(UnitCanAttack, "player", u) then return (T.Of("player", u)) end
    local mob = T.Mob()
    if not mob then return nil end
    return (T.Of(u == "target" and "player" or u, mob))
end

local CLASSIFICATION = { elite = "Elite", rareelite = "Rare Elite", rare = "Rare", worldboss = "Boss" }

local function Money()
    local m = GetMoney and Num(GetMoney()) or nil
    if not m then return "" end
    local g = math.floor(m / 10000)
    local s = math.floor((m % 10000) / 100)
    local c = m % 100
    if g > 0 then return "%dg %ds %dc", g, s, c end
    if s > 0 then return "%ds %dc", s, c end
    return "%dc", c
end

---------------------------------------------------------------------------
-- Text tokens. Each function returns a format piece and its arguments.
-- Unit tokens are "uf.<unit>.<name>"; the function gets the unit.
---------------------------------------------------------------------------
local UNIT_EVENTS_HEALTH = { "UNIT_HEALTH", "UNIT_MAXHEALTH", "UNIT_MAX_HEALTH_MODIFIERS_CHANGED", "UNIT_CONNECTION" }
local UNIT_EVENTS_POWER = { "UNIT_POWER_FREQUENT", "UNIT_MAXPOWER", "UNIT_DISPLAYPOWER" }
local UNIT_EVENTS_PRED = { "UNIT_HEALTH", "UNIT_MAXHEALTH", "UNIT_HEAL_PREDICTION", "UNIT_ABSORB_AMOUNT_CHANGED",
    "UNIT_MAX_HEALTH_MODIFIERS_CHANGED", "UNIT_CONNECTION", "UNIT_FACTION" }
-- (kept with the saved settings: a picture or a cast that fails in the game can be looked up afterwards)
do
    local out = CreateFrame("Frame")
    pcall(out.RegisterEvent, out, "PLAYER_LOGOUT")
    out:SetScript("OnEvent", function()
        if type(FormalizeDB) == "table" and S.Render and S.Render.client then FormalizeDB.client = S.Render.client end
    end)
end
local UNIT_EVENTS_CAST = { "UNIT_SPELLCAST_START", "UNIT_SPELLCAST_STOP", "UNIT_SPELLCAST_FAILED",
    "UNIT_SPELLCAST_INTERRUPTED", "UNIT_SPELLCAST_DELAYED", "UNIT_SPELLCAST_CHANNEL_START",
    "UNIT_SPELLCAST_CHANNEL_STOP", "UNIT_SPELLCAST_CHANNEL_UPDATE" }
B.CAST_EVENTS = {}
for _, e in ipairs(UNIT_EVENTS_CAST) do B.CAST_EVENTS[e] = true end
local UNIT_EVENTS_THREAT = { "UNIT_THREAT_LIST_UPDATE", "UNIT_THREAT_SITUATION_UPDATE" }

local function PercentPiece(pct)
    if not IsSecret(pct) and pct == nil then return "" end
    return "%.0f%%", pct
end

local function FullPiece(cur, max, pct)
    if not IsSecret(pct) and pct == nil then return "%s / %s", Short(cur), Short(max) end
    return "%s / %s (%.0f%%)", Short(cur), Short(max), pct
end

-- Addition.md, the guild line: a player shows their guild, an NPC its title (<Bread Vendor>), and a
-- mob (any reaction, any level) how many of it you have killed in total.
local function NpcId(guid)
    if type(guid) ~= "string" or IsSecret(guid) then return nil end
    local kind, _, _, _, _, id = strsplit("-", guid)
    if kind == "Creature" or kind == "Vehicle" then return tonumber(id) end
    return nil
end
B.NpcId = NpcId
function B.KillCount(u)
    local id = NpcId(UnitGUID and UnitGUID(u))
    local db = FormalizeDB and FormalizeDB.kills
    return id and db and db[id] or 0
end
-- counted from the combat log: a killing blow by you, your pet or your group
function B.CountKill(sourceGUID, destGUID, sourceFlags)
    local id = NpcId(destGUID)
    if not id or not FormalizeDB then return end
    local mine = sourceGUID == (UnitGUID and UnitGUID("player")) or sourceGUID == (UnitGUID and UnitGUID("pet"))
    if not mine and sourceFlags and S.CombatFlag("Party") and bit and bit.band then
        mine = bit.band(sourceFlags, (S.CombatFlag("Mine") or 1) + S.CombatFlag("Party") + (S.CombatFlag("Raid") or 0)) ~= 0
    end
    if not mine then return end
    FormalizeDB.kills = FormalizeDB.kills or {}
    FormalizeDB.kills[id] = (FormalizeDB.kills[id] or 0) + 1
    if B.RefreshAll then pcall(B.RefreshAll) end
end
-- an NPC's title: the tooltip line under its name, when it isn't the "Level ..." line
local function NpcTitle(u)
    local lines
    if C_TooltipInfo and C_TooltipInfo.GetUnit then
        local d = C_TooltipInfo.GetUnit(u)
        lines = d and d.lines
    end
    local second
    if lines and lines[2] then second = lines[2].leftText
    elseif GameTooltip and GameTooltip.SetUnit and GameTooltipTextLeft2 then
        local tip = B.scanTip
        if not tip then
            tip = CreateFrame("GameTooltip", "FormalizeScanTip", nil, "GameTooltipTemplate")
            B.scanTip = tip
        end
        tip:SetOwner(WorldFrame, "ANCHOR_NONE")
        tip:SetUnit(u)
        local fs = _G["FormalizeScanTipTextLeft2"]
        second = fs and fs:GetText()
        tip:Hide()
    end
    if type(second) ~= "string" or IsSecret(second) or second == "" then return nil end
    local lvl = (LEVEL or "Level")
    if second:find("^" .. lvl) or second:find("^%%" .. lvl) then return nil end
    return second
end
B.NpcTitle = NpcTitle
local function XPOf(u)   -- the player's or the pet's XP: cur, max
    if u == "pet" then
        if GetPetExperience then return GetPetExperience() end
        return nil, nil
    end
    return UnitXP("player"), UnitXPMax("player")
end
B.XPOf = XPOf

local UNIT_TOKENS = {
    -- w = the text widget: its nameFormat (text.name) or the setting names.format cuts player names
    name = { events = { "UNIT_NAME_UPDATE" }, fn = function(u, w)
        return B.NameText(u, w and w.nameFormat)
    end },
    guild = { events = { "UNIT_NAME_UPDATE", "PLAYER_GUILD_UPDATE" }, poll = "slow", fn = function(u)
        if Setting("unitframes.guild", true) == false then return "" end
        local isPlayer = UnitIsPlayer and UnitIsPlayer(u)
        if IsSecret(isPlayer) or isPlayer or not UnitExists(u) then
            local g = GetGuildInfo and GetGuildInfo(u)
            if not IsSecret(g) and (g == nil or g == "") then return "" end
            return "<%s>", g
        end
        local title = NpcTitle(u)
        if title then return "<%s>", title end
        -- a mob: the total you have killed (pets and companions show nothing)
        if UnitPlayerControlled and UnitPlayerControlled(u) then return "" end
        if not NpcId(UnitGUID and UnitGUID(u)) then return "" end
        return "Kills: %s", B.KillCount(u)
    end },
    -- the owner of a pet (the player, for your own pet)
    owner = { events = { "UNIT_PET", "UNIT_NAME_UPDATE" }, fn = function(u)
        local owner
        if u == "pet" then owner = "player"
        elseif u:find("^partypet") then owner = "party" .. u:sub(9)
        elseif u:find("^raidpet") then owner = "raid" .. u:sub(8) end
        if not owner or not UnitExists(u) then return "" end
        return B.NameText(owner)
    end },
    level = { events = { "UNIT_LEVEL", "PLAYER_LEVEL_UP" }, fn = function(u)
        local lvl = UnitLevel(u)
        if not IsSecret(lvl) and (lvl == nil or lvl < 1) then return "??" end
        return "%s", lvl
    end },
    class = { events = { "UNIT_NAME_UPDATE" }, fn = function(u)
        local c = UnitClass and UnitClass(u)
        if not IsSecret(c) and c == nil then return "" end
        return "%s", c
    end },
    race = { events = { "UNIT_NAME_UPDATE" }, fn = function(u)
        local r
        if UnitIsPlayer and UnitIsPlayer(u) then r = UnitRace and UnitRace(u)
        else r = UnitCreatureType and UnitCreatureType(u) end
        if not IsSecret(r) and r == nil then return "" end
        return "%s", r
    end },
    classification = { events = { "UNIT_CLASSIFICATION_CHANGED" }, fn = function(u)
        local c = UnitClassification and UnitClassification(u)
        if IsSecret(c) then return "" end
        local label = CLASSIFICATION[c or ""]
        if not label then return "" end
        return "%s", label
    end },

    health = { events = UNIT_EVENTS_HEALTH, fn = function(u) return "%s / %s", Short(UnitHealth(u)), Short(UnitHealthMax(u)) end },
    ["health.current"] = { events = UNIT_EVENTS_HEALTH, fn = function(u) return "%s", Short(UnitHealth(u)) end },
    ["health.max"] = { events = UNIT_EVENTS_HEALTH, fn = function(u) return "%s", Short(UnitHealthMax(u)) end },
    ["health.percent"] = { events = UNIT_EVENTS_HEALTH, fn = function(u)
        if IsDead(u) then return PercentPiece(0) end
        return PercentPiece(Percent(HealthPctFn(u), UnitHealth(u), UnitHealthMax(u)))
    end },
    ["health.full"] = { events = UNIT_EVENTS_HEALTH, fn = function(u)
        local cur, max = UnitHealth(u), UnitHealthMax(u)
        return FullPiece(cur, max, Percent(HealthPctFn(u), cur, max))
    end },
    ["health.deficit"] = { events = UNIT_EVENTS_HEALTH, fn = function(u)
        if UnitHealthMissing then
            local ok, m = pcall(UnitHealthMissing, u)
            if ok and IsSecret(m) then return "-%s", Short(m) end
            if ok and tonumber(m) then
                if m <= 0 then return "" end
                return "-%s", Short(m)
            end
        end
        local cur, max = Num(UnitHealth(u)), Num(UnitHealthMax(u))
        if not cur or not max or max - cur <= 0 then return "" end
        return "-%s", Short(max - cur)
    end },

    power = { events = UNIT_EVENTS_POWER, fn = function(u) return "%s / %s", Short(UnitPower(u)), Short(UnitPowerMax(u)) end },
    ["power.current"] = { events = UNIT_EVENTS_POWER, fn = function(u) return "%s", Short(UnitPower(u)) end },
    ["power.max"] = { events = UNIT_EVENTS_POWER, fn = function(u) return "%s", Short(UnitPowerMax(u)) end },
    ["power.percent"] = { events = UNIT_EVENTS_POWER, fn = function(u)
        return PercentPiece(Percent(PowerPctFn(u), UnitPower(u), UnitPowerMax(u)))
    end },
    ["power.full"] = { events = UNIT_EVENTS_POWER, fn = function(u)
        local cur, max = UnitPower(u), UnitPowerMax(u)
        return FullPiece(cur, max, Percent(PowerPctFn(u), cur, max))
    end },

    heal = { events = UNIT_EVENTS_PRED, fn = function(u)
        local h = IncomingHeal(u)
        if IsSecret(h) then return "+%s", Short(h) end
        h = tonumber(h)
        if not h or h <= 0 then return "" end
        return "+%s", Short(h)
    end },
    ["heal.percent"] = { events = UNIT_EVENTS_PRED, fn = function(u)
        local cur, max, h = Num(UnitHealth(u)), Num(UnitHealthMax(u)), Num(IncomingHeal(u))
        if not cur or not max or max <= 0 or not h then return "" end
        return "%.0f%%", math.min(100, (cur + h) / max * 100)
    end },
    absorb = { events = UNIT_EVENTS_PRED, fn = function(u)
        local a = Absorbs(u)
        if IsSecret(a) then return "%s", Short(a) end
        a = tonumber(a)
        if not a or a <= 0 then return "" end
        return "%s", Short(a)
    end },
    ["absorb.percent"] = { events = UNIT_EVENTS_PRED, fn = function(u)
        local cur, max = Num(UnitHealth(u)), Num(UnitHealthMax(u))
        local h, a = Num(IncomingHeal(u)) or 0, Num(Absorbs(u))
        if not cur or not max or max <= 0 or not a then return "" end
        return "%.0f%%", math.min(100, (cur + h + a) / max * 100)
    end },

    cast = { events = UNIT_EVENTS_CAST, fn = function(u)
        local name = CastInfo(u)
        if type(name) == "nil" then return "" end
        return "%s", name
    end },
    ["cast.percent"] = { events = UNIT_EVENTS_CAST, poll = "frame", fn = function(u)
        local name, startMS, endMS, channel = CastInfo(u)
        startMS, endMS = Num(startMS), Num(endMS)
        if type(name) == "nil" then return "" end
        if not startMS or not endMS then
            local d, c = CastClock(u, channel), PercentCurve()
            local fn = d and c and ClockFn(d, channel)
            local ok, share = pcall(fn or error, c)
            if fn and ok and type(share) ~= "nil" then return "%.0f%%", share end
            return ""
        end
        if endMS <= startMS then return "" end
        local f = (GetTime() * 1000 - startMS) / (endMS - startMS)
        if f < 0 then f = 0 elseif f > 1 then f = 1 end
        if channel then f = 1 - f end
        return "%.0f%%", f * 100
    end },
    ["cast.time"] = { events = UNIT_EVENTS_CAST, poll = "frame", fn = function(u)
        local name, _, endMS, channel = CastInfo(u)
        endMS = Num(endMS)
        if type(name) == "nil" then return "" end
        if not endMS then
            local d = CastClock(u, channel)
            local ok, left = pcall(function() return d:GetRemainingDuration() end)
            if ok and type(left) ~= "nil" then return "%.2f", left end
            return ""
        end
        local left = endMS / 1000 - GetTime()
        if left <= 0 then return "" end
        return "%.2f", left   -- (counts on with every picture, as smoothly as the health and resource numbers)
    end },
    threat = { events = UNIT_EVENTS_THREAT, poll = "slow", fn = function(u)
        local t = Threat(u)
        if not IsSecret(t) and t == nil then return "" end
        return "%.0f%%", t
    end },

    xp = { events = { "PLAYER_XP_UPDATE", "PLAYER_LEVEL_UP", "UNIT_PET_EXPERIENCE" }, fn = function(u)
        local cur, max = XPOf(u)
        if not Num(max) or Num(max) == 0 then return "" end
        return "%s / %s", Short(cur), Short(max)
    end },
    ["xp.percent"] = { events = { "PLAYER_XP_UPDATE", "PLAYER_LEVEL_UP", "UNIT_PET_EXPERIENCE" }, fn = function(u)
        local cur, max = XPOf(u)
        cur, max = Num(cur), Num(max)
        if not cur or not max or max <= 0 then return "" end
        return "%.1f%%", cur / max * 100
    end },
    -- "27.4K / 100K (27.4%)  Rested 15K (15%)" (the rested part only while there is rested XP)
    ["xp.turnin"] = { events = B.XP_EVENTS, fn = function()
        local t = B.TurnInText()
        if t == "" then return "" end
        return "%s", t
    end },
    ["xp.full"] = { events = B.XP_EVENTS, fn = function()
        local cur, max = Num(UnitXP("player")), Num(UnitXPMax("player"))
        if not cur or not max or max <= 0 then return "" end
        local r, t = Num(B.Rested()), B.TurnInText()
        if t ~= "" then t = "  " .. t end
        if r and r > 0 then
            return "%s / %s (%.1f%%)%s  Rested %s (%d%%)", Short(cur), Short(max), cur / max * 100, t, Short(r),
                math.floor(r / max * 100 + 0.5)
        end
        return "%s / %s (%.1f%%)%s", Short(cur), Short(max), cur / max * 100, t
    end },
    ["xp.rested.percent"] = { events = { "PLAYER_XP_UPDATE", "UPDATE_EXHAUSTION", "PLAYER_LEVEL_UP" }, fn = function()
        local max, r = Num(UnitXPMax("player")), Num(B.Rested())
        if not r or r <= 0 or not max or max <= 0 then return "" end
        return "%d%%", math.floor(r / max * 100 + 0.5)
    end },
    ["xp.rested"] = { events = { "PLAYER_XP_UPDATE", "UPDATE_EXHAUSTION", "PLAYER_LEVEL_UP" }, fn = function()
        local r = B.Rested()
        if not r or r <= 0 then return "" end
        return "+%s", Short(r)
    end },
    money = { events = { "PLAYER_MONEY" }, fn = function() return Money() end },
    combo = { events = B.COMBO_EVENTS, fn = function()
        local c = B.ComboPoints()
        if IsSecret(c) then return "%s", c end
        if not tonumber(c) or c <= 0 then return "" end
        return "%d", c
    end },
}
-- Format 1 names
UNIT_TOKENS["health.value"] = UNIT_TOKENS.health
UNIT_TOKENS["power.value"] = UNIT_TOKENS.power
UNIT_TOKENS["xp.current"] = { events = { "PLAYER_XP_UPDATE" }, fn = function() return "%s", Short(UnitXP("player")) end }

local function TrackedQuest()
    if C_QuestLog and C_QuestLog.GetQuestIDForQuestWatchIndex then
        local ok, id = pcall(C_QuestLog.GetQuestIDForQuestWatchIndex, 1)
        if ok and id then return id end
    end
    return nil
end

local TOKENS = {
    text = { fn = function() return "" end },
    ["chat.tab"] = { events = { "UPDATE_CHAT_WINDOWS" }, poll = "slow", fn = function()
        local f = SELECTED_CHAT_FRAME or DEFAULT_CHAT_FRAME
        local name = f and f.name
        if (not name or name == "") and f and GetChatWindowInfo and f.GetID then name = GetChatWindowInfo(f:GetID()) end
        if not name then return "" end
        return "%s", name
    end },
    ["chat.channel"] = { poll = "slow", fn = function()
        local eb = (type(ChatFrameUtil) == "table" and ChatFrameUtil.GetActiveWindow and ChatFrameUtil.GetActiveWindow()) or (ChatEdit_GetActiveWindow and ChatEdit_GetActiveWindow()) or (DEFAULT_CHAT_FRAME and DEFAULT_CHAT_FRAME.editBox)
        if not eb or not eb.GetAttribute then return "" end
        local chatType = eb:GetAttribute("chatType")
        if chatType == "CHANNEL" and GetChannelName then
            local target = eb:GetAttribute("channelTarget")
            local id, name = GetChannelName(target or 0)
            if id and name then return "[%s. %s]", id, name end
        end
        local label = chatType and _G[chatType]
        if type(label) ~= "string" then return "" end
        return "[%s]", label
    end },
    ["chat.last"] = { events = { "CHAT_MSG_SAY" }, fn = function()
        if B.lastChat == "" then return "" end
        return "%s", B.lastChat
    end },
    ["quest.title"] = { events = { "QUEST_LOG_UPDATE", "QUEST_WATCH_LIST_CHANGED" }, poll = "slow", fn = function()
        local id = TrackedQuest()
        if id and C_QuestLog.GetTitleForQuestID then
            local t = C_QuestLog.GetTitleForQuestID(id)
            if t then return "%s", t end
        end
        if GetQuestIndexForWatch and GetQuestLogTitle then
            local index = GetQuestIndexForWatch(1)
            if index then
                local t = GetQuestLogTitle(index)
                if t then return "%s", t end
            end
        end
        return ""
    end },
    ["quest.objective"] = { events = { "QUEST_LOG_UPDATE", "QUEST_WATCH_LIST_CHANGED" }, poll = "slow", fn = function()
        local id = TrackedQuest()
        if id and C_QuestLog.GetQuestObjectives then
            local obj = C_QuestLog.GetQuestObjectives(id)
            if type(obj) == "table" then
                for _, o in ipairs(obj) do
                    if o.text and not o.finished then return "%s", o.text end
                end
                if obj[1] and obj[1].text then return "%s", obj[1].text end
            end
        end
        if GetQuestIndexForWatch and GetQuestLogLeaderBoard then
            local index = GetQuestIndexForWatch(1)
            if index then
                local t = GetQuestLogLeaderBoard(1, index)
                if t then return "%s", t end
            end
        end
        return ""
    end },
    ["quest.count"] = { events = { "QUEST_LOG_UPDATE" }, poll = "slow", fn = function()
        local n
        if C_QuestLog and C_QuestLog.GetNumQuestLogEntries then
            local _, quests = C_QuestLog.GetNumQuestLogEntries()
            n = quests
        elseif GetNumQuestLogEntries then
            local _, quests = GetNumQuestLogEntries()
            n = quests
        end
        if not n then return "" end
        local max = (C_QuestLog and C_QuestLog.GetMaxNumQuestsCanAccept and C_QuestLog.GetMaxNumQuestsCanAccept())
            or MAX_QUESTS or 25
        return "%d/%d", n, max
    end },
    ["map.zone"] = { events = { "ZONE_CHANGED_NEW_AREA", "ZONE_CHANGED", "PLAYER_ENTERING_WORLD" }, fn = function()
        return "%s", GetZoneText and GetZoneText() or ""
    end },
    ["map.subzone"] = { events = { "ZONE_CHANGED", "ZONE_CHANGED_INDOORS", "ZONE_CHANGED_NEW_AREA" }, fn = function()
        local s = GetSubZoneText and GetSubZoneText() or ""
        if s == "" and GetMinimapZoneText then s = GetMinimapZoneText() or "" end
        return "%s", s
    end },
    ["minimap.zone"] = { events = { "ZONE_CHANGED", "ZONE_CHANGED_INDOORS", "ZONE_CHANGED_NEW_AREA" }, fn = function()
        return "%s", GetMinimapZoneText and GetMinimapZoneText() or ""
    end },
    ["map.coords"] = { poll = "fast", fn = function()
        if C_Map and C_Map.GetBestMapForUnit and C_Map.GetPlayerMapPosition then
            local map = S.PlayerMap()
            local pos = map and C_Map.GetPlayerMapPosition(map, "player")
            if pos and pos.GetXY then
                local x, y = pos:GetXY()
                if x and y and not IsSecret(x) and (x > 0 or y > 0) then return "%.1f, %.1f", x * 100, y * 100 end
            end
            return ""
        end
        if GetPlayerMapPosition then
            local x, y = GetPlayerMapPosition("player")
            if x and y and (x > 0 or y > 0) then return "%.1f, %.1f", x * 100, y * 100 end
        end
        return ""
    end },
    ["clock.time"] = { poll = "slow", fn = function() return "%s", date and date("%H:%M") or "" end },
    ["clock.date"] = { poll = "slow", fn = function() return "%s", date and date("%d %b") or "" end },
    -- meters (Meter.lua)
    ["meter.dps"] = { events = { "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED" }, poll = "slow", fn = function()
        if S.Meter then return S.Meter.TextDps() end
        return ""
    end },
    ["meter.top"] = { events = { "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED" }, poll = "slow", fn = function(_, w)
        if S.Meter then return S.Meter.TextTop(w) end
        return ""
    end },
    ["meter.title"] = { poll = "slow", fn = function(_, w)
        if S.Meter then return S.Meter.TextTitle(w) end
        return "%s", "Current Damage"
    end },
    ["threat.percent"] = { events = UNIT_EVENTS_THREAT, poll = "slow", fn = function()
        if not UnitExists("target") then return "" end
        local t = Threat("target")
        if not IsSecret(t) and t == nil then return "" end
        return "%.0f%%", t
    end },
    ["threat.tank"] = { events = UNIT_EVENTS_THREAT, poll = "slow", fn = function()
        if not UnitExists("target") or not UnitDetailedThreatSituation then return "" end
        local first = S.ThreatMeter.Group(S.ThreatMeter.Mob())[1]
        if first and first.tanking then return B.NameText(first.unit) end
        return ""
    end },
    ["system.fps"] = { poll = "fast", fn = function() return "%.0f fps", GetFramerate and GetFramerate() or 0 end },
    ["system.latency"] = { poll = "slow", fn = function()
        if not GetNetStats then return "" end
        local _, _, home, world = GetNetStats()
        return "%d ms", world or home or 0
    end },
    ["bags.money"] = { events = { "PLAYER_MONEY" }, poll = "slow", fn = function()
        if S.Bags and S.Bags.MoneyText then return "%s", S.Bags.MoneyText() end
        return Money()
    end },
    ["bags.free"] = { events = { "BAG_UPDATE" }, poll = "slow", fn = function()
        local total, free = B.BagSpace()
        if total <= 0 then return "" end
        return "%d/%d", free, total
    end },
}
TOKENS["chat.last"].events = { "CHAT_MSG_SAY", "CHAT_MSG_YELL", "CHAT_MSG_GUILD", "CHAT_MSG_PARTY",
    "CHAT_MSG_PARTY_LEADER", "CHAT_MSG_RAID", "CHAT_MSG_RAID_LEADER", "CHAT_MSG_WHISPER", "CHAT_MSG_CHANNEL",
    "CHAT_MSG_INSTANCE_CHAT" }
local CHAT_EVENTS = {}
for _, e in ipairs(TOKENS["chat.last"].events) do CHAT_EVENTS[e] = true end

-- Returns the token definition and unit for an id, or nil for ids this addon can't show.
-- {setting:<key>}: the label of a setting (S.Config), refreshed when any setting changes.
local settingDefs = {}
B.settingTexts = {}
local function SettingDef(key)
    local d = settingDefs[key]
    if not d then
        d = { setting = key, fn = function()
            local label = ""
            if S.Config and S.Config.Label then
                local ok, s = pcall(S.Config.Label, key)
                if ok and s ~= nil then label = tostring(s) end
            end
            return "%s", label
        end }
        settingDefs[key] = d
    end
    return d
end

function B.ParseId(id)
    if type(id) ~= "string" then return nil end
    local settingKey = id:match("^setting:(.+)$")
    if settingKey then return SettingDef(settingKey), nil end
    local unit, rest = id:match("^uf%.([%w]+)%.(.+)$")
    if unit then
        if unit == "raid" then unit = "raid1" end
        if not VALID_UNIT[unit] then return nil end
        return UNIT_TOKENS[rest], unit
    end
    return TOKENS[id], nil
end

---------------------------------------------------------------------------
-- Bar sources: return cur, max, heal, absorb, pctFn, extra (cur/max may be secret).
-- extra (optional, reused between calls): cast bars { casting, channel, duration },
-- XP bars { rested }. A source with cast = true is a cast bar (hidden while idle).
---------------------------------------------------------------------------
local castExtra, xpExtra = {}, {}
local BAR_UNIT = {
    health = { events = UNIT_EVENTS_PRED, fn = function(u)
        if IsDead(u) then return 0, 1 end
        if IsAway(u) then return 1, 1 end
        return UnitHealth(u), UnitHealthMax(u), IncomingHeal(u), Absorbs(u), HealthPctFn(u)
    end },
    power = { events = UNIT_EVENTS_POWER, fn = function(u)
        return UnitPower(u), UnitPowerMax(u), nil, nil, PowerPctFn(u)
    end },
    cast = { events = UNIT_EVENTS_CAST, poll = "frame", cast = true, fn = function(u)
        local name, startMS, endMS, channel = CastInfo(u)
        castExtra.casting = type(name) ~= "nil"
        castExtra.channel = channel == true
        castExtra.duration = nil
        startMS, endMS = Num(startMS), Num(endMS)
        if castExtra.casting and not (startMS and endMS) then
            local d = CastClock(u, channel)
            local share
            if d then share = ClockShare(d, channel) end
            if type(share) ~= "nil" then return share, 1, nil, nil, ClockFn(d, channel), castExtra end
        end
        if not castExtra.casting then return 0, 1, nil, nil, nil, castExtra end
        if not startMS or not endMS or endMS <= startMS then return 1, 1, nil, nil, nil, castExtra end   -- (without an end: full while it lasts)
        castExtra.duration = endMS - startMS
        local f = (GetTime() * 1000 - startMS) / (endMS - startMS)
        if f < 0 then f = 0 elseif f > 1 then f = 1 end
        if channel then f = 1 - f end
        return f, 1, nil, nil, nil, castExtra
    end },
    threat = { events = UNIT_EVENTS_THREAT, poll = "slow", fn = function(u)
        local t = Num(Threat(u))
        return t or 0, 100
    end },
    xp = { events = { "UNIT_PET_EXPERIENCE", unpack(B.XP_EVENTS) }, fn = function(u)
        if u == "pet" then
            xpExtra.rested = nil
            local cur, max = XPOf("pet")
            return cur or 0, (Num(max) and Num(max) > 0) and max or 1, nil, nil, nil, xpExtra
        end
        xpExtra.rested = B.Rested()
        return UnitXP("player"), UnitXPMax("player"), B.TurnIn(), nil, nil, xpExtra   -- (the green part: where heals are on a health bar)
    end },
    ["xp.rested"] = { events = { "PLAYER_XP_UPDATE", "UPDATE_EXHAUSTION", "PLAYER_LEVEL_UP" }, fn = function()
        local cur, max, r = Num(UnitXP("player")), Num(UnitXPMax("player")), B.Rested() or 0
        if not cur or not max then return 0, 1 end
        return math.min(max, cur + (r or 0)), max
    end },
    reputation = { events = { "UPDATE_FACTION" }, fn = function()
        if C_Reputation and C_Reputation.GetWatchedFactionData then
            local d = C_Reputation.GetWatchedFactionData()
            if d and d.nextReactionThreshold and d.currentReactionThreshold and d.currentStanding then
                local span = d.nextReactionThreshold - d.currentReactionThreshold
                if span <= 0 then return 1, 1 end   -- (as far as it goes)
                return d.currentStanding - d.currentReactionThreshold, span
            end
        end
        if GetWatchedFactionInfo then
            local name, _, lo, hi, value = GetWatchedFactionInfo()
            if name and hi and lo and value then
                if hi <= lo then return 1, 1 end
                return value - lo, hi - lo
            end
        end
        return 0, 1
    end },
}
local function MirrorTimer(which)
    return { poll = "fast", fn = function()
        if not GetMirrorTimerInfo or not GetMirrorTimerProgress then return 0, 1 end
        for i = 1, (MIRRORTIMER_NUMTIMERS or 3) do
            local timer, _, max = GetMirrorTimerInfo(i)
            if timer == which and max and max > 0 then
                return GetMirrorTimerProgress(timer) or 0, max
            end
        end
        return 0, 1
    end }
end
local BAR_GLOBAL = {
    ["meter.row"] = { fn = function() return 0, 1 end },
    ["threat.percent"] = { events = UNIT_EVENTS_THREAT, poll = "slow", fn = function()
        if not UnitExists("target") then return 0, 100 end
        return Num(Threat("target")) or 0, 100
    end },
    ["mirror.breath"] = MirrorTimer("BREATH"),
    ["mirror.fatigue"] = MirrorTimer("EXHAUSTION"),
    -- a timed quest: fills up as its time passes (like Rage); Render colours it by the time left
    ["timer.quest"] = { events = { "QUEST_LOG_UPDATE" }, poll = "slow", fn = function()
        local timers = S.Api("GetQuestTimers")
        local left = timers and tonumber((timers()))
        if not left or left <= 0 then B.questTimerTotal = nil return 0, 1 end
        if not B.questTimerTotal or left > B.questTimerTotal then B.questTimerTotal = left end
        return B.questTimerTotal - left, B.questTimerTotal
    end },
}

B.BAR_GLOBAL = BAR_GLOBAL   -- BarSources.lua adds the timers, pet, travel, gear and bag values
B.TOKENS = TOKENS           -- TextSources.lua adds more texts
B.Num = Num

function B.ParseBarSource(source)
    if type(source) ~= "string" then return nil end
    local unit, rest = source:match("^uf%.([%w]+)%.(.+)$")
    if unit then
        if unit == "raid" then unit = "raid1" end
        if not VALID_UNIT[unit] then return nil end
        return BAR_UNIT[rest], unit
    end
    return BAR_GLOBAL[source], nil
end

---------------------------------------------------------------------------
-- Widgets. A widget is a table with:
--   update(w)   draws the current value
--   units       set of units it follows (refreshed when they change)
--   events      set of events that change it
--   poll        "frame" (every frame), "fast" (4 times a second), "slow" (once a second) or nil
--   frame       the frame it lives in (polling skips hidden widgets)
---------------------------------------------------------------------------
B.byUnit = {}      -- unit -> list of widgets
B.byEvent = {}     -- event -> list of widgets
B.polled = { frame = {}, fast = {}, slow = {} }
B.all = {}

local ev = CreateFrame("Frame")
local registered = {}
local function Listen(e)
    if registered[e] then return end
    registered[e] = true
    if not pcall(ev.RegisterEvent, ev, e) then S.Debug("Event not available: " .. e) end
end

local pollFrame
local function EnsurePolling()
    if pollFrame then return end
    pollFrame = CreateFrame("Frame")
    local tFrame, tFast, tSlow, tUnits = 0, 0, 0, 0
    pollFrame:SetScript("OnUpdate", function(_, dt)
        if not S.built then return end
        tFrame, tFast, tSlow, tUnits = tFrame + dt, tFast + dt, tSlow + dt, tUnits + dt
        local function run(list)
            for _, w in ipairs(list) do
                if w.always or not w.frame or w.frame:IsVisible() then B.Update(w) end
            end
        end
        local iFrame, iFast, iSlow = 0.03, 0.25, 1
        if S.Motion then iFrame, iFast, iSlow = S.Motion.Intervals() end   -- (performance mode: slower)
        if tFrame >= iFrame then tFrame = 0; run(B.polled.frame) end
        if tFast >= iFast then tFast = 0; run(B.polled.fast) end
        if tSlow >= iSlow then tSlow = 0; run(B.polled.slow) end
        if tUnits >= 0.25 then
            tUnits = 0
            for unit in pairs(POLLED) do B.RefreshUnit(unit) end
        end
    end)
end

function B.Register(w)
    w.owner = w.owner or S.building   -- the element being built (Render), for fault reports
    B.all[#B.all + 1] = w
    for unit in pairs(w.units or {}) do
        B.byUnit[unit] = B.byUnit[unit] or {}
        table.insert(B.byUnit[unit], w)
        if POLLED[unit] then EnsurePolling() end
    end
    for e in pairs(w.events or {}) do
        B.byEvent[e] = B.byEvent[e] or {}
        table.insert(B.byEvent[e], w)
        Listen(e)
    end
    if w.poll and B.polled[w.poll] then
        table.insert(B.polled[w.poll], w)
        EnsurePolling()
    end
    if w.frame and w.frame.HookScript then
        w.frame:HookScript("OnShow", function() B.Update(w) end)
    end
    return w
end

-- An update that fails switches that one binding off (S.Fault); /formalize retry turns it on again.
function B.Update(w)
    if w.disabled or w.faulted then return end
    if w.unit and not UnitExists(w.unit) and not (S.Test and S.Test.on) then
        if w.clear then pcall(w.clear, w) end
        return
    end
    local t0 = S.profiling and debugprofilestop and debugprofilestop()
    local R, scope = S.Render, nil
    if R then scope = R.scope; R.scope = w.frame end   -- (the settings of this one Component come first: Render.lua)
    local ok, err = pcall(w.update, w)
    if R then R.scope = scope end
    if t0 then S.Timing("B.Update", debugprofilestop() - t0, w.owner) end
    if ok then return end
    w.faulted = true
    local function retry()
        w.faulted = nil
        local again, e = pcall(w.update, w)
        if not again then w.faulted = true; error(e, 0) end
    end
    local o = w.owner
    local what = "'" .. tostring(w.name) .. "'"
    if o and o.l then
        what = "Component '" .. tostring(o.l.name or o.l.id) .. "' in '" .. tostring(o.p.name or o.p.id) .. "'"
        if S.Render and S.Render.FaultLayer then
            S.Render.FaultLayer(o.layout, o.p, o.l, what, err, retry, S.Capture(w.update, w))
            return
        end
    end
    S.Fault(tostring(w.name), what, err, retry, S.Capture(w.update, w))
end

function B.RefreshUnit(unit)
    local list = B.byUnit[unit]
    if not list then return end
    for _, w in ipairs(list) do B.Update(w) end
end

function B.RefreshAll()
    for _, w in ipairs(B.all) do B.Update(w) end
end

-- On the first login of a session a text can be right and still show nothing: it was written before its font had come,
-- and writing the same again changes nothing. Each is emptied and written once more, a few times after entering.
function B.RewriteTexts()
    for _, w in ipairs(B.all) do
        if w.fs and w.parts then
            pcall(w.fs.SetText, w.fs, "")
            B.Update(w)
        end
    end
end

---------------------------------------------------------------------------
-- Text widgets
---------------------------------------------------------------------------
local function CountArgs(piece)
    local n = 0
    for _ in piece:gsub("%%%%", ""):gmatch("%%") do n = n + 1 end
    return n
end

-- A single line too long for its box shrinks until it fits, down to half its size, so both names of a player
-- stay readable (text.fit in the Designer; w.fit false: cut off). A width the game keeps secret changes nothing.
function B.Fit(w)
    local fs, frame = w.fs, w.frame
    if w.fit == false or not (fs.SetTextScale and fs.GetFont and frame and frame.GetWidth) then return end
    pcall(function()
        local _, size = fs:GetFont()
        local bw, bh = frame:GetWidth(), frame:GetHeight()
        if not (size and bw and bw > 1) or bh >= size * 2.4 then return end
        if fs.SetWordWrap and not w.oneLine then fs:SetWordWrap(false) w.oneLine = true end
        fs:SetTextScale(1)
        local long = (fs.GetUnboundedStringWidth or fs.GetStringWidth)(fs)
        if long > bw then fs:SetTextScale(math.max(0.5, bw / long * 0.99)) end
    end)
end

local function UpdateText(w)
    local fmt, args, n = {}, {}, 0
    for _, part in ipairs(w.parts) do
        if part.lit then
            fmt[#fmt + 1] = part.lit
        else
            local res
            if S.Test and S.Test.on and part.id then   -- /formalize test: sample text where there is one
                local tf, tv = S.Test.Text(part.id, part.unit)
                if tf then res = { true, tf, tv } end
            end
            res = res or { pcall(part.def.fn, part.unit, w) }
            if res[1] and type(res[2]) == "string" then
                local piece = res[2]
                local want = CountArgs(piece)
                fmt[#fmt + 1] = piece
                for k = 1, want do
                    local a = res[2 + k]
                    if type(a) == "nil" then a = "" end
                    n = n + 1
                    args[n] = a
                end
            end
        end
    end
    local f = table.concat(fmt)
    if w.nameUnit and w.baseColor then B.ColorName(w) end
    if pcall(w.fs.SetFormattedText, w.fs, f, unpack(args, 1, n)) then B.Fit(w) return end
    local ok, s = pcall(string.format, f, unpack(args, 1, n))
    if not (ok and pcall(w.fs.SetText, w.fs, s)) then w.fs:SetText("") end
    B.Fit(w)
end

-- Parses "{id} text {id}" into parts. Unknown ids show nothing.
-- The design element being built (for Missing reports), as { path, id }.
local function BuildingElement()
    local b = S.building
    if not (b and b.l) then return nil end
    return { path = tostring(b.layout and b.layout.name) .. " > " .. tostring(b.p and (b.p.name or b.p.id)) .. " > "
        .. tostring(b.l.name or b.l.id), id = b.l.fzid }
end

local function ParseTemplate(template, w)
    local pos = 1
    local parts = {}
    while pos <= #template do
        local a, b, id = template:find("{([%w%._:]+)}", pos)
        if not a then
            parts[#parts + 1] = { lit = template:sub(pos):gsub("%%", "%%%%") }
            break
        end
        if a > pos then parts[#parts + 1] = { lit = template:sub(pos, a - 1):gsub("%%", "%%%%") } end
        local def, unit = B.ParseId(id)
        if def then
            parts[#parts + 1] = { def = def, unit = unit, id = id }
            if def.setting then w.setting = true end
            if unit then w.units[unit] = true end
            if unit and id:match("%.name$") then w.nameUnit = w.nameUnit or unit end
            for _, e in ipairs(def.events or {}) do w.events[e] = true end
            if def.poll == "frame" or (def.poll == "fast" and w.poll ~= "frame") or (def.poll == "slow" and not w.poll) then w.poll = def.poll end
        elseif id ~= "value" and id ~= "row.label" then   -- (those two are filled by the controls: Controls.lua)
            S.ReportMissing("The text id {" .. id .. "} (in '" .. tostring(w.name) .. "', it stays empty)", BuildingElement())
        end
        pos = b + 1
    end
    -- lit parts may carry a second return value from gsub; keep only the string
    for _, p in ipairs(parts) do
        if p.lit then p.lit = tostring(p.lit) end
    end
    return parts
end

-- The colour of a player's class, or nil. A class the game keeps secret is looked up by the game: such a colour
-- may only be handed on, never compared.
function B.UnitClassRGB(unit)
    if unit == nil or not (UnitIsPlayer and UnitClass) then return nil end
    local ok, isPlayer = pcall(UnitIsPlayer, unit)
    if not ok or IsSecret(isPlayer) or not isPlayer then return nil end
    local got, _, class = pcall(UnitClass, unit)
    if not got then return nil end
    if IsSecret(class) then
        if not (C_ClassColor and C_ClassColor.GetClassColor) then return nil end
        local fine, c = pcall(C_ClassColor.GetClassColor, class)
        if fine and type(c) == "table" and c.GetRGB then return c:GetRGB() end
        return nil
    end
    if type(class) ~= "string" then return nil end
    local c = (CUSTOM_CLASS_COLORS and CUSTOM_CLASS_COLORS[class]) or (RAID_CLASS_COLORS and RAID_CLASS_COLORS[class])
    if c then return c.r, c.g, c.b end
end

-- Name texts ({uf.<unit>.name}) of players take their class colour while unitframes.classcolors
-- is on, else the text's own colour (w.baseColor).
function B.ColorName(w)
    local c = w.baseColor
    local r, g, b, a = c[1] or 1, c[2] or 1, c[3] or 1, c[4] or 1
    -- (a colour the player picked for this text in game wins over class colours: Adjust.lua)
    if not w.playerColor and Setting("unitframes.classcolors", true) ~= false then
        local cr, cg, cb = B.UnitClassRGB(w.nameUnit)
        if type(cr) ~= "nil" then r, g, b = cr, cg, cb end
    end
    w.fs:SetTextColor(r, g, b, a)
end

-- A text's format changed in game (Adjust.lua): the same widget, a new template.
function B.SetTemplate(w, template)
    local hadUnit, hadEvent, wasSetting = {}, {}, w.setting
    for u in pairs(w.units or {}) do hadUnit[u] = true end
    for e in pairs(w.events or {}) do hadEvent[e] = true end
    w.parts = ParseTemplate(tostring(template or ""), w)
    -- only what the new format newly needs is listened to (the widget is already listed)
    for unit in pairs(w.units or {}) do
        if not hadUnit[unit] then
            B.byUnit[unit] = B.byUnit[unit] or {}
            table.insert(B.byUnit[unit], w)
            if POLLED[unit] then EnsurePolling() end
        end
    end
    for e in pairs(w.events or {}) do
        if not hadEvent[e] then
            B.byEvent[e] = B.byEvent[e] or {}
            table.insert(B.byEvent[e], w)
            Listen(e)
        end
    end
    if w.setting and not wasSetting then B.settingTexts[#B.settingTexts + 1] = w end
    B.Update(w)
end

-- opts (optional): nameFormat = "full" | "first" | "last" (text.name; nil = the setting names.format),
-- color = { r, g, b, a } (the text's own colour, for class-coloured names)
function B.AttachText(fs, frame, template, name, opts)
    local w = { kind = "text", fs = fs, frame = frame, name = name, units = {}, events = {}, update = UpdateText }
    if type(opts) == "table" then
        local nf = opts.nameFormat
        if nf == "full" or nf == "first" or nf == "last" then w.nameFormat = nf end
        w.fit = opts.fit
        if type(opts.color) == "table" then w.baseColor = opts.color end
    end
    w.parts = ParseTemplate(tostring(template or ""), w)
    if w.setting then B.settingTexts[#B.settingTexts + 1] = w end
    B.Register(w)
    B.Update(w)
    return w
end

---------------------------------------------------------------------------
-- Bar widgets
--   w.single = { bar = StatusBar, clip = Frame, smooth = bool }   one bar filling in one direction
--   w.singleHeal / singleAbsorb / singleRested / singleLag         its overlays (same shape)
--   w.fill / w.heal / w.absorb / w.rested / w.lag = list of slices { bar = StatusBar, f0, f1, x, y, w, h, dir }
--   w.fallback = single bar used when values are secret and curves are missing
--   w.spark = { holder, glow, core }, w.sparkBox = { x, y, w, h, dir } (single bars)
--   w.castFrame = what to hide while a cast bar's unit isn't casting (the layer, or a cast bar parent)
---------------------------------------------------------------------------
local function SetSingle(s, cur, max)
    local bar = s.bar
    if not IsSecret(max) then
        max = tonumber(max) or 0
        if max <= 0 then
            bar:SetMinMaxValues(0, 1)
            bar:SetValue(0)
            if s.clip then s.clip:Hide() end
            return
        end
    end
    -- A StatusBar may hide its fill texture at 0, leaving the clip frame at an
    -- old size; so hide the SVG fill when the bar is known to be empty.
    if IsSecret(cur) then
        if s.clip then s.clip:Show() end
    else
        cur = tonumber(cur) or 0
        if s.clip then s.clip:SetShown(cur > 0) end
    end
    bar:SetMinMaxValues(0, max)
    if not (B.interp and s.smooth and pcall(bar.SetValue, bar, cur, B.interp)) then
        bar:SetValue(cur)
    end
end
B.SetSingle = SetSingle

-- Shows a share the game keeps secret: fn(curve) lets the game work out each slice.
function B.SetSlicesSecret(set, fn)
    if not (set and fn) then return end
    for _, s in ipairs(set) do
        local c = SliceCurve(s.f0, s.f1)
        local ok, v = pcall(fn, c)
        if s.cut then s.cut = nil S.Render.UncutSlice(s) end
        if c and ok then s.v = nil pcall(s.bar.SetValue, s.bar, v) end
    end
end

-- Shows `frac` (0..1) of the bar on a set of slices.
function B.SetSlices(set, frac)
    if not set then return end
    for i, s in ipairs(set) do
        local v = (frac - s.f0) / (s.f1 - s.f0)
        if v < 0 then v = 0 elseif v > 1 then v = 1 end
        if s.v ~= v then
            s.v = v
            local cut = s.bar.FormalizeFade and v > 0 and v < 1 and S.Render.CutSlice(set, i, v) or nil
            if s.cut and not cut then S.Render.UncutSlice(s) end
            s.cut = cut
            s.bar:SetValue(cut and 1 or v)
        end
    end
end

-- The Lag Bar: `frac` of the bar at its end (a cast), or at its start (a channel,
-- which empties towards the start). The overlay fills backwards for a cast.
function B.SetLag(w, frac, channel)
    frac = tonumber(frac) or 0
    if w.singleLag then
        local s = w.singleLag
        local rev = (not channel) ~= (s.bar.FormalizeRev == true)
        if s.rev ~= rev then
            s.rev = rev
            pcall(s.bar.SetReverseFill, s.bar, rev)
        end
        SetSingle(s, frac, 1)
    end
    if w.lag then
        local from = 1 - frac
        for _, s in ipairs(w.lag) do
            local v
            if channel then v = (frac - s.f0) / (s.f1 - s.f0) else v = (s.f1 - from) / (s.f1 - s.f0) end
            if v < 0 then v = 0 elseif v > 1 then v = 1 end
            local rev = (not channel) ~= (s.bar.FormalizeRev == true)
            if s.rev ~= rev then
                s.rev = rev
                pcall(s.bar.SetReverseFill, s.bar, rev)
                s.v = nil
            end
            if s.v ~= v then
                s.v = v
                s.bar:SetValue(v)
            end
        end
    end
end

-- The spark: a bright line across the bar at its fill edge (frac 0..1, nil hides it).
local SPARK_GLOW, SPARK_CORE = 7, 2
function B.PlaceSpark(w, frac)
    local sp = w.spark
    if not sp then return end
    if w.def and w.def.cast and Setting("castbar.spark", true) == false then   -- cast bars: castbar.spark
        sp.holder:Hide()
        return
    end
    if type(frac) ~= "number" or frac <= 0.001 or frac >= 0.999 then
        sp.holder:Hide()
        return
    end
    if sp.lines then
        local x1, y1, x2, y2 = S.Render.FrontAt(w, frac)
        if not x1 then sp.holder:Hide() return end
        for _, line in ipairs(sp.lines) do
            line:SetStartPoint("TOPLEFT", w.frame, x1, -y1)
            line:SetEndPoint("TOPLEFT", w.frame, x2, -y2)
            line:Show()
        end
        sp.holder:Show()
        return
    end
    local box, t
    if w.fill and #w.fill > 0 then
        for _, s in ipairs(w.fill) do
            if frac >= s.f0 and frac <= s.f1 then box = s break end
        end
        if not box or not box.w then sp.holder:Hide() return end
        t = (frac - box.f0) / math.max(0.0001, box.f1 - box.f0)
    else
        box, t = w.sparkBox, frac
        if not box then sp.holder:Hide() return end
    end
    local x, y, bw, bh, dir = box.x or 0, box.y or 0, box.w or 1, box.h or 1, tostring(box.dir or "RIGHT"):upper()
    local cx, cy, across, vertical
    if dir == "UP" or dir == "DOWN" then
        cx, cy = x + bw / 2, (dir == "DOWN") and (y + t * bh) or (y + (1 - t) * bh)
        across, vertical = bw, true
    else
        cx, cy = (dir == "LEFT") and (x + (1 - t) * bw) or (x + t * bw), y + bh / 2
        across, vertical = bh, false
    end
    for _, part in ipairs({ { sp.glow, SPARK_GLOW }, { sp.core, SPARK_CORE } }) do
        local tex, along = part[1], part[2]
        tex:ClearAllPoints()
        tex:SetPoint("CENTER", w.frame, "TOPLEFT", cx, -cy)
        if vertical then tex:SetSize(across, along) else tex:SetSize(along, across) end
    end
    sp.holder:Show()
end

-- Cast bars are hidden while the unit isn't casting (and shown while frames are unlocked).
function B.ShowCast(w, on)
    local target = w.castFrame
    if not target then return end
    if on or S.unlocked then
        if target.FormalizeDef and not target.FormalizeOn then return end   -- a parent that is turned off
        if not target:IsShown() then
            if InCombatLockdown() and target.IsProtected and target:IsProtected() then return end
            target:Show()
        end
    elseif target:IsShown() then
        if InCombatLockdown() and target.IsProtected and target:IsProtected() then return end
        target:Hide()
    end
end

local function ShowSets(w, on)
    for _, set in pairs({ w.fill or false, w.heal or false, w.absorb or false, w.rested or false, w.lag or false }) do
        if set then
            for _, s in ipairs(set) do s.bar:SetShown(on) end
        end
    end
    if w.fallback then w.fallback.bar:SetShown(not on) end
end

-- A bar that eases (bar.ease; XP bars by themselves): sets off slowly, runs to its new value, slows down.
-- Plain values only: a secret one jumps, as the game allows nothing else.
local easing = {}
local easer = CreateFrame("Frame")
easer:Hide()
easer:SetScript("OnUpdate", function()
    for w in pairs(easing) do B.Update(w) end
    if next(easing) == nil then easer:Hide() end
end)
function B.Eased(w, cur, max)
    local ms = w.ease or (w.source and tostring(w.source):match("%.xp$") and 1000) or 0
    local c, m = Num(cur), Num(max)
    if ms <= 0 or not c or not m or m <= 0 or (S.Motion and S.Motion.Speed and S.Motion.Speed() == 0) then
        w.easeTo, easing[w] = nil, nil
        return cur
    end
    local f, now, who = c / m, GetTime(), UnitGUID and w.unit and UnitGUID(w.unit)
    if type(who) ~= "string" or IsSecret(who) then who = w.unit end   -- (another target: the bar starts at its value)
    if w.easeTo == nil or w.easeWho ~= who then w.easeTo, w.easeNow, w.easeWho, easing[w] = f, f, who, nil return cur end
    if f ~= w.easeTo then
        -- a new level: it starts from empty again
        w.easeFrom, w.easeAt = (f < w.easeTo and tostring(w.source):match("%.xp$")) and 0 or w.easeNow, now
        w.easeTo = f
        easing[w] = true
        easer:Show()
    end
    if not easing[w] then return cur end
    local t = (now - w.easeAt) * 1000 / ms
    if t >= 1 then easing[w] = nil w.easeNow = f return cur end
    w.easeNow = w.easeFrom + (f - w.easeFrom) * t * t * (3 - 2 * t)
    return w.easeNow * m
end

local function UpdateBarCore(w)
    local cur, max, heal, absorb, pctFn, extra
    if S.Test and S.Test.on then cur, max, heal, absorb, pctFn, extra = S.Test.Bar(w)   -- /formalize test
    else cur, max, heal, absorb, pctFn, extra = w.def.fn(w.unit) end
    cur = B.Eased(w, cur, max)
    if w.colorize then pcall(w.colorize, w, cur, max, pctFn) end   -- power / health colours (Render.BarColor)
    if w.def.cast then
        local casting = type(extra) == "table" and extra.casting == true
        B.ShowCast(w, casting)
        if w.lagOn then
            local lagOn = Setting("castbar.lag", true) ~= false
            B.SetLag(w, casting and lagOn and LagFraction(extra.duration) or 0, casting and extra.channel)
        end
    end
    -- (a shield that runs out by itself tells nobody: it is looked at again while it is up)
    if (w.absorb or w.singleAbsorb) and not w.shieldWatch and (IsSecret(absorb) or (Num(absorb) or 0) > 0) then
        w.shieldWatch = true
        S.After(0.5, function()
            w.shieldWatch = nil
            if not w.frame or w.frame:IsVisible() then B.Update(w) end
        end)
    end
    local rested = type(extra) == "table" and Num(extra.rested) or 0
    local chained = B.Chain and B.Chain(w, cur, max, heal, absorb)   -- (secret heals and shields: Kinds/BarChain.lua)
    if w.single then
        SetSingle(w.single, cur, max)
        local c, m = Num(cur), Num(max)
        local known = c ~= nil and m ~= nil and m > 0
        if (w.singleHeal or w.singleAbsorb) and not chained then
            if known then
                local h = c + (Num(heal) or 0)
                if w.singleHeal then SetSingle(w.singleHeal, math.min(h, m), m) end
                if w.singleAbsorb then SetSingle(w.singleAbsorb, math.min(h + (Num(absorb) or 0), m), m) end
            else
                -- secret values: heals and shields can't be placed without math
                if w.singleHeal then SetSingle(w.singleHeal, 0, 1) end
                if w.singleAbsorb then SetSingle(w.singleAbsorb, 0, 1) end
            end
        end
        if w.singleRested then
            if known then SetSingle(w.singleRested, math.min(c + rested, m), m) else SetSingle(w.singleRested, 0, 1) end
        end
        if w.spark then B.PlaceSpark(w, known and c / m or nil) end
        return
    end
    if not IsSecret(cur) and not IsSecret(max) then
        if w.showingFallback then ShowSets(w, true); w.showingFallback = false end
        cur, max = tonumber(cur) or 0, tonumber(max) or 0
        local f = max > 0 and cur / max or 0
        if f < 0 then f = 0 elseif f > 1 then f = 1 end
        B.SetSlices(w.fill, f)
        local h = Num(heal) or 0
        local a = Num(absorb) or 0
        if w.heal and not chained then B.SetSlices(w.heal, max > 0 and math.min(1, (cur + h) / max) or 0) end
        if w.absorb and not chained then B.SetSlices(w.absorb, max > 0 and math.min(1, (cur + h + a) / max) or 0) end
        if w.rested then B.SetSlices(w.rested, max > 0 and math.min(1, (cur + rested) / max) or 0) end
        if w.spark then B.PlaceSpark(w, f) end
        return
    end
    if w.spark then w.spark.holder:Hide() end
    B.SetSlices(w.rested, 0)
    -- Secret values: no math. Each slice asks the game how full it is.
    if pctFn and curvesOk then
        if w.showingFallback then ShowSets(w, true); w.showingFallback = false end
        for _, s in ipairs(w.fill) do
            local c = SliceCurve(s.f0, s.f1)
            if not c then break end
            s.v = nil
            if s.cut then s.cut = nil S.Render.UncutSlice(s) end
            s.bar:SetValue(pctFn(c))
        end
        if not chained then
            B.SetSlices(w.heal, 0)
            B.SetSlices(w.absorb, 0)
        end
        return
    end
    if w.fallback then
        if not w.showingFallback then ShowSets(w, false); w.showingFallback = true end
        SetSingle(w.fallback, cur, max)
    end
end

-- A bar's update, then its extras (low-health / threat glow, tick spark: BarFx.lua).
local function UpdateBar(w)
    UpdateBarCore(w)
    if w.fxClips and S.FxPlay then   -- Effects on its fill show as far as it is filled
        local cur, max, pct, _
        if S.Test and S.Test.on then cur, max, _, _, pct = S.Test.Bar(w) else cur, max, _, _, pct = w.def.fn(w.unit) end
        S.FxPlay.SetClips(w, cur, max, pct)
    end
    if w.fx and S.BarFx then
        local cur, max, pct, _
        if S.Test and S.Test.on then cur, max = S.Test.Bar(w) else cur, max, _, _, pct = w.def.fn(w.unit) end
        S.BarFx.Update(w, cur, max, pct)
    end
end

-- w must hold single or fill/heal/absorb (see above). Returns false if the source is unknown.
function B.AttachBar(w, source)
    local def, unit = B.ParseBarSource(source)
    if not def then
        S.ReportMissing("The bar value '" .. tostring(source) .. "' (tracked by '" .. tostring(w.name) .. "')", BuildingElement())
        return false
    end
    w.def, w.unit, w.update = def, unit, UpdateBar
    w.source = source
    w.units, w.events = {}, {}
    if unit then w.units[unit] = true end
    for _, e in ipairs(def.events or {}) do w.events[e] = true end
    w.poll = def.poll
    w.lagOn = (w.lag ~= nil or w.singleLag ~= nil) and def.cast == true
    if not def.cast then w.castFrame = nil end
    -- (a cast bar is looked at while it is hidden too: opening a chest or picking something up is a cast that
    -- doesn't always tell when it starts)
    w.always = def.cast == true or nil
    w.clear = function(self)
        if B.Unchain then B.Unchain(self) end
        if self.single then SetSingle(self.single, 0, 0) end
        if self.singleHeal then SetSingle(self.singleHeal, 0, 0) end
        if self.singleAbsorb then SetSingle(self.singleAbsorb, 0, 0) end
        if self.singleRested then SetSingle(self.singleRested, 0, 0) end
        B.SetSlices(self.fill, 0); B.SetSlices(self.heal, 0); B.SetSlices(self.absorb, 0); B.SetSlices(self.rested, 0)
        if self.lagOn then B.SetLag(self, 0, false) end
        if self.spark then self.spark.holder:Hide() end
        if self.def and self.def.cast then B.ShowCast(self, false) end
    end
    B.Register(w)
    B.Update(w)
    return true
end

---------------------------------------------------------------------------
-- Format 1 bindings: "<unit>.<value>[.<format>]", "unit" = the parent's unit
---------------------------------------------------------------------------
function B.ConvertBind(bind, parentUnit)
    if type(bind) ~= "string" then return nil, "binding must be text" end
    local parts = {}
    for p in bind:gmatch("[^%.]+") do parts[#parts + 1] = p:lower() end
    local unit, stat, fmt = parts[1], parts[2], parts[3]
    if unit == "unit" then
        unit = parentUnit
        if not unit then return nil, "'" .. bind .. "' uses 'unit' but its parent has no unit" end
    end
    if stat == "xp" then unit = "player" end
    if not unit or not VALID_UNIT[unit] then return nil, "unknown unit in '" .. bind .. "'" end
    if not stat then return nil, "no value in '" .. bind .. "'" end
    return "uf." .. unit .. "." .. stat .. (fmt and ("." .. fmt) or "")
end

-- w = { kind = "bar"|"text", bar = StatusBar, clip = Frame, fs = FontString, name, smooth, frame }
function B.Attach(w, bind, parentUnit)
    local id, err = B.ConvertBind(bind, parentUnit)
    local label = "Layer '" .. tostring(w.name or "?") .. "': "
    if not id then
        S.Warn("bind:" .. tostring(bind) .. tostring(w.name), label .. err)
        return false
    end
    if w.kind == "bar" then
        local source = id:match("^(uf%.[^%.]+%.[^%.]+)")
        local bw = { name = w.name, frame = w.frame, single = { bar = w.bar, clip = w.clip, smooth = w.smooth } }
        return B.AttachBar(bw, source)
    end
    local template = "{" .. id .. "}"
    if id:match("%.xp$") then template = "{" .. id .. "}" end
    B.AttachText(w.fs, w.frame, template, w.name)
    return true
end

---------------------------------------------------------------------------
-- Text of one id, for custom code (Formalize.Value). Only plain (non-secret) text.
---------------------------------------------------------------------------
function B.ValueText(id)
    local def, unit = B.ParseId(id)
    if not def then return "" end
    local res = { pcall(def.fn, unit) }
    if not res[1] or type(res[2]) ~= "string" then return "" end
    for k = 3, #res do
        if IsSecret(res[k]) then return "" end
    end
    local ok, s = pcall(string.format, res[2], unpack(res, 3, 2 + CountArgs(res[2])))
    return ok and s or ""
end

---------------------------------------------------------------------------
-- Events
---------------------------------------------------------------------------
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "PLAYER_TARGET_CHANGED", "PLAYER_FOCUS_CHANGED", "UNIT_PET",
                     "UNIT_TARGET", "GROUP_ROSTER_UPDATE", "INSTANCE_ENCOUNTER_ENGAGE_UNIT",
                     "ARENA_OPPONENT_UPDATE", "UNIT_TARGETABLE_CHANGED" }) do
    Listen(e)
end

local function RefreshList(list, unitFilter)
    if not list then return end
    for _, w in ipairs(list) do
        if not unitFilter or (w.units and w.units[unitFilter]) or not w.units or next(w.units) == nil then
            B.Update(w)
        end
    end
end

-- The greatest health changes first and the health follows: drawn again a frame later, or it shows the old share.
local SETTLES = { UNIT_MAXHEALTH = true, UNIT_MAX_HEALTH_MODIFIERS_CHANGED = true }
local settling = {}
function B.Settle(unit)
    if settling[unit] then return end
    settling[unit] = true
    S.After(0, function()
        settling[unit] = nil
        RefreshList(B.byEvent.UNIT_MAXHEALTH, unit)
    end)
end

function B.OnEvent(event, arg1, arg2)
    B.event = event   -- (what an update may ask for: PortraitKind.lua)
    if CHAT_EVENTS[event] then
        if not IsSecret(arg1) and not IsSecret(arg2) and type(arg1) == "string" then
            local who = type(arg2) == "string" and arg2 or "?"
            if Ambiguate then
                local ok, short = pcall(Ambiguate, who, "short")
                if ok and short then who = short end
            end
            B.lastChat = "[" .. who .. "]: " .. arg1
        end
    end
    if not S.built then return end
    if event == "PLAYER_TARGET_CHANGED" then
        B.RefreshUnit("target"); B.RefreshUnit("targettarget")
    elseif event == "PLAYER_FOCUS_CHANGED" then
        B.RefreshUnit("focus"); B.RefreshUnit("focustarget")
    elseif event == "UNIT_PET" then
        if arg1 == "player" then B.RefreshUnit("pet") end
    elseif event == "UNIT_TARGET" then
        if arg1 == "target" then B.RefreshUnit("targettarget")
        elseif arg1 == "focus" then B.RefreshUnit("focustarget") end
    elseif event == "UNIT_TARGETABLE_CHANGED" then
        if type(arg1) == "string" and not IsSecret(arg1) then B.RefreshUnit(arg1) end   -- (a boss that steps in or out)
    elseif event == "PLAYER_ENTERING_WORLD" or event == "GROUP_ROSTER_UPDATE"
        or event == "INSTANCE_ENCOUNTER_ENGAGE_UNIT" or event == "ARENA_OPPONENT_UPDATE" then
        if event == "PLAYER_ENTERING_WORLD" then
            B.DetectPercentScale()
            if not B.rewritten then
                B.rewritten = true
                for _, t in ipairs({ 0.25, 1, 3 }) do S.After(t, B.RewriteTexts) end
            end
        end
        B.RefreshAll()
        -- (bosses still change places as this is told)
        if event == "INSTANCE_ENCOUNTER_ENGAGE_UNIT" then
            S.After(0, function() for i = 1, 8 do B.RefreshUnit("boss" .. i) end end)
        end
    end
    local list = B.byEvent[event]
    if list then
        if event:sub(1, 5) == "UNIT_" and type(arg1) == "string" then
            RefreshList(list, arg1)
            if SETTLES[event] then B.Settle(arg1) end
        else
            RefreshList(list, nil)
        end
    end
    B.event = nil
end
ev:SetScript("OnEvent", function(_, ...) B.OnEvent(...) end)

-- Smooth bar movement, if this client supports it.
B.interp = Enum and Enum.StatusBarInterpolation and Enum.StatusBarInterpolation.ExponentialEaseOut or nil
