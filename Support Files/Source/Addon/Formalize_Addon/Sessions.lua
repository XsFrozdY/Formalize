-- Formalize: the damage meter's history (Meter.lua shows it).
--
-- A session is a stay in one place: the open world, a dungeon, a raid, a battleground or an arena match.
-- It holds one battle for every fight in it. "Overall" is never counted apart: it is the sum of the battles.
--
-- Where the numbers come from:
--   * clients with a damage meter of their own (C_DamageMeter) keep them from addons during combat, so a battle
--     is read when the fight is over: damage, healing, damage taken, absorbs, deaths, interrupts and dispels,
--     for every player and ability. Crowd control isn't in it.
--   * other clients: the combat log (Meter.lua counts it), kept as it is when the fight ends.
--
-- Saved for each character (FormalizeMeterDB), at most meter.keep sessions. The game writes saved data at logout
-- and /reload; when the program itself is killed, what happened since then is lost.
--   db = { next = id, open = id of the running session, list = { session, ... } oldest first, ids, running }
--   session = { id, kind, key, name, start, stop, seen, began, result, battles = { battle, ... } }
--   battle = { id, name, at, dur, boss, result, actors = { [key] = { name, class, damage = n, ..., s = { damage = { [ability] = n } } } } }

local S = Formalize
local H = {}
S.Sessions = H
local M = S.Meter

local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret(v) end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local r = { pcall(fn, ...) }
    if r[1] then return unpack(r, 2, table.maxn(r)) end
end
local function Plain(v) if IsSecret(v) or v == nil then return nil end return v end
local function Num(v) v = Plain(v) return type(v) == "number" and v or nil end
local function Now() return time() end

H.FIELDS = { "damage", "healing", "taken", "deaths", "interrupts", "dispels", "mitigation", "utility", "impaired", "control", "broken" }
H.KINDS = { world = "Open world", dungeon = "Dungeon", raid = "Raid", battleground = "Battleground", arena = "Arena" }
H.RESUME = 1800       -- coming back to a place within this time goes on with its session
H.BATTLES = 60        -- in one session; the oldest are put together beyond it
H.ABILITIES = 10      -- kept for each player and number; the rest is "Other"
H.DETAILS = 120000    -- ability numbers kept in all; beyond it the oldest sessions keep their totals only

if S.Config then
    S.Config.Define("meter.keep", { kind = "number", default = 20, min = 1, max = 100, step = 1, label = "Sessions kept",
        section = "meter", combat = true })
end

---------------------------------------------------------------------------
-- The store
---------------------------------------------------------------------------
function H.DB()
    if type(FormalizeMeterDB) ~= "table" then FormalizeMeterDB = {} end
    local d = FormalizeMeterDB
    d.next, d.list, d.ids = d.next or 1, d.list or {}, d.ids or {}
    return d
end
local function NewId() local d = H.DB() d.next = d.next + 1 return d.next - 1 end
function H.Find(id) for i, s in ipairs(H.DB().list) do if s.id == id then return s, i end end end
function H.Battle(s, id) for i, b in ipairs(s and s.battles or {}) do if b.id == id then return b, i end end end
function H.Open() local d = H.DB() return d.open and H.Find(d.open) or nil end

local sums = {}   -- [session id] = its overall, until something in it changes
local function Changed(s) if s then sums[s.id] = nil end end

function H.AddTo(to, actors)
    for key, a in pairs(actors or {}) do
        local t = to[key]
        if not t then t = { name = a.name, class = a.class }; to[key] = t end
        t.class = t.class or a.class
        for _, f in ipairs(H.FIELDS) do if a[f] and a[f] ~= 0 then t[f] = (t[f] or 0) + a[f] end end
        for f, list in pairs(a.s or {}) do
            t.s = t.s or {}
            t.s[f] = t.s[f] or {}
            for k, v in pairs(list) do t.s[f][k] = (t.s[f][k] or 0) + v end
        end
    end
    return to
end
-- A session's overall: { actors, dur }, the sum of its battles.
function H.Sum(s)
    if not s then return { actors = {}, dur = 0 } end
    local r = sums[s.id]
    if not r then
        r = { actors = {}, dur = 0 }
        for _, b in ipairs(s.battles) do H.AddTo(r.actors, b.actors); r.dur = r.dur + (b.dur or 0) end
        sums[s.id] = r
    end
    return r
end

