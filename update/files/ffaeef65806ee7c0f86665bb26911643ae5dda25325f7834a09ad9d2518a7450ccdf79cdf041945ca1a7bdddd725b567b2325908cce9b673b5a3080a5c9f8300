-- Formalize: recipes and materials (checklist 4.15, U1 13.4-13.8). Native: works without any design.
--   * Recipe colours: red = you don't have the profession, orange = your skill is too low to learn it,
--     yellow = you can learn it, dark green = you can, but it's far below your skill, grey = known.
--   * Material colours: the best recipe of yours it is used in (orange, yellow, dark green, grey = no
--     skill from it); red = your profession uses it, but only in recipes you don't know yet.
--     Both in tooltips, on the bags' borders and in merchants' lists.
--   * Hovering a recipe lists its materials and how many you have; hovering anything else says which
--     professions use it, and in how many recipes.
--   * /formalize recipes [text] (also a button at the profession window): search items and recipes, with
--     materials and where to get them. A click on a recipe puts it on the shopping list.
-- The recipe book is read from the game itself, once per game version, a little every frame out of
-- combat, and again from each profession window you open. "Where" is the game's own text, and what
-- your characters have seen: trainers, merchants, loot, fishing.
-- Kept in FormalizeDB.recipes = { build, at, list = { [id] = { n, p, r = { [item] = count }, o } },
-- names = { [item] = name }, where = { [key] = { [text] = true } }, known = { [character] = { [id] = difficulty } } }.
local S = Formalize
local R = {}
S.Recipes = R
local C = S.Config
if C then
    C.Define("professions.colours", { kind = "bool", default = true, label = "Colour recipes and materials by skill", section = "general", combat = true })
    C.Define("professions.uses", { kind = "bool", default = true, label = "Professions and materials in item tooltips", section = "general", combat = true })
end
local function On(key) if not C then return true end return C.Get(key) ~= false end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g end
end
local function T() return type(C_TradeSkillUI) == "table" and C_TradeSkillUI or {} end
local function Secret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local function Plain(s)
    if type(s) ~= "string" or Secret(s) then return nil end
    s = s:gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", ""):gsub("|T.-|t", ""):gsub("|A.-|a", ""):gsub("|n", ", "):gsub("%s*\n%s*", ", ")
    return (s:gsub("^[%s,]+", ""):gsub("[%s,]+$", ""))
end

function R.DB()
    local d = type(FormalizeDB.recipes) == "table" and FormalizeDB.recipes or {}
    FormalizeDB.recipes = d
    for _, k in ipairs({ "list", "names", "where", "known" }) do d[k] = type(d[k]) == "table" and d[k] or {} end
    return d
end
local function Me()
    local D = S.Bags and S.Bags.Data
    local k = D and D.CharKey() or "me"
    local d = R.DB()
    d.known[k] = d.known[k] or {}
    return d.known[k]
end

---------------------------------------------------------------------------
-- The recipe book
---------------------------------------------------------------------------
local index          -- { uses = { [item] = { recipe ids } }, byName = { [lower name] = id }, makes = { [item] = { ids } } }
local shades = {}    -- [item] = colour or false; emptied when your skill or recipes change
function R.Dirty() index = nil; shades = {} end
function R.Forget() shades = {} end
local function Index()
    if index then return index end
    index = { uses = {}, byName = {}, makes = {} }
    for id, e in pairs(R.DB().list) do
        if e.n then index.byName[e.n:lower()] = id end
        for item in pairs(e.r or {}) do index.uses[item] = index.uses[item] or {}; table.insert(index.uses[item], id) end
        if e.o then index.makes[e.o] = index.makes[e.o] or {}; table.insert(index.makes[e.o], id) end
    end
    return index
end
R.Index = Index

function R.ItemName(id)
    local d = R.DB()
    local n = d.names[id]
    if n then return n end
    n = Call(C_Item and C_Item.GetItemNameByID, id) or Call(C_Item and C_Item.GetItemInfo or GetItemInfo, id)
    if type(n) == "string" and n ~= "" then d.names[id] = n return n end
    if C_Item and C_Item.RequestLoadItemDataByID then Call(C_Item.RequestLoadItemDataByID, id) end
    return nil
