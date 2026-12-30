-- Formalize: merchant helpers (checklist 4.21 "Auto repair and auto sell trash toggles", U1 14.1,
-- and "Vendor price in tooltips"). Native: they work without any design.
--   merchant.autorepair  (bool, def true)   repair everything when a merchant that repairs opens
--   merchant.guildrepair (bool, def false)  pay with guild funds first, when the guild allows it
--   merchant.autosell    (bool, def true)   sell grey (junk) items when a merchant opens
--   tooltip.vendorprice  (bool, def true)   the sell price per item and per stack in item tooltips,
--                                           unless the game's tooltip already shows one
local S = Formalize
local M = {}
S.Merchant = M
local C = S.Config

if C then
    C.Define("merchant.autorepair", { kind = "bool", default = true, label = "Repair automatically at merchants", section = "general" })
    C.Define("merchant.guildrepair", { kind = "bool", default = false, label = "Use guild funds for repairs when allowed", section = "general" })
    C.Define("merchant.autosell", { kind = "bool", default = true, label = "Sell junk automatically at merchants", section = "general" })
    C.Define("tooltip.vendorprice", { kind = "bool", default = true, label = "Vendor price in item tooltips", section = "general", combat = true })
end

local function On(key, def)
    if not C then return def end
    local v = C.Get(key)
    if v == nil then return def end
    return v
end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g, h, i, j, k = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g, h, i, j, k end
end
local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local function Money(c)
    local D = S.Bags and S.Bags.Data
    if D and D.MoneyString then return D.MoneyString(c) end
    local coins = S.Api("GetCoinTextureString")
    if coins then return coins(c) end
    return tostring(c)
end

-- Repairs everything: guild funds first when chosen and allowed, else your own gold.
function M.Repair()
    if not On("merchant.autorepair", true) then return nil end
    if not Call(CanMerchantRepair) then return nil end
    local cost, need = Call(GetRepairAllCost)
    cost = tonumber(cost)
    if not need or not cost or cost <= 0 then return nil end
    local guild = false
    if On("merchant.guildrepair", false) and Call(CanGuildBankRepair) then
        local limit = tonumber(Call(GetGuildBankWithdrawMoney))
        guild = limit and (limit == -1 or limit >= cost) or false
    end
    if not guild and (tonumber(Call(GetMoney)) or 0) < cost then
        S.Print("Not enough gold to repair (" .. Money(cost) .. ").")
        return false
    end
    Call(RepairAllItems, guild)
    S.Print("Repaired for " .. Money(cost) .. (guild and " (guild funds)." or "."))
    M.repaired = { cost = cost, guild = guild }
    return true
end

function M.SellJunk()
    if not On("merchant.autosell", true) then return 0 end
    local B = S.Bags
    if not (B and B.SellJunk) then return 0 end
    B.merchantOpen = true
    if B.Scan then pcall(B.Scan) end
    local ok, n = pcall(B.SellJunk)
    return ok and n or 0
end

local ev = CreateFrame("Frame")
ev:RegisterEvent("MERCHANT_SHOW")
ev:SetScript("OnEvent", function(_, event)
    if event ~= "MERCHANT_SHOW" then return end
    if InCombatLockdown() then return end
    -- next frame: the merchant's own window and the bags' scan come first
    local run = function() pcall(M.SellJunk); pcall(M.Repair) end
    if S.After then S.After(0, run) else run() end
end)

-------------------------------------------------------------------- vendor price in tooltips
-- How many items the tooltip's owner holds (a bag or bank slot), else 1.
local function OwnerCount(tip)
    local owner = tip.GetOwner and tip:GetOwner()
    if not owner then return 1 end
    local n = rawget(owner, "count") or (owner.Count and owner.Count.GetText and tonumber(owner.Count:GetText()))
    n = tonumber(n)
    return (n and n > 1) and n or 1
end

-- The lines to add for a link (or none): returns per-item price, stack price.
function M.PriceLines(link, count)
    if not link or IsSecret(link) then return nil end
    local price = select(11, Call((C_Item and C_Item.GetItemInfo) or GetItemInfo, link))
    price = tonumber(price)
    if not price or price <= 0 then return nil end
    count = tonumber(count) or 1
    return price, count > 1 and price * count or nil
end

function M.AddPrice(tip)
    if not On("tooltip.vendorprice", true) or not tip or not tip.GetItem then return end
    if (tonumber(tip.shownMoneyFrames) or 0) > 0 then return end   -- the game already shows one
    local _, link = tip:GetItem()
    local per, stack = M.PriceLines(link, OwnerCount(tip))
    if not per then return end
    tip:AddDoubleLine("Vendor price", Money(per), 0.8, 0.8, 0.8, 1, 1, 1)
    if stack then tip:AddDoubleLine("Vendor price (stack)", Money(stack), 0.8, 0.8, 0.8, 1, 1, 1) end
    M.added = (M.added or 0) + 1
end

if TooltipDataProcessor and TooltipDataProcessor.AddTooltipPostCall and Enum and Enum.TooltipDataType then
    TooltipDataProcessor.AddTooltipPostCall(Enum.TooltipDataType.Item, function(tip) pcall(M.AddPrice, tip) end)
elseif GameTooltip and GameTooltip.HookScript then
    -- (older clients: the tooltip's own OnTooltipSetItem; nothing is written into the tooltip frame)
    GameTooltip:HookScript("OnTooltipSetItem", function(tip) pcall(M.AddPrice, tip) end)
end
