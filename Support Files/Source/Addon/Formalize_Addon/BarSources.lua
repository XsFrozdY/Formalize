-- Formalize: more values a bar can show (checklist 1.8, Update 1 roles). Each returns
-- cur, max like the others in Bindings.lua; a value the client can't give shows empty (0 of 1).
--   pet.xp, pet.happiness          the hunter's pet
--   travel.flight                  in-flight progress (learned per route; first time: estimated)
--   craft.progress                 the tradeskill being made
--   prof.skill                     the first profession's skill
--   swing.melee, swing.ranged      swing timer and Auto Shot
--   totem.time                     the time left on the longest-running totem
--   power.mana                     your mana, also while a druid form runs on rage or energy
--   gear.durability                the most worn item's durability
--   bags.space                     bag slots in use
local S = Formalize
local B = S.Bindings
local BAR = B.BAR_GLOBAL
local Num = B.Num

local function Now() return (GetTime and GetTime()) or 0 end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g, h = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g, h end
    return nil
end

-------------------------------------------------------------------- pet
BAR["pet.xp"] = { events = { "UNIT_PET_EXPERIENCE", "UNIT_PET" }, poll = "slow", fn = function()
    local c, m = Call(GetPetExperience)
    local cur, max = Num(c), Num(m)
    if not cur or not max or max <= 0 then return 0, 1 end
    return cur, max
end }
BAR["pet.happiness"] = { events = { "UNIT_HAPPINESS", "UNIT_PET", "PLAYER_ENTERING_WORLD" }, poll = "slow", fn = function()
    local h = B.PetMood()
    if not h then return 0, 3 end
    return h, 3
end }

-------------------------------------------------------------------- travel
-- Flights: Flight.lua learns every route's time and knows the flight in progress.
BAR["travel.flight"] = { events = { "PLAYER_CONTROL_LOST", "PLAYER_CONTROL_GAINED" }, poll = "fast", fn = function()
    local cur, total
    if S.Flight then cur, total = S.Flight.Progress() end
    if cur then return cur, total end
    return 0, 1
end }

-------------------------------------------------------------------- professions
BAR["craft.progress"] = { events = { "UNIT_SPELLCAST_START", "UNIT_SPELLCAST_STOP", "UNIT_SPELLCAST_SUCCEEDED" }, poll = "frame", fn = function()
    local name, _, _, startMs, endMs, isTrade = Call(UnitCastingInfo, "player")
    startMs, endMs = Num(startMs), Num(endMs)
    if not name or not isTrade or not startMs or not endMs or endMs <= startMs then return 0, 1 end
    return math.max(0, Now() * 1000 - startMs), endMs - startMs
end }
BAR["prof.skill"] = { events = { "SKILL_LINES_CHANGED" }, poll = "slow", fn = function()
    if GetProfessions and GetProfessionInfo then
        local first, second = Call(GetProfessions)
        if not (first or second) then return 0, 1 end
        local _, _, rank, max = Call(GetProfessionInfo, first or second)
        return Num(rank) or 0, math.max(1, Num(max) or 1)
    end
    local want, seen = 1, 0   -- the first profession
    for i = 1, (Num(Call(S.Api("GetNumSkillLines"))) or 0) do
        local name, header, _, rank, _, _, max, abandon = Call(S.Api("GetSkillLineInfo"), i)
        if name and not header and abandon then
            seen = seen + 1
            if seen == want then return Num(rank) or 0, math.max(1, Num(max) or 1) end
        end
    end
    return 0, 1
end }

-------------------------------------------------------------------- swing timers
-- Melee: from each swing of yours (the combat log) to the next, at your attack speed.
-- Ranged: Auto Shot, from each shot to the next at your ranged speed.
-- WoW Forever has no combat log for addons, but says each swing itself (PLAYER_SWING: how long it takes, which hand).
local swing = { melee = 0, ranged = 0 }
function B.OnSwing(event, duration, hand)
    if B.IsSecret(duration) or B.IsSecret(hand) or type(duration) ~= "number" or duration <= 0 or duration == math.huge then return end
    local T = type(Enum) == "table" and Enum.PlayerSwingType
    if type(T) ~= "table" then return end
    if hand == T.MainHand then swing.melee, swing.meleeSpeed = Now(), duration
    elseif hand == T.Ranged then swing.ranged, swing.rangedSpeed = Now(), duration end
end
local guid
local log = CreateFrame("Frame")
S.CombatLog(log)   -- (not on clients that refuse it to addons: the melee swing bar then stays empty)
local native = type(C_SwingTimer) == "table" and pcall(log.RegisterEvent, log, "PLAYER_SWING")
if not native then log:RegisterEvent("UNIT_SPELLCAST_SUCCEEDED") end
log:SetScript("OnEvent", function(_, event, unit, hand, spellID)
    if event == "PLAYER_SWING" then B.OnSwing(event, unit, hand) return end
    if event == "UNIT_SPELLCAST_SUCCEEDED" then
        if unit == "player" and (spellID == 75 or spellID == 5019) then swing.ranged = Now() end   -- Auto Shot / Shoot
        return
    end
    guid = guid or Call(UnitGUID, "player")
    local _, sub, _, source = Call(S.Api("CombatLogGetCurrentEventInfo"))
    if source and source == guid and (sub == "SWING_DAMAGE" or sub == "SWING_MISSED") then swing.melee = Now() end
end)
local function SwingValue(last, speed)
    speed = Num(speed)
    if not speed or speed <= 0 or last <= 0 then return 0, 1 end
    local t = Now() - last
    if t >= speed then return speed, speed end
    return t, speed