end

-- Reads one recipe into the book; true when there is one with that id.
function R.Read(id, line)
    local t = T()
    if not line then
        local l, _, parent = Call(t.GetTradeSkillLineForRecipe, id)
        line = tonumber(parent) and parent > 0 and parent or tonumber(l)
        if not line or line == 0 then return false end
    end
    local sch = Call(t.GetRecipeSchematic, id, false)
    if type(sch) ~= "table" or type(sch.name) ~= "string" or sch.name == "" then return false end
    local e = { n = sch.name, p = line, r = {}, o = tonumber(sch.outputItemID) }
    for _, slot in ipairs(sch.reagentSlotSchematics or {}) do
        local r = slot.reagents and slot.reagents[1]
        if r and r.itemID and (slot.reagentType == nil or slot.reagentType == 1) then
            e.r[r.itemID] = (e.r[r.itemID] or 0) + (tonumber(slot.quantityRequired) or 1)
        end
    end
    if not next(e.r) then return false end
    local src = Plain(Call(t.GetRecipeSourceText, id))
    if src and src ~= "" then e.s = src end
    R.DB().list[id] = e
    return true
end

-- Every id that can be a recipe, a little per frame.
R.RANGES = { { 1, 65000 }, { 365000, 480000 }, { 1200000, 1320000 } }
R.BUDGET = 2       -- milliseconds per frame
local scan = CreateFrame("Frame")
scan:Hide()
R.scanFrame = scan
local function Build() return tostring(select(2, Call(GetBuildInfo)) or "?") end
function R.StartScan()
    if not T().GetTradeSkillLineForRecipe or not T().GetRecipeSchematic then return false end
    local d = R.DB()
    if d.build == Build() and d.done then return false end
    if d.build ~= Build() then d.build, d.done, d.range, d.at = Build(), nil, 1, nil end
    scan:Show()
    return true
end
local clock = type(debugprofilestop) == "function" and debugprofilestop
function R.Step()
    local d = R.DB()
    local r = R.RANGES[d.range or 1]
    if not r then d.done = true; scan:Hide(); R.Dirty() return false end
    local id, stop, t0 = d.at or r[1], math.min(r[2], (d.at or r[1]) + 2000), clock and clock() or 0
    while id <= stop do
        pcall(R.Read, id)
        id = id + 1
        if clock and id % 50 == 0 and clock() - t0 > R.BUDGET then break end
    end
    if id > r[2] then d.range, d.at = (d.range or 1) + 1, nil else d.at = id end
    return true
end
scan:SetScript("OnUpdate", function() if not InCombatLockdown() then R.Step() end end)

