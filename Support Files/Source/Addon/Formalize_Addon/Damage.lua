-- Formalize: what hurts and what heals over time (the logic triggers "Damaging Poison", "Healing over time", ...
-- and the rows of a debuff list).
--
-- The game doesn't say whether an aura does damage, but the aura's own words do: "Inflicts 4 Nature damage
-- every 3 sec." Only those count as damage over time. A debuff that slows or weakens stays a plain bar.
--   disease, curse (Bane / Curse), poison, spell (Magic)   as the aura's type says
--   bleed                                                  no type, but it bleeds
--   other                                                  no type: nothing dispels it
-- In fights the game may keep an aura's data secret. Then what was read of that same aura before still counts;
-- one never seen openly counts as a plain debuff.
local S = Formalize
local D = {}
S.Damage = D

-- colours: Data/DamageTypes.h
D.RGB = { disease = { 0.761, 0.604, 0.227 }, curse = { 0.635, 0.294, 0.91 }, poison = { 0.369, 0.839, 0.18 },
    bleed = { 0.722, 0.059, 0.094 }, spell = { 0.427, 0.725, 0.745 }, other = { 1, 0.188, 0.188 } }
D.SHADE = 0.62   -- a debuff's bar: its type's colour, this bright
local BY_TYPE = { Disease = "disease", Curse = "curse", Bane = "curse", Poison = "poison", Magic = "spell" }

-- { damage, healing, "every" or "over", bleeding } in the game's languages, lower case
local WORDS = {
    enUS = { { "damage" }, { "heal", "health every" }, { "every", "each second", " over " }, { "bleed" } },
    deDE = { { "schaden" }, { "heil", "gesundheit" }, { "alle ", "jede", "%d sek", "im verlauf", "über" }, { "blut" } },
    frFR = { { "dégâts", "points de dégâts" }, { "soign", "rend " }, { "toutes les", "pendant", "chaque", " en " }, { "saign" } },
    esES = { { "daño" }, { "sana", "salud" }, { "cada", "durante" }, { "sangr", "hemorrag" } },
    ptBR = { { "dano" }, { "cura", "vida" }, { "a cada", "durante", "ao longo" }, { "sangr" } },
    itIT = { { "danni" }, { "cura", "salute", "rigenera" }, { "ogni", "in %d" }, { "sanguin" } },
    ruRU = { { "урон" }, { "здоров", "исцел" }, { "каждые", "раз в", "в течение" }, { "кровот" } },
    koKR = { { "피해" }, { "치유", "생명력" }, { "마다", "동안", "매초" }, { "출혈" } },
    zhCN = { { "伤害" }, { "治疗", "生命值" }, { "每", "在%d" }, { "流血" } },
    zhTW = { { "傷害" }, { "治療", "生命力" }, { "每", "在%d" }, { "流血" } },
}
WORDS.enGB, WORDS.esMX = WORDS.enUS, WORDS.esES
-- bleeds whose words don't say so (Rend, Garrote, Rupture, Rip, Rake, Pounce Bleed, Deep Wounds)
local BLEEDS = { 772, 703, 1943, 1079, 1822, 9007, 12162, 12721 }

local function Plain(v)
    if (issecretvalue and issecretvalue(v)) or v == nil then return nil end
    return v
end
local function Has(text, list)
    for _, w in ipairs(list) do if text:find(w) then return true end end
    return false
end
-- What an aura's words say: "damage", "heal" or false, and whether it bleeds.
function D.Read(text, helpful)
    text = tostring(text or ""):gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", ""):lower()
    if text == "" then return nil end
    local mine = WORDS[GetLocale and GetLocale() or "enUS"] or WORDS.enUS
    for _, w in ipairs(mine == WORDS.enUS and { mine } or { mine, WORDS.enUS }) do
        if Has(text, w[3]) then
            if helpful and Has(text, w[2]) then return "heal", false end
            if not helpful and Has(text, w[1]) then return "damage", Has(text, w[4]) end
        end
        if not helpful and Has(text, w[4]) then return "damage", true end   -- "Bleeding."
    end
    return false, false
end

