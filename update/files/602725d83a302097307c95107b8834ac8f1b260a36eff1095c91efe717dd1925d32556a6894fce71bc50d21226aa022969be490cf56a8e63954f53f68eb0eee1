-- Formalize: the best quest reward highlighted (checklist 4.9). Native: works without any design.
-- When a quest offers a choice of rewards:
--   * each choice is scored with your class's and talent build's stat weights (a strength item is
--     worth nothing to a mage), against what you wear in that slot (the weaker ring or trinket);
--   * armour below your class's best type and weapons your build doesn't use (one-handers for a
--     two-handed build, and the other way round) count for little;
--   * hunters (on clients with ammo): with only an ammo pouch (no quiver) guns are preferred over
--     bows and crossbows, and the other way round; a bow that is a big upgrade anyway says what's
--     needed: "This is a significant upgrade, but you'll need a quiver and arrows for it to work.";
--   * without a clear upgrade the reward with the highest vendor value is highlighted instead.
-- The highlight is Formalize's own frame laid over the game's reward button (nothing is written
-- into the game's frames), plus a chat line naming it.
--   quests.bestreward (bool, def true)
local S = Formalize
local R = {}
S.RewardPick = R
local C = S.Config

if C then
    C.Define("quests.bestreward", { kind = "bool", default = true, label = "Highlight the best quest reward", section = "general", combat = true })
end

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f, g, h, i, j, k, l, m = pcall(fn, ...)
    if ok then return a, b, c, d, e, f, g, h, i, j, k, l, m end
end
local function ItemInfo(link) return Call((C_Item and C_Item.GetItemInfo) or GetItemInfo, link) end

-------------------------------------------------------------------- the build
-- role: "strdps", "strtank", "agidps", "agitank", "hunter", "caster", "healer"
-- classic talent tabs (and the modern spec order where the client gives no role) per class
local TABS = {
    WARRIOR = { "strdps", "strdps", "strtank" }, PALADIN = { "healer", "strtank", "strdps" },
    HUNTER = { "hunter", "hunter", "hunter" }, ROGUE = { "agidps", "agidps", "agidps" },
    PRIEST = { "healer", "healer", "caster" }, DEATHKNIGHT = { "strtank", "strdps", "strdps" },
    SHAMAN = { "caster", "agidps", "healer" }, MAGE = { "caster", "caster", "caster" },
    WARLOCK = { "caster", "caster", "caster" }, MONK = { "agitank", "healer", "agidps" },
    DRUID = { "caster", "agidps", "healer" }, DEMONHUNTER = { "agidps", "agitank" }, EVOKER = { "caster", "healer", "caster" },
}
-- builds that use a two-handed weapon (by class and talent tab / spec index)
local TWO_HAND = { WARRIOR = { [1] = true }, PALADIN = { [3] = true }, DEATHKNIGHT = { [1] = true, [3] = true }, DRUID = { [2] = true } }
-- the best armour each class wears (classID 4 subclass: 1 cloth, 2 leather, 3 mail, 4 plate) and
-- the level it starts at on clients where it comes later (classic: mail / plate at 40)
local ARMOR = { WARRIOR = { 4, 3 }, PALADIN = { 4, 3 }, DEATHKNIGHT = { 4 }, HUNTER = { 3, 2 }, SHAMAN = { 3, 2 }, EVOKER = { 3 },
    ROGUE = { 2 }, DRUID = { 2 }, MONK = { 2 }, DEMONHUNTER = { 2 }, PRIEST = { 1 }, MAGE = { 1 }, WARLOCK = { 1 } }

-- Classic rules: talent trees, mail and plate from level 40, arrows and bullets. WoW Forever has them too.
local function Classic() return S.Forever() or not (S.Api("GetSpecialization") and S.Api("GetSpecializationInfo")) end

function R.Build()
    local _, class = Call(UnitClass, "player")
    class = class or "WARRIOR"
    local tab, role = 1, nil
    local trees = S.TalentTrees()
    if trees then
        local best = -1
        for t, tree in ipairs(trees) do
            if tree.spent > best then best, tab = tree.spent, t end
        end
    elseif not Classic() then
        tab = Call(S.Api("GetSpecialization")) or 1
        local _, _, _, _, srole, primary = Call(S.Api("GetSpecializationInfo"), tab)
        if srole == "TANK" then role = primary == 2 and "agitank" or "strtank"
        elseif srole == "HEALER" then role = "healer"
        elseif primary == 4 then role = "caster"
        elseif primary == 2 then role = class == "HUNTER" and "hunter" or "agidps"
        elseif primary == 1 then role = "strdps" end
    elseif GetNumTalentTabs and GetTalentTabInfo then
        local best = -1
        for t = 1, (Call(GetNumTalentTabs) or 3) do
            local a, b, c, d, e = Call(GetTalentTabInfo, t)
            local spent = tonumber(type(c) == "number" and c or (type(e) == "number" and e) or (type(d) == "number" and d)) or 0
            if spent > best then best, tab = spent, t end
        end
    end
    role = role or (TABS[class] and TABS[class][tab]) or "strdps"
    return { class = class, tab = tab, role = role, twoHand = TWO_HAND[class] and TWO_HAND[class][tab] or false }
end

-------------------------------------------------------------------- stat weights
local W = {
    strdps = { STRENGTH = 1, ATTACK_POWER = 0.5, CRIT_RATING = 0.6, HIT_RATING = 0.6, HASTE_RATING = 0.5, MASTERY_RATING = 0.5,
               VERSATILITY = 0.5, STAMINA = 0.3, AGILITY = 0.3, DPS = 3 },
    strtank = { STRENGTH = 0.6, STAMINA = 1, ARMOR = 0.05, DEFENSE_SKILL_RATING = 0.8, DODGE_RATING = 0.6, PARRY_RATING = 0.6,
                BLOCK_RATING = 0.4, HASTE_RATING = 0.4, MASTERY_RATING = 0.4, VERSATILITY = 0.6, CRIT_RATING = 0.3, AGILITY = 0.3, DPS = 1.5 },
    agidps = { AGILITY = 1, ATTACK_POWER = 0.5, CRIT_RATING = 0.6, HIT_RATING = 0.6, HASTE_RATING = 0.5, MASTERY_RATING = 0.5,
               VERSATILITY = 0.5, STAMINA = 0.3, STRENGTH = 0.15, DPS = 3 },
    agitank = { AGILITY = 0.8, STAMINA = 1, ARMOR = 0.05, DODGE_RATING = 0.6, HASTE_RATING = 0.4, MASTERY_RATING = 0.4,
                VERSATILITY = 0.6, CRIT_RATING = 0.3, DPS = 1.5 },
    hunter = { AGILITY = 1, ATTACK_POWER = 0.5, RANGED_ATTACK_POWER = 0.5, CRIT_RATING = 0.6, HIT_RATING = 0.6, HASTE_RATING = 0.5,
               MASTERY_RATING = 0.5, VERSATILITY = 0.5, STAMINA = 0.3, INTELLECT = 0.1, DPS = 3 },
    caster = { INTELLECT = 1, SPELL_POWER = 0.8, CRIT_RATING = 0.5, HIT_RATING = 0.6, HASTE_RATING = 0.6, MASTERY_RATING = 0.5,
               VERSATILITY = 0.5, SPIRIT = 0.3, STAMINA = 0.3 },
    healer = { INTELLECT = 1, SPELL_POWER = 0.8, HEALING = 0.7, SPIRIT = 0.6, MANA_REGENERATION = 0.8, CRIT_RATING = 0.5,
               HASTE_RATING = 0.6, MASTERY_RATING = 0.5, VERSATILITY = 0.5, STAMINA = 0.3 },
}
R.WEIGHTS = W

-- "ITEM_MOD_STRENGTH_SHORT" -> "STRENGTH"; "RESISTANCE0_NAME" -> "ARMOR"; DPS
local function StatName(k)
    if k == "RESISTANCE0_NAME" then return "ARMOR" end
    if k == "ITEM_MOD_DAMAGE_PER_SECOND_SHORT" then return "DPS" end
    local s = k:match("^ITEM_MOD_(.-)_SHORT$") or k:match("^ITEM_MOD_(.+)$") or k
    s = s:gsub("^POWER_REGEN0", "MANA_REGENERATION"):gsub("^SPELL_HEALING_DONE", "HEALING"):gsub("^CR_", "")
    if s == "SPELL_DAMAGE_DONE" or s == "SPELL_POWER" then return "SPELL_POWER" end
    if s == "VERSATILITY" or s == "CR_VERSATILITY_DAMAGE_DONE" then return "VERSATILITY" end
    return s
end

function R.Stats(link)
    local fn = (C_Item and C_Item.GetItemStats) or GetItemStats
    local raw = Call(fn, link)
    local out = {}
    for k, v in pairs(type(raw) == "table" and raw or {}) do
        local n = tonumber(v)
        if n then out[StatName(k)] = (out[StatName(k)] or 0) + n end
    end
    return out
end

-- The item's worth to this build (before slot and type rules).
function R.Score(stats, build)
    local w = W[build.role] or W.strdps
    local sum = 0
    for k, v in pairs(stats) do sum = sum + (w[k] or 0) * v end
    return sum
end

-------------------------------------------------------------------- slots and kinds
local SLOTS = { INVTYPE_HEAD = { 1 }, INVTYPE_NECK = { 2 }, INVTYPE_SHOULDER = { 3 }, INVTYPE_BODY = { 4 }, INVTYPE_CHEST = { 5 },
    INVTYPE_ROBE = { 5 }, INVTYPE_WAIST = { 6 }, INVTYPE_LEGS = { 7 }, INVTYPE_FEET = { 8 }, INVTYPE_WRIST = { 9 }, INVTYPE_HAND = { 10 },
    INVTYPE_FINGER = { 11, 12 }, INVTYPE_TRINKET = { 13, 14 }, INVTYPE_CLOAK = { 15 }, INVTYPE_WEAPON = { 16, 17 }, INVTYPE_SHIELD = { 17 },
    INVTYPE_2HWEAPON = { 16 }, INVTYPE_WEAPONMAINHAND = { 16 }, INVTYPE_WEAPONOFFHAND = { 17 }, INVTYPE_HOLDABLE = { 17 },
    INVTYPE_RANGED = { 18 }, INVTYPE_RANGEDRIGHT = { 18 }, INVTYPE_THROWN = { 18 }, INVTYPE_RELIC = { 18 } }

local function SlotLink(slot)
    if slot == 18 and not Call(GetInventoryItemLink, "player", 18) then slot = 16 end   -- (modern clients: ranged in the main hand)
    return Call(GetInventoryItemLink, "player", slot)
end

-- What you wear there now: the weaker of two (rings, trinkets, one-handers) is the one to replace.
function R.Current(equipLoc, build)
    local worst
    for _, slot in ipairs(SLOTS[equipLoc] or {}) do
        local link = SlotLink(slot)
        local sc = link and R.Score(R.Stats(link), build) or 0
        if not worst or sc < worst then worst = sc end
    end
    return worst or 0
end

-- Hunters on clients with ammo: what the equipped bags hold (quiver: arrows; ammo pouch: bullets)
function R.AmmoBags()
    local quiver, pouch = false, false
    for slot = 20, 23 do
        local link = Call(GetInventoryItemLink, "player", slot)
        if link then
            local _, _, _, _, _, _, sub, _, _, _, _, classID, subID = ItemInfo(link)
            if classID == 11 then
                if subID == 2 then quiver = true elseif subID == 3 then pouch = true end
            elseif type(sub) == "string" then
                if sub:find("Quiver") then quiver = true elseif sub:find("Ammo") then pouch = true end
            end
        end
    end
    return quiver, pouch
end

-- One choice: { index, link, score (gain over what you wear), value, note }
function R.Judge(link, build)
    local _, _, _, _, _, _, _, _, equipLoc, _, price, classID, subID = ItemInfo(link)
    local value = tonumber(price) or 0
    if not equipLoc or equipLoc == "" or not SLOTS[equipLoc] then return { link = link, gain = nil, value = value } end
    local score = R.Score(R.Stats(link), build)
    local note
    if classID == 4 and subID and subID >= 1 and subID <= 4 and equipLoc ~= "INVTYPE_CLOAK" then
        local best = ARMOR[build.class] or { 1 }
        local lvl = tonumber(Call(UnitLevel, "player")) or 60
        local wears = best[1]
        if best[2] and lvl < 40 and Classic() then wears = best[2] end
        if subID < wears then score = score * 0.5 end
    end
    if classID == 2 then
        if build.twoHand and (equipLoc == "INVTYPE_WEAPON" or equipLoc == "INVTYPE_WEAPONMAINHAND" or equipLoc == "INVTYPE_WEAPONOFFHAND") then score = score * 0.3 end
        if not build.twoHand and equipLoc == "INVTYPE_2HWEAPON" and (build.role == "strdps" or build.role == "agidps") and build.class ~= "HUNTER" then score = score * 0.6 end
        -- hunters and ammo (bows / crossbows use arrows from a quiver; guns use bullets from a pouch)
        if build.class == "HUNTER" and (subID == 2 or subID == 18 or subID == 3) and Classic() then
            local quiver, pouch = R.AmmoBags()
            local needsQuiver = subID ~= 3
            if needsQuiver and pouch and not quiver then
                note = "This is a significant upgrade, but you'll need a quiver and arrows for it to work."
                score = score * 0.5
            elseif not needsQuiver and quiver and not pouch then
                note = "This is a significant upgrade, but you'll need an ammo pouch and bullets for it to work."
                score = score * 0.5
            end
        end
    end
    local gain = score - R.Current(equipLoc, build)
    return { link = link, gain = gain, value = value, note = note, raw = score }
end

-- The pick: the biggest clear gain (over 5 % of what you wear, at least 1 point), else the highest
-- vendor value. Returns index, why ("upgrade" / "value"), the judged list.
function R.Pick(links, build)
    build = build or R.Build()
    local list, best, bestGain = {}, nil, 0
    for i, link in ipairs(links) do
        local j = R.Judge(link, build)
        j.index = i
        list[i] = j
        if j.gain and j.gain > bestGain and j.gain >= math.max(1, (j.raw - j.gain) * 0.05) then best, bestGain = i, j.gain end
    end
    if best then
        -- a note is kept only when the item is a big upgrade anyway (the gain survived the penalty)
        return best, "upgrade", list
    end
    local v, vi = -1, nil
    for i, j in ipairs(list) do if j.value > v then v, vi = j.value, i end end
    for _, j in ipairs(list) do j.note = nil end
    return vi, "value", list
end

-------------------------------------------------------------------- showing it
local mark
local function Mark()
    if mark then return mark end
    mark = CreateFrame("Frame", nil, UIParent)
    mark:SetFrameStrata("DIALOG")
    local function edge(p1, p2, w, h)
        local t = mark:CreateTexture(nil, "OVERLAY")
        t:SetColorTexture(0.3, 1, 0.35, 0.95)
        t:SetPoint(p1, mark, p1); t:SetPoint(p2, mark, p2)
        if w then t:SetWidth(w) else t:SetHeight(h) end
    end
    edge("TOPLEFT", "BOTTOMLEFT", 2); edge("TOPRIGHT", "BOTTOMRIGHT", 2); edge("TOPLEFT", "TOPRIGHT", nil, 2); edge("BOTTOMLEFT", "BOTTOMRIGHT", nil, 2)
    mark.label = mark:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    mark.label:SetPoint("BOTTOMRIGHT", mark, "TOPRIGHT", 0, 1)
    mark:Hide()
    return mark
end

function R.RewardButton(i)
    if QuestInfo_GetRewardButton and QuestInfoFrame and QuestInfoFrame.rewardsFrame then
        local b = Call(QuestInfo_GetRewardButton, QuestInfoFrame.rewardsFrame, i)
        if b then return b end
    end
    return _G["QuestInfoRewardsFrameQuestInfoItem" .. i] or _G["QuestInfoItem" .. i] or _G["QuestRewardItem" .. i]
end

function R.OnComplete()
    if C and C.Get("quests.bestreward") == false then return end
    local n = tonumber(Call(GetNumQuestChoices)) or 0
    if n < 2 then return end
    local links = {}
    for i = 1, n do links[i] = Call(GetQuestItemLink, "choice", i) or "" end
    local pick, why, list = R.Pick(links)
    R.last = { pick = pick, why = why, list = list }
    if not pick then return end
    local m = Mark()
    local btn = R.RewardButton(pick)
    if btn then
        m:ClearAllPoints()
        m:SetPoint("TOPLEFT", btn, "TOPLEFT", -2, 2)
        m:SetPoint("BOTTOMRIGHT", btn, "BOTTOMRIGHT", 2, -2)
        m.label:SetText(why == "upgrade" and "Best for you" or "Best value")
        m:Show()
    end
    S.Print((why == "upgrade" and "Best reward for you: " or "No upgrade here; best vendor value: ") .. tostring(links[pick]))
    if list[pick] and list[pick].note then S.Print(list[pick].note) end
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "QUEST_COMPLETE", "QUEST_FINISHED", "QUEST_DETAIL" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, event)
    if event == "QUEST_COMPLETE" then
        -- next frame: the game fills its reward buttons first
        if S.After then S.After(0, function() pcall(R.OnComplete) end) else pcall(R.OnComplete) end
    elseif mark then
        mark:Hide()
    end
end)
