-- Formalize: equipment wardrobe (checklist 4.23). Native: works without any design.
-- Gear profiles per character (FormalizeDB.wardrobe["Name - Realm"][profile] =
-- { slots = { [slot] = item string | false (empty) }, spec = 1|2|nil }), swapped with one click
-- outside combat: one item per step (the game locks an item while it moves), items found in the
-- bags by their exact item string (so two copies with different enchants aren't mixed up), a slot
-- saved empty is emptied into a free bag slot. A profile linked to a talent set (dual spec) is put
-- on when that set becomes active (after combat if it changes in combat).
--   /formalize gear                       the window (Wear / Delete per profile, Save current)
--   /formalize gear save <name> [1|2]     save what you wear (optionally linked to talent set 1 or 2)
--   /formalize gear <name>                wear a profile
--   /formalize gear delete <name>
local S = Formalize
local W = {}
S.Wardrobe = W

local SLOTS = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19 }

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end
local function InCombat() return InCombatLockdown and InCombatLockdown() end
local function CharKey()
    local d = S.Bags and S.Bags.Data
    if d then return d.CharKey() end
    return tostring(Call(UnitName, "player")) .. " - " .. tostring(Call(GetRealmName))
end
function W.Profiles()
    FormalizeDB.wardrobe = FormalizeDB.wardrobe or {}
    local k = CharKey()
    FormalizeDB.wardrobe[k] = FormalizeDB.wardrobe[k] or {}
    return FormalizeDB.wardrobe[k]
