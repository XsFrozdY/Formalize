-- Formalize: bag data for the one-bag (Bags.lua).
--   * container API wrappers that work with the modern C_Container / C_Item API and the
--     old global functions (GetContainerItemInfo & co.)
--   * which containers exist (bags, reagent bag, keyring, bank, bank bags, reagent bank)
--     and what kind of special bag each one is (quiver, ammo pouch, soul bag, herb bag...)
--   * scanning, and the per-character copy in FormalizeBagsDB (account wide) used by
--     "Switch character" and to look at the bank away from the bank
--   * the automatic mover: restacks partial stacks and fills special bags first
--     (reagents -> reagent bag, arrows -> quiver, shards -> soul bag, herbs -> herb bag...)
--     out of combat, one move per tick, never touching locked items.

local S = Formalize
local B = S.Bags or {}
S.Bags = B
local D = {}
B.Data = D

---------------------------------------------------------------------------
-- Small helpers
---------------------------------------------------------------------------
local function band(a, b)
    if bit and bit.band then return bit.band(a, b) end
    if bit32 and bit32.band then return bit32.band(a, b) end
    local r, p = 0, 1
    while a > 0 and b > 0 do
        if a % 2 == 1 and b % 2 == 1 then r = r + p end
        a, b, p = math.floor(a / 2), math.floor(b / 2), p * 2
    end
    return r
end
D.band = band

local function Call(fn, ...)
    if type(fn) ~= "function" then return false end
    return pcall(fn, ...)
end

local function Now()
    return (GetTime and GetTime()) or 0
end

local function Enum(name, fallback)
    local e = _G.Enum and _G.Enum.BagIndex
    if type(e) == "table" and e[name] ~= nil then return e[name] end
    return fallback
end

function D.IdFromLink(link)
    if type(link) ~= "string" then return nil end
    return tonumber(link:match("item:(%-?%d+)"))
end

function D.NameFromLink(link)
    if type(link) ~= "string" then return nil end
    return link:match("%[(.-)%]")
end

local LINK_QUALITY = { ["9d9d9d"] = 0, ["ffffff"] = 1, ["1eff00"] = 2, ["0070dd"] = 3, ["a335ee"] = 4, ["ff8000"] = 5,
    ["e6cc80"] = 6, ["00ccff"] = 7 }
function D.QualityFromLink(link)
    if type(link) ~= "string" then return nil end
    local hex = link:match("|c%x%x(%x%x%x%x%x%x)")
    return hex and LINK_QUALITY[hex:lower()] or nil
end

---------------------------------------------------------------------------
-- Container API (modern first, old global functions second)
---------------------------------------------------------------------------
local CC = function() return _G.C_Container end
local CI = function() return _G.C_Item end

function D.NumSlots(bag)
    local fn = (CC() and CC().GetContainerNumSlots) or _G.GetContainerNumSlots
    local ok, n = Call(fn, bag)
    return ok and tonumber(n) or 0
end

-- free slots, bag family (0 = normal bag)
function D.FreeSlots(bag)
    local fn = (CC() and CC().GetContainerNumFreeSlots) or _G.GetContainerNumFreeSlots
    local ok, free, family = Call(fn, bag)
    if not ok then return 0, 0 end
    return tonumber(free) or 0, tonumber(family) or 0
end

-- One slot: a table, or nil when the slot is empty.
function D.SlotInfo(bag, slot)
    local c = CC()
    if c and c.GetContainerItemInfo then
        local ok, t = pcall(c.GetContainerItemInfo, bag, slot)
        if ok then
            if type(t) ~= "table" then return nil end
            local id = t.itemID or D.IdFromLink(t.hyperlink)
            if not id and not t.iconFileID then return nil end
            return { id = id, link = t.hyperlink, count = tonumber(t.stackCount) or 1, icon = t.iconFileID,
                locked = t.isLocked == true, quality = t.quality, readable = t.isReadable, lootable = t.hasLoot,
                noValue = t.hasNoValue, bound = t.isBound }
        end
    end
    if _G.GetContainerItemInfo then
        local ok, icon, count, locked, quality, readable, lootable, link, _, noValue, id = pcall(_G.GetContainerItemInfo, bag, slot)
        if ok and icon then
            return { id = id or D.IdFromLink(link), link = link, count = tonumber(count) or 1, icon = icon,
                locked = locked and true or false, quality = quality, readable = readable, lootable = lootable,
                noValue = noValue }
        end
    end
    return nil