-- The largest abilities of a list, the others as one.
local function Largest(list)
    local keys = {}
    for k in pairs(list) do if k ~= "other" then keys[#keys + 1] = k end end
    if #keys <= H.ABILITIES then return list end
    table.sort(keys, function(a, b) if list[a] ~= list[b] then return list[a] > list[b] end return tostring(a) < tostring(b) end)
    local out = { other = list.other or 0 }
    for i, k in ipairs(keys) do if i <= H.ABILITIES then out[k] = list[k] else out.other = out.other + list[k] end end
    return out
end
-- What is saved of the actors of a fight: no zeros, the largest abilities. nil when nothing happened.
function H.Pack(actors)
    local out, any = {}, false
    for key, a in pairs(actors or {}) do
        local t = { name = a.name, class = a.class }
        local has = false
        for _, f in ipairs(H.FIELDS) do if (a[f] or 0) > 0 then t[f] = a[f]; has = true end end
        for f, list in pairs(a.s or {}) do
            if next(list) and (a[f] or 0) > 0 then t.s = t.s or {}; t.s[f] = Largest(list) end
        end
        if has then out[key] = t; any = true end
    end
    return any and out or nil
end

local function Details(s)
    local n = 0
    for _, b in ipairs(s.battles) do for _, a in pairs(b.actors) do for _, list in pairs(a.s or {}) do for _ in pairs(list) do n = n + 1 end end end end
    return n
end
-- Keeps the store within its limits: the number of sessions, of battles in one, and of ability numbers in all.
function H.Trim()
    local d = H.DB()
    local keep = tonumber(S.Config and S.Config.Get("meter.keep")) or 20
    local i = 1
    while #d.list > math.max(1, keep) and i <= #d.list do
        if d.list[i].id ~= d.open then sums[d.list[i].id] = nil; table.remove(d.list, i) else i = i + 1 end
    end
    for _, s in ipairs(d.list) do
        while #s.battles > H.BATTLES do
            local a, b = s.battles[1], table.remove(s.battles, 2)
            if not a.joined then a.actors = H.AddTo({}, a.actors) end
            H.AddTo(a.actors, b.actors)
            a.dur, a.joined = (a.dur or 0) + (b.dur or 0), (a.joined or 1) + (b.joined or 1)
            a.name, a.boss, a.result = "Earlier fights (" .. a.joined .. ")", nil, nil
            a.actors = H.Pack(a.actors) or {}
            Changed(s)
        end
    end
    local all = 0
    for k = #d.list, 1, -1 do
        local s = d.list[k]
        if not s.short then
            all = all + Details(s)
            if all > H.DETAILS and k < #d.list then
                s.short = true
                for _, b in ipairs(s.battles) do for _, a in pairs(b.actors) do a.s = nil end end
                Changed(s)
            end
        end
    end
end

---------------------------------------------------------------------------
-- Sessions: where you are
---------------------------------------------------------------------------
local INSTANCE = { party = "dungeon", scenario = "dungeon", raid = "raid", pvp = "battleground", arena = "arena" }
function H.Place()
    local inside, what = Call(IsInInstance)
    local kind = Plain(inside) and INSTANCE[Plain(what) or ""] or "world"
    if kind == "world" then return { kind = kind, key = kind, name = H.KINDS.world } end
    local r = { Call(GetInstanceInfo) }
    local name, id, difficulty = Plain(r[1]), Plain(r[8]), Plain(r[3])
    local p = { kind = kind, key = kind .. ":" .. tostring(id or name) .. ":" .. tostring(difficulty or 0), name = name or H.KINDS[kind] }
    if kind == "arena" or kind == "battleground" then
        local ms = Num(Call(GetBattlefieldInstanceRunTime))
        if ms and ms > 0 then p.began = Now() - math.floor(ms / 1000) end
    end
    return p
end
local function Match(kind) return kind == "arena" or kind == "battleground" end
-- Is the session `s` (last there at `at`) the one of the place `p`? A match is one session however often you come back to it.
local function Same(s, p, at)
    if s.key ~= p.key or s.over then return false end
    if Match(p.kind) then
        if s.began and p.began then return math.abs(s.began - p.began) < 90 end
        return s.stop == nil and Now() - at < 600
    end
    return Now() - at < H.RESUME
end

function H.Close(s, at)
    local d = H.DB()
    s.stop = at or Now()
    if d.open == s.id then d.open = nil end
    if #s.battles == 0 then   -- (nothing happened: nothing to look back at)
        local waiting = false
        for _, e in pairs(d.ids) do if e.s == s.id and e.dirty then waiting = true end end
        local _, i = H.Find(s.id)
        if i and not waiting then table.remove(d.list, i) end
    end
end

-- Called when the place may have changed, at login and now and then.
function H.Check()
    local d, p = H.DB(), H.Place()
    local s = H.Open()
    if s then
        if Same(s, p, s.seen or s.start) then
            s.seen, s.began = Now(), s.began or p.began
            return s
        end
        -- released outside a dungeon or raid: the run isn't over
        if p.kind == "world" and (s.kind == "dungeon" or s.kind == "raid") and Now() - (s.seen or s.start) < H.RESUME
            and Plain(Call(UnitIsGhost, "player")) then return s end
        H.encounter = nil
        if H.fight then H.EndFight() end
        -- (left just now, or at the last logout)
        H.Close(s, Now() - (s.seen or s.start) < 120 and Now() or s.seen)
    end
    for i = #d.list, 1, -1 do
        local o = d.list[i]
        if Same(o, p, o.stop or o.seen or o.start) then
            table.remove(d.list, i)
            table.insert(d.list, o)
            o.stop, o.seen, d.open = nil, Now(), o.id
            return o
        end
    end
    s = { id = NewId(), kind = p.kind, key = p.key, name = p.name, start = Now(), seen = Now(), began = p.began, battles = {} }
    d.list[#d.list + 1] = s
    d.open = s.id
    H.Trim()
    return s
end

---------------------------------------------------------------------------
-- Fights
---------------------------------------------------------------------------
local function UnitNameOf(unit)
    local n = Plain(Call(UnitName, unit))
    return type(n) == "string" and n ~= "" and n or nil
end
local function Opponents()
    local out = {}
    for i = 1, 5 do out[#out + 1] = UnitNameOf("arena" .. i) end
    return #out > 0 and "vs " .. table.concat(out, ", ") or nil
end
-- What a fight is called: the boss, the opponents, the place, or whom it was against.
function H.FightName(fight, s, given)
    if fight and fight.boss then return fight.boss end
    if s.kind == "arena" then return (fight and fight.foes) or Opponents() or s.name end
    if s.kind == "battleground" and fight and fight.place then return fight.place end
    if type(given) == "string" and given ~= "" then return given end
    return fight and (fight.foe or fight.place) or s.name
end
function H.StartFight()
    if H.fight then return H.fight end
    local s = H.Check()
    local place = Plain(Call(GetSubZoneText))
    if type(place) ~= "string" or place == "" then place = Plain(Call(GetRealZoneText)) end
    H.fight = { s = s.id, at = Now(), from = GetTime(), place = place, foe = UnitNameOf("target"), foes = s.kind == "arena" and Opponents() or nil }
    if H.encounter then H.fight.boss = H.encounter.name end
    M.BeginSegment()
    if M.HasOwnMeter() then H.Look() end
    return H.fight
end

local function InFight(unit)
    return Plain(Call(UnitAffectingCombat, unit)) and true or false
end
-- A fight goes on while you are in it, while its boss is, and, when you are dead, while the group near you still fights.
function H.Going()
    if (InCombatLockdown and InCombatLockdown()) or InFight("player") then return true end
    if H.encounter then return true end
    if Plain(Call(UnitIsDeadOrGhost, "player")) then
        local raid = IsInRaid and IsInRaid()
        for i = 1, raid and 40 or 4 do
            local u = (raid and "raid" or "party") .. i
            if Plain(Call(UnitExists, u)) and Plain(Call(UnitIsVisible, u)) and InFight(u) then return true end
        end
    end
    return false
end
local function File(s, fight, actors, dur, given, old)
    local b = old or { id = NewId() }
    b.name, b.at = H.FightName(fight, s, given), fight and fight.at or b.at or Now()
    b.boss, b.result, b.dur, b.actors = fight and fight.boss and true or b.boss, fight and fight.result or b.result, math.max(1, dur or 1), actors
    if not old then
        local at = #s.battles + 1
        while at > 1 and (s.battles[at - 1].at or 0) > b.at do at = at - 1 end
        table.insert(s.battles, at, b)
    end
    if s.kind == "arena" and b.name:find("^vs ") then s.foes = b.name end
    Changed(s)
    H.Trim()
    return b
end
function H.EndFight()
    local fight = H.fight
    if not fight then return end
    H.fight = nil
    local seg = M.data.current
    if seg and not seg.stop then seg.stop = GetTime() end
    local s = H.Find(fight.s)
    if not s then return end
    s.seen = Now()
    if M.HasOwnMeter() then
        H.Look(fight)
        fight.own = H.Pack(seg and seg.actors)   -- (what only Formalize counts: time impaired)
        H.Read()
    else
        local actors = H.Pack(seg and seg.actors)
        if actors then seg.battle = File(s, fight, actors, seg.stop - seg.start).id end
    end
end

---------------------------------------------------------------------------
-- The game's own meter: which of its fights are ours, and reading them once it lets us
---------------------------------------------------------------------------
-- db.ids[the game's id] = { s = session, b = battle, fight, dirty = to read, off = reset by the player, name }
local waiting = {}   -- [id] = the fight it belongs to, while this login lasts
local function Newest()
    local list, top = Call(C_DamageMeter.GetAvailableCombatSessions), nil
    if type(list) ~= "table" then return nil, {} end
    local known = {}
    for _, e in ipairs(list) do
        local id = Num(e.sessionID)
        if id then known[id] = e; if not top or id > top then top = id end end
    end
    return top, known
end
function H.Newest() return (Newest()) end
-- New ones belong to the fight going on (or just over).
function H.Look(fight)
    fight = fight or H.fight
    local d = H.DB()
    local top, known = Newest()
    for id in pairs(d.ids) do if not known[id] then d.ids[id] = nil end end
    if not fight then return end
    for id in pairs(known) do
        if not d.ids[id] and (H.first or 0) < id then d.ids[id] = { s = fight.s, dirty = true }; waiting[id] = fight end
        if waiting[id] == nil and d.ids[id] and d.ids[id].dirty then waiting[id] = fight end
    end
end
-- At login: what the game has from before, and we know nothing about, isn't ours.
function H.SkipOld()
    local top, known = Newest()
    H.first = 0
    for id, e in pairs(H.DB().ids) do   -- (a new start of the game counts from 1 again)
        local name = known[id] and Plain(known[id].name)
        if not known[id] or (e.b and e.name and name and e.name ~= name) then H.DB().ids[id] = nil end
    end
    for id in pairs(known) do if not H.DB().ids[id] and id > H.first then H.first = id end end
end

local TYPES = { { "DamageDone", "damage" }, { "HealingDone", "healing" }, { "DamageTaken", "taken" }, { "Absorbs", "mitigation" },
    { "Interrupts", "interrupts" }, { "Dispels", "dispels" }, { "Deaths", "deaths" } }
-- One of the game's fights as actors, or nil while something in it is still kept from us.
function H.FromGame(id)
    local actors, dur = {}, nil
    for _, t in ipairs(TYPES) do
        local which, field = Enum.DamageMeterType[t[1]], t[2]
        local ses = which ~= nil and Call(C_DamageMeter.GetCombatSessionFromID, id, which)
        if type(ses) == "table" then
            if IsSecret(ses.combatSources) or IsSecret(ses.totalAmount) then return nil end
            dur = dur or Num(ses.durationSeconds)
            for _, src in ipairs(ses.combatSources or {}) do
                local guid, name, total = src.sourceGUID, src.name, src.totalAmount
                if IsSecret(guid) or IsSecret(name) or IsSecret(total) then return nil end
                if Plain(src.sourceDisplayType) ~= 2 and (field ~= "deaths" or M.RealDeath(src)) then   -- (2: an enemy)
                    local pet = guid and M.data.pets[guid]
                    local owner = pet and M.data.names[pet]
                    local key = pet or guid or name or "?"
                    local a = actors[key]
                    if not a then
                        a = { name = owner and owner.name or name or "?", class = owner and owner.class or Plain(src.classFilename), s = {} }
                        if Ambiguate then a.name = Call(Ambiguate, a.name, "short") or a.name end
                        actors[key] = a
                    end
                    -- (a line for every death)
                    a[field] = (a[field] or 0) + (field == "deaths" and 1 or tonumber(total) or 0)
                    local one = field ~= "deaths" and Call(C_DamageMeter.GetCombatSessionSourceFromID, id, which, guid, src.sourceCreatureID)
                    if type(one) == "table" and not IsSecret(one.combatSpells) then
                        local list = a.s[field] or {}
                        a.s[field] = list
                        for _, sp in ipairs(one.combatSpells or {}) do
                            if IsSecret(sp.spellID) or IsSecret(sp.totalAmount) or IsSecret(sp.creatureName) then return nil end
                            local by = sp.creatureName ~= "" and sp.creatureName or (pet and name) or nil
                            local k = by and (tostring(sp.spellID) .. "|" .. by) or sp.spellID
                            if k then list[k] = (list[k] or 0) + (tonumber(sp.totalAmount) or 0) end
                        end
                    end
                end
            end
        end
    end
    for _, a in pairs(actors) do a.utility = (a.interrupts or 0) + (a.dispels or 0) end
    return actors, dur
end
-- Reads what is waiting. True when nothing is left.
function H.Read()
    if not M.HasOwnMeter() then return true end
    if InCombatLockdown and InCombatLockdown() then return false end
    local d, done = H.DB(), true
    local _, known = Newest()
    local order = {}
    for id, e in pairs(d.ids) do if e.dirty then order[#order + 1] = id end end
    table.sort(order)
    for _, id in ipairs(order) do
        local e, fight = d.ids[id], waiting[id]
        local s = H.Find(e.s)
        if e.off or not s or not known[id] then e.dirty = nil
        else
            local actors, dur = H.FromGame(id)
            if not actors then done = false
            elseif not (fight and fight == H.fight) then
                e.dirty = nil
                e.name = Plain(known[id].name)
                local own = fight and fight.own
                if own then
                    fight.own = nil
                    for key, a in pairs(own) do
                        local t = actors[key]
                        if not t then t = { name = a.name, class = a.class }; actors[key] = t end
                        t.impaired = a.impaired
                    end
                end
                local old = e.b and H.Battle(s, e.b)
                if old and not own then for key, a in pairs(old.actors) do if a.impaired and actors[key] then actors[key].impaired = a.impaired end end end
                local packed = H.Pack(actors)
                if packed then
                    e.b = File(s, fight, packed, dur or Num(known[id].durationSeconds) or 1, e.name, old).id
                end
            end
        end
    end
    return done
end

---------------------------------------------------------------------------
-- Reset: only what was chosen
---------------------------------------------------------------------------
local function Forget(test)
    local d = H.DB()
    for id, e in pairs(d.ids) do if test(e, id) then e.off, e.dirty, waiting[id] = true, nil, nil end end
end
function H.RemoveBattle(s, id)
    local _, i = H.Battle(s, id)
    if not i then return false end
    table.remove(s.battles, i)
    Changed(s)
    Forget(function(e) return e.b == id end)
    if M.data.current and M.data.current.battle == id then M.data.current = nil end
    return true
end
-- The fight going on or last seen.
function H.ResetCurrent()
    local s = H.fight and H.Find(H.fight.s) or H.Open()
    local seg = M.data.current
    if M.HasOwnMeter() then
        if H.fight then H.Look() end
        local top = Newest()
        local e = top and H.DB().ids[top]
        if e and e.b then for _, q in ipairs(H.DB().list) do if H.RemoveBattle(q, e.b) then break end end end
        if top then H.DB().ids[top] = { s = s and s.id, off = true } waiting[top] = nil end
        M.data.current = nil
    elseif seg and seg.battle then
        for _, q in ipairs(H.DB().list) do if H.RemoveBattle(q, seg.battle) then break end end
        M.data.current = nil
    end
    if H.fight then M.BeginSegment(true) end
end
function H.RemoveSession(s)
    local d = H.DB()
    local ids = {}
    for _, b in ipairs(s.battles) do ids[b.id] = true end
    Forget(function(e) return e.s == s.id end)
    if M.data.current and (ids[M.data.current.battle or 0] or (H.fight and H.fight.s == s.id)) then
        M.data.current = nil
        if H.fight then M.BeginSegment(true) end
    end
    sums[s.id] = nil
    if d.open == s.id then s.battles = {}   -- (you are still there: it starts again)
    else local _, i = H.Find(s.id) if i then table.remove(d.list, i) end end
end
function H.ResetAll()
    local d = H.DB()
    d.list, d.open, d.ids, sums, waiting = {}, nil, {}, {}, {}
    M.data.current = nil
    if C_DamageMeter and C_DamageMeter.ResetAllCombatSessions then Call(C_DamageMeter.ResetAllCombatSessions) end
    local s = H.Check()
    if H.fight then H.fight.s = s.id; M.BeginSegment(true) end
end

---------------------------------------------------------------------------
-- Events (once a design has a meter: M.Need)
---------------------------------------------------------------------------
-- /reload or a lost connection in the middle of a fight: the fight goes on when it still does, else it is kept as it was.
function H.Save()
    local d = H.DB()
    local s = H.Open()
    if s then s.seen = Now() end
    d.running = nil
    local f, seg = H.fight, M.data.current
    if f and seg then
        d.running = { fight = f, actors = seg.actors, lasted = GetTime() - seg.start, seen = Now(), encounter = H.encounter }
        f.from = nil
    end
end
function H.Restore()
    local d = H.DB()
    local r = d.running
    d.running = nil
    if type(r) ~= "table" or type(r.fight) ~= "table" then return end
    local s = H.Find(r.fight.s)
    if not s then return end
    local open = H.Open()
    local on = open == s and Now() - (r.seen or 0) < 180 and InFight("player")
    H.fight = r.fight
    M.data.current = { start = GetTime() - (r.lasted or 0) - (on and Now() - (r.seen or 0) or 0), actors = r.actors or {} }
    for id, e in pairs(d.ids) do if e.dirty and e.s == s.id then waiting[id] = r.fight end end
    if on then H.encounter = r.encounter return end
    M.data.current.stop = GetTime()
    H.EndFight()
end

local ev = CreateFrame("Frame")
H.events = ev
function H.Start()
    if H.started then return end
    H.started = true
    if M.HasOwnMeter() then H.SkipOld(); H.Look() end
    H.Check()
    H.Restore()
    for _, e in ipairs({ "PLAYER_REGEN_DISABLED", "PLAYER_REGEN_ENABLED", "ENCOUNTER_START", "ENCOUNTER_END", "PLAYER_ENTERING_WORLD",
        "ZONE_CHANGED_NEW_AREA", "PLAYER_UNGHOST", "PLAYER_ALIVE", "PLAYER_LOGOUT", "CHAT_MSG_SYSTEM", "PVP_MATCH_COMPLETE", "UPDATE_BATTLEFIELD_STATUS",
        "DAMAGE_METER_COMBAT_SESSION_UPDATED", "DAMAGE_METER_RESET" }) do pcall(ev.RegisterEvent, ev, e) end
    if InFight("player") and not H.fight then H.StartFight() end
end
local function Winner()
    local s = H.Open()
    if not s or not Match(s.kind) then return end
    local w = Num(Call(GetBattlefieldWinner))
    if not w then return end
    local mine = Num(Call(GetBattlefieldArenaFaction))
    if mine == nil and s.kind == "battleground" then mine = Plain(Call(UnitFactionGroup, "player")) == "Alliance" and 1 or 0 end
    s.result = w == 255 and "draw" or mine and (w == mine and "won" or "lost") or nil
end
function H.OnEvent(event, ...)
    if event == "PLAYER_REGEN_DISABLED" then H.StartFight()
    elseif event == "PLAYER_REGEN_ENABLED" then if H.fight and not H.Going() then H.EndFight() end
    elseif event == "ENCOUNTER_START" then
        local id, name = ...
        H.encounter = { id = Plain(id), name = Plain(name) }
        H.StartFight().boss = H.encounter.name
    elseif event == "ENCOUNTER_END" then
        local _, name, _, _, success = ...
        H.encounter = nil
        if H.fight then
            H.fight.boss = Plain(name) or H.fight.boss
            H.fight.result = Plain(success) == 1 and "kill" or "wipe"
            if not H.Going() then H.EndFight() end
        end
    elseif event == "PLAYER_LOGOUT" then H.Save()
    elseif event == "DAMAGE_METER_COMBAT_SESSION_UPDATED" then
        local _, id = ...
        id = Num(id)
        if id and M.HasOwnMeter() then
            local e = H.DB().ids[id]
            if e and not e.off then e.dirty = true elseif not e then H.Look() end
        end
    elseif event == "DAMAGE_METER_RESET" then
        -- the game's own numbers were cleared; the history isn't
        H.DB().ids, waiting, H.first = {}, {}, 0
    elseif event == "CHAT_MSG_SYSTEM" then
        -- "%s has been reset.": the next run there is a new one
        local text = Plain((...))
        if type(text) == "string" and type(INSTANCE_RESET_SUCCESS) == "string" then
            local a, b = INSTANCE_RESET_SUCCESS:match("^(.-)%%s(.*)$")
            if a and text:sub(1, #a) == a and (b == "" or text:sub(-#b) == b) then
                local place = text:sub(#a + 1, -#b - 1)
                for _, s in ipairs(H.DB().list) do if s.name == place and s.id ~= H.DB().open then s.over = true end end
            end
        end
    elseif event == "PVP_MATCH_COMPLETE" or event == "UPDATE_BATTLEFIELD_STATUS" then Winner()
    else H.Check() end
end
ev:SetScript("OnEvent", function(_, event, ...)
    local ok, err = pcall(H.OnEvent, event, ...)
    if not ok then S.Debug("Sessions: " .. tostring(err)) end
    M.RefreshAll()
end)
-- Twice a second (the meter's own timer).
local ticks = 0
function H.Tick()
    if not H.started then return end
    ticks = ticks + 1
    if H.fight and not H.Going() then H.EndFight(); M.RefreshAll() end
    if ticks % 4 == 0 and M.HasOwnMeter() then
        for _, e in pairs(H.DB().ids) do if e.dirty then H.Read() M.RefreshAll() break end end
    end
    if ticks % 60 == 0 then local s = H.Open() if s then s.seen = Now() end end
end
if S.Config and S.Config.OnChange then S.Config.OnChange("meter.keep", function() H.Trim(); H.CheckViews() end) end

---------------------------------------------------------------------------
-- What the meter shows of it: a view is "current", "overall" or { s = session, b = battle or nil }
---------------------------------------------------------------------------
local function Clock(t) return date("%H:%M", t or 0) end
local function Day(t) return date("%Y%m%d", t) == date("%Y%m%d", Now()) and Clock(t) or date("%d.%m. %H:%M", t) end
function H.Length(sec)
    sec = math.floor((tonumber(sec) or 0) + 0.5)
    if sec >= 3600 then return ("%d:%02d:%02d"):format(math.floor(sec / 3600), math.floor(sec % 3600 / 60), sec % 60) end
    return ("%d:%02d"):format(math.floor(sec / 60), sec % 60)
end
function H.SessionName(s) return s.name .. (s.foes and " " .. s.foes or "") .. (s.result and " (" .. s.result .. ")" or "") end
function H.BattleName(b) return b.name .. (b.result and " (" .. b.result .. ")" or "") end
function H.SessionLabel(s)
    local last = s.stop or (H.DB().open == s.id and Now()) or s.seen or s.start
    return ("%s, %s, %s"):format(H.SessionName(s), Day(s.start), H.Length(last - s.start))
end
function H.BattleLabel(b) return ("%s, %s, %s"):format(H.BattleName(b), Clock(b.at), H.Length(b.dur)) end

-- The actors and length of a view; nil when it is gone. live: the fight going on is in it.
function H.Actors(view)
    if type(view) == "table" then
        local s = H.Find(view.s)
        if not s then return nil end
        if not view.b then local r = H.Sum(s) return r.actors, r.dur end
        local b = H.Battle(s, view.b)
        if not b then return nil end
        return b.actors, b.dur
    end
    local seg = M.data.current
    local len = seg and math.max(1, (seg.stop or GetTime()) - seg.start) or 0
    if view ~= "overall" then return seg and seg.actors or {}, len end
    local r = H.Sum(H.Open())
    if not (H.fight and seg and not seg.stop) then return r.actors, r.dur end
    return H.AddTo(H.AddTo({}, r.actors), seg.actors), r.dur + len
end
function H.ViewName(view)
    if view == "current" then return "the current fight" end
    if view == "overall" then local s = H.Open() return "all fights of this session" .. (s and " (" .. H.SessionName(s) .. ")" or "") end
    local s = H.Find(view.s)
    local b = s and view.b and H.Battle(s, view.b)
    return b and H.BattleLabel(b) or s and H.SessionLabel(s) or "it"
end
-- Meters that look at something that is gone go back to what they showed before.
function H.CheckViews()
    for _, m in ipairs(M.meters) do if m.view and not H.Actors(m.view) then m.view = nil end end
    M.UpdateModes()
end
function H.Reset(view)
    if view == "all" then H.ResetAll()
    elseif view == "current" then H.ResetCurrent()
    elseif view == "overall" then local s = H.Open() if s then H.RemoveSession(s) end
    else
        local s = H.Find(view.s)
        if s and view.b then H.RemoveBattle(s, view.b) elseif s then H.RemoveSession(s) end
    end
    H.CheckViews()
end