local known = {}    -- spell -> { what, bleeds }
local seen = {}     -- the aura's own ID in the game -> its type (for when it turns secret)
local function Words(unit, d, helpful)
    local id = Plain(d.auraInstanceID)
    local tip = C_TooltipInfo and (helpful and C_TooltipInfo.GetUnitBuffByAuraInstanceID or not helpful and C_TooltipInfo.GetUnitDebuffByAuraInstanceID)
    if id and tip then
        local ok, data = pcall(tip, unit, id)
        local line = ok and type(data) == "table" and type(data.lines) == "table" and data.lines[2]
        local text = line and Plain(line.leftText)
        if type(text) == "string" and text ~= "" then return text end
    end
    local spell = Plain(d.spellId)
    local describe = C_Spell and C_Spell.GetSpellDescription or GetSpellDescription
    if spell and describe then
        local ok, text = pcall(describe, spell)
        text = ok and Plain(text) or nil
        if type(text) == "string" then return text end
    end
end
local function Bleeds(name)
    local info = S.Api("GetSpellInfo")
    if not name or not info then return false end
    for _, id in ipairs(BLEEDS) do
        local ok, n = pcall(info, id)
        if ok and n and n == name then return true end
    end
    return false
end

-- The kind of one aura (the game's aura data): a type of D.RGB for damage over time, "hot" for healing
-- over time, nil for everything else.
function D.Kind(unit, d, helpful)
    if type(d) ~= "table" then return nil end
    local id = Plain(d.auraInstanceID)
    local name, spell = Plain(d.name), Plain(d.spellId)
    if not name and not spell then return id and seen[id] or nil end
    local k = known[spell or name]
    if not k then
        local what, bleeds = D.Read(Words(unit, d, helpful), helpful)
        k = { what, bleeds }
        if what ~= nil then known[spell or name] = k end   -- (nil: its words aren't loaded yet)
    end
    local kind
    if k[1] == "heal" and helpful then kind = "hot"
    elseif k[1] == "damage" and not helpful then
        kind = BY_TYPE[tostring(Plain(d.dispelName) or "")] or ((k[2] or Bleeds(name)) and "bleed") or "other"
    end
    if id then seen[id] = kind end
    return kind
end

-- What a unit has now: { hot = true, poison = true, ... }. Read once after each UNIT_AURA.
local has = {}
function D.Forget(unit) if unit then has[unit] = nil else has = {} end end
function D.On(unit)
    local now = has[unit]
    if now then return now end
    now = {}
    has[unit] = now
    if not (C_UnitAuras and C_UnitAuras.GetAuraDataByIndex) then return now end
    for _, filter in ipairs({ "HARMFUL", "HELPFUL" }) do
        for i = 1, 40 do
            local ok, d = pcall(C_UnitAuras.GetAuraDataByIndex, unit, i, filter)
            if not ok or type(d) ~= "table" then break end
            local k = D.Kind(unit, d, filter == "HELPFUL")
            if k then now[k] = true end
        end
    end
    return now
end

-- What gives resource back for as long as it lasts: drinks, Innervate, Evocation, Mana Tide, Bloodrage. The game's
-- own names of these spells, so it holds in every language. (A potion is a gain at once: Logic.lua, Anim.lua.)
local RESTORES = { 430, 431, 432, 1133, 1135, 1137, 22734, 29166, 12051, 16191, 16190, 29131, 2687 }
local restores
function D.Restores(unit)
    if not (C_UnitAuras and C_UnitAuras.GetAuraDataByIndex) then return false end
    if not restores then
        restores = {}
        for _, id in ipairs(RESTORES) do
            restores[id] = true
            local ok, n = pcall(S.Api("GetSpellInfo") or function() end, id)
            if ok and type(n) == "string" then restores[n] = true end
        end
    end
    for i = 1, 40 do
        local ok, d = pcall(C_UnitAuras.GetAuraDataByIndex, unit, i, "HELPFUL")
        if not ok and C_UnitAuras.GetUnitAuraBySpellID then   -- (a dungeon or raid fight: the list is closed, single ones still answer)
            for _, id in ipairs(RESTORES) do
                local okS, one = pcall(C_UnitAuras.GetUnitAuraBySpellID, unit, id)
                if okS and type(one) == "table" then return true end
            end
            return false
        end
        if not ok or type(d) ~= "table" then return false end
        local name, id = Plain(d.name), Plain(d.spellId)
        if (id and restores[id]) or (name and restores[name]) then return true end
    end
    return false
end

-- A debuff's colours on its bar: its kind of damage, else its type, else "none".
function D.Look(kind, dtype) return kind or BY_TYPE[tostring(Plain(dtype) or "")] or "none" end

-- Spell texts load after the first look: look again then.
local ev = CreateFrame("Frame")
pcall(ev.RegisterEvent, ev, "SPELL_TEXT_UPDATE")
ev:SetScript("OnEvent", function() D.Forget() end)
