-- Formalize: the one-bag's rules (checklist 4.10, U1 8.3-8.21), over the tables of BagsData.lua and
-- BagsFlags.lua. Bags.lua draws.
--   * which stack of an item is shown and used: the smallest, but the largest while things are moved
--     away (bank or mail open); one that is locked (on its way) only when there is no other
--   * a stack you split off stays a slot of its own until it is put back, or gone
--   * what is moved by itself: special items into their bags (what the character's professions and
--     level need first), the smallest part of a stack onto the second smallest, bigger bags filled
--     first; one move at a time (D.PlanMove, the mover of BagsData.lua)
--   * Alt+click with mail open attaches every stack
--   * what doesn't fit is dimmed while a spell, kit or crate waits for an item
local S = Formalize
local B = S.Bags
local D, F = B.Data, B.Flags
local L = {}
B.Rules = L

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g end
end
local function N(v) return tonumber(v) or 0 end

---------------------------------------------------------------------------
-- Stacks split off by hand
---------------------------------------------------------------------------
function L.Splits()
    local c = D.CharData()
    if not c then return {} end
    c.splits = c.splits or {}
    return c.splits
end
function L.IsSplit(bag, slot, id)
    local s = L.Splits()[tostring(bag) .. ":" .. tostring(slot)]
    return s ~= nil and (id == nil or s == id)
end
-- Slots that no longer hold it are free again.
function L.CleanSplits(live)
    local splits = L.Splits()
    for key, id in pairs(splits) do
        local bag, slot = key:match("^(-?%d+):(%d+)$")
        local c = live and live[tonumber(bag)]
        if c then
            local it = c.slots[tonumber(slot)]
            if not it or it.id ~= id then
                -- (put down a moment ago: the bag may not have caught up yet)
                if not L.fresh or L.fresh.key ~= key or D.Now() > L.fresh.t + 3 then splits[key] = nil end
            end
        end
    end
end
local inHand
function L.OnSplit(bag, slot, n)
    local it = D.SlotInfo(bag, slot)
    inHand = it and it.id and { id = it.id, t = D.Now() } or nil
end
function L.OnPickup(bag, slot)
    local held = inHand
    if not held then return end
    inHand = nil
    if D.Now() - held.t > 120 then return end
    local s = D.SlotInfo(bag, slot)
    if s and s.id and s.id ~= held.id then return end
    local c = B.live and B.live[bag]
    if c and c.slots[slot] then return end       -- put onto a stack: merged, not a stack of its own
    local key = bag .. ":" .. slot
    L.Splits()[key] = held.id
    L.fresh = { key = key, t = D.Now() }
end

---------------------------------------------------------------------------
-- Virtual stacks
---------------------------------------------------------------------------
-- Is `a` a better slot to show and use than `b`?
function L.Better(a, b)
    if (a.locked and true or false) ~= (b.locked and true or false) then return not a.locked end
    local ac, bc = N(a.count), N(b.count)
    if ac ~= bc then
        if L.moving then return ac > bc end
        return ac < bc
    end
    return false
end
L.moving = false
function L.SetMoving()
    local on = B.bankOpen or L.mail or false
    if on ~= L.moving then L.moving = on; if B.isOpen then B.ScheduleLayout() end end
end
function L.Slots(e)
    local seen, n = {}, 0
    for _, m in ipairs(e.members or {}) do
        local k = tostring(m.bag) .. ":" .. tostring(m.slot)
        if not seen[k] then seen[k] = true; n = n + 1 end
    end
    return n
end

---------------------------------------------------------------------------
-- What a special bag takes first
---------------------------------------------------------------------------
-- trade goods subclass -> the professions (skill line ids) that use it
local USED_BY = { [5] = { 197, 129 }, [6] = { 165, 393 }, [7] = { 186, 164, 202, 755 }, [8] = { 185 }, [9] = { 171, 182, 773 }, [10] = { 171, 164, 333 },
    [12] = { 333 }, [4] = { 755 }, [1] = { 202 }, [2] = { 202 }, [3] = { 202 } }
local BY_NAME = { alchemy = 171, blacksmithing = 164, cooking = 185, enchanting = 333, engineering = 202, ["first aid"] = 129, fishing = 356, herbalism = 182,
    inscription = 773, jewelcrafting = 755, leatherworking = 165, mining = 186, skinning = 393, tailoring = 197 }
-- skill line id -> skill
function L.Professions()
    local out = {}
    if type(GetProfessions) == "function" then
        local list = { pcall(GetProfessions) }
        for i = 2, 8 do
            if list[1] and list[i] then
                local name, _, rank, _, _, _, line = Call(GetProfessionInfo, list[i])
                line = line or (type(name) == "string" and BY_NAME[name:lower()])
                if line then out[line] = N(rank) end
            end
        end
    end
    if not next(out) and S.Api("GetNumSkillLines") then
        for i = 1, N(Call(S.Api("GetNumSkillLines"))) do
            local name, header, _, rank = Call(S.Api("GetSkillLineInfo"), i)
            local line = type(name) == "string" and not header and BY_NAME[name:lower()]
            if line then out[line] = N(rank) end
        end
    end
    return out
