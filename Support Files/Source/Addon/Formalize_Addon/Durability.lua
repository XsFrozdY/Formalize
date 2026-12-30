-- Formalize: durability (checklist 4.23). Native: works without any design.
--   * instead of the game's armour figure, a small bar per gear slot (head ... ranged) under the
--     minimap, green > yellow > red, shown while anything is at 50 % or less (or always, with
--     durability.always); the game's figure is made see-through (nothing else about it changes). Every part
--     has its item's icon under its bar, never on it
--   * the same thin bar along the bottom of each slot on the character sheet
--   * a repair reminder in chat when the worst item drops to 25 % (once per drop) and at a vendor
--     that repairs when auto-repair is off ("Repair all: 1g 20s")
--   * the repair cost of an equipped item in its tooltip
-- Settings: durability.native (def true), durability.always (def false)
local S = Formalize
local D = {}
S.Durability = D
local C = S.Config

if C then
    C.Define("durability.native", { kind = "bool", default = true, label = "Durability bars per gear slot (instead of the armour figure)", section = "general", combat = true })
    C.Define("durability.always", { kind = "bool", default = false, label = "Durability bars: always shown", section = "general", combat = true })
end

local function Get(k, d) if C then local v = C.Get(k); if v ~= nil then return v end end return d end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c = pcall(fn, ...)
    if ok then return a, b, c end
end

D.SLOTS = { { 1, "Head" }, { 3, "Shoulder" }, { 5, "Chest" }, { 6, "Waist" }, { 7, "Legs" }, { 8, "Feet" },
    { 9, "Wrist" }, { 10, "Hands" }, { 16, "MainHand" }, { 17, "SecondaryHand" }, { 18, "Ranged" } }
D.NAMES = { Head = "Head", Shoulder = "Shoulders", Chest = "Chest", Waist = "Waist", Legs = "Legs", Feet = "Feet",
    Wrist = "Wrists", Hands = "Hands", MainHand = "Main hand", SecondaryHand = "Off hand", Ranged = "Ranged" }

-- The picture of a slot: the item worn there, or the empty slot's own.
function D.Icon(slot)
    local tex = Call(GetInventoryItemTexture, "player", slot)
    if tex then return tex end
    for _, s in ipairs(D.SLOTS) do
        if s[1] == slot then local _, empty = Call(S.Api("GetInventorySlotInfo"), s[2] .. "Slot"); return empty end
    end
end

