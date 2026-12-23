-- Formalize: container opening (checklist 4.23). Native: works without any design.
-- WoW opens a container (clams, loot bags, unlocked lockboxes, crates) only on a key press or a
-- click, so Formalize offers one button that always holds the next one: each press opens one.
-- The button (FormalizeOpenContainer, a secure item button) shows the container's icon and how
-- many are left, under the bags' corner; it hides when there's nothing to open. A key can be
-- bound to it with hover-to-bind (/formalize bind, then hover the button). Its item is set out of
-- combat only (in combat it keeps the last one). Locked lockboxes are left out.
--   containers.button (bool, def true)
local S = Formalize
local O = {}
S.Containers = O
local C = S.Config

if C then
    C.Define("containers.button", { kind = "bool", default = true, label = "A button that opens containers (one per press)", section = "general", combat = false })
end

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end
local function CC() return C_Container or {} end
local OPEN = ITEM_OPENABLE or "<Right Click to Open>"
local LOCKED = LOCKED or "Locked"

-- The tooltip lines of a bag item (text only).
local scan
local function Lines(bag, slot)
    local out = {}
    if C_TooltipInfo and C_TooltipInfo.GetBagItem then
        local data = Call(C_TooltipInfo.GetBagItem, bag, slot)
        for _, l in ipairs(type(data) == "table" and data.lines or {}) do out[#out + 1] = l.leftText end
        return out
    end
    if not scan then
        local ok, t = pcall(CreateFrame, "GameTooltip", "FormalizeContainerScan", nil, "GameTooltipTemplate")
        if not ok or not t then return out end
        scan = t
    end
    if scan.SetOwner then scan:SetOwner(WorldFrame or UIParent, "ANCHOR_NONE") end
    Call(scan.SetBagItem, scan, bag, slot)
    for i = 1, (tonumber(Call(scan.NumLines, scan)) or 0) do
        local fs = _G["FormalizeContainerScanTextLeft" .. i]
        if fs then out[#out + 1] = fs:GetText() end
    end
    return out
end

-- Can this bag item be opened now?
function O.Openable(bag, slot)
    local info = Call(CC().GetContainerItemInfo, bag, slot)
    local locked
    if type(info) == "table" then
        if info.isLocked then return false end   -- (moving)
        if info.hasLoot then return true end
    end
    local open = false
    for _, t in ipairs(Lines(bag, slot)) do
        if t == OPEN then open = true end
        if t == LOCKED then locked = true end
    end
    return open and not locked
end

-- Every openable container: { { bag, slot, icon, count } }, first first.
function O.Find()
    local out = {}
    for bag = 0, 4 do
        for slot = 1, (tonumber(Call(CC().GetContainerNumSlots or GetContainerNumSlots, bag)) or 0) do
            local link = Call(CC().GetContainerItemLink or GetContainerItemLink, bag, slot)
            if link and O.Openable(bag, slot) then
                local info = Call(CC().GetContainerItemInfo, bag, slot)
                local icon, count
                if type(info) == "table" then icon, count = info.iconFileID, info.stackCount
                else icon, count = Call(GetContainerItemInfo, bag, slot) end
                out[#out + 1] = { bag = bag, slot = slot, icon = icon, count = tonumber(count) or 1, link = link }
            end
        end
    end
    return out
end

-------------------------------------------------------------------- the button
local ok, btn = pcall(CreateFrame, "Button", "FormalizeOpenContainer", UIParent, "SecureActionButtonTemplate")
if not ok or not btn then btn = CreateFrame("Button", "FormalizeOpenContainer", UIParent) end
btn:SetSize(36, 36)
btn:SetPoint("BOTTOMRIGHT", UIParent, "BOTTOMRIGHT", -260, 120)
if btn.RegisterForClicks then btn:RegisterForClicks("AnyUp", "AnyDown") end
btn:SetAttribute("type", "item")
btn.icon = btn:CreateTexture(nil, "ARTWORK")
btn.icon:SetAllPoints(btn)
btn.count = btn:CreateFontString(nil, "OVERLAY", "NumberFontNormal")
btn.count:SetPoint("BOTTOMRIGHT", btn, "BOTTOMRIGHT", -2, 2)
btn:SetScript("OnEnter", function(self)
    if not GameTooltip or not self.bag then return end
    GameTooltip:SetOwner(self, "ANCHOR_LEFT")
    pcall(GameTooltip.SetBagItem, GameTooltip, self.bag, self.slot)
    GameTooltip:AddLine("Click (or its key) opens one.", 0.6, 0.8, 1)
    GameTooltip:Show()
end)
btn:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
btn:Hide()
O.button = btn
O.CLICK = "CLICK FormalizeOpenContainer:LeftButton"
btn.FormalizeClickBind = O.CLICK
if S.KeyBind then table.insert(S.KeyBind.extra, btn) end

-- Points the button at the first container (out of combat). Returns how many there are.
function O.Update()
    if InCombatLockdown and InCombatLockdown() then O.dirty = true return nil end
    O.dirty = nil
    local list = (C and C.Get("containers.button") == false) and {} or O.Find()
    local first = list[1]
    if first then
        btn:SetAttribute("item", first.bag .. " " .. first.slot)
        btn.bag, btn.slot = first.bag, first.slot
        btn.icon:SetTexture(first.icon)
        local total = 0
        for _, e in ipairs(list) do total = total + e.count end
        btn.count:SetText(total > 1 and tostring(total) or "")
        btn:Show()
    else
        btn:SetAttribute("item", nil)
        btn.bag, btn.slot = nil, nil
        btn:Hide()
    end
    O.list = list
    return #list
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "BAG_UPDATE_DELAYED", "PLAYER_ENTERING_WORLD", "PLAYER_REGEN_ENABLED" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    if e == "PLAYER_REGEN_ENABLED" and not O.dirty then return end
    pcall(O.Update)
end)
if C and C.OnChange then C.OnChange("containers.button", function() pcall(O.Update) end) end