end

-- isQuestItem, questID, isActive
function D.QuestInfo(bag, slot)
    local c = CC()
    if c and c.GetContainerItemQuestInfo then
        local ok, t = pcall(c.GetContainerItemQuestInfo, bag, slot)
        if ok and type(t) == "table" then return t.isQuestItem, t.questID, t.isActive end
    end
    if _G.GetContainerItemQuestInfo then
        local ok, isQuest, questID, active = pcall(_G.GetContainerItemQuestInfo, bag, slot)
        if ok then return isQuest, questID, active end
    end
    return nil
end

function D.Cooldown(bag, slot)
    local fn = (CC() and CC().GetContainerItemCooldown) or _G.GetContainerItemCooldown
    local ok, start, duration, enable = Call(fn, bag, slot)
    if not ok then return 0, 0, 0 end
    return tonumber(start) or 0, tonumber(duration) or 0, enable
end

function D.Pickup(bag, slot)
    local fn = (CC() and CC().PickupContainerItem) or _G.PickupContainerItem
    return (Call(fn, bag, slot))
end

-- Bought a moment ago and still returnable: never sold for its sell price behind the owner's back.
function D.Refundable(bag, slot)
    local fn = (CC() and CC().GetContainerItemPurchaseInfo) or _G.GetContainerItemPurchaseInfo
    if not fn then return false end
    local ok, a, _, _, _, r = pcall(fn, bag, slot, false)
    local left = ok and (type(a) == "table" and a.refundSeconds or r) or nil
    return type(left) == "number" and left > 0
end

function D.Use(bag, slot)
    local fn = (CC() and CC().UseContainerItem) or _G.UseContainerItem
    return (Call(fn, bag, slot))
end

-- The inventory slot a bag sits in (for icons, equipping bags and tooltips).
function D.InvSlot(bag)
    if bag == nil or bag == D.BACKPACK or bag == D.BANK or bag == D.REAGENTBANK or bag == D.KEYRING then return nil end
    local fn = (CC() and CC().ContainerIDToInventoryID) or _G.ContainerIDToInventoryID
    local ok, inv = Call(fn, bag)
    if ok and inv then return inv end
    return nil
end

function D.IsNew(bag, slot)
    local N = _G.C_NewItems
    if N and N.IsNewItem then
        local ok, v = pcall(N.IsNewItem, bag, slot)
        if ok then return v == true end
    end
    return nil   -- unknown on this client: Bags uses its own tracking
end

function D.ClearNew(bag, slot)
    local N = _G.C_NewItems
    if N and N.RemoveNewItem then pcall(N.RemoveNewItem, bag, slot) end
end

---------------------------------------------------------------------------
-- Item API
---------------------------------------------------------------------------
-- itemID, itemType, itemSubType, equipLoc, icon, classID, subClassID
function D.Instant(item)
    local fn = (CI() and CI().GetItemInfoInstant) or _G.GetItemInfoInstant
    local ok, id, itype, sub, loc, icon, classID, subClassID = Call(fn, item)
    if ok and id then return id, itype, sub, loc, icon, classID, subClassID end
    return nil
end

-- name, link, quality, ilvl, reqLevel, type, subType, maxStack, equipLoc, icon, sellPrice,
-- classID, subClassID, bindType, expacID, setID, isCraftingReagent
local function InfoResult(ok, ...)
    if not ok or (...) == nil then return nil end
    return ...
end
function D.Info(item)
    local fn = (CI() and CI().GetItemInfo) or _G.GetItemInfo
    if type(fn) ~= "function" or item == nil then return nil end
    return InfoResult(pcall(fn, item))
end

