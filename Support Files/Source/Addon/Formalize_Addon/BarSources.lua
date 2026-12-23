-- Formalize: more values a bar can show (checklist 1.8, Update 1 roles). Each returns
-- cur, max like the others in Bindings.lua; a value the client can't give shows empty (0 of 1).
--   pet.xp, pet.happiness          the hunter's pet
--   travel.flight                  in-flight progress (learned per route; first time: estimated)
--   craft.progress                 the tradeskill being made
--   prof.skill                     the first profession's skill
--   swing.melee, swing.ranged      swing timer and Auto Shot
--   totem.time                     the time left on the longest-running totem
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
BAR["pet.happiness"] = { events = { "UNIT_HAPPINESS", "UNIT_PET" }, poll = "slow", fn = function()
    local h = Num(Call(GetPetHappiness))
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
    local want, seen = 1, 0   -- the first profession
    for i = 1, (Num(Call(GetNumSkillLines)) or 0) do
        local name, header, _, rank, _, _, max, abandon = Call(GetSkillLineInfo, i)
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
local swing = { melee = 0, ranged = 0 }
local guid
local log = CreateFrame("Frame")
S.CombatLog(log)   -- (not on clients that refuse it to addons: the melee swing bar then stays empty)
log:RegisterEvent("UNIT_SPELLCAST_SUCCEEDED")
log:SetScript("OnEvent", function(_, event, unit, _, spellID)
    if event == "UNIT_SPELLCAST_SUCCEEDED" then
        if unit == "player" and (spellID == 75 or spellID == 5019) then swing.ranged = Now() end   -- Auto Shot / Shoot
        return
    end
    guid = guid or Call(UnitGUID, "player")
    local _, sub, _, source = Call(CombatLogGetCurrentEventInfo)
    if source and source == guid and (sub == "SWING_DAMAGE" or sub == "SWING_MISSED") then swing.melee = Now() end
end)
local function SwingValue(last, speed)
    speed = Num(speed)
    if not speed or speed <= 0 or last <= 0 then return 0, 1 end
    local t = Now() - last
    if t >= speed then return speed, speed end
    return t, speed
end
BAR["swing.melee"] = { poll = "frame", fn = function() return SwingValue(swing.melee, (Call(UnitAttackSpeed, "player"))) end }
BAR["swing.ranged"] = { poll = "frame", fn = function() return SwingValue(swing.ranged, (Call(UnitRangedDamage, "player"))) end }
B.Swing = swing

-------------------------------------------------------------------- totems
BAR["totem.time"] = { events = { "PLAYER_TOTEM_UPDATE" }, poll = "fast", fn = function()
    local best, bestDur
    for i = 1, 4 do
        local have, _, start, dur = Call(GetTotemInfo, i)
        start, dur = Num(start), Num(dur)
        if have and start and dur and dur > 0 then
            local left = start + dur - Now()
            if left > 0 and (not best or left > best) then best, bestDur = left, dur end
        end
    end
    if not best then return 0, 1 end
    return best, bestDur
end }

-------------------------------------------------------------------- gear and bags
BAR["gear.durability"] = { events = { "UPDATE_INVENTORY_DURABILITY" }, poll = "slow", fn = function()
    local low
    for slot = 1, 18 do
        local cur, max = Call(GetInventoryItemDurability, slot)
        cur, max = Num(cur), Num(max)
        if cur and max and max > 0 and (not low or cur / max < low) then low = cur / max end
    end
    if not low then return 1, 1 end
    return math.floor(low * 100 + 0.5), 100
end }
local function BagSlots(bag)
    local CC = C_Container
    local total = Num(CC and CC.GetContainerNumSlots and Call(CC.GetContainerNumSlots, bag) or Call(GetContainerNumSlots, bag)) or 0
    local free = Num(CC and CC.GetContainerNumFreeSlots and Call(CC.GetContainerNumFreeSlots, bag) or Call(GetContainerNumFreeSlots, bag)) or 0
    return total, free
end
B.BagSlots = BagSlots
BAR["bags.space"] = { events = { "BAG_UPDATE" }, poll = "slow", fn = function()
    local total, free = 0, 0
    for bag = 0, 4 do
        local t, f = BagSlots(bag)
        total, free = total + t, free + f
    end
    if total <= 0 then return 0, 1 end
    return total - free, total
end }