-- Where a row of bars and icons goes in w x h: a list of { slot, frac, bar = { x, y, w, h }, icon = { x, y, size } or nil }
-- (x, y from the bottom left). Each part has its icon beside its bar, under it or to the left, whichever leaves the
-- larger icon.
function D.Arrange(fr, w, h)
    local list = {}
    for _, s in ipairs(D.SLOTS) do
        local f = fr[s[1]]
        if f then list[#list + 1] = { slot = s[1], frac = f } end
    end
    local gap = math.min(2, 0.15 * w / math.max(1, #list))
    local cw = (w - gap * (#list - 1)) / math.max(1, #list)
    local under, beside = math.min(cw, h * 0.6 - 1, 24), math.min(h, cw * 0.6 - 1, 24)
    local side = beside > under
    local icon = math.max(1, side and beside or under)
    for i, e in ipairs(list) do
        local x = (i - 1) * (cw + gap)
        if side then
            e.bar = { x + cw * 0.6, 0, cw * 0.4, h }
            e.icon = { x + (cw * 0.6 - 1 - icon) / 2, (h - icon) / 2, icon }
        else
            e.bar = { x, icon + 1, cw, h - icon - 1 }
            e.icon = { x + (cw - icon) / 2, 0, icon }
        end
    end
    return list
end

-- A thrown weapon wears a little with every throw: that is its use, no reason to warn.
function D.Thrown(slot)
    if slot ~= 18 then return false end
    local id = Call(GetInventoryItemID, "player", slot)
    if not id then return false end
    local fn = C_Item and C_Item.GetItemInfoInstant or GetItemInfoInstant
    if type(fn) ~= "function" then return false end
    local ok, _, _, _, _, _, class, sub = pcall(fn, id)
    return ok and class == 2 and sub == 16
end

-- { [slot] = fraction 0-1 } for items that have durability, and the worst fraction (thrown weapons aside).
function D.Read()
    local out, worst = {}, 1
    for _, s in ipairs(D.SLOTS) do
        local cur, max = Call(GetInventoryItemDurability, s[1])
        cur, max = tonumber(cur), tonumber(max)
        if cur and max and max > 0 then
            local f = cur / max
            out[s[1]] = f
            if f < worst and not D.Thrown(s[1]) then worst = f end
        end
    end
    return out, worst
end

function D.RGB(f)
    if f > 0.5 then return 0.3 + (1 - f) * 1.2, 0.85, 0.25 end
    if f > 0.25 then return 1, 0.4 + (f - 0.25) * 1.8, 0.1 end
    return 0.95, 0.15, 0.1
end

-------------------------------------------------------------------- the panel
local panel = CreateFrame("Frame", "FormalizeDurability", UIParent)
local COL = 16   -- a part's column: its bar, and under it the icon
panel:SetSize(#D.SLOTS * COL + 6, 42)
panel:SetPoint("TOPRIGHT", Minimap or UIParent, "BOTTOMRIGHT", 0, -34)
panel.bars = {}
for i, s in ipairs(D.SLOTS) do
    local bg = panel:CreateTexture(nil, "BACKGROUND")
    bg:SetSize(6, 20)
    bg:SetPoint("BOTTOMLEFT", panel, "BOTTOMLEFT", 8 + (i - 1) * COL, 19)
    bg:SetColorTexture(0, 0, 0, 0.6)
    local fill = panel:CreateTexture(nil, "ARTWORK")
    fill:SetWidth(6)
    fill:SetPoint("BOTTOM", bg, "BOTTOM")
    local icon = panel:CreateTexture(nil, "ARTWORK")
    icon:SetSize(14, 14)
    icon:SetPoint("TOP", bg, "BOTTOM", 0, -2)
    icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    icon:Hide()
    panel.bars[s[1]] = { bg = bg, fill = fill, icon = icon }
end
panel:Hide()
D.panel = panel

-- the bars on the character sheet's slots
local sheet = {}
local function SheetBar(slotName)
    if sheet[slotName] then return sheet[slotName] end
    local b = _G["Character" .. slotName .. "Slot"]
    if not b then return nil end
    local t = b:CreateTexture(nil, "OVERLAY")
    t:SetHeight(3)
    t:SetPoint("BOTTOMLEFT", b, "BOTTOMLEFT", 2, 2)
    sheet[slotName] = { tex = t, button = b }
    return sheet[slotName]
end

D.lastWorst = 1
function D.Update()
    local on = Get("durability.native", true)
    local fr, worst = D.Read()
    -- the game's armour figure: see-through while ours is on
    if DurabilityFrame and DurabilityFrame.SetAlpha then DurabilityFrame:SetAlpha(on and 0 or 1) end
    D.shown = on and (Get("durability.always", false) or worst <= 0.5) or false
    for _, s in ipairs(D.SLOTS) do
        local f = fr[s[1]]
        local bar = panel.bars[s[1]]
        if f then
            bar.fill:SetHeight(math.max(1, 20 * f))
            bar.fill:SetColorTexture(D.RGB(f))
            bar.fill:Show(); bar.bg:Show()
            bar.bg:SetAlpha(1)
        else
            bar.fill:Hide(); bar.bg:SetAlpha(0.25)
        end
        local picture = f and D.Icon(s[1])
        if picture then bar.icon:SetTexture(picture) end
        bar.icon:SetShown(picture and true or false)
        local sb = on and SheetBar(s[2])
        if sb then
            if f and f < 1 then
                sb.tex:SetWidth(math.max(1, ((sb.button:GetWidth() or 36) - 4) * f))
                sb.tex:SetColorTexture(D.RGB(f))
                sb.tex:Show()
            else
                sb.tex:Hide()
            end
        end
    end
    panel:SetShown(D.shown)
    -- the reminder: once each time the worst item drops to 25 %
    if on and worst <= 0.25 and D.lastWorst > 0.25 then
        local parts = {}
        for _, s in ipairs(D.SLOTS) do
            local f = fr[s[1]]
            if f and f <= 0.25 then
                local picture = D.Icon(s[1])
                parts[#parts + 1] = (picture and ("|T%s:14|t "):format(tostring(picture)) or "") .. D.NAMES[s[2]] .. (" %d%%"):format(math.floor(f * 100 + 0.5))
            end
        end
        S.Print(("Your gear is at %d%%: repair soon. "):format(math.floor(worst * 100 + 0.5)) .. table.concat(parts, ", "))
        D.reminded = worst
    end
    D.lastWorst = worst
    D.worst = worst
    return fr, worst
end

-------------------------------------------------------------------- repair cost in tooltips
local scan
function D.RepairCost(slot)
    if not scan then
        local ok, t = pcall(CreateFrame, "GameTooltip", "FormalizeRepairScan", nil, "GameTooltipTemplate")
        if not ok or not t then return nil end
        scan = t
        if scan.SetOwner then scan:SetOwner(WorldFrame or UIParent, "ANCHOR_NONE") end
    end
    local ok, _, _, cost = pcall(scan.SetInventoryItem, scan, "player", slot)
    if ok and tonumber(cost) and cost > 0 then return cost end
    return nil
end

function D.OnInventoryTip(tip, unit, slot)
    if unit ~= "player" or not slot or slot > 19 then return end
    if MerchantFrame and MerchantFrame.IsShown and MerchantFrame:IsShown() then return end   -- (the game shows it there)
    local cost = D.RepairCost(slot)
    if not cost then return end
    local money = S.Bags and S.Bags.Data and S.Bags.Data.MoneyString(cost) or tostring(cost)
    tip:AddLine("Repair cost: " .. money, 1, 0.82, 0)
    if tip.Show then tip:Show() end
    return cost
end
if GameTooltip and hooksecurefunc then
    pcall(hooksecurefunc, GameTooltip, "SetInventoryItem", function(tip, unit, slot) pcall(D.OnInventoryTip, tip, unit, slot) end)
end

-- At a repair vendor with auto-repair off: the total.
function D.OnMerchant()
    if not Call(CanMerchantRepair) then return end
    if Get("merchant.autorepair", true) then return end
    local cost = Call(GetRepairAllCost)
    if tonumber(cost) and cost > 0 then
        local money = S.Bags and S.Bags.Data and S.Bags.Data.MoneyString(cost) or tostring(cost)
        S.Print("Repair all: " .. money)
        return cost
    end
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "UPDATE_INVENTORY_DURABILITY", "UPDATE_INVENTORY_ALERTS", "PLAYER_EQUIPMENT_CHANGED", "MERCHANT_SHOW" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    if e == "MERCHANT_SHOW" then pcall(D.OnMerchant) end
    pcall(D.Update)
end)
if C and C.OnChange then
    C.OnChange("durability.native", function() pcall(D.Update) end)
    C.OnChange("durability.always", function() pcall(D.Update) end)
end