function D.Family(item)
    local fn = (CI() and CI().GetItemFamily) or _G.GetItemFamily
    local ok, f = Call(fn, item)
    return ok and tonumber(f) or 0
end

function D.DetailedLevel(link)
    local fn = (CI() and CI().GetDetailedItemLevelInfo) or _G.GetDetailedItemLevelInfo
    local ok, lvl = Call(fn, link)
    return ok and tonumber(lvl) or nil
end

function D.RequestInfo(id)
    local fn = (CI() and CI().RequestLoadItemDataByID) or nil
    if fn then pcall(fn, id) end
end

-- Static item data by link (or id), cached. complete = false while the client hasn't loaded it yet.
local cache = {}
D.cache = cache
D.waiting = false
function D.Describe(link, id)
    local key = link or id
    if key == nil then return nil end
    local c = cache[key]
    if c and c.complete then return c end
    c = c or {}
    id = id or D.IdFromLink(link)
    local _, itype, isub, loc, icon, classID, subClassID = D.Instant(link or id)
    c.id = id
    c.itemType, c.itemSubType, c.equipLoc, c.icon = itype, isub, loc, icon
    c.classID, c.subClassID = classID, subClassID
    local name, _, quality, ilvl, minLevel, _, _, maxStack, _, _, sellPrice, _, _, _, _, _, reagent = D.Info(link or id)
    if name then
        c.name, c.quality, c.ilvl, c.maxStack, c.sellPrice = name, quality, ilvl, maxStack, sellPrice
        c.reagent = reagent == true
        c.minLevel = minLevel
        if reagent == nil then c.reagentUnknown = true end
        c.complete = true
    else
        c.name = c.name or D.NameFromLink(link)
        c.quality = c.quality or D.QualityFromLink(link)
        if id then D.RequestInfo(id) end
        D.waiting = true
    end
    if link and (classID == 2 or classID == 4) then
        c.ilvl = D.DetailedLevel(link) or c.ilvl
    end
    c.family = id and D.Family(id) or 0
    cache[key] = c
    return c
end

