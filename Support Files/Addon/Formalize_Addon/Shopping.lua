-- Formalize: shopping list from recipes you want to craft (checklist 4.25). Native: works without any design.
--   * In the profession window, "Add to list" (or /formalize shop add [count]) puts the selected
--     recipe on the list, with how many you want to make.
--   * The list (/formalize shop) adds up every reagent over all recipes and shows what's still to
--     get: needed, have (bags and bank, GetItemCount), to buy. Remove one recipe, or clear all.
--   * An item on the list says so in its tooltip: "Shopping list: 6 more (Silk Bandage x10)".
-- Kept per character in FormalizeDB.shopping = { [recipe] = { count, reagents = { [item] = per craft } } }.
local S = Formalize
local L = {}
S.Shopping = L

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e = pcall(fn, ...)
    if ok then return a, b, c, d, e end
end
function L.DB()
    FormalizeDB.shopping = type(FormalizeDB.shopping) == "table" and FormalizeDB.shopping or {}
    return FormalizeDB.shopping
end

-- The recipe selected in the profession window: name, { [item] = per craft } (or nil)
function L.Selected()
    if C_TradeSkillUI and C_TradeSkillUI.GetRecipeSchematic then
        local id = L.recipeID or (ProfessionsFrame and ProfessionsFrame.CraftingPage and ProfessionsFrame.CraftingPage.SchematicForm
            and ProfessionsFrame.CraftingPage.SchematicForm.recipeSchematic and ProfessionsFrame.CraftingPage.SchematicForm.recipeSchematic.recipeID)
        if id then
            local sch = Call(C_TradeSkillUI.GetRecipeSchematic, id, false)
            if type(sch) == "table" then
                local reagents = {}
                for _, slot in ipairs(sch.reagentSlotSchematics or {}) do
                    local r = slot.reagents and slot.reagents[1]
                    if r and r.itemID and (slot.reagentType == nil or slot.reagentType == 1) then
                        local name = Call(C_Item and C_Item.GetItemNameByID or GetItemInfo, r.itemID) or ("item:" .. r.itemID)
                        reagents[name] = (reagents[name] or 0) + (tonumber(slot.quantityRequired) or 1)
                    end
                end
                return sch.name, reagents
            end
        end
    end
    if GetTradeSkillSelectionIndex and GetTradeSkillNumReagents then
        local i = Call(GetTradeSkillSelectionIndex)
        if not i or i == 0 then return nil end
        local name = Call(GetTradeSkillInfo, i)
        local reagents = {}
        for r = 1, (tonumber(Call(GetTradeSkillNumReagents, i)) or 0) do
            local rname, _, count = Call(GetTradeSkillReagentInfo, i, r)
            if rname then reagents[rname] = (reagents[rname] or 0) + (tonumber(count) or 1) end
        end
        return name, reagents
    end
end

function L.Add(name, reagents, count)
    if not name or type(reagents) ~= "table" then return false, "Pick a recipe in the profession window first." end
    count = math.max(1, math.floor(tonumber(count) or 1))
    local db = L.DB()
    local e = db[name]
    if e then e.count = e.count + count else db[name] = { count = count, reagents = reagents } end
    if L.window and L.window:IsShown() then L.Draw() end
    return true
end
function L.AddSelected(count)
    local name, reagents = L.Selected()
    local ok, why = L.Add(name, reagents, count)
    S.Print(ok and ("Added to the shopping list: " .. name .. " x" .. (L.DB()[name].count)) or why)
    return ok
end
function L.Remove(name) L.DB()[name] = nil; if L.window and L.window:IsShown() then L.Draw() end end
function L.Clear() FormalizeDB.shopping = {}; if L.window and L.window:IsShown() then L.Draw() end end