end
BAR["swing.melee"] = { poll = "frame", fn = function() return SwingValue(swing.melee, swing.meleeSpeed or (Call(UnitAttackSpeed, "player"))) end }
BAR["swing.ranged"] = { poll = "frame", fn = function() return SwingValue(swing.ranged, swing.rangedSpeed or (Call(UnitRangedDamage, "player"))) end }
B.Swing = swing

-------------------------------------------------------------------- totems
-- One totem slot: nil while it is empty, else its time left, its length, its name and its icon. In fights the game may
-- keep all of it secret: then the fifth answer is whether there is a totem (secret too) and the sixth the game's own
-- clock, or nothing when it gives none.
function B.Totem(i)
    local have, name, start, dur, icon = Call(GetTotemInfo, i)
    if B.IsSecret(have) or B.IsSecret(start) or B.IsSecret(dur) then
        local clock = Call(GetTotemDuration, i)
        if type(clock) == "nil" then return nil end
        return nil, nil, name, icon, have, clock
    end
    start, dur = Num(start), Num(dur)
    if not have or not start or not dur or dur <= 0 then return nil end
    local left = start + dur - Now()
    if left <= 0 then return nil end
    return left, dur, name, icon
end
local longest = 1   -- the slot that runs longest, as last known
BAR["totem.time"] = { events = { "PLAYER_TOTEM_UPDATE" }, poll = "fast", fn = function()
    local best, bestDur, slot
    for i = 1, 4 do
        local left, dur = B.Totem(i)
        if left and (not best or left > best) then best, bestDur, slot = left, dur, i end
    end
    if best then longest = slot
    else
        local clock = select(6, B.Totem(longest))
        local share
        if clock then share = B.ClockShare(clock, true) end
        if type(share) ~= "nil" then return share, 1, nil, nil, B.ClockFn(clock, true) end
    end
    if not best then return 0, 1 end
    return best, bestDur
end }

-------------------------------------------------------------------- mana
local MANA_TYPE = type(Enum) == "table" and Enum.PowerType and Num(Enum.PowerType.Mana) or 0
BAR["power.mana"] = { events = { "UNIT_DISPLAYPOWER", "PLAYER_ENTERING_WORLD" }, poll = "fast", fn = function()
    local cur, max = Call(UnitPower, "player", MANA_TYPE), Call(UnitPowerMax, "player", MANA_TYPE)
    if type(cur) == "nil" or type(max) == "nil" then return 0, 1 end
    if not B.IsSecret(max) and max <= 0 then return 0, 1 end
    return cur, max, nil, nil, UnitPowerPercent and function(c) return UnitPowerPercent("player", MANA_TYPE, false, c) end or nil
end }
-- Has the player mana that their power bar doesn't show (a druid as a bear or a cat)?
local aside = false
function B.ManaAside()
    local _, class = Call(UnitClass, "player")
    if B.IsSecret(class) or class ~= "DRUID" then return false end
    local kind = Call(UnitPowerType, "player")
    if not B.IsSecret(kind) and type(kind) == "number" then aside = kind ~= MANA_TYPE end
    return aside
end

-------------------------------------------------------------------- gear and bags
BAR["gear.durability"] = { events = { "UPDATE_INVENTORY_DURABILITY", "UPDATE_INVENTORY_ALERTS" }, poll = "slow", fn = function()
    local low
    for slot = 1, 18 do
        local cur, max = Call(GetInventoryItemDurability, slot)
        cur, max = Num(cur), Num(max)
        if cur and max and max > 0 and (not low or cur / max < low)
            and not (S.Durability and S.Durability.Thrown(slot)) then low = cur / max end
    end
    if not low then return 1, 1 end
    return math.floor(low * 100 + 0.5), 100
end }
local function BagSlots(bag)
    local CC = C_Container
    local total = Num(CC and CC.GetContainerNumSlots and Call(CC.GetContainerNumSlots, bag) or Call(GetContainerNumSlots, bag)) or 0
    local free, family = Call(CC and CC.GetContainerNumFreeSlots or GetContainerNumFreeSlots, bag)
    return total, Num(free) or 0, (Num(family) or 0) ~= 0
end
B.BagSlots = BagSlots   -- slots, free slots, whether only some items fit (quiver, soul bag, herbs)
-- The room for anything: special bags don't count, a full backpack beside an empty quiver is full.
function B.BagSpace()
    local total, free = 0, 0
    for bag = 0, tonumber(NUM_BAG_SLOTS) or 4 do
        local t, f, special = BagSlots(bag)
        if not special then total, free = total + t, free + f end
    end
    return total, free
end
BAR["bags.space"] = { events = { "BAG_UPDATE" }, poll = "slow", fn = function()
    local total, free = B.BagSpace()
    if total <= 0 then return 0, 1 end
    return total - free, total
end }