end
function W.Names()
    local out = {}
    for name in pairs(W.Profiles()) do out[#out + 1] = name end
    table.sort(out)
    return out
end

-- "item:19019:1900:0:..." from a link (the exact copy: enchants and gems included)
function W.ItemString(link)
    if type(link) ~= "string" then return nil end
    local s = link:match("|H(item:[^|]+)|h") or link:match("^(item:[%-%d:]+)$")
    if not s then return nil end
    -- The ninth and tenth numbers are your own level and specialization, not the item's: they change as you level.
    local head, tail = s:match("^(item:[^:]*:[^:]*:[^:]*:[^:]*:[^:]*:[^:]*:[^:]*:[^:]*:)[^:]*:?[^:]*(.*)$")
    return head and (head .. ":" .. tail) or s
end

function W.Save(name, spec)
    if type(name) ~= "string" or name == "" then return false, "Give the profile a name." end
    local slots = {}
    for _, s in ipairs(SLOTS) do slots[s] = W.ItemString(Call(GetInventoryItemLink, "player", s)) or false end
    W.Profiles()[name] = { slots = slots, spec = tonumber(spec) }
    if W.window and W.window:IsShown() then W.Draw() end
    return true
end

function W.Delete(name)
    W.Profiles()[name] = nil
    if W.window and W.window:IsShown() then W.Draw() end
end

-------------------------------------------------------------------- bags
local function C_() return C_Container or {} end
local function NumSlots(bag) return tonumber(Call(C_().GetContainerNumSlots or GetContainerNumSlots, bag)) or 0 end
local function LinkAt(bag, slot) return Call(C_().GetContainerItemLink or GetContainerItemLink, bag, slot) end

-- bag, slot of an item string in the bags, or nil
function W.FindInBags(itemString)
    for bag = 0, 4 do
        for slot = 1, NumSlots(bag) do
            if W.ItemString(LinkAt(bag, slot)) == itemString then return bag, slot end
        end
    end
end
-- A free slot in an ordinary bag (a quiver or a herb bag takes no gear).
function W.FreeSlot()
    for bag = 0, 4 do
        local _, family = Call(C_().GetContainerNumFreeSlots or GetContainerNumFreeSlots, bag)
        if bag == 0 or not family or family == 0 then
            for slot = 1, NumSlots(bag) do
                if not LinkAt(bag, slot) then return bag, slot end
            end
        end
    end
end
-- The other slot an item is worn in (two rings or trinkets the other way round), or nil.
local PAIRS = { [11] = 12, [12] = 11, [13] = 14, [14] = 13, [16] = 17, [17] = 16 }
local function WornIn(slot, itemString)
    local other = PAIRS[slot]
    if other and W.ItemString(Call(GetInventoryItemLink, "player", other)) == itemString then return other end
end

-------------------------------------------------------------------- swapping
-- The steps a profile needs now: { { slot, want = item string | false } }
function W.Plan(name)
    local p = W.Profiles()[name]
    if not p then return nil end
    local steps = {}
    for _, s in ipairs(SLOTS) do
        local want = p.slots[s]
        if want ~= nil then
            local have = W.ItemString(Call(GetInventoryItemLink, "player", s)) or false
            if want then want = W.ItemString(want) or want end
            if have ~= want then steps[#steps + 1] = { slot = s, want = want } end
        end
    end
    return steps
end

-- One step: true when done (or impossible), false to try again next tick (item locked).
function W.Step(st)
    if st.want then
        if W.ItemString(Call(GetInventoryItemLink, "player", st.slot)) == st.want then return true end
        local bag, slot = W.FindInBags(st.want)
        local worn = not bag and WornIn(st.slot, st.want)
        if not bag and not worn then return false end   -- (it may still be on its way into a bag)
        if Call(CursorHasItem) then Call(ClearCursor) end
        if bag then Call(C_().PickupContainerItem or PickupContainerItem, bag, slot) else Call(PickupInventoryItem, worn) end
        if not Call(CursorHasItem) then return false end   -- locked: once more
        Call(EquipCursorItem, st.slot)
        if Call(CursorHasItem) then Call(ClearCursor) return false end
        return true
    else
        local bag, slot = W.FreeSlot()
        if not Call(GetInventoryItemLink, "player", st.slot) then return true end
        if not bag then st.nospace = true return true end
        Call(PickupInventoryItem, st.slot)
        if not Call(CursorHasItem) then return false end
        local put = C_().PickupContainerItem or PickupContainerItem
        Call(put, bag, slot)
        if Call(CursorHasItem) then Call(ClearCursor) return false end
        return true
    end
end

W.queue = nil
function W.Wear(name)
    local steps = W.Plan(name)
    if not steps then S.Print("No gear profile called " .. tostring(name) .. ".") return false end
    if InCombat() then
        S.Print("Gear changes after combat: " .. name)
        if S.AfterCombat then S.AfterCombat(function() W.Wear(name) end) end
        return "later"
    end
    W.queue = { name = name, steps = steps, i = 1, tries = 0, missing = {} }
    if #steps == 0 then W.queue = nil S.Print("Already wearing " .. name .. ".") return true end
    W.Run()
    return true
end

-- Works through the queue, one item per call.
function W.Run()
    local q = W.queue
    if not q or InCombat() then return end
    -- nothing can be put on while you are dead or casting (a cast's name can be hidden: only whether there is one counts)
    if Call(UnitIsDeadOrGhost, "player") == true or type((Call(UnitCastingInfo, "player"))) ~= "nil" then return end
    local st = q.steps[q.i]
    if not st then
        W.queue = nil
        local gone, left = 0, 0
        for _, s in ipairs(W.Plan(q.name) or {}) do
            if s.want and not W.FindInBags(s.want) then gone = gone + 1 else left = left + 1 end
        end
        if gone + left == 0 then S.Print("Now wearing " .. q.name .. ".")
        else
            S.Print(q.name .. " is not complete." .. (gone > 0 and (" Not in your bags: " .. gone .. ".") or "")
                .. (left > 0 and (" Could not be changed: " .. left .. (q.nospace and " (your bags are full)." or ".")) or ""))
        end
        W.lastDone = q
        return
    end
    if W.Step(st) or q.tries >= 10 then
        if q.tries >= 10 or st.nospace then q.missing[#q.missing + 1] = st.slot end
        if st.nospace then q.nospace = true end
        q.i, q.tries = q.i + 1, 0
    else
        q.tries = q.tries + 1
    end
end

-- dual spec: the profile linked to the talent set now active
function W.ActiveSpec()
    return tonumber(Call(GetActiveTalentGroup) or Call(S.Api("GetActiveSpecGroup")) or 1) or 1
end
function W.OnSpecChanged()
    local spec = W.ActiveSpec()
    if W.lastSpec == spec then return end   -- (the same events come with every talent you learn)
    W.lastSpec = spec
    for _, name in ipairs(W.Names()) do
        if W.Profiles()[name].spec == spec then return W.Wear(name), name end
    end
end

-------------------------------------------------------------------- the window
function W.Draw()
    local f = W.window
    if not f then return end
    local names = W.Names()
    for i, r in ipairs(f.rows) do
        local n = names[i]
        if n then
            local p = W.Profiles()[n]
            r.name = n
            r.label:SetText(n .. (p.spec and ("  (talent set " .. p.spec .. ")") or ""))
            r:Show()
        else
            r:Hide()
        end
    end
end

function W.Open()
    if not W.window then
        local UI = S.Designs and S.Designs.UI
        if not UI then return end
        local f = UI.Window("FormalizeWardrobe", 340, 330, "Gear Profiles")
        f.rows = {}
        for i = 1, 9 do
            local r = CreateFrame("Frame", nil, f)
            r:SetSize(316, 24)
            r:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -40 - (i - 1) * 26)
            r.label = UI.Text(r, 12)
            r.label:SetPoint("LEFT", r, "LEFT", 0, 0)
            r.wear = UI.Button(r, "Wear", 56, 22, function() if r.name then W.Wear(r.name) end end)
            r.wear:SetPoint("RIGHT", r, "RIGHT", -62, 0)
            r.del = UI.Button(r, "Delete", 56, 22, function() if r.name then W.Delete(r.name) end end)
            r.del:SetPoint("RIGHT", r, "RIGHT", 0, 0)
            f.rows[i] = r
        end
        local eb = CreateFrame("EditBox", nil, f)
        eb:SetSize(180, 22)
        eb:SetPoint("BOTTOMLEFT", f, "BOTTOMLEFT", 14, 14)
        eb:SetAutoFocus(false)
        if eb.SetFontObject then pcall(eb.SetFontObject, eb, "ChatFontNormal") end
        eb:SetScript("OnEnterPressed", function(self) W.Save(self:GetText()); self:SetText(""); self:ClearFocus() end)
        eb:SetScript("OnEscapePressed", function(self) self:ClearFocus() end)
        eb.bg = eb:CreateTexture(nil, "BACKGROUND")
        eb.bg:SetAllPoints(eb)
        eb.bg:SetColorTexture(0, 0, 0, 0.5)
        f.nameBox = eb
        f.save = UI.Button(f, "Save current", 110, 22, function() W.Save(eb:GetText()); eb:SetText("") end)
        f.save:SetPoint("LEFT", eb, "RIGHT", 8, 0)
        if f.Skin then pcall(f.Skin, f, S.Style and S.Style.Active and S.Style.Active() or nil) end
        W.window = f
    end
    W.Draw()
    W.window:Show()
    return W.window
end

local ev = CreateFrame("Frame")
local SPEC_EVENTS = { ACTIVE_TALENT_GROUP_CHANGED = true, ACTIVE_COMBAT_CONFIG_CHANGED = true, PLAYER_TALENT_UPDATE = true }
for e in pairs(SPEC_EVENTS) do pcall(ev.RegisterEvent, ev, e) end
pcall(ev.RegisterEvent, ev, "PLAYER_ENTERING_WORLD")
ev:SetScript("OnEvent", function(_, e)
    if e == "PLAYER_ENTERING_WORLD" then W.lastSpec = W.lastSpec or W.ActiveSpec()   -- (logging in is no change)
    elseif SPEC_EVENTS[e] and W.lastSpec then pcall(W.OnSpecChanged) end
end)
local acc = 0
ev:SetScript("OnUpdate", function(_, dt)
    acc = acc + (dt or 0)
    if acc < 0.1 then return end
    acc = 0
    if W.queue then pcall(W.Run) end
end)

if S.AddCommand then
    S.AddCommand({ "gear", "wardrobe" }, "gear profiles: /formalize gear [save <name> [1|2] | delete <name> | <name>]", function(rest)
        rest = rest or ""
        local cmd, arg = rest:match("^(%S+)%s*(.-)$")
        if not cmd or cmd == "" then W.Open() return end
        if cmd == "save" then
            local name, spec = arg:match("^(.-)%s+([12])$")
            local ok, why = W.Save(name or arg, spec)
            S.Print(ok and ("Saved " .. (name or arg) .. ".") or why)
        elseif cmd == "delete" then W.Delete(arg); S.Print("Deleted " .. arg .. ".")
        else W.Wear(rest) end
    end)
end