end
-- Higher = goes in first.
function L.Priority(it, profs, level)
    if it.classID == 6 then   -- ammo: the best you can use, then what you can't yet
        local need = N(it.minLevel) > 0 and N(it.minLevel) or N(it.ilvl)
        if need <= level then return 1000 + need end
        return 500 - need
    end
    local best = 0
    for _, line in ipairs(it.classID == 7 and USED_BY[it.subClassID] or {}) do
        if profs[line] then
            -- (materials for skill 300 are around item level 60: how near they are to your skill)
            local far = math.min(99, math.abs(N(it.ilvl) - profs[line] / 5))
            best = math.max(best, 1000 + 100 - far)
        end
    end
    return best
end

---------------------------------------------------------------------------
-- The next move (one per tick), or nil: srcBag, srcSlot, dstBag, dstSlot, reason
---------------------------------------------------------------------------
local function Movable(c, slot, now)
    local it = c.slots[slot]
    if it and not it.locked and not D.Busy(c.bag, slot, now) and not L.IsSplit(c.bag, slot, it.id) then return it end
end
local function Tried(c, slot, dst) return D.failed[c.bag .. ":" .. slot .. ">" .. dst.bag] or 0 end

function D.PlanMove(containers, opts)
    opts = opts or {}
    local now = D.Now()
    local ordered = {}
    for _, c in pairs(containers) do if not c.readonly then ordered[#ordered + 1] = c end end
    table.sort(ordered, function(a, b) return a.bag < b.bag end)
    local normal = {}
    for _, c in ipairs(ordered) do if c.kind == "bags" and c.type == "normal" then normal[#normal + 1] = c end end

    -- 1. special bags, the most useful first; a full one gives its least useful for a better one
    if opts.autofill then
        local profs, level
        for _, special in ipairs(ordered) do
            if (special.kind == "bags" or special.kind == "keys") and D.IsSpecial(special.type) then
                profs = profs or L.Professions()
                level = level or N(Call(UnitLevel, "player"))
                local bestP, bestC, bestSlot
                for _, src in ipairs(normal) do
                    for slot = 1, src.size do
                        local it = Movable(src, slot, now)
                        if it and D.Fits(special, it) and Tried(src, slot, special) < 3 then
                            local p = L.Priority(it, profs, level)
                            if not bestP or p > bestP then bestP, bestC, bestSlot = p, src, slot end
                        end
                    end
                end
                if bestP then
                    local free = D.FreeSlotsOf(special, now)
                    if #free > 0 then return bestC.bag, bestSlot, special.bag, free[1], "fill" end
                    local lowP, lowSlot
                    for slot = 1, special.size do
                        local it = Movable(special, slot, now)
                        if it then
                            local p = L.Priority(it, profs, level)
                            if not lowP or p < lowP then lowP, lowSlot = p, slot end
                        end
                    end
                    if lowP and bestP > lowP then return bestC.bag, bestSlot, special.bag, lowSlot, "swap" end
                end
            end
        end
    end

    -- 2. the smallest part of a stack fills the second smallest (per place: bags / bank)
    local groups, keys = {}, {}
    for _, c in ipairs(ordered) do
        local place = (c.kind == "bank" or c.kind == "reagentbank") and "bank" or "bags"
        for slot = 1, c.size do
            local it = Movable(c, slot, now)
            local max = it and N(it.maxStack) or 0
            if it and it.id and max > 1 and N(it.count) < max then
                local key = place .. ":" .. it.id
                if not groups[key] then groups[key] = {}; keys[#keys + 1] = key end
                table.insert(groups[key], { c = c, slot = slot, it = it, special = D.IsSpecial(c.type) and D.Fits(c, it) })
            end
        end
    end
    table.sort(keys)
    for _, k in ipairs(keys) do
        local g = groups[k]
        table.sort(g, function(a, b)
            if N(a.it.count) ~= N(b.it.count) then return N(a.it.count) < N(b.it.count) end
            if a.c.bag ~= b.c.bag then return a.c.bag > b.c.bag end
            return a.slot > b.slot
        end)
        for i = 1, #g do
            for j = i + 1, #g do
                local src, dst = g[i], g[j]
                -- never out of a special bag into a normal one
                if src.special and not dst.special then src, dst = dst, src end
                if Tried(src.c, src.slot, dst.c) < 3 then return src.c.bag, src.slot, dst.c.bag, dst.slot, "stack" end
            end
        end
    end

    -- 3. the backpack (it can't be swapped) and the bigger bags first, so the smaller ones are empty
    if opts.autofill then
        local rank = {}
        for i, c in ipairs(normal) do rank[i] = c end
        table.sort(rank, function(a, b)
            local ab, bb = a.bag == D.BACKPACK, b.bag == D.BACKPACK
            if ab ~= bb then return ab end
            if a.size ~= b.size then return a.size > b.size end
            return a.bag < b.bag
        end)
        for i = #rank, 2, -1 do
            for slot = rank[i].size, 1, -1 do
                if Movable(rank[i], slot, now) then
                    for j = 1, i - 1 do
                        local free = D.FreeSlotsOf(rank[j], now)
                        if #free > 0 and Tried(rank[i], slot, rank[j]) < 3 then return rank[i].bag, slot, rank[j].bag, free[1], "bigger" end
                    end
                end
            end
        end
    end
    return nil
end

---------------------------------------------------------------------------
-- Mail
---------------------------------------------------------------------------
function L.MailOpen() return type(SendMailFrame) == "table" and SendMailFrame.IsVisible and SendMailFrame:IsVisible() and true or false end
-- Every stack of an entry goes on the letter, as far as there is room; returns how many.
function L.Attach(e)
    if not L.MailOpen() or D.CursorBusy() or type(ClickSendMailItemButton) ~= "function" then return 0 end
    local room = N(_G.ATTACHMENTS_MAX_SEND) > 0 and _G.ATTACHMENTS_MAX_SEND or 12
    for i = 1, room do if Call(GetSendMailItem, i) then room = room - 1 end end
    local list = {}
    for _, m in ipairs(e.members or {}) do if not m.locked and not m.readonly then list[#list + 1] = m end end
    table.sort(list, function(a, b) return N(a.count) > N(b.count) end)
    local n = 0
    for _, m in ipairs(list) do
        local now = D.SlotInfo(m.bag, m.slot)
        if n < room and now and now.id == m.id and not now.locked then
            D.Pickup(m.bag, m.slot)
            pcall(ClickSendMailItemButton)
            if D.CursorBusy() then if ClearCursor then ClearCursor() end break end   -- (soulbound: the game keeps it)
            n = n + 1
        end
    end
    return n
end
function L.Clicked(b)
    local e = b.FormalizeEntry
    if not e or e.empty or not (IsAltKeyDown and IsAltKeyDown()) then return false end
    return L.Attach(e) > 0
end

---------------------------------------------------------------------------
-- Dim what doesn't fit
---------------------------------------------------------------------------
local used   -- { text, t }: what was used last (a kit, a crate, a spell of an action bar)
local function Lines(info)
    local out = {}
    for _, l in ipairs(type(info) == "table" and info.lines or {}) do
        if type(l.leftText) == "string" and not (S.Bindings and S.Bindings.IsSecret(l.leftText)) then out[#out + 1] = l.leftText end
    end
    return table.concat(out, "\n"):lower()
end
function L.UsedItem(bag, slot)
    local text = Lines(Call(C_TooltipInfo and C_TooltipInfo.GetBagItem, bag, slot))
    used = text ~= "" and { text = text, t = D.Now(), bag = bag, slot = slot } or nil
end
function L.UsedSpell(id)
    local name = id and (Call(C_Spell and C_Spell.GetSpellName, id) or Call(GetSpellInfo, id)) or ""
    local text = (tostring(name) .. "\n" .. tostring(Call(C_Spell and C_Spell.GetSpellDescription or GetSpellDescription, id) or "")):lower()
    used = #text > 1 and { text = text, t = D.Now() } or nil
end

local SLOT_WORDS = { INVTYPE_CHEST = "chest", INVTYPE_ROBE = "chest", INVTYPE_LEGS = "leg", INVTYPE_HAND = "hand", INVTYPE_FEET = "feet",
    INVTYPE_CLOAK = "cloak", INVTYPE_WRIST = "wrist", INVTYPE_HEAD = "head", INVTYPE_SHOULDER = "shoulder", INVTYPE_SHIELD = "shield",
    INVTYPE_WEAPON = "weapon", INVTYPE_2HWEAPON = "weapon", INVTYPE_WEAPONMAINHAND = "weapon", INVTYPE_WEAPONOFFHAND = "weapon" }
-- Does the text of what is being used ask for this item?
function L.TextWants(text, it)
    local name = tostring(it.name or ""):lower()
    if name ~= "" and text:find(name, 1, true) then return true end
    if text:find("scroll", 1, true) and it.classID == 0 and it.subClassID == 4 then return true end
    local word = SLOT_WORDS[it.equipLoc or ""]
    if word and (it.classID == 2 or it.classID == 4) and text:find(word, 1, true) then
        if word ~= "weapon" and word ~= "shield" and not (text:find("armor", 1, true) or text:find("enchant", 1, true)) then return false end
        local need = N(text:match("item level (%d+)") or text:match("level (%d+) and") or text:match("level (%d+) or"))
        return N(it.ilvl) >= need
    end
    return false
end
-- fn(item) -> fits, or nil when nothing waits for an item.
function L.Wants()
    -- the game's own answer, where the client has it (crates, enchanting, scrapping...)
    local U = _G.ItemButtonUtil
    if type(U) == "table" and type(U.GetItemContext) == "function" and Call(U.GetItemContext) ~= nil and type(ItemLocation) == "table" then
        local yes = type(U.ItemContextMatchResult) == "table" and U.ItemContextMatchResult.Match
        return function(it)
            if not it.bag then return true end
            local loc = Call(ItemLocation.CreateFromBagAndSlot, ItemLocation, it.bag, it.slot)
            local r = Call(U.GetItemContextMatchResultForItem, loc)
            return r == nil or r == yes
        end, true
    end
    if Call(SpellIsTargeting) and used and D.Now() - used.t < 60 then
        local text, bag, slot = used.text, used.bag, used.slot
        return function(it) return (it.bag == bag and it.slot == slot and bag ~= nil) or L.TextWants(text, it) end
    end
    return nil
end
local EQUIP = { "Head", "Neck", "Shoulder", "Back", "Chest", "Shirt", "Tabard", "Wrist", "Hands", "Waist", "Legs", "Feet", "Finger0", "Finger1", "Trinket0", "Trinket1",
    "MainHand", "SecondaryHand", "Ranged", "Ammo" }
L.DIM = 0.35
-- Bags.lua asks per button; the character sheet is dimmed here.
function L.UpdateDim()
    local fits, own = L.Wants()
    if fits and not own then
        -- nothing in the bags or worn matches: the text wasn't understood, so nothing is dimmed
        local any = false
        for _, c in pairs(B.live or {}) do
            for slot = 1, c.size or 0 do
                local it = c.slots[slot]
                if it and not (used and used.bag == c.bag and used.slot == slot) and fits(it) then any = true break end
            end
        end
        for i = 1, 19 do
            if any then break end
            local link = Call(GetInventoryItemLink, "player", i)
            if link and fits(D.Describe(link) or {}) then any = true end
        end
        if not any then fits = nil end
    end
    local changed = (L.fits ~= nil) ~= (fits ~= nil)
    L.fits = fits
    if fits or changed then
        for _, n in ipairs(EQUIP) do
            local b = _G["Character" .. n .. "Slot"]
            if type(b) == "table" and b.SetAlpha and b.GetID then
                local link = fits and Call(GetInventoryItemLink, "player", b:GetID())
                local it = link and D.Describe(link)
                b:SetAlpha((not fits or own or (it and fits(it))) and 1 or L.DIM)
            end
        end
        if B.isOpen then B.ScheduleLayout() end
    end
end

---------------------------------------------------------------------------
-- What happens in the game
---------------------------------------------------------------------------
if hooksecurefunc then
    local CC = type(_G.C_Container) == "table" and _G.C_Container or nil
    local function hook(name, fn)
        if CC and type(CC[name]) == "function" then hooksecurefunc(CC, name, fn)
        elseif type(_G[name]) == "function" then hooksecurefunc(name, fn) end
    end
    hook("SplitContainerItem", function(bag, slot, n) pcall(L.OnSplit, bag, slot, n) end)
    hook("PickupContainerItem", function(bag, slot) pcall(L.OnPickup, bag, slot) end)
    hook("UseContainerItem", function(bag, slot) pcall(L.UsedItem, bag, slot) end)
    if type(_G.UseAction) == "function" then
        hooksecurefunc("UseAction", function(slot)
            local t, id = Call(GetActionInfo, slot)
            if t == "spell" then pcall(L.UsedSpell, id) end
        end)
    end
end
local ev = CreateFrame("Frame")
for _, e in ipairs({ "CURRENT_SPELL_CAST_CHANGED", "MAIL_SHOW", "MAIL_CLOSED", "BANKFRAME_OPENED", "BANKFRAME_CLOSED" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    if e == "MAIL_SHOW" then L.mail = true elseif e == "MAIL_CLOSED" then L.mail = false
    elseif e == "CURRENT_SPELL_CAST_CHANGED" then S.After(0, function() pcall(L.UpdateDim) end) return end
    S.After(0, function() if B.ScheduleLayout then L.SetMoving() end end)
end)
if type(_G.ItemButtonUtil) == "table" and type(ItemButtonUtil.RegisterCallback) == "function" and type(ItemButtonUtil.Event) == "table" then
    pcall(ItemButtonUtil.RegisterCallback, ItemButtonUtil.Event.ItemContextChanged, function() pcall(L.UpdateDim) end, L)
end
