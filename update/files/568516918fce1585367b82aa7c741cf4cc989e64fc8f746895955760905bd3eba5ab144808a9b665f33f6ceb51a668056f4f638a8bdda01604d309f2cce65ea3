-- Formalize: gear score and % to BiS (checklist 4.15). Native: works without any design.
--   * item level on item tooltips (where the game doesn't say it), on every slot of the character
--     sheet and the inspect window, with the average and the gear score under them
--     (gear score = the item levels of everything worn added up; a two-hander counts twice)
--   * your BiS list is the data source: paste any list with item links or numbers (item=16866,
--     item:16866, or plain numbers) into the window, or /formalize gearscore bis <item link>. Formalize
--     ships no list of its own: which item is best differs per server, phase and guild. Item
--     stats come from the game itself. One list per character and build (tank, healer, ...).
--   * under each stat's tooltip on the character sheet:
--       Current Strength: 120
--       BiS Strength: 160 (25% from BiS)
--   * resistances against the dungeons and raids that deal that damage: how much less you take on
--     average from casters of that place's highest level (resistance / (level x 5) x 75%, at most 75%)
--   /formalize gearscore            the window
-- Settings: gear.tips, gear.sheet, gear.stats (all on)
local S = Formalize
local G = {}
S.GearScore = G
local C = S.Config

if C then
    C.Define("gear.tips", { kind = "bool", default = true, label = "Item level in item tooltips", section = "general", combat = true })
    C.Define("gear.sheet", { kind = "bool", default = true, label = "Item level on character and inspect slots", section = "general", combat = true })
    C.Define("gear.stats", { kind = "bool", default = true, label = "Current and BiS under each stat", section = "general", combat = true })
end
local function On(k) if C then local v = C.Get(k); if v ~= nil then return v and true or false end end return true end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g, h, i = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g, h, i end
end
local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local function Num(v) if IsSecret(v) or v == nil then return nil end return tonumber(v) end

G.SLOTS = { { 1, "Head", "Head" }, { 2, "Neck", "Neck" }, { 3, "Shoulder", "Shoulders" }, { 15, "Back", "Back" }, { 5, "Chest", "Chest" },
    { 9, "Wrist", "Wrists" }, { 10, "Hands", "Hands" }, { 6, "Waist", "Waist" }, { 7, "Legs", "Legs" }, { 8, "Feet", "Feet" },
    { 11, "Finger0", "Ring 1" }, { 12, "Finger1", "Ring 2" }, { 13, "Trinket0", "Trinket 1" }, { 14, "Trinket1", "Trinket 2" },
    { 16, "MainHand", "Main hand" }, { 17, "SecondaryHand", "Off hand" }, { 18, "Ranged", "Ranged" } }
local LOC = { INVTYPE_HEAD = { 1 }, INVTYPE_NECK = { 2 }, INVTYPE_SHOULDER = { 3 }, INVTYPE_CHEST = { 5 }, INVTYPE_ROBE = { 5 },
    INVTYPE_WAIST = { 6 }, INVTYPE_LEGS = { 7 }, INVTYPE_FEET = { 8 }, INVTYPE_WRIST = { 9 }, INVTYPE_HAND = { 10 },
    INVTYPE_FINGER = { 11, 12 }, INVTYPE_TRINKET = { 13, 14 }, INVTYPE_CLOAK = { 15 }, INVTYPE_WEAPON = { 16, 17 },
    INVTYPE_SHIELD = { 17 }, INVTYPE_2HWEAPON = { 16 }, INVTYPE_WEAPONMAINHAND = { 16 }, INVTYPE_WEAPONOFFHAND = { 17 },
    INVTYPE_HOLDABLE = { 17 }, INVTYPE_RANGED = { 18 }, INVTYPE_RANGEDRIGHT = { 18 }, INVTYPE_THROWN = { 18 }, INVTYPE_RELIC = { 18 } }

-------------------------------------------------------------------- items
local function EquipLoc(item)
    local fn = (C_Item and C_Item.GetItemInfoInstant) or GetItemInfoInstant
    local _, _, _, loc = Call(fn, item)
    return loc
end
function G.ItemLevel(link)
    local n = Num(Call((C_Item and C_Item.GetDetailedItemLevelInfo) or GetDetailedItemLevelInfo, link))
    if n then return n end
    local _, _, _, lvl = Call((C_Item and C_Item.GetItemInfo) or GetItemInfo, link)
    return Num(lvl)
end
local function Name(id)
    local n = Call((C_Item and C_Item.GetItemInfo) or GetItemInfo, "item:" .. id)
    if not n then Call(C_Item and C_Item.RequestLoadItemDataByID, id) end
    return n
end
local function Stats(item) local R = S.RewardPick; return R and R.Stats and R.Stats(item) or {} end

-- What the unit wears: { [slot] = { link, level } }, average, score, whether any item isn't loaded yet
function G.Read(unit)
    local out, sum, count, loading = {}, 0, 0, false
    local two = false
    for _, s in ipairs(G.SLOTS) do
        local link = Call(GetInventoryItemLink, unit, s[1])
        if link and not IsSecret(link) then
            local lvl = G.ItemLevel(link)
            if lvl then
                out[s[1]] = { link = link, level = lvl }
                sum, count = sum + lvl, count + 1
                if s[1] == 16 and EquipLoc(link) == "INVTYPE_2HWEAPON" then two = lvl end
            else
                loading = true
            end
        end
    end
    if two and not out[17] then sum, count = sum + two, count + 1 end
    return out, count > 0 and sum / count or 0, math.floor(sum + 0.5), loading
end

-------------------------------------------------------------------- the BiS list
function G.Role()
    local b = S.RewardPick and S.RewardPick.Build and Call(S.RewardPick.Build)
    return type(b) == "table" and b.role or "strdps", b
end
function G.List()
    local db = FormalizeDB
    db.bis = type(db.bis) == "table" and db.bis or {}
    local key = tostring(Call(UnitName, "player") or "?") .. "-" .. tostring(Call(GetRealmName) or "?") .. "/" .. G.Role()
    db.bis[key] = type(db.bis[key]) == "table" and db.bis[key] or {}
    return db.bis[key]
end
-- Puts an item in its slot: the first free one of two, else the first. Returns the slot, or nil.
function G.Put(id, list)
    id = tonumber(id)
    if not id then return nil end
    list = list or G.List()
    local loc = EquipLoc(id)
    local slots = loc and LOC[loc]
    if not slots then return nil end
    local at = slots[1]
    for _, s in ipairs(slots) do if not list[s] then at = s; break end end
    list[at] = id
    if loc == "INVTYPE_2HWEAPON" then list[17] = nil end
    Name(id)
    return at
end
-- Every item number in a pasted text, in order: links and web addresses first, else plain numbers.
function G.Parse(text)
    local ids = {}
    if type(text) ~= "string" then return ids end
    for id in text:gmatch("item[:=/](%d+)") do ids[#ids + 1] = tonumber(id) end
    if #ids == 0 then
        for id in text:gmatch("%f[%w](%d%d%d+)%f[%W]") do ids[#ids + 1] = tonumber(id) end
    end
    return ids
end
-- Replaces the list with what the text holds. Returns how many fit a slot and how many didn't.
function G.Import(text)
    local new, good, bad = {}, 0, 0
    for _, id in ipairs(G.Parse(text)) do
        if G.Put(id, new) then good = good + 1 else bad = bad + 1 end
    end
    if good == 0 then return 0, bad end   -- (a wrong paste never empties the list)
    local list = G.List()
    for k in pairs(list) do list[k] = nil end
    for k, v in pairs(new) do list[k] = v end
    G.Changed()
    return good, bad
end
function G.Clear() local l = G.List(); for k in pairs(l) do l[k] = nil end; G.Changed() end

-------------------------------------------------------------------- stats
-- key = the item stat's name (RewardPick), id = the character's base stat (UnitStat)
G.STATS = { { "STRENGTH", "Strength", 1 }, { "AGILITY", "Agility", 2 }, { "STAMINA", "Stamina", 3 }, { "INTELLECT", "Intellect", 4 },
    { "SPIRIT", "Spirit", 5 }, { "ARMOR", "Armor", "armor" }, { "ATTACK_POWER", "Attack power" }, { "SPELL_POWER", "Spell power" },
    { "HEALING", "Healing" }, { "CRIT_RATING", "Critical strike" }, { "HIT_RATING", "Hit" }, { "HASTE_RATING", "Haste" },
    { "DEFENSE_SKILL_RATING", "Defense" }, { "DODGE_RATING", "Dodge" }, { "PARRY_RATING", "Parry" }, { "BLOCK_RATING", "Block" },
    { "MASTERY_RATING", "Mastery" }, { "VERSATILITY", "Versatility" }, { "MANA_REGENERATION", "Mana regeneration" } }

local function Total(stat)   -- the character's whole value, where the game tells it
    if stat[3] == "armor" then local _, eff = Call(UnitArmor, "player"); return Num(eff) end
    if stat[3] then local a, b = Call(UnitStat, "player", stat[3]); return Num(b) or Num(a) end
end
-- { [key] = { label, now, bis, off = % from BiS } }, in the order of G.STATS as an array too.
-- A slot without a BiS entry counts as what you wear there: only your listed items make a gap.
-- With the character's whole value known, both numbers hold everything else (level, race, buffs) too.
function G.Compare()
    local worn, list = G.Read("player"), G.List()
    local now, bis, any = {}, {}, false
    local two = list[16] and EquipLoc(list[16]) == "INVTYPE_2HWEAPON"
    for _, s in ipairs(G.SLOTS) do
        local slot = s[1]
        local mine = worn[slot] and Stats(worn[slot].link) or {}
        for k, v in pairs(mine) do now[k] = (now[k] or 0) + v end
        local best = mine
        if list[slot] then best, any = Stats("item:" .. list[slot]), true
        elseif slot == 17 and two then best = {} end
        for k, v in pairs(best) do bis[k] = (bis[k] or 0) + v end
    end
    local out = {}
    for _, st in ipairs(G.STATS) do
        local n, b = now[st[1]] or 0, bis[st[1]] or 0
        if n > 0 or b > 0 then
            local total = Total(st)
            local rest = total and total - n or 0
            local e = { key = st[1], label = st[2], now = n + rest, bis = b + rest }
            e.off = e.bis > 0 and math.max(0, math.floor((1 - e.now / e.bis) * 100 + 0.5)) or 0
            out[#out + 1] = e
            out[st[1]] = e
        end
    end
    return out, any
end
-- How far the whole set is, by the stats that count for your build: 0-100 %, or nil without a list.
function G.Percent()
    local R = S.RewardPick
    local list = G.List()
    if not R or not R.Score or next(list) == nil then return nil end
    local _, build = G.Role()
    if type(build) ~= "table" then return nil end
    local worn = G.Read("player")
    local now, bis = 0, 0
    for _, s in ipairs(G.SLOTS) do
        if list[s[1]] then
            local b = R.Score(Stats("item:" .. list[s[1]]), build)
            now = now + math.min(b, worn[s[1]] and R.Score(Stats(worn[s[1]].link), build) or 0)
            bis = bis + b
        end
    end
    if bis <= 0 then return nil end
    return math.floor(now / bis * 100 + 0.5)
end

-------------------------------------------------------------------- resistances
-- { place, level of its highest enemies, schools } (UnitResistance: 2 fire, 3 nature, 4 frost, 5 shadow, 6 arcane)
local SCHOOL = { [2] = "Fire", [3] = "Nature", [4] = "Frost", [5] = "Shadow", [6] = "Arcane" }
G.PLACES = { { "Wailing Caverns", 22, 3 }, { "Shadowfang Keep", 26, 5 }, { "Blackfathom Deeps", 28, 4, 5 }, { "Gnomeregan", 34, 3 },
    { "Scarlet Monastery", 42, 2, 5 }, { "Razorfen Downs", 41, 4, 5 }, { "Zul'Farrak", 48, 3, 5 }, { "Maraudon", 51, 3 },
    { "Sunken Temple", 55, 3, 5 }, { "Blackrock Depths", 59, 2 }, { "Blackrock Spire", 62, 2 }, { "Stratholme", 62, 2, 5 },
    { "Scholomance", 62, 4, 5 }, { "Dire Maul", 62, 3, 5 }, { "Zul'Gurub", 63, 3, 5 }, { "Ruins of Ahn'Qiraj", 63, 3 },
    { "Onyxia's Lair", 63, 2 }, { "Molten Core", 63, 2 }, { "Blackwing Lair", 63, 2, 5 }, { "Temple of Ahn'Qiraj", 63, 3, 5 }, { "Naxxramas", 63, 4, 5 } }

function G.Resist(school) local _, total = Call(UnitResistance, "player", school); return Num(total) end
function G.Reduction(resist, level) return math.min(75, math.max(0, resist) / (math.max(20, level) * 5) * 75) end
-- { { place, { { school, resist, less = % } } } } for the places near your level (from 12 under to any above within 6)
function G.Places()
    local lvl = Num(Call(UnitLevel, "player")) or 60
    local out = {}
    for _, p in ipairs(G.PLACES) do
        if p[2] >= lvl - 12 and p[2] <= lvl + 6 then
            local row = { place = p[1] }
            for i = 3, #p do
                local r = G.Resist(p[i])
                if r then row[#row + 1] = { school = SCHOOL[p[i]], resist = r, less = math.floor(G.Reduction(r, p[2]) + 0.5) } end
            end
            if #row > 0 then out[#out + 1] = row end
        end
    end
    return out
end

-------------------------------------------------------------------- tooltips
local LEVEL = type(ITEM_LEVEL) == "string" and ITEM_LEVEL:match("^[^%%]+") or "Item Level "
local function Says(tip, what)   -- whether the tooltip already has a line that starts so
    local n = tip.GetName and Call(tip.GetName, tip)
    if not n or not tip.NumLines then return false end
    for i = 1, tonumber(Call(tip.NumLines, tip)) or 0 do
        local fs = _G[n .. "TextLeft" .. i]
        local t = fs and fs.GetText and Call(fs.GetText, fs)
        if t and not IsSecret(t) and t:sub(1, #what) == what then return true end
    end
    return false
end
function G.OnItemTip(tip)
    if not tip or not tip.GetItem then return end
    local _, link = tip:GetItem()
    if not link or IsSecret(link) then return end
    local slots = LOC[EquipLoc(link) or ""]
    if not slots then return end
    local added
    if On("gear.tips") and not Says(tip, LEVEL) and not Says(tip, "Item level") then
        local lvl = G.ItemLevel(link)
        if lvl then tip:AddLine("Item level " .. lvl, 1, 0.82, 0); added = lvl end
    end
    local id, list = tonumber(link:match("item:(%d+)")), G.List()
    for _, s in ipairs(slots) do
        if id and list[s] == id and not Says(tip, "On your BiS list") then tip:AddLine("On your BiS list", 0.3, 1, 0.5); added = added or true; break end
    end
    if added and tip.Show then tip:Show() end
    return added
end
if TooltipDataProcessor and TooltipDataProcessor.AddTooltipPostCall and Enum and Enum.TooltipDataType then
    TooltipDataProcessor.AddTooltipPostCall(Enum.TooltipDataType.Item, function(tip) pcall(G.OnItemTip, tip) end)
elseif GameTooltip and GameTooltip.HookScript then
    GameTooltip:HookScript("OnTooltipSetItem", function(tip) pcall(G.OnItemTip, tip) end)
end

-- The two lines of one stat, or nil when neither your gear nor your list has it.
function G.StatLines(key)
    local all, any = G.Compare()
    local e = all[key]
    if not e then return nil end
    local a = ("Current %s: %d"):format(e.label, e.now)
    if not any then return a, ("BiS %s: no list yet (/formalize gearscore)"):format(e.label) end
    return a, ("BiS %s: %d (%d%% from BiS)"):format(e.label, e.bis, e.off)
end
-- the game's own (translated) names of the stats, as the character sheet's tooltips begin with them
local function StatKey(text)
    if type(text) ~= "string" or IsSecret(text) then return nil end
    text = text:gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", "")
    local best, long
    local function try(word, key)
        if type(word) == "string" and word ~= "" and text:sub(1, #word) == word and (not long or #word > long) then best, long = key, #word end
    end
    for i = 1, 5 do try(_G["SPELL_STAT" .. i .. "_NAME"], G.STATS[i][1]) end
    for k, g in pairs({ ARMOR = "ARMOR", ATTACK_POWER = "ATTACK_POWER_TOOLTIP", CRIT_RATING = "STAT_CRITICAL_STRIKE", HASTE_RATING = "STAT_HASTE",
        MASTERY_RATING = "STAT_MASTERY", VERSATILITY = "STAT_VERSATILITY", DODGE_RATING = "STAT_DODGE", PARRY_RATING = "STAT_PARRY",
        BLOCK_RATING = "STAT_BLOCK", SPELL_POWER = "STAT_SPELLPOWER", DEFENSE_SKILL_RATING = "DEFENSE" }) do try(_G[g], k) end
    for _, st in ipairs(G.STATS) do try(st[2], st[1]) end
    return best
end
G.StatKey = StatKey
function G.OnStatTip(frame)
    if not On("gear.stats") or not frame or not GameTooltip or not GameTooltip:IsShown() then return end
    local key = StatKey(frame.tooltip)
    if not key then return end
    local a, b = G.StatLines(key)
    if not a then return end
    GameTooltip:AddLine(" ")
    GameTooltip:AddLine(a, 1, 1, 1)
    GameTooltip:AddLine(b, 0.3, 1, 0.5)
    GameTooltip:Show()
    return a, b
end
if hooksecurefunc and type(PaperDollStatTooltip) == "function" then
    pcall(hooksecurefunc, "PaperDollStatTooltip", function(f) pcall(G.OnStatTip, f) end)
end

-------------------------------------------------------------------- the character sheet and inspect
local marks = {}
local function Mark(button)
    if marks[button] then return marks[button] end
    local t = button:CreateFontString(nil, "OVERLAY", "NumberFontNormalSmall")
    t:SetPoint("TOPLEFT", button, "TOPLEFT", 2, -2)
    marks[button] = t
    return t
end
local foot = {}
function G.ModelSide()
    local c = _G.CharacterFrame
    local host = type(c) == "table" and rawget(c, "LeftPaneHost") or nil
    for _, o in ipairs({ host or false, _G.CharacterModelScene or false, _G.CharacterModelFrame or false }) do
        if type(o) == "table" and o.GetTop then return o end
    end
    return PaperDollFrame
end
G.foot = foot
function G.Paint(prefix, unit, parent, y)
    if not parent then return end
    local on = On("gear.sheet")
    local worn, avg, score, loading = G.Read(unit)
    for _, s in ipairs(G.SLOTS) do
        local b = _G[prefix .. s[2] .. "Slot"]
        if b and b.CreateFontString then
            local w = on and worn[s[1]]
            if w then
                local t = Mark(b)
                t:SetText(tostring(w.level)); t:Show()
            elseif marks[b] then
                marks[b]:Hide()
            end
        end
    end
    local line = foot[prefix]
    if not line then
        line = parent:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        foot[prefix] = line
    end
    -- over the character itself: opening or closing the stats beside it moves nothing
    local host = prefix == "Character" and G.ModelSide() or parent
    local top, at = host.GetTop and host:GetTop(), parent.GetTop and parent:GetTop()
    local dy = 0
    if type(top) == "number" and type(at) == "number" and not (issecretvalue and (issecretvalue(top) or issecretvalue(at))) then dy = at - top end
    line:ClearAllPoints()
    line:SetPoint("TOP", host, "TOP", 0, y + dy)
    if on and score > 0 then
        local text = ("Item level %.1f   Gear score %d"):format(avg, score)
        local pct = unit == "player" and G.Percent()
        if pct then text = text .. ("   BiS %d%%"):format(pct) end
        line:SetText(text); line:Show()
    else
        line:Hide()
    end
    return avg, score, loading
end
function G.PaintAll()
    if PaperDollFrame and PaperDollFrame.IsVisible and PaperDollFrame:IsVisible() then G.Paint("Character", "player", PaperDollFrame, -38) end
    if InspectFrame and InspectFrame:IsShown() then G.Paint("Inspect", InspectFrame.unit or "target", InspectFrame, -66) end
end

-------------------------------------------------------------------- the window
local W, H, ROW = 700, 636, 18
local LEFT, RIGHT = 24, 372   -- (inside the left and right sections)
local function Hex(off) return off <= 0 and "|cff40ff80" or (off <= 25 and "|cffffd200" or "|cffff7060") end
function G.Draw()
    local f = G.window
    if not f then return end
    local worn, avg, score = G.Read("player")
    local list, pct = G.List(), G.Percent()
    f.head:SetText(("Item level %.1f     Gear score %d     %s"):format(avg, score, pct and ("BiS " .. pct .. "%") or "No BiS list yet: paste one below"))
    for i, s in ipairs(G.SLOTS) do
        local w, id = worn[s[1]], list[s[1]]
        local have = w and id and tonumber(w.link:match("item:(%d+)")) == id
        local r = f.slots[i]
        r.a:SetText(("%s  %s"):format(s[3], w and w.level or "-"))
        r.b:SetText(id and ((have and "|cff40ff80" or "|cffffd200") .. (Name(id) or ("item " .. id)) .. "|r") or "|cff808890-|r")
    end
    local all, any = G.Compare()
    for i, r in ipairs(f.stats) do
        local e = all[i]
        r.a:SetText(e and e.label or "")
        r.b:SetText(e and (any and ("%d / %d  %s%d%% from BiS|r"):format(e.now, e.bis, Hex(e.off), e.off) or tostring(math.floor(e.now + 0.5))) or "")
    end
    local places = G.Places()
    -- the last (highest) ones when they don't all fit
    local first = math.max(0, #places - #f.places)
    for i, r in ipairs(f.places) do
        local p = places[first + i]
        local t = {}
        for _, x in ipairs(p or {}) do t[#t + 1] = ("%s %d: -%d%%"):format(x.school, x.resist, x.less) end
        r.a:SetText(p and p.place or (i == 1 and "Nothing near your level" or ""))
        r.b:SetText(table.concat(t, "   "))
    end
end
function G.Changed()
    if G.window and G.window:IsShown() then G.Draw() end
    pcall(G.PaintAll)
end

function G.Open()
    if not G.window then
        local UI = S.Designs and S.Designs.UI
        if not UI then return end
        local f = UI.Window("FormalizeGearScore", W, H, "Gear Score")
        -- a section: its own panel with a heading; nothing of one reaches into another
        local function Section(text, x, y, w, h)
            local bg = f:CreateTexture(nil, "BORDER")
            bg:SetColorTexture(1, 1, 1, 0.05)
            bg:SetPoint("TOPLEFT", f, "TOPLEFT", x, y)
            bg:SetSize(w, h)
            if text then
                local t = UI.Text(f, 13, "accent")
                t:SetPoint("TOPLEFT", f, "TOPLEFT", x + 12, y - 8)
                t:SetText(text)
            end
        end
        local function Rows(n, x, y, width, split)
            local out = {}
            for i = 1, n do
                local r = CreateFrame("Frame", nil, f)
                r:SetSize(width, ROW)
                r:SetPoint("TOPLEFT", f, "TOPLEFT", x, y - (i - 1) * ROW)
                r.a, r.b = UI.Text(r, 11), UI.Text(r, 11)
                r.a:SetPoint("LEFT", r, "LEFT", 0, 0); r.a:SetWidth(split - 6); r.a:SetJustifyH("LEFT")
                r.b:SetPoint("LEFT", r, "LEFT", split, 0); r.b:SetWidth(width - split); r.b:SetJustifyH("LEFT")
                if r.a.SetWordWrap then r.a:SetWordWrap(false); r.b:SetWordWrap(false) end
                out[i] = r
            end
            return out
        end
        f.head = UI.Text(f, 14)
        f.head:SetPoint("TOPLEFT", f, "TOPLEFT", LEFT, -51)
        Section(nil, 12, -42, W - 24, 32)
        Section("Worn item level, and your BiS", 12, -82, 340, 396)
        f.slots = Rows(#G.SLOTS, LEFT, -110, 316, 106)
        Section("Stats: current / BiS", 360, -82, 328, 252)
        f.stats = Rows(12, RIGHT, -110, 304, 116)
        Section("Resistances: damage from casters there", 360, -342, 328, 136)
        f.places = Rows(5, RIGHT, -370, 304, 116)
        Section("Paste a BiS list (item links or numbers)", 12, -486, W - 24, 138)
        local box = CreateFrame("Frame", nil, f)
        box:SetSize(W - 2 * LEFT, 66)
        box:SetPoint("TOPLEFT", f, "TOPLEFT", LEFT, -512)
        local bg = box:CreateTexture(nil, "BACKGROUND")
        bg:SetAllPoints(box); bg:SetColorTexture(0, 0, 0, 0.45)
        local sf = CreateFrame("ScrollFrame", nil, box)
        sf:SetPoint("TOPLEFT", box, "TOPLEFT", 6, -4)
        sf:SetPoint("BOTTOMRIGHT", box, "BOTTOMRIGHT", -6, 4)
        local eb = CreateFrame("EditBox", nil, sf)
        eb:SetMultiLine(true); eb:SetAutoFocus(false); eb:SetWidth(W - 2 * LEFT - 12)
        if eb.SetFontObject then eb:SetFontObject("ChatFontSmall") end
        eb:SetScript("OnEscapePressed", function(self) self:ClearFocus() end)
        sf:SetScrollChild(eb)
        box:EnableMouse(true)
        box:SetScript("OnMouseDown", function() eb:SetFocus() end)
        f.box = eb
        f.note = UI.Text(f, 11)
        f.note:SetPoint("BOTTOMLEFT", f, "BOTTOMLEFT", LEFT, 24)
        f.note:SetWidth(400); f.note:SetJustifyH("LEFT")
        f.use = UI.Button(f, "Use this list", 110, 24, function()
            local good, bad = G.Import(eb:GetText() or "")
            f.note:SetText(good > 0 and ("%d items on your list%s."):format(good, bad > 0 and (", " .. bad .. " can't be worn or aren't known") or "")
                or "No item links or numbers found: your list stays as it was.")
            if good > 0 then eb:SetText("") end
            eb:ClearFocus()
        end)
        f.use:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -LEFT, 18)
        f.clear = UI.Button(f, "Clear list", 100, 24, function()
            local function yes() G.Clear(); f.note:SetText("Your BiS list is empty.") end
            if S.Ask then S.Ask("Clear your BiS list?", yes, nil, { "Clear", "Keep" }) else yes() end
        end)
        f.clear:SetPoint("RIGHT", f.use, "LEFT", -6, 0)
        if f.Skin then pcall(f.Skin, f, S.Style and S.Style.Active and S.Style.Active() or nil) end
        for _, b in ipairs({ f.use, f.clear }) do if b.Skin then pcall(b.Skin, b, S.Style and S.Style.Active and S.Style.Active() or nil) end end
        G.window = f
    end
    G.Draw()
    G.window:Show()
    return G.window
end

-------------------------------------------------------------------- events
local soon
local function Soon()   -- (item data and stats arrive in bursts: one redraw for all of them)
    if soon then return end
    if C_Timer and C_Timer.After then soon = true; C_Timer.After(0.2, function() soon = nil; pcall(G.Changed) end) else pcall(G.Changed) end
end
local hooked = {}
local function Hook()
    for _, f in ipairs({ PaperDollFrame or false, InspectFrame or false }) do
        if f and f.HookScript and not hooked[f] then hooked[f] = true; f:HookScript("OnShow", Soon) end
    end
end
local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "PLAYER_EQUIPMENT_CHANGED", "INSPECT_READY", "GET_ITEM_INFO_RECEIVED", "ADDON_LOADED",
    "UNIT_RESISTANCES", "PLAYER_LEVEL_UP" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e, a)
    pcall(Hook)
    if e == "UNIT_RESISTANCES" and a ~= "player" then return end
    if e ~= "ADDON_LOADED" and ((G.window and G.window:IsShown()) or (PaperDollFrame and PaperDollFrame.IsVisible and PaperDollFrame:IsVisible())
        or (InspectFrame and InspectFrame:IsShown())) then Soon() end
end)
if C and C.OnChange then C.OnChange("gear.sheet", function() pcall(G.PaintAll) end) end

if S.AddCommand then
    S.AddCommand({ "gearscore", "gs" }, "gear score, stats against your BiS list, resistances; /formalize gearscore bis <item link>", function(rest)
        local cmd, arg = (rest or ""):match("^(%S*)%s*(.-)$")
        if cmd:lower() == "bis" then
            local id = G.Parse(arg)[1]
            local slot = id and G.Put(id)
            if slot then S.Print("Added to your BiS list."); G.Changed() else S.Print("Give an item you can wear: /formalize gearscore bis <item link>") end
        else
            G.Open()
        end
    end)
end