-- The open profession window: what you know, and how much skill it still gives.
-- (difficulty: 0 orange, 1 yellow, 2 green, 3 grey)
function R.ReadWindow()
    local t = T()
    if not t.GetAllRecipeIDs or (t.IsTradeSkillReady and not Call(t.IsTradeSkillReady)) then return 0 end
    if Call(t.IsTradeSkillLinked) or Call(t.IsTradeSkillGuildMember) or Call(t.IsNPCCrafting) then return 0 end   -- (somebody else's)
    local base = Call(t.GetBaseProfessionInfo)
    local line = type(base) == "table" and tonumber(base.professionID) or nil
    local me, n = Me(), 0
    for _, id in ipairs(Call(t.GetAllRecipeIDs) or {}) do
        local info = Call(t.GetRecipeInfo, id)
        if type(info) == "table" then
            if not R.DB().list[id] then R.Read(id, line and line > 0 and line or nil) end
            me[id] = info.learned and (tonumber(info.relativeDifficulty) or 0) or nil
            n = n + 1
        end
    end
    R.Dirty()
    return n
end

function R.LineName(line)
    return Plain(Call(T().GetTradeSkillDisplayName, line)) or R.NAMES[line] or "Profession"
end
R.NAMES = { [171] = "Alchemy", [164] = "Blacksmithing", [185] = "Cooking", [333] = "Enchanting", [202] = "Engineering", [129] = "First Aid", [356] = "Fishing",
    [182] = "Herbalism", [773] = "Inscription", [755] = "Jewelcrafting", [165] = "Leatherworking", [186] = "Mining", [393] = "Skinning", [197] = "Tailoring" }

---------------------------------------------------------------------------
-- Colours
---------------------------------------------------------------------------
R.COLORS = { red = { 0.95, 0.2, 0.16 }, orange = { 1, 0.5, 0.25 }, yellow = { 1, 0.9, 0.1 }, green = { 0.2, 0.62, 0.2 }, grey = { 0.55, 0.55, 0.55 } }
local BY_DIFFICULTY = { [0] = "orange", [1] = "yellow", [2] = "green", [3] = "grey" }
-- the profession of a recipe item, by its kind (item class 9)
local SUB_LINE = { [1] = 165, [2] = 197, [3] = 202, [4] = 164, [5] = 185, [6] = 171, [7] = 129, [8] = 333, [9] = 356, [10] = 755, [11] = 773 }
R.LOW = 50         -- this far below your skill a recipe hardly gives any

local function Skills() return S.Bags and S.Bags.Rules and S.Bags.Rules.Professions() or {} end
local function Lines(id)
    local info = Call(C_TooltipInfo and C_TooltipInfo.GetItemByID, id)
    local out = {}
    for _, l in ipairs(type(info) == "table" and info.lines or {}) do
        local s = Plain(l.leftText)
        if s then out[#out + 1] = s end
    end
    return out
end
-- "Requires %s (%d)" of the game's language as a pattern
local function Pattern(fmt)
    fmt = fmt:gsub("%%%d?%$?s", "\1"):gsub("%%%d?%$?d", "\2"):gsub("([%(%)%.%%%+%-%*%?%[%]%^%$])", "%%%1")
    return "^" .. fmt:gsub("\1", "(.-)"):gsub("\2", "(%%d+)") .. "$"
end
function R.NeedSkill(id)
    local p = Pattern(type(ITEM_MIN_SKILL) == "string" and ITEM_MIN_SKILL or "Requires %s (%d)")
    local known = type(ITEM_SPELL_KNOWN) == "string" and ITEM_SPELL_KNOWN or "Already known"
    local need, have = nil, false
    for _, l in ipairs(Lines(id)) do
        local _, n = l:match(p)
        if tonumber(n) and not need then need = tonumber(n) end
        if l == known then have = true end
    end
    return need, have
end
-- What a recipe item teaches: its id in the book, or nil.
function R.Taught(id, name)
    local x = Index()
    name = type(name) == "string" and name or R.ItemName(id) or ""
    local spell = Call(C_Item and C_Item.GetItemSpell or GetItemSpell, id)
    return x.byName[(name:match("^.-:%s*(.+)$") or name):lower()] or (type(spell) == "string" and x.byName[spell:lower()]) or nil
end

-- colour name, text for the tooltip
function R.RecipeState(id, sub, name)
    local line = SUB_LINE[sub]
    local taught = R.Taught(id, name)
    if not line and taught then line = R.DB().list[taught].p end
    if not line then return nil end
    local rank, prof = Skills()[line], R.LineName(line)
    local need, known = R.NeedSkill(id)
    if not rank then return "red", ("You don't have %s"):format(prof) end
    if known or (taught and Me()[taught]) then return "grey", "You know this recipe" end
    if need and need > rank then return "orange", ("Needs %s %d, you have %d"):format(prof, need, rank) end
    if need and rank - need >= R.LOW then return "green", ("You can learn this, but it is far below your %s"):format(prof) end
    return "yellow", "You can learn this"
end
function R.MaterialState(id)
    local ids = Index().uses[id]
    if not ids then return nil end
    local me, skills, best, mine = Me(), Skills(), nil, false
    for _, rid in ipairs(ids) do
        if me[rid] and (not best or me[rid] < best) then best = me[rid] end
        if skills[R.DB().list[rid].p] then mine = true end
    end
    if best then return BY_DIFFICULTY[best] or "grey" end
    return mine and "red" or nil
end
-- { r, g, b } for an item, or nil
function R.Colour(id, class, sub, name)
    if not id or not On("professions.colours") then return nil end
    local c = shades[id]
    if c == nil then
        if class == nil then local _, _, _, _, _, k, s = Call(C_Item and C_Item.GetItemInfoInstant or GetItemInfoInstant, id); class, sub = k, s end
        local which
        if class == 9 then which = R.RecipeState(id, sub, name) else which = R.MaterialState(id) end
        c = which and R.COLORS[which] or false
        shades[id] = c
    end
    return c or nil
end

---------------------------------------------------------------------------
-- Tooltips
---------------------------------------------------------------------------
local function Have(id) return tonumber(Call(C_Item and C_Item.GetItemCount or GetItemCount, id, true)) or 0 end
-- "3/5 Peacebloom" ... and whether that's everything
function R.Materials(rid)
    local out, all = {}, true
    for item, n in pairs(R.DB().list[rid].r) do
        local h = Have(item)
        if h < n then all = false end
        out[#out + 1] = { name = R.ItemName(item) or ("Item " .. item), need = n, have = h, id = item }
    end
    table.sort(out, function(a, b) return a.name < b.name end)
    return out, all
end
-- { { "Alchemy", 12, 4 }, ... }: how many recipes of each profession use it, and how many you know
function R.UsedBy(id)
    local by, me = {}, Me()
    for _, rid in ipairs(Index().uses[id] or {}) do
        local n = R.LineName(R.DB().list[rid].p)
        by[n] = by[n] or { n, 0, 0 }
        by[n][2] = by[n][2] + 1
        if me[rid] then by[n][3] = by[n][3] + 1 end
    end
    local out = {}
    for _, v in pairs(by) do out[#out + 1] = v end
    table.sort(out, function(a, b) if a[2] ~= b[2] then return a[2] > b[2] end return a[1] < b[1] end)
    return out
end
function R.OnTip(tip)
    if not tip or not tip.GetItem then return end
    local name, link = tip:GetItem()
    if not link or Secret(link) then return end
    local id = tonumber(tostring(link):match("item:(%d+)"))
    if not id then return end
    local _, _, _, _, _, class, sub = Call(C_Item and C_Item.GetItemInfoInstant or GetItemInfoInstant, id)
    local col = R.Colour(id, class, sub, name)
    local tn = tip.GetName and tip:GetName()
    local first = col and tn and _G[tn .. "TextLeft1"]
    if first and first.SetTextColor then first:SetTextColor(col[1], col[2], col[3]) end
    if not On("professions.uses") then return end
    local added
    if class == 9 then
        local which, text = R.RecipeState(id, sub, name)
        if which then local k = R.COLORS[which]; tip:AddLine(text, k[1], k[2], k[3]); added = true end
        local rid = R.Taught(id, name)
        if rid then
            local list, all = R.Materials(rid)
            tip:AddLine(all and "Materials: you have them all" or "Materials:", 1, 0.82, 0)
            for _, m in ipairs(list) do
                local ok = m.have >= m.need
                tip:AddDoubleLine("  " .. m.name, m.have .. "/" .. m.need, 1, 1, 1, ok and 0.3 or 1, ok and 1 or 0.35, 0.3)
            end
            added = true
        end
    end
    for _, u in ipairs(R.UsedBy(id)) do
        tip:AddDoubleLine(u[1], ("%d recipe%s%s"):format(u[2], u[2] == 1 and "" or "s", u[3] > 0 and (", you know " .. u[3]) or ""), 0.4, 0.85, 1, 1, 1, 1)
        added = true
    end
    if added and tip.Show then tip:Show() end
end
if TooltipDataProcessor and TooltipDataProcessor.AddTooltipPostCall and Enum and Enum.TooltipDataType then
    TooltipDataProcessor.AddTooltipPostCall(Enum.TooltipDataType.Item, function(tip) pcall(R.OnTip, tip) end)
elseif GameTooltip and GameTooltip.HookScript then
    GameTooltip:HookScript("OnTooltipSetItem", function(tip) pcall(R.OnTip, tip) end)
end

-- the merchant's list
function R.PaintMerchant()
    local page = tonumber(MerchantFrame and MerchantFrame.page) or 1
    local per = tonumber(MERCHANT_ITEMS_PER_PAGE) or 10
    if MerchantFrame and MerchantFrame.selectedTab == 2 then return end
    for i = 1, per do
        local fs = _G["MerchantItem" .. i .. "Name"]
        local id = tonumber(tostring(Call(GetMerchantItemLink, (page - 1) * per + i) or ""):match("item:(%d+)"))
        local col = fs and id and R.Colour(id)
        if col then fs:SetTextColor(col[1], col[2], col[3]) end
    end
end
if hooksecurefunc and type(MerchantFrame_Update) == "function" then hooksecurefunc("MerchantFrame_Update", function() pcall(R.PaintMerchant) end) end

---------------------------------------------------------------------------
-- Where things come from, as your characters see it
---------------------------------------------------------------------------
R.MAX_WHERE = 6
function R.Seen(key, text)
    if not key or not text then return end
    local w = R.DB().where
    w[key] = w[key] or {}
    local n = 0
    for _ in pairs(w[key]) do n = n + 1 end
    if w[key][text] or n < R.MAX_WHERE then w[key][text] = true end
end
local function Place()
    local z, s = Plain(Call(GetRealZoneText)) or "", Plain(Call(GetSubZoneText)) or ""
    if s ~= "" and s ~= z then return z ~= "" and (s .. ", " .. z) or s end
    return z ~= "" and z or "an unknown place"
end
function R.SeeTrainer()
    local npc = Plain(Call(UnitName, "npc")) or "a trainer"
    for i = 1, tonumber(Call(GetNumTrainerServices)) or 0 do
        local n = Plain(Call(GetTrainerServiceInfo, i))
        local id = n and Index().byName[n:lower()]
        if id then
            local _, rank = Call(GetTrainerServiceSkillReq, i)
            R.Seen("r" .. id, ("Taught by %s in %s%s"):format(npc, Place(), tonumber(rank) and rank > 0 and (" (skill " .. rank .. ")") or ""))
        end
    end
end
function R.SeeMerchant()
    local npc = Plain(Call(UnitName, "npc")) or "a merchant"
    for i = 1, tonumber(Call(GetMerchantNumItems)) or 0 do
        local id = tonumber(tostring(Call(GetMerchantItemLink, i) or ""):match("item:(%d+)"))
        if id then R.SeeItem(id, ("Sold by %s in %s"):format(npc, Place())) end
    end
end
-- Only what the book is about is remembered: materials, products and recipes.
function R.SeeItem(id, text)
    local x = Index()
    local _, _, _, _, _, class = Call(C_Item and C_Item.GetItemInfoInstant or GetItemInfoInstant, id)
    if class == 9 then
        local rid = R.Taught(id)
        if rid then R.Seen("r" .. rid, text) end
    end
    if x.uses[id] or x.makes[id] or class == 9 then R.Seen("i" .. id, text) end
end
function R.SeeLoot()
    local how = Call(IsFishingLoot) and "Fishing in " or "Looted in "
    for i = 1, tonumber(Call(GetNumLootItems)) or 0 do
        local id = tonumber(tostring(Call(GetLootSlotLink, i) or ""):match("item:(%d+)"))
        if id then R.SeeItem(id, how .. Place()) end
    end
end
local function Texts(key)
    local out = {}
    for t in pairs(R.DB().where[key] or {}) do out[#out + 1] = t end
    table.sort(out)
    return out
end
function R.WhereRecipe(rid)
    local out = Texts("r" .. rid)
    local s = Plain(Call(T().GetRecipeSourceText, rid)) or R.DB().list[rid].s
    if s and s ~= "" then table.insert(out, 1, s) end
    return out
end
function R.WhereItem(id)
    local out = Texts("i" .. id)
    for _, rid in ipairs(Index().makes[id] or {}) do out[#out + 1] = "Made with " .. R.LineName(R.DB().list[rid].p) end
    return out
end

---------------------------------------------------------------------------
-- Search
---------------------------------------------------------------------------
-- { { kind = "item", id, name, uses, where } or { kind = "recipe", id, name, prof, state, mats, where } }
R.MAX = 200
local function RecipeRow(rid)
    local e, me = R.DB().list[rid], Me()
    local d = me[rid]
    local mats = {}
    for _, m in ipairs((R.Materials(rid))) do mats[#mats + 1] = m.need .. " " .. m.name end
    return { kind = "recipe", id = rid, name = e.n, prof = R.LineName(e.p), color = R.COLORS[d and (BY_DIFFICULTY[d] or "grey") or (Skills()[e.p] and "yellow" or "red")],
        known = d ~= nil, mats = table.concat(mats, ", "), where = R.WhereRecipe(rid) }
end
function R.Search(text)
    text = tostring(text or ""):lower():gsub("^%s+", ""):gsub("%s+$", "")
    local out = {}
    if #text < 2 then return out end
    local x, seen, items = Index(), {}, {}
    local function consider(id)
        if seen[id] then return end
        seen[id] = true
        local n = R.ItemName(id)
        if n and n:lower():find(text, 1, true) then items[#items + 1] = { id = id, name = n } end
    end
    for id in pairs(x.uses) do consider(id) end
    for id in pairs(x.makes) do consider(id) end
    local function byName(a, b)
        local ae, be = a.name:lower() == text, b.name:lower() == text
        if ae ~= be then return ae end
        if a.name ~= b.name then return a.name < b.name end
        return a.id < b.id
    end
    table.sort(items, byName)
    local shown = {}
    local function add(ids)
        local list = {}
        for _, rid in ipairs(ids) do if not shown[rid] then list[#list + 1] = { id = rid, name = R.DB().list[rid].n } end end
        table.sort(list, byName)
        for _, r in ipairs(list) do
            if #out < R.MAX then shown[r.id] = true; out[#out + 1] = RecipeRow(r.id) end
        end
    end
    for _, it in ipairs(items) do
        if x.uses[it.id] and #out < R.MAX then
            out[#out + 1] = { kind = "item", id = it.id, name = it.name, uses = #x.uses[it.id], where = R.WhereItem(it.id) }
            add(x.uses[it.id])
        end
    end
    local named = {}
    for n, rid in pairs(x.byName) do if n:find(text, 1, true) then named[#named + 1] = rid end end
    add(named)
    return out
end

---------------------------------------------------------------------------
-- The window
---------------------------------------------------------------------------
local W, H, ROW_H, ROWS = 620, 520, 54, 7
function R.Draw()
    local f = R.window
    if not f then return end
    local list = f.results or {}
    f.at = math.max(0, math.min(f.at or 0, math.max(0, #list - ROWS)))
    for i, r in ipairs(f.rows) do
        local e = list[f.at + i]
        r.entry = e
        if e then
            if e.kind == "item" then
                r.a:SetText(e.name)
                r.a:SetTextColor(1, 0.82, 0)
                r.right:SetText(e.uses .. (e.uses == 1 and " recipe" or " recipes"))
                r.b:SetText("Material")
            else
                r.a:SetText(e.name)
                r.a:SetTextColor(e.color[1], e.color[2], e.color[3])
                r.right:SetText(e.prof .. (e.known and ", known" or ""))
                r.b:SetText(e.mats)
            end
            r.c:SetText(#e.where > 0 and table.concat(e.where, "; ") or "Where: not seen by your characters yet")
            r:Show()
        else
            r:Hide()
        end
    end
    local n = 0
    for _ in pairs(R.DB().list) do n = n + 1 end
    local status
    if n == 0 then status = "The recipe book is empty: open a profession window once."
    elseif not R.DB().done and scan:IsShown() then status = n .. " recipes read so far, still reading"
    elseif #list > ROWS then status = ("%d-%d of %d results, scroll for more"):format(f.at + 1, math.min(#list, f.at + ROWS), #list)
    else status = #list .. (#list == 1 and " result" or " results") .. " in " .. n .. " recipes" end
    f.status:SetText(status)
end
function R.Open(text)
    local UI = S.Designs and S.Designs.UI
    if not UI then return end
    if not R.window then
        local f = UI.Window("FormalizeRecipes", W, H, "Recipes and Materials")
        f.box = CreateFrame("EditBox", nil, f)
        f.box:SetPoint("TOPLEFT", f, "TOPLEFT", 14, -44)
        f.box:SetSize(W - 28, 26)
        f.box:SetAutoFocus(false)
        S.SetFont(f.box, STANDARD_TEXT_FONT or "Fonts\\FRIZQT__.TTF", 13, "")
        f.box:SetTextInsets(8, 8, 0, 0)
        f.box:SetTextColor(1, 1, 1)
        local bg = f.box:CreateTexture(nil, "BACKGROUND")
        bg:SetAllPoints(f.box)
        bg:SetColorTexture(0, 0, 0, 0.45)
        f.hint = UI.Text(f.box, 12, "muted")
        f.hint:SetPoint("LEFT", f.box, "LEFT", 8, 0)
        f.hint:SetText("Search a material or a recipe")
        f.box:SetScript("OnTextChanged", function(self)
            local t = self:GetText() or ""
            f.hint:SetShown(t == "")
            f.results, f.at = R.Search(t), 0
            R.Draw()
        end)
        f.box:SetScript("OnEscapePressed", function(self) self:ClearFocus() end)
        f.box:SetScript("OnEnterPressed", function(self) self:ClearFocus() end)
        f.rows = {}
        for i = 1, ROWS do
            local r = CreateFrame("Button", nil, f)
            r:SetSize(W - 28, ROW_H)
            r:SetPoint("TOPLEFT", f, "TOPLEFT", 14, -78 - (i - 1) * (ROW_H + 2))
            local line = r:CreateTexture(nil, "BACKGROUND")
            line:SetAllPoints(r)
            line:SetColorTexture(1, 1, 1, 0.04)
            local hl = r:CreateTexture(nil, "HIGHLIGHT")
            hl:SetAllPoints(r)
            hl:SetColorTexture(1, 1, 1, 0.06)
            r.a, r.right, r.b, r.c = UI.Text(r, 13), UI.Text(r, 11, "muted"), UI.Text(r, 11), UI.Text(r, 11, "muted")
            r.a:SetPoint("TOPLEFT", r, "TOPLEFT", 8, -5)
            r.a:SetWidth(W - 228)
            r.right:SetPoint("TOPRIGHT", r, "TOPRIGHT", -8, -6)
            r.right:SetWidth(180)
            r.right:SetJustifyH("RIGHT")
            r.b:SetPoint("TOPLEFT", r, "TOPLEFT", 8, -21)
            r.b:SetWidth(W - 44)
            r.c:SetPoint("TOPLEFT", r, "TOPLEFT", 8, -36)
            r.c:SetWidth(W - 44)
            for _, fs in ipairs({ r.a, r.right, r.b, r.c }) do if fs.SetWordWrap then fs:SetWordWrap(false) end end
            r:SetScript("OnClick", function(self)
                local e = self.entry
                if not e then return end
                if e.kind == "item" then f.box:SetText(e.name) return end
                local mats = {}
                for item, n in pairs(R.DB().list[e.id].r) do mats[R.ItemName(item) or ("item:" .. item)] = n end
                if S.Shopping and S.Shopping.Add(e.name, mats, 1) then S.Print("Added to the shopping list: " .. e.name) end
            end)
            -- (long lines in full)
            r:SetScript("OnEnter", function(self)
                local e = self.entry
                if not e or not GameTooltip then return end
                GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
                GameTooltip:SetText(e.name)
                if e.kind == "recipe" then for _, m in ipairs((R.Materials(e.id))) do GameTooltip:AddDoubleLine(m.name, m.have .. "/" .. m.need, 1, 1, 1, 1, 1, 1) end end
                for _, w in ipairs(e.where) do GameTooltip:AddLine(w, 0.4, 0.85, 1, true) end
                GameTooltip:AddLine(e.kind == "recipe" and "Click: put it on the shopping list" or "Click: only this material", 0.6, 0.6, 0.6)
                GameTooltip:Show()
            end)
            r:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
            f.rows[i] = r
        end
        f:EnableMouseWheel(true)
        f:SetScript("OnMouseWheel", function(_, d) f.at = (f.at or 0) - d; R.Draw() end)
        f.status = UI.Text(f, 11, "muted")
        f.status:SetPoint("BOTTOMLEFT", f, "BOTTOMLEFT", 14, 18)
        f.list = UI.Button(f, "Shopping list", 120, 24, function() if S.Shopping then S.Shopping.Open() end end)
        f.list:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -14, 12)
        f.results = {}
        if f.Skin then pcall(f.Skin, f, S.Style and S.Style.Active and S.Style.Active() or nil) end
        R.window = f
    end
    local f = R.window
    if text and text ~= "" then f.box:SetText(text); f.results, f.at = R.Search(text), 0 end
    R.Draw()
    f:Show()
    return f
end

-- Buttons under the profession window
function R.AttachButtons()
    local pf = ProfessionsFrame or TradeSkillFrame
    if not pf or R.buttons then return end
    local UI = S.Designs and S.Designs.UI
    if not UI then return end
    -- one row under the window's tabs, from the left
    local tabs = rawget(pf, "TabSystem")
    local add = UI.Button(pf, "Add to shopping list", 150, 24, function() if S.Shopping then S.Shopping.AddSelected(1) end end)
    if type(tabs) == "table" and tabs.GetObjectType then add:SetPoint("TOPLEFT", tabs, "BOTTOMLEFT", 0, -4)
    else add:SetPoint("TOPLEFT", pf, "BOTTOMLEFT", 12, -34) end
    local list = UI.Button(pf, "Shopping list", 110, 24, function()
        local L = S.Shopping
        if not L then return end
        if L.window and L.window:IsShown() then L.window:Hide() else L.Open() end
    end)
    list:SetPoint("LEFT", add, "RIGHT", 6, 0)
    local find = UI.Button(pf, "Recipes and materials", 160, 24, function() R.Open() end)
    find:SetPoint("LEFT", list, "RIGHT", 6, 0)
    local kit = S.Style and S.Style.Active and S.Style.Active() or nil
    R.buttons = { add, list, find }
    for _, b in ipairs(R.buttons) do b:Skin(kit) end
end

---------------------------------------------------------------------------
local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_LOGIN", "TRADE_SKILL_SHOW", "TRADE_SKILL_LIST_UPDATE", "NEW_RECIPE_LEARNED", "SKILL_LINES_CHANGED", "TRAINER_SHOW", "TRAINER_UPDATE", "MERCHANT_SHOW",
    "LOOT_OPENED", "ITEM_DATA_LOAD_RESULT" }) do pcall(ev.RegisterEvent, ev, e) end
R.eventFrame = ev
local waiting
local function Soon(fn, key) if waiting == key then return end waiting = key; S.After(0.3, function() waiting = nil; pcall(fn) end) end
ev:SetScript("OnEvent", function(_, e, a, b)
    if e == "PLAYER_LOGIN" then S.After(8, function() pcall(R.StartScan) end)
    elseif e == "TRADE_SKILL_SHOW" then pcall(R.AttachButtons); Soon(R.ReadWindow, "window")
    elseif e == "TRADE_SKILL_LIST_UPDATE" then Soon(R.ReadWindow, "window")
    elseif e == "NEW_RECIPE_LEARNED" then if tonumber(a) then Me()[a] = 0 end R.Forget()
    elseif e == "SKILL_LINES_CHANGED" then R.Forget()
    elseif e == "TRAINER_SHOW" or e == "TRAINER_UPDATE" then Soon(R.SeeTrainer, "trainer")
    elseif e == "MERCHANT_SHOW" then pcall(R.SeeMerchant)
    elseif e == "LOOT_OPENED" then pcall(R.SeeLoot)
    elseif e == "ITEM_DATA_LOAD_RESULT" then
        if b and Index().uses[a] and R.window and R.window:IsShown() then Soon(function() R.window.results = R.Search(R.window.box:GetText() or ""); R.Draw() end, "search") end
    end
end)
if S.AddCommand then
    S.AddCommand({ "recipes", "recipe", "materials" }, "recipe search: /formalize recipes [text]", function(rest) R.Open(rest) end)
end