---------------------------------------------------------------------------
-- Containers
---------------------------------------------------------------------------
D.BACKPACK = _G.BACKPACK_CONTAINER or Enum("Backpack", 0)
-- With bank tabs (WoW Forever among them) the old numbers of the bank and the reagent bank belong to something
-- else (the keyring, the shelf the bank's own bags sit on), so there they only count when the game still names them.
local TABS = Enum("CharacterBankTab_1", nil) ~= nil
local function OldBank(global, name, number)
    if not TABS then return _G[global] or Enum(name, number) end
    return Enum(name, -99)
end
D.BANK = OldBank("BANK_CONTAINER", "Bank", -1)
D.KEYRING = Enum("Keyring", nil) or _G.KEYRING_CONTAINER or -2
D.REAGENTBANK = OldBank("REAGENTBANK_CONTAINER", "Reagentbank", -3)

function D.NumBagSlots() return tonumber(_G.NUM_BAG_SLOTS) or 4 end

function D.ReagentBag()
    if (tonumber(_G.NUM_REAGENTBAG_SLOTS) or 0) <= 0 then return nil end
    return Enum("ReagentBag", D.NumBagSlots() + 1)
end

-- backpack and bags 1..N
function D.InventoryBags()
    local list = {}
    for bag = D.BACKPACK, D.BACKPACK + D.NumBagSlots() do list[#list + 1] = bag end
    return list
end

-- the bank's tabs (WoW Forever: up to nine, the bank itself and the bags put in it), or on older clients the bank
-- itself and its bags; never both, their numbers overlap
function D.BankBags()
    if TABS then
        local tabs = {}
        for i = 1, 9 do
            local tab = Enum("CharacterBankTab_" .. i, nil)
            if tab then tabs[#tabs + 1] = tab end
        end
        return tabs
    end
    local list = { D.BANK }
    local first = Enum("BankBag_1", D.NumBagSlots() + (tonumber(_G.NUM_REAGENTBAG_SLOTS) or 0) + 1)
    local n = tonumber(_G.NUM_BANKBAGSLOTS) or 7
    for i = 0, n - 1 do list[#list + 1] = first + i end
    return list
end

-- the bag family bits that make a special bag
local FAMILY_TYPES = {
    { bit = 1, type = "quiver" }, { bit = 2, type = "ammo" }, { bit = 4, type = "soul" },
    { bit = 8, type = "leather" }, { bit = 16, type = "inscription" }, { bit = 32, type = "herb" },
    { bit = 64, type = "enchanting" }, { bit = 128, type = "engineering" }, { bit = 256, type = "keyring" },
    { bit = 512, type = "gem" }, { bit = 1024, type = "mining" }, { bit = 33554432, type = "leather" }, { bit = 32768, type = "fishing" },
    { bit = 65536, type = "cooking" },
}
D.PROFESSION_TYPES = { leather = true, inscription = true, herb = true, enchanting = true, engineering = true,
    gem = true, mining = true, fishing = true, cooking = true }
D.TYPE_LABELS = { normal = "Bags", reagent = "Reagent bag", keyring = "Keyring", quiver = "Quiver",
    ammo = "Ammo pouch", soul = "Soul bag", leather = "Leatherworking bag", inscription = "Inscription bag",
    herb = "Herb bag", enchanting = "Enchanting bag", engineering = "Engineering bag", gem = "Gem bag",
    mining = "Mining bag", fishing = "Fishing bag", cooking = "Cooking bag", bank = "Bank",
    reagentbank = "Reagent bank" }
D.TYPE_ORDER = { "normal", "bank", "reagent", "reagentbank", "quiver", "ammo", "soul", "herb", "enchanting",
    "mining", "gem", "engineering", "leather", "inscription", "fishing", "cooking", "keyring" }

-- "bags", "bank", "reagentbank" or "keys": where a container lives
function D.KindOf(bag)
    if bag == D.KEYRING then return "keys" end
    if bag == D.REAGENTBANK then return "reagentbank" end
    if bag == D.BANK then return "bank" end
    for _, b in ipairs(D.BankBags()) do if b == bag then return "bank" end end
    return "bags"
end

-- What the bag in that place is, by the bag itself: the place beside the bags takes a soul bag, a quiver or an herb bag as
-- well as a reagent bag, so the place says nothing.
local BAG_KINDS = { [1] = { [0] = "normal", "soul", "herb", "enchanting", "engineering", "gem", "mining", "leather", "inscription", "fishing", "cooking", "reagent" },
    [11] = { [2] = "quiver", [3] = "ammo" } }
function D.BagKind(bag)
    local inv = D.InvSlot(bag)
    local ok, item = Call(_G.GetInventoryItemID, "player", inv)
    if not inv or not ok or not tonumber(item) then return nil end
    local _, _, _, _, _, classID, subClassID = D.Instant(item)
    return BAG_KINDS[classID or -1] and BAG_KINDS[classID][subClassID or -1] or nil
end
function D.TypeOf(bag, family)
    if bag == D.KEYRING then return "keyring" end
    if bag == D.REAGENTBANK then return "reagentbank" end
    if bag ~= D.BACKPACK and D.KindOf(bag) == "bags" then
        local kind = D.BagKind(bag)
        if kind then return kind end
    end
    family = tonumber(family) or 0
    if family > 0 then
        for _, ft in ipairs(FAMILY_TYPES) do
            if band(family, ft.bit) ~= 0 then return ft.type end
        end
    end
    if bag == D.ReagentBag() then return "reagent" end
    if D.KindOf(bag) == "bank" then return "bank" end
    return "normal"
end

-- Is this a special bag (ring colour, autofill target)?
function D.IsSpecial(ctype)
    return ctype ~= nil and ctype ~= "normal" and ctype ~= "bank"
end

---------------------------------------------------------------------------
-- Scanning
---------------------------------------------------------------------------
-- Item tracking for "new items" on clients without C_NewItems, and "Newest first".
D.known = nil          -- id -> true, filled by the first scan of the session
D.sessionNew = {}      -- id -> true: appeared after the first scan, not seen in an open window yet

function D.ReadSlot(bag, slot, seen)
    local s = D.SlotInfo(bag, slot)
    if not s then return nil end
    local info = D.Describe(s.link, s.id) or {}
    local it = {
        bag = bag, slot = slot, id = s.id or info.id, link = s.link, count = s.count or 1, icon = s.icon or info.icon,
        locked = s.locked, quality = s.quality or info.quality, noValue = s.noValue, bound = s.bound,
        readable = s.readable, lootable = s.lootable,
        name = info.name or D.NameFromLink(s.link) or "", classID = info.classID, subClassID = info.subClassID,
        itemType = info.itemType, itemSubType = info.itemSubType, equipLoc = info.equipLoc, ilvl = info.ilvl,
        maxStack = info.maxStack, sellPrice = info.sellPrice, reagent = info.reagent, reagentUnknown = info.reagentUnknown,
        family = info.family or 0, minLevel = info.minLevel,
    }
    local isQuest, questID, active = D.QuestInfo(bag, slot)
    it.quest = isQuest and true or (questID and true) or false
    it.questStarter = (questID and not active) and true or false
    local new = D.IsNew(bag, slot)
    if new == nil then new = it.id and D.sessionNew[it.id] or false end
    it.isNew = new and true or false
    if seen and it.id then
        if not seen[it.id] then seen[it.id] = (time and time()) or 0 end
        it.seenAt = seen[it.id]
    end
    return it
end

function D.ScanContainer(bag, seen)
    local size = D.NumSlots(bag)
    if size <= 0 then return nil end
    local _, family = D.FreeSlots(bag)
    if bag == D.KEYRING and family == 0 then family = 256 end
    local c = { bag = bag, size = size, family = family, kind = D.KindOf(bag), slots = {} }
    c.type = D.TypeOf(bag, family)
    for slot = 1, size do c.slots[slot] = D.ReadSlot(bag, slot, seen) or false end
    return c
end

-- The containers that can be read right now: bags, reagent bag, keyring, and the bank
-- while it is open. Returns bag -> container, and saves them for this character.
function D.ScanAll(bankOpen)
    local seen = D.CharData() and D.CharData().seen or nil
    local firstScan = D.known == nil
    local list = D.InventoryBags()
    local rb = D.ReagentBag()
    if rb then list[#list + 1] = rb end
    list[#list + 1] = D.KEYRING
    if bankOpen then
        for _, b in ipairs(D.BankBags()) do list[#list + 1] = b end
        list[#list + 1] = D.REAGENTBANK
    end
    local out = {}
    for _, bag in ipairs(list) do
        local c = D.ScanContainer(bag, seen)
        if c then out[bag] = c end
    end
    -- new items (own tracking)
    local ids = {}
    for _, c in pairs(out) do
        if c.kind == "bags" or c.kind == "keys" then
            for _, it in pairs(c.slots) do if it and it.id then ids[it.id] = true end end
        end
    end
    if firstScan then
        D.known = ids
    else
        for id in pairs(ids) do
            if not D.known[id] then
                D.known[id] = true
                D.sessionNew[id] = true
            end
        end
        -- (the slots already read this scan pick it up next time; mark them now)
        for _, c in pairs(out) do
            for _, it in pairs(c.slots) do
                if it and it.id and D.sessionNew[it.id] and D.IsNew(it.bag, it.slot) == nil then it.isNew = true end
            end
        end
    end
    D.Save(out, bankOpen)
    return out
end

-- Everything the player has seen in an open window is no longer new.
function D.AcknowledgeNew(containers)
    for id in pairs(D.sessionNew) do D.sessionNew[id] = nil end
    for _, c in pairs(containers or {}) do
        for _, it in pairs(c.slots or {}) do
            if it and it.isNew then
                D.ClearNew(it.bag, it.slot)
                it.isNew = false
            end
        end
    end
end

---------------------------------------------------------------------------
-- Saved data (FormalizeBagsDB, account wide)
--   chars["Name - Realm"] = { name, realm, class, faction, money, updated, seen = { [id] = time },
--     containers = { [bag] = { size, family, type, kind, items = { [slot] = { l = link, c = count } } } } }
---------------------------------------------------------------------------
function D.DB()
    if type(_G.FormalizeBagsDB) ~= "table" then _G.FormalizeBagsDB = {} end
    local db = _G.FormalizeBagsDB
    db.chars = db.chars or {}
    db.colors = db.colors or {}
    db.windows = db.windows or {}
    return db
end

function D.CharKey()
    local name = UnitName and UnitName("player") or "Player"
    local realm = (GetRealmName and GetRealmName()) or ""
    if realm == "" then return name or "Player" end
    return tostring(name) .. " - " .. realm
end

function D.CharData(key)
    local db = D.DB()
    key = key or D.CharKey()
    local c = db.chars[key]
    if not c and key == D.CharKey() then
        c = { containers = {}, seen = {} }
        db.chars[key] = c
    end
    if c then
        c.containers = c.containers or {}
        c.seen = c.seen or {}
    end
    return c
end

function D.Save(containers, bankOpen)
    local c = D.CharData()
    if not c then return end
    c.name = UnitName and UnitName("player") or c.name
    c.realm = GetRealmName and GetRealmName() or c.realm
    if UnitClass then local _, class = UnitClass("player"); c.class = class or c.class end
    if UnitFactionGroup then c.faction = UnitFactionGroup("player") or c.faction end
    if GetMoney then c.money = tonumber(GetMoney()) or c.money end
    c.updated = (time and time()) or 0
    -- inventory containers that are gone now (a bag taken off) are forgotten; bank ones only while open
    for bag, saved in pairs(c.containers) do
        local kind = saved.kind or D.KindOf(bag)
        local readable = (kind == "bags" or kind == "keys") or bankOpen
        if readable and not containers[bag] then c.containers[bag] = nil end
    end
    for bag, con in pairs(containers) do
        local items = {}
        for slot, it in pairs(con.slots) do
            if it and it.link then items[slot] = { l = it.link, c = it.count } end
        end
        c.containers[bag] = { size = con.size, family = con.family, type = con.type, kind = con.kind, items = items }
    end
end

function D.SaveMoney()
    local c = D.CharData()
    if c and GetMoney then c.money = tonumber(GetMoney()) or c.money end
end

-- A saved container as a read-only container table, or nil.
function D.LoadSaved(key, bag)
    local ch = D.CharData(key)
    local saved = ch and ch.containers[bag]
    if not saved then return nil end
    local c = { bag = bag, size = tonumber(saved.size) or 0, family = saved.family or 0, type = saved.type or D.TypeOf(bag, saved.family),
        kind = saved.kind or D.KindOf(bag), slots = {}, readonly = true }
    for slot = 1, c.size do
        local s = saved.items and saved.items[slot]
        if s and s.l then
            local info = D.Describe(s.l) or {}
            c.slots[slot] = { bag = bag, slot = slot, id = info.id or D.IdFromLink(s.l), link = s.l, count = tonumber(s.c) or 1,
                icon = info.icon, quality = info.quality or D.QualityFromLink(s.l), name = info.name or D.NameFromLink(s.l) or "",
                classID = info.classID, subClassID = info.subClassID, itemType = info.itemType, itemSubType = info.itemSubType,
                equipLoc = info.equipLoc, ilvl = info.ilvl, maxStack = info.maxStack, sellPrice = info.sellPrice,
                reagent = info.reagent, family = info.family or 0, readonly = true,
                seenAt = ch.seen and info.id and ch.seen[info.id] or nil }
        else
            c.slots[slot] = false
        end
    end
    return c
end

-- Saved characters, sorted by name: { { key, name, realm, class, money }, ... }
function D.Characters()
    local list = {}
    for key, c in pairs(D.DB().chars) do
        list[#list + 1] = { key = key, name = c.name or key, realm = c.realm, class = c.class, money = c.money or 0 }
    end
    table.sort(list, function(a, b)
        if a.name ~= b.name then return tostring(a.name) < tostring(b.name) end
        return a.key < b.key
    end)
    return list
end

---------------------------------------------------------------------------
-- Money and currencies
---------------------------------------------------------------------------
local GOLD = "|TInterface\\MoneyFrame\\UI-GoldIcon:0:0:2:0|t"
local SILVER = "|TInterface\\MoneyFrame\\UI-SilverIcon:0:0:2:0|t"
local COPPER = "|TInterface\\MoneyFrame\\UI-CopperIcon:0:0:2:0|t"
function D.MoneyString(copper, plain)
    copper = math.floor(tonumber(copper) or 0)
    local g = math.floor(copper / 10000)
    local s = math.floor((copper % 10000) / 100)
    local c = copper % 100
    local gs, ss, cs = plain and "g" or GOLD, plain and "s" or SILVER, plain and "c" or COPPER
    local parts = {}
    if g > 0 then
        local txt = tostring(g)
        if BreakUpLargeNumbers then local ok, v = pcall(BreakUpLargeNumbers, g); if ok and v then txt = v end end
        parts[#parts + 1] = txt .. gs
    end
    if g > 0 or s > 0 then parts[#parts + 1] = s .. ss end
    parts[#parts + 1] = c .. cs
    return table.concat(parts, " ")
end

-- Tracked ("shown in backpack") currencies: { { name, count, icon, id }, ... }
function D.Currencies()
    local list = {}
    local CU = _G.C_CurrencyInfo
    for i = 1, 8 do
        local entry
        if CU and CU.GetBackpackCurrencyInfo then
            local ok, t = pcall(CU.GetBackpackCurrencyInfo, i)
            if ok and type(t) == "table" and t.name then
                entry = { name = t.name, count = t.quantity or 0, icon = t.iconFileID, id = t.currencyTypesID, index = i }
            end
        elseif _G.GetBackpackCurrencyInfo then
            local ok, name, count, icon, id = pcall(_G.GetBackpackCurrencyInfo, i)
            if ok and name then entry = { name = name, count = count or 0, icon = icon, id = id, index = i } end
        end
        if not entry then break end
        list[#list + 1] = entry
    end
    return list
end

---------------------------------------------------------------------------
-- Equipment sets: item ids that belong to one (for the "Equipment sets" flag)
---------------------------------------------------------------------------
function D.SetItemIDs()
    local ids = {}
    local ES = _G.C_EquipmentSet
    if not (ES and ES.GetEquipmentSetIDs and ES.GetItemIDs) then return ids end
    pcall(function()
        for _, sid in ipairs(ES.GetEquipmentSetIDs() or {}) do
            local name = ES.GetEquipmentSetInfo and ES.GetEquipmentSetInfo(sid) or tostring(sid)
            for _, id in pairs(ES.GetItemIDs(sid) or {}) do
                if type(id) == "number" and id > 0 then ids[id] = name end
            end
        end
    end)
    return ids
end

---------------------------------------------------------------------------
-- Moving items: restack and fill special bags first
---------------------------------------------------------------------------
-- Does item `it` belong in container `c`?
function D.Fits(c, it)
    if not it or not it.id or not c then return false end
    if c.type == "normal" or c.type == "bank" then return true end
    if it.classID == 1 or it.classID == 11 then return false end   -- bags and quivers stay where they are
    -- soul shards only, arrows only, bullets only
    if c.type == "soul" then return D.SOUL_SHARDS[it.id] == true end
    if c.type == "quiver" then return it.classID == 6 and it.subClassID == 2 end
    if c.type == "ammo" then return it.classID == 6 and it.subClassID == 3 end
    if c.type == "reagent" or c.type == "reagentbank" then
        if D.SOUL_SHARDS[it.id] or it.classID == 6 or it.classID == 12 or it.classID == 13 then return false end
        if it.reagent then return true end
        -- what a class's own spells use up: the game takes some of it. Tried once; taken, the rest follows.
        if it.classID == 5 or (B.Flags and B.Flags.CLASS_REAGENT_IDS[it.id]) then
            for slot = 1, c.size or 0 do local there = c.slots and c.slots[slot] if there and there.id == it.id then return true end end
            return not D.refused[c.bag .. ">" .. it.id]
        end
        -- clients without the crafting-reagent flag: trade goods
        return it.reagentUnknown == true and it.classID == 7
    end
    local fam = tonumber(it.family) or 0
    if fam == 0 or (tonumber(c.family) or 0) == 0 then return false end
    return band(fam, c.family) ~= 0
end

D.SOUL_SHARDS = { [6265] = true, [205019] = true, [205020] = true, [225929] = true }
D.refused = {}      -- "bag>item" -> a class reagent that was tried once in a reagent bag
D.pending = {}      -- "bag:slot" -> time until which a slot is treated as busy
D.failed = {}       -- "src>dst" -> attempts (a move planned again and again is given up)

local function Busy(bag, slot, now)
    local t = D.pending[bag .. ":" .. slot]
    return t ~= nil and t > now
end

local function FreeSlotsOf(c, now)
    local list = {}
    for slot = 1, c.size do
        if not c.slots[slot] and not Busy(c.bag, slot, now) then list[#list + 1] = slot end
    end
    return list
end

D.Busy, D.FreeSlotsOf, D.Now = Busy, FreeSlotsOf, Now   -- (D.PlanMove, the next move: BagsRules.lua)

local function CursorBusy()
    if GetCursorInfo then
        local ok, what = pcall(GetCursorInfo)
        if ok and what ~= nil then return true end
    end
    if CursorHasItem then
        local ok, has = pcall(CursorHasItem)
        if ok and has then return true end
    end
    return false
end
D.CursorBusy = CursorBusy

-- Does one move right now. Returns true when a move was made.
function D.DoMove(srcBag, srcSlot, dstBag, dstSlot)
    if InCombatLockdown() or CursorBusy() then return false end
    local key = srcBag .. ":" .. srcSlot .. ">" .. dstBag
    D.failed[key] = (D.failed[key] or 0) + 1
    local moved = D.SlotInfo(srcBag, srcSlot)
    if moved and moved.id then D.refused[dstBag .. ">" .. moved.id] = true end
    D.Pickup(srcBag, srcSlot)
    D.Pickup(dstBag, dstSlot)
    -- whatever is left on the cursor goes back where it came from
    if CursorHasItem and CursorHasItem() and ClearCursor then ClearCursor() end
    local now = Now()
    D.pending[srcBag .. ":" .. srcSlot] = now + 1.5
    D.pending[dstBag .. ":" .. dstSlot] = now + 1.5
    return true
end

-- The mover: after a bag change (and out of combat) it makes one move per tick until
-- nothing is left to do. `D.moverSource()` returns the live containers.
local mover = CreateFrame("Frame")
mover:Hide()
D.moverFrame = mover
D.MOVE_INTERVAL = 0.12
D.MOVE_BUDGET = 400
local elapsedSince = 0
mover:SetScript("OnUpdate", function(self, elapsed)
    elapsedSince = elapsedSince + (elapsed or 0)
    if elapsedSince < D.MOVE_INTERVAL then return end
    elapsedSince = 0
    if InCombatLockdown() then self:Hide() return end
    if CursorBusy() then return end
    if D.budget <= 0 then self:Hide() return end
    local containers = D.moverSource and D.moverSource() or nil
    if not containers then self:Hide() return end
    local sb, ss, db, ds = D.PlanMove(containers, D.moverOpts or {})
    if not sb then self:Hide() return end
    D.budget = D.budget - 1
    D.moves = (D.moves or 0) + 1
    D.DoMove(sb, ss, db, ds)
    if D.onMoved then pcall(D.onMoved, sb, ss, db, ds) end
end)
D.budget = D.MOVE_BUDGET

function D.KickMover(opts)
    D.moverOpts = opts or D.moverOpts
    if InCombatLockdown() then return end
    if not mover:IsShown() then
        D.budget = D.MOVE_BUDGET
        elapsedSince = 0
        mover:Show()
    end
end

function D.StopMover()
    mover:Hide()
end

function D.MoverRunning()
    return mover:IsShown()
end