-- { { item, need, have, buy, for = "Silk Bandage x10, ..." } } sorted by most to buy
function L.Totals()
    local need, uses = {}, {}
    for recipe, e in pairs(L.DB()) do
        for item, per in pairs(e.reagents or {}) do
            need[item] = (need[item] or 0) + per * (e.count or 1)
            uses[item] = uses[item] or {}
            uses[item][#uses[item] + 1] = recipe .. " x" .. (e.count or 1)
        end
    end
    local out = {}
    for item, n in pairs(need) do
        local have = tonumber(Call(C_Item and C_Item.GetItemCount or GetItemCount, item, true)) or 0
        table.sort(uses[item])
        out[#out + 1] = { item = item, need = n, have = have, buy = math.max(0, n - have), uses = table.concat(uses[item], ", ") }
    end
    table.sort(out, function(a, b) if a.buy ~= b.buy then return a.buy > b.buy end return a.item < b.item end)
    return out
end

function L.TooltipLine(itemName)
    if type(itemName) ~= "string" then return nil end
    for _, t in ipairs(L.Totals()) do
        if t.item == itemName then
            if t.buy > 0 then return ("Shopping list: %d more (%s)"):format(t.buy, t.uses) end
            return ("Shopping list: you have enough (%s)"):format(t.uses)
        end
    end
end
local function OnItemTip(tip)
    if not tip or not tip.GetItem then return end
    local name = tip:GetItem()
    local line = L.TooltipLine(name)
    if line then tip:AddLine(line, 0.4, 0.85, 1); if tip.Show then tip:Show() end end
end
L.OnItemTip = OnItemTip
if TooltipDataProcessor and TooltipDataProcessor.AddTooltipPostCall and Enum and Enum.TooltipDataType then
    TooltipDataProcessor.AddTooltipPostCall(Enum.TooltipDataType.Item, function(tip) pcall(OnItemTip, tip) end)
elseif GameTooltip and GameTooltip.HookScript then
    GameTooltip:HookScript("OnTooltipSetItem", function(tip) pcall(OnItemTip, tip) end)
end

-------------------------------------------------------------------- the window
local ROWS = 14
function L.Draw()
    local f = L.window
    if not f then return end
    local list = L.Totals()
    local recipes = {}
    for name, e in pairs(L.DB()) do recipes[#recipes + 1] = { name = name, count = e.count } end
    table.sort(recipes, function(a, b) return a.name < b.name end)
    f.recipes = recipes
    for i, r in ipairs(f.rows) do
        local t = list[i]
        if t then
            r.text:SetText(("%s   need %d   have %d   %s"):format(t.item, t.need, t.have, t.buy > 0 and ("|cffffd200buy " .. t.buy .. "|r") or "|cff40ff40done|r"))
            r:Show()
        else
            r:Hide()
        end
    end
    local names = {}
    for _, rc in ipairs(recipes) do names[#names + 1] = rc.name .. " x" .. rc.count end
    f.recipeText:SetText(#names > 0 and ("For: " .. table.concat(names, ", ")) or "Empty: add recipes from the profession window.")
end

function L.Open()
    if not L.window then
        local UI = S.Designs and S.Designs.UI
        if not UI then return end
        local f = UI.Window("FormalizeShopping", 420, 420, "Shopping List")
        f.rows = {}
        for i = 1, ROWS do
            local r = CreateFrame("Frame", nil, f)
            r:SetSize(396, 20)
            r:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -40 - (i - 1) * 20)
            r.text = UI.Text(r, 12)
            r.text:SetPoint("LEFT")
            f.rows[i] = r
        end
        f.recipeText = UI.Text(f, 11)
        f.recipeText:SetPoint("BOTTOMLEFT", f, "BOTTOMLEFT", 12, 44)
        f.recipeText:SetWidth(396)
        f.clear = UI.Button(f, "Clear all", 90, 24, function() L.Clear() end)
        f.clear:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -12, 12)
        f.removeLast = UI.Button(f, "Remove last recipe", 140, 24, function()
            local rc = f.recipes and f.recipes[#f.recipes]
            if rc then L.Remove(rc.name) end
        end)
        f.removeLast:SetPoint("RIGHT", f.clear, "LEFT", -6, 0)
        if f.Skin then pcall(f.Skin, f, S.Style and S.Style.Active and S.Style.Active() or nil) end
        L.window = f
    end
    L.Draw()
    L.window:Show()
    return L.window
end

-- "Add to list" on the older profession window
local function AttachButton()
    local tf = TradeSkillFrame
    if not tf or L.addButton then return end
    local b = CreateFrame("Button", nil, tf, "UIPanelButtonTemplate")
    b:SetSize(90, 22)
    b:SetText("Add to list")
    b:SetPoint("TOPRIGHT", tf, "TOPRIGHT", -40, -44)
    b:SetScript("OnClick", function() L.AddSelected(1) end)
    L.addButton = b
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "TRADE_SKILL_SHOW", "BAG_UPDATE_DELAYED" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    if e == "TRADE_SKILL_SHOW" then pcall(AttachButton) end
    if L.window and L.window:IsShown() then pcall(L.Draw) end
end)

if S.AddCommand then
    S.AddCommand({ "shop", "shopping" }, "shopping list: /formalize shop [add [count] | clear]", function(rest)
        rest = rest or ""
        local cmd, arg = rest:match("^(%S*)%s*(.-)$")
        if cmd == "add" then L.AddSelected(tonumber(arg) or 1)
        elseif cmd == "clear" then L.Clear(); S.Print("Shopping list cleared.")
        else L.Open() end
    end)
end
