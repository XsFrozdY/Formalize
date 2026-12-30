-- Formalize: logic triggers (checklist 1.13, 4.19): stacks of Statement, Whom, Trigger and Duration that
-- say when a timeline or an Effect plays. The Designer's Anim/Logic.cpp has the same words and rules.
--   logic = { { "if", "player", "combat", "", "loop", ms, "until trigger" }, ... }
--
-- Without needless work: each question ("is my target casting Fireball?") is asked once however many
-- stacks need it, only after an event that can change the answer, and only what the game has no event
-- for (running, swimming, ...) is looked at 5 times a second, while something asks for it.
-- An answer the game keeps secret counts as no.
local S = Formalize
local L = { questions = {}, rules = {} }
S.Logic = L

local function Plain(v)
    if issecretvalue and issecretvalue(v) then return nil end   -- (asked first: a secret may not even be compared with nothing)
    return v
end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g, h = pcall(fn, ...)
    if ok then return Plain(a), Plain(b), Plain(c), Plain(d), Plain(e), Plain(f), Plain(g), Plain(h) end
end
-- Is there an answer at all? (The name of somebody's cast can be secret; that there is one is not.)
local function Some(fn, u)
    if type(fn) ~= "function" then return false end
    local ok, v = pcall(fn, u)
    return ok and type(v) ~= "nil"
end
local function Same(a, b) return a ~= nil and tostring(a):lower() == tostring(b):lower() end

-------------------------------------------------------------------- the questions
local function Share(percent, cur, max, u)
    local p = tonumber((Call(percent, u)))
    if not p then
        local c, m = tonumber((Call(cur, u))), tonumber((Call(max, u)))
        p = c and m and m > 0 and c / m * 100 or nil
    end
    if p and p > 1 then p = p / 100 end
    return p
end
-- Heals on their way. Their size is always secret on WoW Forever, but the game tells the moment one starts or ends, and
-- whose cast started or ended at that moment says which of the two it was.
local ready, castAt = {}, { on = -10, off = -10 }   -- unit -> { on, till }
L.HEAL_MOST = 4    -- (longer than any heal takes: one whose end was missed goes away by itself)
local function Now() return GetTime and GetTime() or 0 end
local function Incoming(u)
    local ok, v = pcall(UnitGetIncomingHeals or error, u)
    if not ok or type(v) == "nil" then return 0 end
    if not (issecretvalue and issecretvalue(v)) then return tonumber(v) or 0 end
    local r = ready[u]
    return r and r.on and Now() < r.till and 1 or 0
end
function L.Cast(event, unit)
    if type(unit) ~= "string" or (issecretvalue and issecretvalue(unit)) or not (unit == "player" or unit:match("^party%d$") or unit:match("^raid%d+$")) then return end
    if event == "UNIT_SPELLCAST_START" then castAt.on = Now() else castAt.off = Now() end
end
function L.Prediction(u)
    if type(u) ~= "string" then return end
    local ok, v = pcall(UnitGetIncomingHeals or error, u)
    if not (ok and issecretvalue and issecretvalue(v)) then return end
    local function settle()   -- (the cast may be told of a moment after the heal)
        local r, t = ready[u] or {}, Now()
        ready[u] = r
        local starts, ends = t - castAt.on < 0.3, t - castAt.off < 0.3
        local was = r.on and t < r.till
        if starts ~= ends then r.on = starts else r.on = not was end
        r.till = t + L.HEAL_MOST
        L.Asked("UNIT_HEAL_PREDICTION", u)
        if r.on and C_Timer and C_Timer.After then C_Timer.After(L.HEAL_MOST + 0.05, function() L.Asked("UNIT_HEAL_PREDICTION", u) end) end
    end
    if C_Timer and C_Timer.After then C_Timer.After(0.05, settle) else settle() end
end

local function Aura(u, filter, name)
    local C = C_UnitAuras
    if name ~= "" and C and C.GetAuraDataByIndex and C.GetAuraDataBySpellName
        and not pcall(C.GetAuraDataByIndex, u, 1, filter) then
        -- (a dungeon or raid fight: the list is closed, one asked for by name still answers)
        return type(Call(C.GetAuraDataBySpellName, u, name, filter)) == "table"
    end
    for i = 1, 40 do
        local found
        if C_UnitAuras and C_UnitAuras.GetAuraDataByIndex then
            local d = Call(C_UnitAuras.GetAuraDataByIndex, u, i, filter)
            if type(d) ~= "table" then return false end
            found = Plain(d.name)
        else
            found = Call(UnitAura, u, i, filter)
            if found == nil then return false end
        end
        if name == "" or Same(found, name) then return true end
    end
    return false
end
-- trigger -> { its events ("U" = only for the unit asked about), poll, the question itself }
local ASK = {
    combat = { ev = { "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED", "UNIT_FLAGS" }, fn = function(u)
        if u == "player" and InCombatLockdown and InCombatLockdown() then return true end
        return Call(UnitAffectingCombat, u) end },
    casting = { ev = { "UNIT_SPELLCAST_START", "UNIT_SPELLCAST_STOP", "UNIT_SPELLCAST_FAILED", "UNIT_SPELLCAST_INTERRUPTED" }, fn = function(u, t)
        if t == "" then return Some(UnitCastingInfo, u) end return Same(Call(UnitCastingInfo, u), t) end },
    channeling = { ev = { "UNIT_SPELLCAST_CHANNEL_START", "UNIT_SPELLCAST_CHANNEL_STOP" }, fn = function(u, t)
        if t == "" then return Some(UnitChannelInfo, u) end return Same(Call(UnitChannelInfo, u), t) end },
    running = { poll = true, fn = function(u) return (tonumber((Call(GetUnitSpeed, u))) or 0) > 0 end },
    exists = { ev = {}, fn = function(u) return Call(UnitExists, u) end },
    dead = { ev = { "UNIT_HEALTH", "PLAYER_DEAD", "PLAYER_ALIVE", "PLAYER_UNGHOST" }, fn = function(u) return Call(UnitIsDeadOrGhost, u) end },
    lowhealth = { ev = { "UNIT_HEALTH", "UNIT_MAXHEALTH" }, fn = function(u) local h = Share(UnitHealthPercent, UnitHealth, UnitHealthMax, u)
        if h == nil and u == "player" then return S.Anim.LowSensor() == true end
        return h ~= nil and h < 0.35 end },
    fullhealth = { ev = { "UNIT_HEALTH", "UNIT_MAXHEALTH" }, fn = function(u) local h = Share(UnitHealthPercent, UnitHealth, UnitHealthMax, u) return h ~= nil and h >= 0.999 end },
    lowpower = { ev = { "UNIT_POWER_UPDATE", "UNIT_MAXPOWER" }, fn = function(u) local p = Share(UnitPowerPercent, UnitPower, UnitPowerMax, u) return p ~= nil and p < 0.25 end },
    fullpower = { ev = { "UNIT_POWER_UPDATE", "UNIT_MAXPOWER" }, fn = function(u) local p = Share(UnitPowerPercent, UnitPower, UnitPowerMax, u) return p ~= nil and p >= 0.999 end },
    buff = { ev = { "UNIT_AURA" }, fn = function(u, t) return Aura(u, "HELPFUL", t) end },
    debuff = { ev = { "UNIT_AURA" }, fn = function(u, t) return Aura(u, "HARMFUL", t) end },
    friendly = { ev = { "UNIT_FACTION" }, fn = function(u) return Call(UnitIsFriend, "player", u) end },
    hostile = { ev = { "UNIT_FACTION" }, fn = function(u) return Call(UnitCanAttack, "player", u) end },
    isplayer = { ev = {}, fn = function(u) return Call(UnitIsPlayer, u) end },
    resting = { ev = { "PLAYER_UPDATE_RESTING" }, fn = function() return Call(IsResting) end },
    -- (a druid's travel, aquatic and flight forms count as a mount: form 3, 4 and 27)
    mounted = { poll = true, fn = function()
        if Call(IsMounted) then return true end
        local form = Call(GetShapeshiftFormID)
        return form == 3 or form == 4 or form == 27
    end },
    flying = { poll = true, fn = function(u) return u == "player" and Call(IsFlying) or Call(UnitOnTaxi, u) end },
    swimming = { poll = true, fn = function() return Call(IsSwimming) end },
    stealthed = { ev = { "UPDATE_STEALTH" }, fn = function() return Call(IsStealthed) end },
    grouped = { ev = { "GROUP_ROSTER_UPDATE" }, fn = function(u) return u == "player" and Call(IsInGroup) or Call(UnitInParty, u) or Call(UnitInRaid, u) ~= nil end },
    pvp = { ev = { "UNIT_FACTION", "PLAYER_FLAGS_CHANGED" }, fn = function(u) return Call(UnitIsPVP, u) end },
    hot = { ev = { "UNIT_AURA" }, fn = function(u) return S.Damage ~= nil and S.Damage.On(u).hot end },
    healing = { ev = { "UNIT_HEAL_PREDICTION" }, anycast = true, fn = function(u) return Incoming(u) > 0 end },
    -- the heal that was on its way is gone, and at that same moment somebody's cast was broken off
    healbroken = { ev = { "UNIT_HEAL_PREDICTION" }, anycast = true, fn = function(u, _, q)
        local t, now = Now(), Incoming(u)
        if (q.heal or 0) > 0 and now <= 0 then q.lost = t end
        q.heal = now
        if q.lost and L.broke and math.abs(q.lost - L.broke) <= 0.4 and t - q.lost < 1 and q.said ~= q.lost then
            q.said, q.gain = q.lost, t
            if C_Timer and C_Timer.After then C_Timer.After(L.BROKEN + 0.02, function() L.Again(q) end) end
        end
        return q.gain ~= nil and t - q.gain < L.BROKEN end },
    powergain = { ev = { "UNIT_POWER_UPDATE", "UNIT_MAXPOWER", "UNIT_AURA" }, fn = function(u, _, q)
        if S.Damage and S.Damage.Restores(u) then return true end
        local now, most = tonumber((Call(UnitPower, u))), tonumber((Call(UnitPowerMax, u)))
        return L.Gained(q, now, tostring((Call(UnitGUID, u))) .. tostring((Call(UnitPowerType, u))), most and most * 0.03) end },
    xpgain = { ev = { "PLAYER_XP_UPDATE" }, fn = function(_, _, q)
        return L.Gained(q, tonumber((Call(UnitXP, "player"))), "xp", 1, tonumber((Call(UnitLevel, "player")))) end },
    proc = { state = "proc" },
    command = { state = "command:" },
}
L.ASK = ASK
for id, kind in pairs({ dotdisease = "disease", dotcurse = "curse", dotpoison = "poison", dotbleed = "bleed", dotspell = "spell", dotother = "other" }) do
    ASK[id] = { ev = { "UNIT_AURA" }, fn = function(u) return S.Damage ~= nil and S.Damage.On(u)[kind] end }
end
-- Whether a number of a question went up in the last second. who: of whom it is (another one: start over);
-- least: smaller steps don't count (mana that ticks back); level: a new one counts as a gain too.
L.GAIN = 1.2
L.BROKEN = 0.5
function L.Gained(q, now, who, least, level)
    local t = GetTime and GetTime() or 0
    if now then
        if q.last and q.who == who and (now - q.last >= math.max(1, least or 1) or (level and q.level and level > q.level)) then
            q.gain = t
            if C_Timer and C_Timer.After then C_Timer.After(L.GAIN + 0.05, function() L.Again(q) end) end
        elseif q.who ~= who then q.gain = nil end
        q.last, q.who, q.level = now, who, level
    end
    return q.gain ~= nil and t - q.gain < L.GAIN
end
local WHO = {   -- what tells that "target" is somebody else now
    target = { "PLAYER_TARGET_CHANGED" }, targettarget = { "PLAYER_TARGET_CHANGED", "UNIT_TARGET" }, focus = { "PLAYER_FOCUS_CHANGED" },
    pet = { "UNIT_PET" }, mouseover = { "UPDATE_MOUSEOVER_UNIT" }, party = { "GROUP_ROSTER_UPDATE" }, raid = { "GROUP_ROSTER_UPDATE" },
    boss = { "INSTANCE_ENCOUNTER_ENGAGE_UNIT" },
}
local MANY = { party = { "party", 4 }, raid = { "raid", 40 }, boss = { "boss", 5 } }

local function Answer(q)
    local ask = q.ask
    if ask.state then return S.Anim.on[ask.state .. (ask.state == "command:" and q.text:lower() or "")] == true end
    local many = MANY[q.whom]
    if not many then
        if q.whom ~= "player" and not Call(UnitExists, q.whom) then return false end
        return ask.fn(q.whom, q.text, q) and true or false
    end
    for i = 1, many[2] do
        local u = many[1] .. i
        if Call(UnitExists, u) and ask.fn(u, q.text, {}) then return true end
    end
    return false
end

local watch = CreateFrame("Frame")
local byEvent = {}   -- event -> list of questions
local changed        -- set when an answer is another one now
local function Look(q)
    local ok, now = pcall(Answer, q)
    now = ok and now or false
    if now ~= q.now then q.now = now changed = true end
end
local function On(event, q)
    if not byEvent[event] then
        byEvent[event] = {}
        pcall(watch.RegisterEvent, watch, event)
    end
    table.insert(byEvent[event], q)
end
local function Question(whom, trigger, text)
    local ask = ASK[trigger]
    if not ask then return { now = false } end
    text = tostring(text or "")
    local key = tostring(whom) .. "|" .. trigger .. "|" .. text
    local q = L.questions[key]
    if q then return q end
    q = { whom = whom, ask = ask, text = text, now = false }
    L.questions[key] = q
    for _, e in ipairs(ask.ev or {}) do On(e, q) end
    if ask.anycast then
        On("UNIT_SPELLCAST_INTERRUPTED", q)
        pcall(watch.RegisterEvent, watch, "UNIT_SPELLCAST_START")
        pcall(watch.RegisterEvent, watch, "UNIT_SPELLCAST_STOP")
    end
    for _, e in ipairs(WHO[whom] or {}) do On(e, q) end
    On("PLAYER_ENTERING_WORLD", q)
    if ask.poll or whom == "mouseover" or whom == "targettarget" then
        L.polled = L.polled or {}
        L.polled[#L.polled + 1] = q
    end
    if ask.state then L.states = L.states or {} L.states[#L.states + 1] = q end
    Look(q)
    return q
end
L.Question = Question

-------------------------------------------------------------------- the rules
-- Which stack's duration counts now, nil when nothing plays (Anim/Logic.cpp Evaluate).
function L.Evaluate(stacks, is)
    local plays, last, any, cur = nil, nil, false, false
    local function close()
        if cur and not plays then plays = last end
        any = any or cur
    end
    for i, s in ipairs(stacks) do
        local st = s[1]
        if i == 1 or st == "if" then
            if i > 1 then close() end
            any, cur = false, is(i)
        elseif st == "elseif" then close() cur = not any and is(i)
        elseif st == "else" then close() cur = not any
        else
            local b = is(i)
            if st == "and" or st == "thenif" then cur = cur and b
            elseif st == "or" then cur = cur or b
            elseif st == "nand" then cur = not (cur and b)
            elseif st == "nor" then cur = not (cur or b)
            elseif st == "xor" then cur = cur ~= b
            else cur = cur == b end
        end
        last = i
    end
    if #stacks > 0 then close() end
    return plays
end

-- A rule plays (r.on) from r.since on, with the duration of the stack that is true:
--   once, oncestop   one run (its length is the item's own: L.Playing), oncestop ends it at a time
--   forever          never stops again     loop   while it is true
--   looptime         for that long         looptrigger   until another trigger is true
local function Follow(r)
    local at = L.Evaluate(r.stacks, function(i) return r.asks[i].now end)
    local now = S.Anim.Now()
    if r.on and r.kind == "forever" then return end
    if at and at ~= r.at then
        local s = r.stacks[at]
        -- a run that is still going isn't cut off by the same rule becoming true again
        r.at, r.on, r.since, r.kind, r.ms, r.untilq, r.round = at, true, now, s[5], tonumber(s[6]) or 0, r.untils[at], (r.round or 0) + 1
    elseif not at then
        r.at = nil
        if r.kind == "loop" then r.on = false end
    end
    if r.on and r.kind == "looptrigger" and r.untilq and r.untilq.now then r.on = false end
end
local function FollowAll()
    changed = nil
    for _, r in ipairs(L.rules) do Follow(r) end
    if S.Anim.LogicChanged then S.Anim.LogicChanged() end
end

L.byUnit = {}   -- stacks -> { [unit] = rule }: "the unit shown here" is another one on every frame
function L.Rule(stacks, unit)
    unit = unit or "player"
    local mine = L.byUnit[stacks]
    if not mine then mine = {} L.byUnit[stacks] = mine end
    if mine[unit] then return mine[unit] end
    local function whom(w) return w == "this" and unit or w end
    local r = { stacks = stacks, asks = {}, untils = {}, on = false }
    for i, s in ipairs(stacks) do
        r.asks[i] = Question(whom(s[2]), s[3], s[4])
        if s[5] == "looptrigger" then r.untils[i] = Question(whom(s[2]), s[7], "") end
    end
    L.rules[#L.rules + 1] = r
    mine[unit] = r
    Follow(r)
    return r
end

-- Whether a rule lets something play now, and since when. len: how long one run of it is (ms).
function L.Playing(r, len)
    if not r.on then return false, r.since end
    local gone = S.Anim.Now() - r.since
    if r.kind == "once" then return gone <= (len or 1500), r.since
    elseif r.kind == "oncestop" then return gone <= math.min(r.ms, len or r.ms), r.since
    elseif r.kind == "looptime" then return gone <= r.ms, r.since end
    return true, r.since
end

-- Every question about `unit` that this event answers, once more.
function L.Asked(event, unit)
    for _, q in ipairs(byEvent[event] or {}) do
        if q.whom == unit or MANY[q.whom] or q.whom == "targettarget" then Look(q) end
    end
    if changed then FollowAll() end
end
function L.Again(q)
    Look(q)
    if changed then FollowAll() end
end
watch:SetScript("OnEvent", function(_, event, unit)
    if S.Damage and (event == "UNIT_AURA" or event:sub(1, 5) ~= "UNIT_") then S.Damage.Forget(event == "UNIT_AURA" and type(unit) == "string" and unit or nil) end
    if event == "UNIT_SPELLCAST_START" or event == "UNIT_SPELLCAST_STOP" then L.Cast(event, unit)
    elseif event == "UNIT_HEAL_PREDICTION" then L.Prediction(unit) end
    local broke = event == "UNIT_SPELLCAST_INTERRUPTED"
    if broke then L.broke = GetTime and GetTime() or 0 end
    for _, q in ipairs(byEvent[event] or {}) do
        -- another unit's event changes nothing for this one ("party" and the like ask all of them)
        if type(unit) ~= "string" or event:sub(1, 5) ~= "UNIT_" or q.whom == unit or (broke and q.ask.anycast) or MANY[q.whom] or q.whom == "targettarget" or event == "UNIT_PET" then Look(q) end
    end
    if changed then FollowAll() end
end)
local since = 0
watch:SetScript("OnUpdate", function(_, dt)
    if not L.polled then return end
    since = since + (dt or 0)
    if since < 0.2 then return end
    since = 0
    for _, q in ipairs(L.polled) do Look(q) end
    if changed then FollowAll() end
end)
-- Procs and /flz toggle commands (Anim.lua tells when one changed).
function L.StateChanged()
    for _, q in ipairs(L.states or {}) do Look(q) end
    if changed then FollowAll() end
end
-- Asks everything again (after loading, and by the tests).
function L.Refresh()
    for _, q in pairs(L.questions) do Look(q) end
    FollowAll()
end
