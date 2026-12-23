
-- Formalize: PROClaim2 built in, plus the PROClaim toast (checklist 4.17, U1 7.6 / 16.2).
-- Native: works without any design. Ported from PROClaim2 0.4.0 (0BSD, see LICENSE note below).
-- Highlights the abilities a proc makes worth pressing, on Formalize's own action buttons, the
-- game's action bars and the spellbook, plays a sound, and shows a toast (the proc's icon with
-- time left and charges) above the character. It only shows; it never casts.
-- When the standalone PROClaim2 (or PROClaim) addon is enabled, this copy stays off so nothing
-- shows twice. Settings: /formalize proclaim (or /proclaim), kept in FormalizeDB.proclaim.
--
-- PROClaim2 is distributed under the 0BSD license: "Permission to use, copy, modify, and/or
-- distribute this software for any purpose with or without fee is hereby granted."
local S = Formalize
do
    local function Enabled(name)
        local who = UnitName and UnitName("player")
        local f = (C_AddOns and C_AddOns.GetAddOnEnableState) or GetAddOnEnableState
        if type(f) ~= "function" then return false end
        local ok, state = pcall(f, name, who)
        if not ok then ok, state = pcall(f, who, name) end   -- (older clients: character first)
        return ok and tonumber(state) and state > 0 or false
    end
    if Enabled("PROClaim2") or Enabled("PROClaim") then
        S.PROClaim = { standalone = true }
        return
    end
end
-- PROClaim2 - WoW Forever proc overlays
-- Proc IDs and detection categories below are based on the WoW Forever ProcDoc
-- reference data (game build 1.60.1.70862). This is not a claim that every
-- talent/spec combination in the game has been independently enumerated.

local addonName = ...
local ADDON = {}
S.PROClaim = ADDON
ADDON.CustomMedia = S.PROClaimMedia

local ART_ROOT = "Interface\\AddOns\\Formalize_Addon\\Media\\PROClaim\\Art\\"
local SOUND_ROOT = "Interface\\AddOns\\Formalize_Addon\\Media\\PROClaim\\Sound\\"
local DEFAULT_SOUND = "Sound\\Interface\\RaidWarning.ogg"
local SCAN_INTERVAL = 0.15

local active, buttonOverlays = {}, {}
local overlayState, auraState, cdmState, actionState = {}, {}, {}, {}
local procBySpell, procByCDM, procByName = {}, {}, {}
local excludedProcIDs = {}
local procExpiry, expiredLatch, procCharges, chargeChangedAt = {}, {}, {}, {}
local cdmRefreshAt, cdmTimerSeen, cdmHooked, cdmSawAura = {}, {}, {}, {}
local lastScan, elapsedSinceRefresh = 0, 0
local playerClass
local issecret = _G.issecretvalue or function() return false end

-- Persistent configuration. Migrate settings from the previous addon name once.
-- The TOC declares both variables so the old data is available during this migration.
local function MergeMissing(target, source)
    if type(target) ~= "table" or type(source) ~= "table" then return end
    for key, value in pairs(source) do
        if target[key] == nil then
            target[key] = value
        elseif type(target[key]) == "table" and type(value) == "table" then
            MergeMissing(target[key], value)
        end
    end
end
-- Formalize: the settings live in FormalizeDB.proclaim, which exists from ADDON_LOADED on
-- (saved variables load after the files run), so InitDB runs again at login.
local DB = {}
local function InitDB()
if type(FormalizeDB) == "table" and DB ~= FormalizeDB.proclaim then
    FormalizeDB.proclaim = type(FormalizeDB.proclaim) == "table" and FormalizeDB.proclaim or {}
    MergeMissing(FormalizeDB.proclaim, DB)
    DB = FormalizeDB.proclaim
end
DB.testUntil = 0
local DEFAULTS = {
    x = 0, y = 0, nudge = 5, overlaySize = 100, opacity = 1,
    testUntil = 0,
    artChoice = "default", soundChoice = "default",
    minimapPos = 220, minimap = { hide = false, minimapPos = 220 },
}
for key, value in pairs(DEFAULTS) do
    if DB[key] == nil then
        if type(value) == "table" then
            DB[key] = {}
            for k, v in pairs(value) do DB[key][k] = v end
        else
            DB[key] = value
        end
    end
end
DB.minimap = DB.minimap or { hide = false, minimapPos = DB.minimapPos or 220 }
if DB.minimap.hide == nil then DB.minimap.hide = false end
DB.minimap.minimapPos = tonumber(DB.minimap.minimapPos) or tonumber(DB.minimapPos) or 220
DB.minimapPos = DB.minimap.minimapPos
DB.mediaGlobal = type(DB.mediaGlobal) == "table" and DB.mediaGlobal or {}
-- The former Global selector was removed. Its saved value now falls back to Default.
if DB.artChoice == nil or DB.artChoice == "global" then DB.artChoice = "default" end
if DB.soundChoice == nil or DB.soundChoice == "global" then DB.soundChoice = "default" end
end
InitDB()

local OPTIONS_FRAME, MINIMAP_BUTTON, LDB_OBJECT, DBICON
local customArtCatalog, customSoundCatalog = {}, {}
ADDON.CustomArtFiles = ADDON.CustomArtFiles or {}
ADDON.CustomSoundFiles = ADDON.CustomSoundFiles or {}

-- Forever proc inventory is cross-checked against ProcDoc and the Forever
-- class definitions in SpellActivationOverlay. spellIDs are proc/aura IDs;
-- cdmIDs are separate Cooldown Manager IDs. All nine class tables are retained
-- in ADDON.procCatalogByClass / ADDON.actionProcCatalogByClass; only the
-- logged-in character's class is live-tracked. Button highlighting uses both
-- affectedSpellIDs and explicit consumedBy ability IDs. Rank variants are matched
-- by the localized spell name, so one mapping covers every rank of an ability.
-- Unknown native proc overlays are registered dynamically from SPELL_ACTIVATION_OVERLAY events.
local PROC_DATA = {
    WARLOCK = {
        { key="Shadow Trance", name="Shadow Trance", spellIDs={17941}, cdmIDs={18094}, duration=10, affectedSpellIDs={686}, consumedBy={686} },
        { key="Decimation", name="Decimation", spellIDs={440873}, cdmIDs={440870}, duration=10, affectedSpellIDs={6353}, talentIDs={440870} },
    },
    MAGE = {
        { key="Missile Barrage", name="Missile Barrage", spellIDs={400589}, cdmIDs={400588}, duration=15, affectedSpellIDs={5143}, consumedBy={5143} },
        { key="Arcane Blast", name="Arcane Blast", spellIDs={400573}, cdmIDs={400574}, duration=18, affectedSpellIDs={400574}, gainedBy={[400574]=1}, charges=4, initialCharges=1, fixedTime=true },
        { key="Fingers of Frost", name="Fingers of Frost", spellIDs={400670,400669}, cdmIDs={400647}, duration=15, affectedSpellIDs={30455,42913,42914,44572}, consumedBy="ANY", charges=2 },
        { key="Heating Up", name="Heating Up", spellIDs={400625}, cdmIDs={400624}, duration=20, affectedSpellIDs={11366}, consumedBy={11366} },
        { key="Wake of Fire", name="Wake of Fire", spellIDs={1312934}, duration=30, affectedSpellIDs={2136}, consumedBy={2136}, special="KILL_TRIGGER_AURA" },
        { key="Wit's End", name="Wit's End", spellIDs={1300140}, duration=15, affectedAnySpell=true },
        { key="Frozen", name="Frozen", spellIDs={12494,122,865,6131,10230,27088,42917,3355,14308,14309,33395,55080,44572,428739,49203,83301,83302,82691}, auraUnit="target", affectedSpellIDs={30455,42913,42914,44572} },
    },
    DRUID = {
        { key="Nature's Grace", name="Nature's Grace", spellIDs={16886}, cdmIDs={16880}, duration=3, affectedAnySpell=true },
        { key="Eclipse", name="Eclipse", spellIDs={408255,441260}, cdmIDs={408248}, duration=15, affectedSpellIDs={2912}, consumedBy={2912}, gainedBy={[5176]=2}, charges=4, initialCharges=2 },
    },
    SHAMAN = {
        { key="Flurry", name="Flurry", spellIDs={16257}, cdmIDs={16256}, duration=15, affectedAnySpell=true },
        { key="Maelstrom Weapon", name="Maelstrom Weapon", spellIDs={408505}, duration=30, affectedSpellIDs={403}, consumedBy={403}, special="CAST_SIGNAL" },
        { key="Stormstrike Debuff", name="Stormstrike Debuff", spellIDs={17364}, auraUnit="target", affectedSpellIDs={403,421,8042} },
    },
    HUNTER = {
        { key="Quick Shots", name="Quick Shots", spellIDs={6150}, cdmIDs={19552}, duration=12, affectedAnySpell=true },
        { key="Rapid Killing", name="Rapid Killing", spellIDs={415407}, cdmIDs={415405}, duration=20, affectedSpellIDs={19434,3044,2643,5116,19503,1310687,19801}, consumedBy={19434,3044,2643,5116,19503,1310687,19801} },
    },
    WARRIOR = {
        { key="Enrage", name="Enrage", spellIDs={12880}, cdmIDs={12317}, duration=12, affectedAnySpell=true },
    },
    PRIEST = {
        { key="Holy Purpose", name="Holy Purpose / Searing Light", spellIDs={1284536}, cdmIDs={1284536}, duration=10, affectedSpellIDs={15237}, consumedBy={15237} },
        { key="Martyrdom", name="Martyrdom", spellIDs={27828}, duration=10, affectedAnySpell=true, talentIDs={14531} },
    },
    PALADIN = {
        { key="Infusion of Light", name="Infusion of Light", spellIDs={53672,437063}, cdmIDs={426065}, duration=15, affectedSpellIDs={635,19750,82326}, consumedBy={635,19750,82326} },
        { key="Unsealed Wrath", name="Unsealed Wrath", spellIDs={1311703,1311701,1311704,1311705,1328198,1328206}, duration=15, talentIDs={1310735}, affectedAnySpell=true },
    },
    ROGUE = {
        { key="Remorseless", name="Remorseless Attacks", spellIDs={14143}, duration=20, affectedSpellIDs={1752,53,16511,8676,14251,14278,1329}, consumedBy={1752,53,16511,8676,14251,14278,1329}, special="KILL_TRIGGER_AURA" },
    },
}

-- Weapon enchant procs. Revelation has a distinct Forever buff ID per class;
-- Insight uses the shared buff ID. These entries are kept in every applicable
-- class catalog, independently of the character's currently selected media.
-- Clearcasting is intentionally excluded for every class/variant, including
-- native overlay auto-detection, at the user's request.
local EXCLUDED_PROC_IDS = {12536,11213,16870,16864,135700,16246,16164}

local REVELATION_BY_CLASS = {
    MAGE={1248808}, WARLOCK={1323392}, PRIEST={1323377}, DRUID={1323400},
    HUNTER={1323410}, SHAMAN={1323418}, PALADIN={1323419},
}
for class, ids in pairs(REVELATION_BY_CLASS) do
    table.insert(PROC_DATA[class], { key="Revelation", name="Revelation", spellIDs=ids, duration=15, affectedAnySpell=true, consumedBy="ANY", special="AURA_ONLY" })
    table.insert(PROC_DATA[class], { key="Insight", name="Insight", spellIDs={1299796}, duration=15, special="AURA_ONLY" })
end

-- Reaction/availability procs are abilities, not ordinary player buffs.
local ACTION_PROCS = {
    ROGUE = {
        {key="Riposte", name="Riposte", spellID=14251, duration=5, consumedBy={14251}, reacts={player={PARRY=true}}},
    },
    WARRIOR = {
        {key="Overpower", name="Overpower", spellID=7384, duration=5, consumedBy={7384}, reacts={target={DODGE=true}}, windowBuff=1289681},
        {key="Revenge", name="Revenge", spellID=6572, duration=5, consumedBy={6572}, reacts={player={BLOCK=true,DODGE=true,PARRY=true}}},
        {key="Victory Rush", name="Victory Rush", spellID=402927, duration=20, consumedBy={402927}},
    },
    HUNTER = {
        {key="Counterattack", name="Counterattack", spellID=19306, duration=5, consumedBy={19306}, reacts={player={PARRY=true}}},
        {key="Mongoose Bite", name="Mongoose Bite", spellID=1495, duration=10, consumedBy={1495}, reacts={player={DODGE=true}}},
    },
}

local function SafeCall(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c = pcall(fn, ...)
    if ok then return a, b, c end
end

local function Clean(value)
    if issecret(value) then return nil end
    return value
end

local function SpellTexture(id)
    if not id then return nil end
    if C_Spell and C_Spell.GetSpellTexture then
        local texture = SafeCall(C_Spell.GetSpellTexture, id)
        if texture then return texture end
    end
    return SafeCall(GetSpellTexture, id)
end

local function SpellName(id)
    if not id then return nil end
    if C_Spell and C_Spell.GetSpellName then
        local name = SafeCall(C_Spell.GetSpellName, id)
        if name then return name end
    end
    if C_Spell and C_Spell.GetSpellInfo then
        local info = SafeCall(C_Spell.GetSpellInfo, id)
        if type(info) == "table" then return info.name end
    end
    return SafeCall(GetSpellInfo, id)
end

-- Rank variants use different spell IDs but share the same localized spell
-- name (e.g. all eight Arcane Missiles ranks). Resolve those variants so a
-- proc follows the actual rank on the player's action bar and when cast.
local spellNameCache = {}
local function CachedSpellName(id)
    id = tonumber(id)
    if not id then return nil end
    if spellNameCache[id] == nil then
        local name = SpellName(id)
        spellNameCache[id] = name or false
    end
    return spellNameCache[id] or nil
end

local function SpellIDsMatch(a, b)
    a, b = tonumber(a), tonumber(b)
    if not a or not b then return false end
    if a == b then return true end
    local nameA, nameB = CachedSpellName(a), CachedSpellName(b)
    return nameA ~= nil and nameB ~= nil and nameA == nameB
end

local function MapHasSpellID(map, spellID)
    if type(map) ~= "table" then return false, nil end
    if map[spellID] ~= nil then return true, map[spellID] end
    for id, value in pairs(map) do
        if type(id) == "number" and SpellIDsMatch(id, spellID) then
            return true, value
        end
    end
    return false, nil
end

local function GlobalMedia()
    local media = ADDON.CustomMedia
    if type(media) ~= "table" then return nil end
    return type(media.global) == "table" and media.global or nil
end

local function MediaFor(id)
    local media = ADDON.CustomMedia
    if type(media) ~= "table" then return nil end
    local spells = media.spells
    if type(spells) == "table" and id ~= nil and type(spells[id]) == "table" then
        return spells[id]
    end
    -- Backward compatibility with the earlier flat [spellID] = {...} format.
    return id ~= nil and type(media[id]) == "table" and media[id] or nil
end

local function MediaIsGlobal(kind, item)
    local key = kind .. ":" .. item.file
    if DB.mediaGlobal and DB.mediaGlobal[key] ~= nil then return DB.mediaGlobal[key] == true end
    return item.global ~= false
end

local function MediaMatchesIDs(item, procID, affectedID)
    local ids = item and item.affectedSpellIDs
    if type(ids) ~= "table" then return false end
    if procID then
        for _, id in ipairs(ids) do if tonumber(id) == tonumber(procID) then return true end end
        for _, proc in pairs(ADDON.procLookup or {}) do
            local matchesProc = false
            for _, spellID in ipairs(proc.spellIDs or {}) do
                if tonumber(spellID) == tonumber(procID) then matchesProc = true; break end
            end
            if matchesProc then
                for _, affected in ipairs(proc.affectedSpellIDs or {}) do
                    for _, configured in ipairs(ids) do
                        if tonumber(configured) == tonumber(affected) then return true end
                    end
                end
            end
        end
    end
    if affectedID then
        for _, id in ipairs(ids) do if tonumber(id) == tonumber(affectedID) then return true end end
    end
    return false
end

local function MediaAllowed(kind, item, procID, affectedID)
    return item and (MediaIsGlobal(kind, item) or MediaMatchesIDs(item, procID, affectedID))
end

local function PlayProcSound(id)
    local choice = DB.soundChoice or "default"
    if choice == "none" then return end
    local perSpell = MediaFor(id)
    local file
    if choice:match("^custom:") then
        local selectedFile = choice:sub(8)
        local selected
        for _, item in ipairs(customSoundCatalog or {}) do
            if item.file == selectedFile then selected = item; break end
        end
        if selected and MediaAllowed("sound", selected, id, nil) then
            file = selected.file
        elseif selected and not MediaIsGlobal("sound", selected) then
            if not MediaMatchesIDs(selected, id, nil) then
                file = perSpell and perSpell.sound or nil
            end
        end
    end
    if not file and perSpell and type(perSpell.sound) == "string" and perSpell.sound ~= "" then
        file = perSpell.sound
    end
    local path = file and (SOUND_ROOT .. file) or DEFAULT_SOUND
    if PlaySoundFile then
        local ok = SafeCall(PlaySoundFile, path, "Master")
        if not ok and path ~= DEFAULT_SOUND then SafeCall(PlaySoundFile, DEFAULT_SOUND, "Master") end
    end
end

local function CreatePulse(group, duration)
    local a = group:CreateAnimation("Alpha")
    a:SetDuration(duration)
    a:SetFromAlpha(0.45)
    a:SetToAlpha(1)
    a:SetSmoothing("IN_OUT")
end

-- Formalize: the proc art as vectors (SVG through CreateVectorGraphics), breathing (scale and
-- alpha). The default ring is Ring.svg; the Circle / Square sprite sheets have vector twins.
-- Where the client can't draw vectors the raster art is used as before.
local VECTOR_TWIN = { ["Circle.tga"] = "Circle.svg", ["Square.tga"] = "Square.svg" }
ADDON.VECTOR_TWIN = VECTOR_TWIN
local function SetVectorArt(frame, svg)
    if not frame.vecHolder then
        if not frame.CreateVectorGraphics then return false end
        local h = CreateFrame("Frame", nil, frame)
        h:SetAllPoints(frame)
        local ok, vg = pcall(h.CreateVectorGraphics, h, nil, "OVERLAY")
        if not ok or not vg then frame.CreateVectorGraphics = nil; return false end
        if vg.SetAllPoints then vg:SetAllPoints(h) end
        local breathe = h:CreateAnimationGroup()
        breathe:SetLooping("BOUNCE")
        local sc = breathe:CreateAnimation("Scale")
        if sc.SetScaleFrom then sc:SetScaleFrom(0.94, 0.94); sc:SetScaleTo(1.08, 1.08)
        elseif sc.SetFromScale then sc:SetFromScale(0.94, 0.94); sc:SetToScale(1.08, 1.08) end
        sc:SetDuration(0.5)
        sc:SetSmoothing("IN_OUT")
        h.breathe, h.vg = breathe, vg
        frame.vecHolder = h
    end
    local h = frame.vecHolder
    if h.file ~= svg then
        local ok, loaded = pcall(h.vg.SetSVG, h.vg, ART_ROOT .. svg)
        if not ok or loaded == false then return false end
        h.file = svg
    end
    h:SetAlpha(DB.opacity or 1)
    h:Show()
    if not h.breathe:IsPlaying() then h.breathe:Play() end
    return true
end
local function HideVectorArt(frame)
    local h = frame.vecHolder
    if h then h.breathe:Stop(); h:Hide() end
end

local function SetStaticArt(frame, file, target)
    target = target or frame.art
    target:SetTexture(file)
    target:SetTexCoord(0, 1, 0, 1)
    if target == frame.overlayArt then frame.sprite = nil end
end

local function SetSpriteArt(frame, sprite)
    local cols = math.max(1, tonumber(sprite.columns) or 1)
    local rows = math.max(1, tonumber(sprite.rows) or 1)
    local fps = math.max(1, tonumber(sprite.fps) or 12)
    frame.overlayArt:SetTexture(ART_ROOT .. sprite.file)
    frame.sprite = {columns=cols, rows=rows, fps=fps, loop=sprite.loop ~= false, count=cols*rows, index=0, elapsed=0}
    frame.overlayArt:SetTexCoord(0, 1/cols, 0, 1/rows)
    frame:SetScript("OnUpdate", function(self, dt)
        local a = self.sprite
        if not a then return end
        a.elapsed = a.elapsed + dt
        local step = 1 / a.fps
        if a.elapsed < step then return end
        local n = math.floor(a.elapsed / step)
        a.elapsed = a.elapsed - n * step
        a.index = a.index + n
        if a.index >= a.count then
            if a.loop then a.index = a.index % a.count else a.index = a.count - 1 end
        end
        local x, y = a.index % a.columns, math.floor(a.index / a.columns)
        self.overlayArt:SetTexCoord(x/a.columns, (x+1)/a.columns, y/a.rows, (y+1)/a.rows)
    end)
end

local function CreateButtonOverlay(button)
    if buttonOverlays[button] then return buttonOverlays[button] end
    local f = CreateFrame("Frame", nil, button)
    f:SetAllPoints(button)
    f:SetFrameLevel(button:GetFrameLevel() + 8)
    f:Hide()
    f.art = f:CreateTexture(nil, "ARTWORK")
    f.art:SetAllPoints(f)
    f.overlayArt = f:CreateTexture(nil, "ARTWORK")
    f.overlayArt:SetAllPoints(f)
    f.overlayArt:SetDrawLayer("ARTWORK", 1)
    local border = f:CreateTexture(nil, "OVERLAY")
    border:SetAllPoints(f)
    border:SetTexture("Interface\\Buttons\\UI-ActionButton-Border")
    border:SetBlendMode("ADD")
    border:SetVertexColor(1, 0.78, 0.18, 1)
    f.border = border
    local pulse = f:CreateAnimationGroup()
    pulse:SetLooping("BOUNCE")
    CreatePulse(pulse, 0.42)
    f.pulse = pulse
    buttonOverlays[button] = f
    return f
end

local function PositionButtonOverlay(button, frame)
    local scale = math.max(20, math.min(200, tonumber(DB.overlaySize) or 100)) / 100
    local width, height = button:GetWidth(), button:GetHeight()
    -- Formalize: only when something changed (no needless anchoring, none at the start of a fight)
    local key = table.concat({ tostring(width), tostring(height), scale, tostring(DB.x), tostring(DB.y) }, ":")
    if frame._fzPlaced == key then return end
    frame._fzPlaced = key
    frame:ClearAllPoints()
    frame:SetSize(width * scale, height * scale)
    frame:SetPoint("CENTER", button, "CENTER", tonumber(DB.x) or 0, tonumber(DB.y) or 0)
end

local function ApplyButtonArt(frame, mediaID, affectedSpellID)
    local choice = DB.artChoice or "default"
    local perSpell = MediaFor(mediaID)
    local file, sprite

    if choice ~= "none" then
        if choice:match("^custom:") then
            local selectedFile = choice:sub(8)
            for _, item in ipairs(customArtCatalog) do
                if item.file == selectedFile then
                    if MediaAllowed("art", item, mediaID, affectedSpellID) then
                        file, sprite = item.file, item.sprite
                    end
                    break
                end
            end
        end
        if not file and not sprite and perSpell then
            file = type(perSpell.art) == "string" and perSpell.art ~= "" and perSpell.art or nil
            sprite = type(perSpell.sprite) == "table" and perSpell.sprite or nil
        end
    end

    frame.overlayArt:Hide()
    frame:SetScript("OnUpdate", nil)
    frame.sprite = nil
    HideVectorArt(frame)
    local twin = (sprite and sprite.file and VECTOR_TWIN[sprite.file]) or (file and VECTOR_TWIN[file])
    local vector = (choice == "default" and not file and not sprite and "Ring.svg") or twin
    frame.vector = nil
    if vector and SetVectorArt(frame, vector) then
        frame.vector = vector
        frame.border:Hide()
    else
    frame.border:SetShown(choice == "default" and not file and not sprite)
    if sprite and sprite.file then
        SetSpriteArt(frame, sprite)
        frame.overlayArt:Show()
    elseif file then
        SetStaticArt(frame, ART_ROOT .. file, frame.overlayArt)
        frame.overlayArt:Show()
    end
    end
    frame.overlayArt:SetAlpha(DB.opacity or 1)
    frame.border:SetAlpha(DB.opacity or 1)
    frame._appliedArtChoice = choice
    frame._appliedMediaID = mediaID
end

local function SetButtonGlow(button, enabled, mediaID, affectedSpellID)
    local f = CreateButtonOverlay(button)
    PositionButtonOverlay(button, f)
    if f._appliedArtChoice ~= (DB.artChoice or "default") or f._appliedMediaID ~= mediaID then
        ApplyButtonArt(f, mediaID, affectedSpellID)
    end
    if enabled then
        if not f:IsShown() then f:Show(); if f.border:IsShown() then f.pulse:Play() end end
    elseif f:IsShown() then
        f.pulse:Stop(); f:Hide()
    end
end

local function ProcAffectsSpell(proc, spellID)
    if type(spellID) ~= "number" then return false end

    -- Broad procs (e.g. Nature's Grace/Revelation) do not nominate a small,
    -- actionable spell set, so they must never blanket-highlight the bars.
    if proc.affectedAnySpell then return false end

    -- Count unique affected abilities, collapsing all ranks by localized spell name.
    -- Six or more affected abilities means no ability-button overlay for that proc.
    local targets = {}
    local function addTarget(id)
        id = tonumber(id)
        if id then
            -- Rank IDs with the same localized spell name count as one ability.
            local name = CachedSpellName(id)
            targets[name and ("name:" .. name) or ("id:" .. id)] = id
        end
    end
    for _, id in ipairs(proc.affectedSpellIDs or {}) do addTarget(id) end
    if type(proc.consumedBy) == "table" then
        for _, id in ipairs(proc.consumedBy) do if type(id) == "number" then addTarget(id) end end
        for id, enabled in pairs(proc.consumedBy) do if type(id) == "number" and enabled == true then addTarget(id) end end
    end
    local targetCount = 0
    for _ in pairs(targets) do targetCount = targetCount + 1 end
    if targetCount == 0 or targetCount > 5 then return false end

    for _, id in pairs(targets) do
        if SpellIDsMatch(id, spellID) then
            if proc.sparedBy then
                local spared = MapHasSpellID(proc.sparedBy, spellID)
                if spared then return false end
            end
            return true
        end
    end

    -- Reaction abilities are themselves the affected action buttons.
    if proc.isAction and SpellIDsMatch(proc.spellID, spellID) then return true end
    return false
end

local function MediaIDForAffectedSpell(spellID)
    if overlayState[spellID] then
        local proc = procBySpell[spellID]
        if proc then return (proc.spellIDs and proc.spellIDs[1]) or proc.spellID end
    end
    for key, proc in pairs(ADDON.procLookup or {}) do
        if active[key] and ProcAffectsSpell(proc, spellID) then
            return (proc.spellIDs and proc.spellIDs[1]) or proc.spellID
        end
    end
    return nil
end

local function IsActive(proc)
    if auraState[proc.key] or cdmState[proc.key] or actionState[proc.key] then return true end
    for _, id in ipairs(proc.spellIDs or {}) do
        if overlayState[id] then return true end
    end
    return false
end

local function RefreshActive()
    local nowTime = GetTime()
    for key, proc in pairs(ADDON.procLookup or {}) do
        if procExpiry[key] and nowTime >= procExpiry[key] and not cdmState[key] then
            -- Duration is a fail-safe for sources whose end event is unavailable.
            auraState[key], cdmState[key], actionState[key] = nil, nil, nil
            for _, id in ipairs(proc.spellIDs or {}) do overlayState[id] = nil end
            procExpiry[key] = nil
            expiredLatch[key] = true
        end
        local was = active[key] == true
        local now = not expiredLatch[key] and IsActive(proc) == true
        active[key] = now or nil
        if now and not was then
            if proc.duration and not procExpiry[key] then procExpiry[key] = nowTime + proc.duration end
            if proc.charges and not procCharges[key] then procCharges[key] = proc.initialCharges or proc.charges end
            PlayProcSound((proc.spellIDs and proc.spellIDs[1]) or proc.spellID)
        elseif not now and was then
            procCharges[key] = nil
            chargeChangedAt[key] = nil
            procExpiry[key] = nil
        end
    end
end

local BUTTON_GROUPS = {"ActionButton","MultiBarBottomLeftButton","MultiBarBottomRightButton","MultiBarRightButton","MultiBarLeftButton","MultiBar5Button","MultiBar6Button","MultiBar7Button","MultiBar8Button"}
local function GetActionInfoSafe(slot)
    if C_ActionBar and C_ActionBar.GetActionInfo then
        local a,b,c = SafeCall(C_ActionBar.GetActionInfo, slot)
        if a then return a,b,c end
    end
    return SafeCall(GetActionInfo, slot)
end
local function GetButtonAction(button)
    local action = button.action
    if not action and button.GetAttribute then action = SafeCall(button.GetAttribute, button, "action") end
    if not action and button.GetID then action = SafeCall(button.GetID, button) end
    return action
end
local function GetSpellBookButtonSpellID(button)
    if not button or not button.GetID or type(GetSpellBookItemInfo) ~= "function" then return nil end
    local slot = SafeCall(button.GetID, button)
    if not slot then return nil end
    local spellBookType = BOOKTYPE_SPELL or "spell"
    local bookType = (SpellBookFrame and SpellBookFrame.bookType) or spellBookType
    if bookType ~= spellBookType then return nil end
    local itemType, spellID = SafeCall(GetSpellBookItemInfo, slot, bookType)
    if itemType == "SPELL" and type(spellID) == "number" then return spellID end
    return nil
end

local function IsTestActive()
    return (tonumber(DB.testUntil) or 0) > GetTime()
end

local function RefreshButtons()
    local testing = IsTestActive()
    local buttons = {}
    for _, prefix in ipairs(BUTTON_GROUPS) do
        for i=1,12 do buttons[#buttons+1] = _G[prefix .. i] end
    end
    -- Formalize: its own action buttons too
    for _, lf in ipairs((S.ActionBars and S.ActionBars.bars) or {}) do
        for _, b in ipairs(lf.FormalizeActionButtons or {}) do buttons[#buttons+1] = b end
    end
    do
        for _, button in ipairs(buttons) do
            if button then
                local slot = GetButtonAction(button)
                local typ, id
                if slot then typ,id = GetActionInfoSafe(slot) end
                local glow = testing and typ == "spell" and id ~= nil or false
                if not glow and typ == "spell" and id then
                    if overlayState[id] then glow = true end
                    for key, proc in pairs(ADDON.procLookup or {}) do
                        if active[key] and ProcAffectsSpell(proc, id) then
                            glow = true
                            break
                        end
                    end
                end
                SetButtonGlow(button, glow, (glow and not testing and id) and MediaIDForAffectedSpell(id) or nil, id)
            end
        end
    end

    -- Spellbook buttons are handled separately from action slots. During Test,
    -- every spell currently shown in the open spellbook page is highlighted.
    local spellBookOpen = SpellBookFrame and SpellBookFrame:IsShown()
    if spellBookOpen then
        for i = 1, 12 do
            local button = _G["SpellButton" .. i]
            if button then
                local id = GetSpellBookButtonSpellID(button)
                local glow = testing and id ~= nil or false
                if not glow and id then
                    if overlayState[id] then glow = true end
                    for key, proc in pairs(ADDON.procLookup or {}) do
                        if active[key] and ProcAffectsSpell(proc, id) then
                            glow = true
                            break
                        end
                    end
                end
                SetButtonGlow(button, glow, (glow and not testing and id) and MediaIDForAffectedSpell(id) or nil, id)
            end
        end
    end
end

-- Formalize: the PROClaim toast. Each active proc's icon above the character, with its time
-- left and charges; it pulses while the proc lasts.
local TOAST_SIZE, TOAST_GAP = 52, 8
if S.Config then S.Config.Define("proclaim.toast", { kind = "bool", default = true, label = "Proc toasts: the proc's icon above your character", section = "general", combat = true }) end
local toastFrames = {}
ADDON.toasts = toastFrames
local toastAnchor
local function ToastsOn()
    local v = S.Config and S.Config.Get and S.Config.Get("proclaim.toast")
    return v ~= false
end
local function CreateToast(proc)
    local texture = SpellTexture(proc.displaySpellID or proc.spellID)
    if not texture then return nil end
    local f = CreateFrame("Frame", nil, toastAnchor)
    f:SetSize(TOAST_SIZE, TOAST_SIZE)
    f:Hide()
    f.icon = f:CreateTexture(nil, "ARTWORK")
    f.icon:SetAllPoints(f)
    f.icon:SetTexture(texture)
    f.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    local border = f:CreateTexture(nil, "OVERLAY")
    border:SetPoint("TOPLEFT", f, "TOPLEFT", -TOAST_SIZE * 0.35, TOAST_SIZE * 0.35)
    border:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", TOAST_SIZE * 0.35, -TOAST_SIZE * 0.35)
    border:SetTexture("Interface\\Buttons\\UI-ActionButton-Border")
    if border.SetBlendMode then border:SetBlendMode("ADD") end
    border:SetVertexColor(1, 0.78, 0.18, 1)
    if SetVectorArt(f, "Ring.svg") then border:Hide() end
    f.time = f:CreateFontString(nil, "OVERLAY", "GameFontNormalLarge")
    f.time:SetPoint("TOP", f, "BOTTOM", 0, -2)
    f.count = f:CreateFontString(nil, "OVERLAY", "NumberFontNormalLarge")
    f.count:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -2, 2)
    local pulse = f:CreateAnimationGroup()
    pulse:SetLooping("BOUNCE")
    CreatePulse(pulse, 0.4)
    f.pulse = pulse
    toastFrames[proc.key] = f
    return f
end
local function LayoutToasts()
    if not toastAnchor then
        toastAnchor = CreateFrame("Frame", "FormalizePROClaimToasts", UIParent)
        toastAnchor:SetSize(TOAST_SIZE, TOAST_SIZE)
        toastAnchor:SetFrameStrata("HIGH")
        toastAnchor:SetPoint("CENTER", UIParent, "CENTER", tonumber(DB.toastX) or 0, tonumber(DB.toastY) or 150)
        ADDON.toastAnchor = toastAnchor
    end
    local list = {}
    if ToastsOn() then
        for key, proc in pairs(ADDON.procLookup or {}) do
            if active[key] then list[#list+1] = proc end
        end
    end
    table.sort(list, function(a, b) return tostring(a.key) < tostring(b.key) end)
    local shown = {}
    local step = TOAST_SIZE + TOAST_GAP
    local x0 = -(#list - 1) * step / 2
    local now = GetTime()
    for i, proc in ipairs(list) do
        local f = toastFrames[proc.key] or CreateToast(proc)
        if f then
            shown[proc.key] = true
            local x = x0 + (i - 1) * step
            if f._fzX ~= x then
                f._fzX = x
                f:ClearAllPoints()
                f:SetPoint("CENTER", toastAnchor, "CENTER", x, 0)
            end
            f:SetAlpha(tonumber(DB.opacity) or 1)
            local left = procExpiry[proc.key] and (procExpiry[proc.key] - now)
            f.time:SetText(left and left > 0 and ("%.0f"):format(left) or "")
            local c = procCharges[proc.key]
            f.count:SetText(c and c > 1 and tostring(c) or "")
            if not f:IsShown() then f:Show(); f.pulse:Play() end
        end
    end
    for key, f in pairs(toastFrames) do
        if not shown[key] and f:IsShown() then f.pulse:Stop(); f:Hide() end
    end
end
ADDON.LayoutToasts = LayoutToasts

local function RefreshAll()
    RefreshActive()
    RefreshButtons()
    LayoutToasts()
end

local function RegisterProc(proc)
    if proc.isAction and proc.spellID then proc.affectedSpellIDs = {proc.spellID} end
    if proc.isAction and proc.windowBuff then proc.spellIDs = {proc.windowBuff} end
    ADDON.procLookup[proc.key] = proc
    for _, id in ipairs(proc.spellIDs or {}) do procBySpell[id] = proc end
    for _, id in ipairs(proc.cdmIDs or {}) do procByCDM[id] = proc end
    if proc.name then procByName[proc.name] = proc end
end

local function BuildCatalog()
    -- Keep the complete reference catalog for all nine Forever classes exposed
    -- at all times. Only the logged-in character's class is activated for live
    -- aura/CDM/reaction tracking; this does not discard the other class data.
    ADDON.procCatalogByClass = PROC_DATA
    ADDON.actionProcCatalogByClass = ACTION_PROCS

    -- Proc definitions are class data, never derived from or filtered by media choices.
    ADDON.procLookup = {}
    wipe(procBySpell); wipe(procByCDM); wipe(procByName); wipe(excludedProcIDs)
    for _, id in ipairs(EXCLUDED_PROC_IDS) do excludedProcIDs[id] = true end
    playerClass = select(2, UnitClass("player"))
    for _, proc in ipairs(PROC_DATA[playerClass] or {}) do
        if not proc.disabled then
            proc.displaySpellID = (proc.affectedSpellIDs and proc.affectedSpellIDs[1]) or (proc.spellIDs and proc.spellIDs[1])
            RegisterProc(proc)
        else
            -- Excluded procs must not be reintroduced by native auto-detection.
            for _, id in ipairs(proc.spellIDs or {}) do excludedProcIDs[id] = true end
            for _, id in ipairs(proc.cdmIDs or {}) do excludedProcIDs[id] = true end
        end
    end
    for _, proc in ipairs(ACTION_PROCS[playerClass] or {}) do
        proc.isAction = true
        proc.displaySpellID = proc.spellID
        RegisterProc(proc)
    end
end

local function AuraScan()
    local inCombat = InCombatLockdown and InCombatLockdown() or false
    local restricted = false
    if C_Secrets and C_Secrets.ShouldAurasBeSecret then
        restricted = SafeCall(C_Secrets.ShouldAurasBeSecret) == true
    end
    local seen, expirations, stacks = {}, {}, {}
    local scannedUnits = {}
    local function RecordAura(unit, id, expirationTime, duration, applications)
        id = Clean(id)
        local proc = id and procBySpell[id]
        if not proc or (proc.auraUnit or "player") ~= unit then return end
        seen[proc.key] = true
        local count = Clean(applications)
        if type(count) == "number" and count > 0 then stacks[proc.key] = count end
        local exp = Clean(expirationTime)
        if type(exp) == "number" and exp > GetTime() then
            expirations[proc.key] = exp
        elseif type(duration) == "number" and duration > 0 then
            expirations[proc.key] = GetTime() + duration
        end
    end
    local function ScanUnit(unit, filter)
        scannedUnits[unit] = true
        if C_UnitAuras and C_UnitAuras.GetAuraDataByIndex then
            for i=1,80 do
                local ok, aura = pcall(C_UnitAuras.GetAuraDataByIndex, unit, i, filter)
                if not ok or not aura then break end
                local fieldOK, id, expirationTime, duration, applications = pcall(function()
                    return aura.spellId, aura.expirationTime, aura.duration, aura.applications
                end)
                if fieldOK then RecordAura(unit, id, expirationTime, duration, applications) end
            end
        elseif filter == "HELPFUL" and UnitBuff then
            for i=1,80 do
                local name, _, count, _, duration, expirationTime, _, _, _, id = UnitBuff(unit, i)
                if not name then break end
                RecordAura(unit, id, expirationTime, duration, count)
            end
        elseif filter == "HARMFUL" and UnitDebuff then
            for i=1,80 do
                local name, _, count, _, duration, expirationTime, _, _, _, id = UnitDebuff(unit, i)
                if not name then break end
                RecordAura(unit, id, expirationTime, duration, count)
            end
        end
    end

    -- Forever hides the player's buff list from addons during combat. Do not
    -- erase the last readable player snapshot while that restriction is active.
    if not inCombat and not restricted then
        ScanUnit("player", "HELPFUL")
    end

    local hasTargetDebuffs = false
    for _, proc in pairs(ADDON.procLookup or {}) do
        if proc.auraUnit == "target" then hasTargetDebuffs = true; break end
    end
    -- Target debuffs are scanned separately; some Forever client builds expose
    -- them even when the player's helpful-aura list is secret in combat.
    if hasTargetDebuffs and not restricted then
        if not UnitExists or UnitExists("target") then
            ScanUnit("target", "HARMFUL")
        else
            scannedUnits.target = true
        end
    end

    for key, proc in pairs(ADDON.procLookup or {}) do
        local unit = proc.auraUnit or "player"
        if scannedUnits[unit] then
            auraState[key] = seen[key] or nil
            if seen[key] then
                expiredLatch[key] = nil
                if stacks[key] then procCharges[key] = stacks[key]
                elseif not procCharges[key] then procCharges[key] = proc.initialCharges or proc.charges end
                if expirations[key] then procExpiry[key] = expirations[key] end
            elseif not cdmState[key] and not actionState[key] then
                procExpiry[key] = nil
            end
        end
    end
end

local function CooldownSpellIDs(cooldownID, frame)
    local ids, seen = {}, {}
    local function add(id)
        id = Clean(id)
        if type(id)=="number" and not seen[id] then seen[id]=true; ids[#ids+1]=id end
    end
    local info = Clean(C_CooldownViewer and SafeCall(C_CooldownViewer.GetCooldownViewerCooldownInfo, cooldownID))
    if type(info)=="table" then
        add(info.spellID); add(info.overrideSpellID); add(info.overrideTooltipSpellID)
        local linked = Clean(info.linkedSpellIDs)
        if type(linked)=="table" then for _, id in ipairs(linked) do add(id) end end
    end
    if frame then
        for _, method in ipairs({"GetSpellID","GetBaseSpellID","GetAuraSpellID"}) do
            if type(frame[method])=="function" then add(SafeCall(frame[method], frame)) end
        end
    end
    return ids
end

local function CooldownFrameActive(frame)
    if type(frame.IsActive) == "function" then
        local v = Clean(SafeCall(frame.IsActive, frame))
        if type(v) == "boolean" then return v end
    end
    local activeValue = Clean(SafeCall(function() return frame.isActive end))
    if type(activeValue) == "boolean" then return activeValue end
    local rawAuraID = SafeCall(function() return frame.auraInstanceID end)
    local auraInstanceID = Clean(rawAuraID)
    if auraInstanceID ~= nil or issecret(rawAuraID) then
        cdmSawAura[frame] = true
        return true
    end
    if cdmSawAura[frame] then
        cdmSawAura[frame] = nil
        return false
    end
    local shown = frame.IsShown and Clean(SafeCall(frame.IsShown, frame))
    if shown == false then return false end
    if shown == true then return true end
    return nil
end

local function HookCooldownTimer(frame, proc)
    local cooldown = frame and frame.Cooldown
    if type(cooldown) ~= "table" or cdmHooked[cooldown] then return end
    cdmHooked[cooldown] = true
    if type(hooksecurefunc) ~= "function" then return end
    local function TimerRestarted()
        local now = GetTime()
        cdmRefreshAt[proc.key] = now
        expiredLatch[proc.key] = nil
        if proc.duration then procExpiry[proc.key] = now + proc.duration end
    end
    for _, method in ipairs({"SetCooldown", "SetCooldownFromDurationObject"}) do
        if type(cooldown[method]) == "function" then
            pcall(hooksecurefunc, cooldown, method, TimerRestarted)
        end
    end
end

local function CooldownFrameStacks(frame)
    for _, field in ipairs({"applications", "auraApplications", "stacks"}) do
        local value = Clean(SafeCall(function() return frame[field] end))
        if type(value) == "number" and value > 0 then return value end
    end
    return nil
end

local function CooldownManagerScan()
    if not C_CooldownViewer then
        for key in pairs(ADDON.procLookup or {}) do cdmState[key] = nil end
        return
    end
    local seen, known = {}, {}
    for _, viewerName in ipairs({"BuffIconCooldownViewer","BuffBarCooldownViewer"}) do
        local viewer = _G[viewerName]
        if viewer and viewer.GetChildren then
            for _, frame in ipairs({viewer:GetChildren()}) do
                local cooldownID = Clean(SafeCall(function() return frame.cooldownID end))
                if type(cooldownID) ~= "number" and frame.GetCooldownID then cooldownID = Clean(SafeCall(frame.GetCooldownID, frame)) end
                if type(cooldownID) == "number" then
                    local ids = CooldownSpellIDs(cooldownID, frame)
                    local proc
                    for _, id in ipairs(ids) do proc = procByCDM[id] or procBySpell[id]; if proc then break end end
                    if proc then
                        known[proc.key] = true
                        HookCooldownTimer(frame, proc)
                        local timerAt = cdmRefreshAt[proc.key]
                        if timerAt and timerAt ~= cdmTimerSeen[proc.key] then
                            cdmTimerSeen[proc.key] = timerAt
                            expiredLatch[proc.key] = nil
                            if proc.duration then procExpiry[proc.key] = timerAt + proc.duration end
                        end
                        local state = CooldownFrameActive(frame)
                        if state == true then
                            seen[proc.key] = true
                            local stacks = CooldownFrameStacks(frame)
                            if stacks then
                                local changedAt = chargeChangedAt[proc.key]
                                local current = procCharges[proc.key]
                                if not (changedAt and GetTime() - changedAt < 1 and current and stacks ~= current) then
                                    procCharges[proc.key] = stacks
                                end
                            elseif not procCharges[proc.key] and proc.charges then
                                procCharges[proc.key] = proc.initialCharges or proc.charges
                            end
                            if not expiredLatch[proc.key] and not procExpiry[proc.key] and proc.duration then
                                procExpiry[proc.key] = GetTime() + proc.duration
                            end
                        elseif state == false then
                            if seen[proc.key] ~= true then seen[proc.key] = false end
                            -- A definite inactive CDM icon clears the aura snapshot
                            -- retained from before combat as well.
                            auraState[proc.key] = nil
                            expiredLatch[proc.key] = nil
                            procExpiry[proc.key] = nil
                        end
                    end
                end
            end
        end
    end
    -- Clear stale CDM state even when an icon vanishes or its row is removed.
    for key in pairs(ADDON.procLookup or {}) do
        if not known[key] then
            cdmState[key] = nil
        else
            cdmState[key] = seen[key] or nil
        end
    end
end

local function IsSpellOverlayed(id)
    if not C_SpellActivationOverlay or not C_SpellActivationOverlay.IsSpellOverlayed then return false end
    return Clean(SafeCall(C_SpellActivationOverlay.IsSpellOverlayed, id)) == true
end

local function HandleCast(spellID)
    spellID = Clean(spellID)
    if type(spellID) ~= "number" then return end
    for key, proc in pairs(ADDON.procLookup) do
        if active[key] then
            -- Stack-building spells are applied before any consume rule.
            local hasGain, gain = MapHasSpellID(proc.gainedBy, spellID)
            if hasGain and gain then
                local current = procCharges[key] or proc.initialCharges or proc.charges or 0
                local cap = proc.charges or math.huge
                procCharges[key] = math.min(cap, current + gain)
                chargeChangedAt[key] = GetTime()
                if not proc.fixedTime and proc.duration then procExpiry[key] = GetTime() + proc.duration end
            end

            local spared = MapHasSpellID(proc.sparedBy, spellID)
            local hasKeptBy, keptBy = MapHasSpellID(proc.keptDuring, spellID)
            local protectedByOtherProc = hasKeptBy and keptBy and active[keptBy]
            local consumes = proc.consumedBy == "ANY"
            if type(proc.consumedBy) == "table" then
                for _, consumerID in ipairs(proc.consumedBy) do
                    if SpellIDsMatch(consumerID, spellID) then consumes = true; break end
                end
                if proc.consumedBy[spellID] == true then consumes = true end
            end

            if consumes and not spared and not protectedByOtherProc then
                local charges = procCharges[key] or proc.charges
                if charges and charges > 1 then
                    procCharges[key] = charges - 1
                    chargeChangedAt[key] = GetTime()
                else
                    auraState[key], cdmState[key], actionState[key] = nil, nil, nil
                    procExpiry[key] = nil
                    procCharges[key] = nil
                    chargeChangedAt[key] = GetTime()
                    expiredLatch[key] = true
                    for _, id in ipairs(proc.spellIDs or {}) do overlayState[id] = nil end
                end
            end
        end
    end
    RefreshAll()
end

local function HandleUnitCombat(unit, action, flag)
    if type(unit) ~= "string" or type(action) ~= "string" then return end
    for _, proc in ipairs(ACTION_PROCS[playerClass] or {}) do
        local byUnit = proc.reacts and proc.reacts[unit]
        if byUnit and (byUnit[action] or (flag and byUnit[flag])) then
            local procKey = proc.key
            actionState[procKey] = true
            expiredLatch[procKey] = nil
            procExpiry[procKey] = GetTime() + (proc.duration or 5)
            C_Timer.After(proc.duration or 5, function() actionState[procKey] = nil; RefreshAll() end)
        end
    end
    RefreshAll()
end

local function Start()
    InitDB()
    BuildCatalog()
    AuraScan()
    CooldownManagerScan()
    RefreshAll()
    if ADDON.InitializeOptionsUI then ADDON.InitializeOptionsUI() end
    if ADDON.InitializeMinimapButton then ADDON.InitializeMinimapButton() end
end

-- Custom files cannot be enumerated from an addon directory by WoW Lua.
-- Supply ADDON.CustomArtFiles / ADDON.CustomSoundFiles to populate extra entries;
-- files referenced by the existing per-spell CustomMedia table are also listed.
local function FileLabel(file)
    local name = tostring(file or "")
    name = name:gsub("^.*[\\/]", "")
    name = name:gsub("%.[^%.]+$", "")
    return name ~= "" and name or "(unnamed)"
end

local function BuildMediaCatalogs()
    local arts, sounds = {}, {}
    local function addArt(file, sprite, global, affectedSpellIDs)
        if type(file) ~= "string" or file == "" then return end
        local item = arts[file] or {file=file, name=FileLabel(file)}
        item.sprite = sprite or item.sprite
        if global ~= nil then item.global = global end
        if type(affectedSpellIDs) == "table" then item.affectedSpellIDs = affectedSpellIDs end
        item.description = (type(sprite)=="table" and (sprite.description or sprite.tooltip)) or item.description
        arts[file] = item
    end
    local function addSound(file, description, global, affectedSpellIDs)
        if type(file) ~= "string" or file == "" then return end
        local item = sounds[file] or {file=file, name=FileLabel(file)}
        item.description = description or item.description
        if global ~= nil then item.global = global end
        if type(affectedSpellIDs) == "table" then item.affectedSpellIDs = affectedSpellIDs end
        sounds[file] = item
    end
    local function addArtValue(value)
        if type(value) == "string" then
            addArt(value)
        elseif type(value) == "table" then
            if type(value.file) == "string" then
                addArt(value.file, value.sprite or (value.columns and value or nil), value.global, value.affectedSpellIDs)
            else
                for _, entry in ipairs(value) do addArtValue(entry) end
            end
        end
    end
    local function addSoundValue(value, description)
        if type(value) == "string" then
            addSound(value, description)
        elseif type(value) == "table" then
            if type(value.file) == "string" then
                addSound(value.file, value.description or value.tooltip or description, value.global, value.affectedSpellIDs)
            else
                for _, entry in ipairs(value) do addSoundValue(entry, description) end
            end
        end
    end
    for _, item in ipairs(ADDON.CustomArtFiles or {}) do addArtValue(item) end
    for _, item in ipairs(ADDON.CustomSoundFiles or {}) do addSoundValue(item) end
    local function addMediaEntry(media)
        if type(media) ~= "table" then return end
        addArtValue(media.art)
        if media.sprite and media.sprite.file then addArt(media.sprite.file, media.sprite, media.sprite.global, media.sprite.affectedSpellIDs) end
        addSoundValue(media.sound, media.description or media.soundDescription)
    end
    local mediaConfig = ADDON.CustomMedia or {}
    if type(mediaConfig) == "table" then
        addMediaEntry(mediaConfig.global)
        if type(mediaConfig.spells) == "table" then
            for _, media in pairs(mediaConfig.spells) do addMediaEntry(media) end
        end
        for key, media in pairs(mediaConfig) do
            if key ~= "global" and key ~= "spells" then addMediaEntry(media) end
        end
    end
    customArtCatalog, customSoundCatalog = {}, {}
    for _, item in pairs(arts) do customArtCatalog[#customArtCatalog+1] = item end
    for _, item in pairs(sounds) do customSoundCatalog[#customSoundCatalog+1] = item end
    table.sort(customArtCatalog, function(a,b) return a.name:lower() < b.name:lower() end)
    table.sort(customSoundCatalog, function(a,b) return a.name:lower() < b.name:lower() end)
end

local function NudgeOverlay(dx, dy)
    local step = tonumber(DB.nudge) or 5
    DB.x = (tonumber(DB.x) or 0) + dx * step
    DB.y = (tonumber(DB.y) or 0) + dy * step
    RefreshButtons()
end

local function ResetOverlayOffset()
    DB.x, DB.y = 0, 0
    RefreshButtons()
end

local function TestAllAbilities()
    DB.testUntil = GetTime() + 8
    RefreshButtons()
end

local function CreateOptionsWindow()
    if OPTIONS_FRAME then return OPTIONS_FRAME end
    local f = CreateFrame("Frame", "FormalizePROClaimOptions", UIParent, "BackdropTemplate")
    f:SetSize(560, 650)
    f:SetPoint("CENTER")
    f:SetFrameStrata("DIALOG")
    f:SetClampedToScreen(true)
    f:SetMovable(true)
    f:EnableMouse(true)
    f:RegisterForDrag("LeftButton")
    f:SetBackdrop({bgFile="Interface\\DialogFrame\\UI-DialogBox-Background", edgeFile="Interface\\DialogFrame\\UI-DialogBox-Border", tile=true, tileSize=32, edgeSize=32, insets={left=11,right=12,top=12,bottom=11}})
    f:SetScript("OnDragStart", f.StartMoving)
    f:SetScript("OnDragStop", f.StopMovingOrSizing)
    local title = f:CreateFontString(nil, "OVERLAY", "GameFontNormalLarge")
    title:SetPoint("TOP", f, "TOP", 0, -18)
    title:SetText("PROClaim2 Settings")
    local close = CreateFrame("Button", nil, f, "UIPanelCloseButton")
    close:SetPoint("TOPRIGHT", f, "TOPRIGHT", -5, -5)

    local scroll = CreateFrame("ScrollFrame", nil, f, "UIPanelScrollFrameTemplate")
    scroll:SetPoint("TOPLEFT", f, "TOPLEFT", 18, -42)
    scroll:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -34, 18)
    local content = CreateFrame("Frame", nil, scroll)
    content:SetSize(500, 1000)
    scroll:SetScrollChild(content)
    local y = -8
    local function label(text, x, yy, font)
        local fs = content:CreateFontString(nil, "OVERLAY", font or "GameFontNormal")
        fs:SetPoint("TOPLEFT", content, "TOPLEFT", x or 4, yy or y)
        fs:SetText(text)
        return fs
    end
    local function section(text)
        y = y - 10
        label(text, 4, y, "GameFontNormalLarge")
        y = y - 28
    end
    local function button(text, x, yy, w, h, fn)
        local b = CreateFrame("Button", nil, content, "UIPanelButtonTemplate")
        b:SetSize(w or 100, h or 24)
        b:SetPoint("TOPLEFT", content, "TOPLEFT", x or 4, yy or y)
        b:SetText(text)
        b:SetScript("OnClick", fn)
        return b
    end
    local choiceRows = {}
    local function RefreshMediaChoiceSelection(choiceType)
        for _, row in ipairs(choiceRows) do
            if not choiceType or row.choiceType == choiceType then
                local selected = row.choiceType ~= nil and DB[row.choiceType] == row.choiceKey
                -- The button itself is the sole source of the displayed choice
                -- state: "Name" or "Name - Selected". This is refreshed from
                -- the saved variable, not from a separately cached marker.
                row:SetText(row.choiceName .. (selected and " - Selected" or ""))
            end
        end
    end
    local function addMediaChoice(text, x, yy, onClick, previewPath, choiceType, choiceKey, sprite)
        local b = CreateFrame("Button", nil, content, "UIPanelButtonTemplate")
        b:SetSize(112, 24)
        b:SetPoint("TOPLEFT", content, "TOPLEFT", x + 5, yy)
        b.choiceType, b.choiceKey = choiceType, choiceKey
        b.choiceName = text
        if b.SetNormalFontObject then b:SetNormalFontObject("GameFontNormalSmall") end
        if b.SetHighlightFontObject then b:SetHighlightFontObject("GameFontHighlightSmall") end
        b:SetText(text)

        -- Art previews occupy the former option-name position beneath the
        -- button. The option name itself sits beneath the preview, where the
        -- old Selected marker used to be. Sound choices intentionally have
        -- no preview or external label: their complete state is in the button.
        if previewPath then
            local preview = content:CreateTexture(nil, "ARTWORK")
            preview:SetSize(40, 40)
            preview:SetPoint("TOP", b, "BOTTOM", 0, -3)
            preview:SetTexture(previewPath)
            if sprite then
                local cols = math.max(1, tonumber(sprite.columns) or 1)
                local rows = math.max(1, tonumber(sprite.rows) or 1)
                preview:SetTexCoord(0, 1 / cols, 0, 1 / rows)
            end
            b.preview = preview

            local name = content:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
            name:SetPoint("TOP", preview, "BOTTOM", 0, -1)
            name:SetSize(122, 13)
            name:SetJustifyH("CENTER")
            name:SetWordWrap(false)
            name:SetText(text)
            b.nameLabel = name
        end

        b:SetScript("OnClick", function(self, mouseButton, down)
            onClick(self, mouseButton, down)
            RefreshMediaChoiceSelection(choiceType)
        end)
        choiceRows[#choiceRows + 1] = b
        return b
    end
    local MEDIA_COLUMNS, MEDIA_CELL_WIDTH, MEDIA_CELL_HEIGHT = 4, 122, 84
    local function mediaGridPosition(index)
        local col = (index - 1) % MEDIA_COLUMNS
        local row = math.floor((index - 1) / MEDIA_COLUMNS)
        return 4 + col * MEDIA_CELL_WIDTH, y - row * MEDIA_CELL_HEIGHT, row
    end
    local function addGlobalCheckbox(kind, item, x, yy)
        local key = kind .. ":" .. item.file
        local initial = DB.mediaGlobal[key]
        if initial == nil then initial = item.global ~= false end
        local cb = CreateFrame("CheckButton", nil, content, "UICheckButtonTemplate")
        cb:SetSize(20, 20)
        cb:SetPoint("TOPLEFT", content, "TOPLEFT", x + 43, yy - 61)
        cb:SetChecked(initial)
        local text = cb:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
        text:SetPoint("LEFT", cb, "RIGHT", 0, 0)
        text:SetText("Global")
        cb:SetScript("OnClick", function(self)
            DB.mediaGlobal[key] = self:GetChecked() and true or false
            for _, frame in pairs(buttonOverlays) do frame._appliedArtChoice = nil end
            RefreshButtons()
        end)
        return cb
    end

    section("Overlay position")
    label("Nudge distance per click:", 4, y)
    local stepValues = {1,5,10,25,50,100}
    local stepX = 180
    local stepButtons = {}
    for _, value in ipairs(stepValues) do
        local b = button(tostring(value) .. " px", stepX, y+5, 52, 23, function()
            DB.nudge = value
            f:RefreshControls()
        end)
        stepButtons[value] = b
        stepX = stepX + 55
    end
    y = y - 34
    label("Nudge overlay position:", 4, y)
    local function drawArrow(buttonFrame, direction)
        local function bar(w, h, px, py, rotation)
            local t = buttonFrame:CreateTexture(nil, "OVERLAY")
            t:SetTexture("Interface\\Buttons\\WHITE8X8")
            t:SetVertexColor(0.92, 0.95, 1, 1)
            t:SetSize(w, h)
            t:SetPoint("CENTER", buttonFrame, "CENTER", px, py)
            if rotation then t:SetRotation(rotation) end
        end
        local angle = math.pi / 4
        if direction == "LEFT" then
            bar(13, 3, 1, 0); bar(8, 3, -5, 4, angle); bar(8, 3, -5, -4, -angle)
        elseif direction == "RIGHT" then
            bar(13, 3, -1, 0); bar(8, 3, 5, 4, -angle); bar(8, 3, 5, -4, angle)
        elseif direction == "UP" then
            bar(3, 13, 0, -1); bar(3, 8, -4, 5, -angle); bar(3, 8, 4, 5, angle)
        else
            bar(3, 13, 0, 1); bar(3, 8, -4, -5, angle); bar(3, 8, 4, -5, -angle)
        end
    end
    local nudges = {
        {"LEFT",-1,0,8},{"UP",0,1,48},{"DOWN",0,-1,88},{"RIGHT",1,0,128},
    }
    for _, n in ipairs(nudges) do
        local b = button("", n[4], y-20, 34, 26, function() NudgeOverlay(n[2], n[3]) end)
        drawArrow(b, n[1])
    end
    y = y - 56
    local testButton = button("Test", 4, y, 220, 26, function() TestAllAbilities() end)
    y = y - 34
    button("Reset offset", 130, y+5, 180, 24, function()
        ResetOverlayOffset()
        f:RefreshControls()
    end)
    y = y - 32
    label("Overlay size:", 4, y)
    local sizeText = label(tostring(math.floor(tonumber(DB.overlaySize) or 100)) .. "%", 320, y+2)
    local overlaySize = CreateFrame("Slider", nil, content, "OptionsSliderTemplate")
    overlaySize:SetPoint("TOPLEFT", content, "TOPLEFT", 4, y-18)
    overlaySize:SetWidth(280); overlaySize:SetHeight(18)
    overlaySize:SetMinMaxValues(20,200); overlaySize:SetValueStep(5); overlaySize:SetObeyStepOnDrag(true)
    if overlaySize.Low then overlaySize.Low:SetText("20%") end
    if overlaySize.High then overlaySize.High:SetText("200%") end
    overlaySize:SetScript("OnValueChanged", function(_, value)
        DB.overlaySize = math.max(20, math.min(200, value))
        sizeText:SetText(tostring(math.floor(value+0.5)) .. "%")
        RefreshButtons()
    end)
    y = y - 66
    section("Notification opacity")
    local opacityText = label("100%", 320, y+2)
    local opacity = CreateFrame("Slider", nil, content, "OptionsSliderTemplate")
    opacity:SetPoint("TOPLEFT", content, "TOPLEFT", 4, y)
    opacity:SetWidth(280); opacity:SetHeight(18)
    opacity:SetMinMaxValues(0,100); opacity:SetValueStep(5); opacity:SetObeyStepOnDrag(true)
    if opacity.Low then opacity.Low:SetText("0%") end
    if opacity.High then opacity.High:SetText("100%") end
    opacity:SetScript("OnValueChanged", function(_, value)
        DB.opacity = math.max(0, math.min(1, value/100))
        opacityText:SetText(tostring(math.floor(value+0.5)) .. "%")
        for _, frame in pairs(buttonOverlays) do
            if frame.overlayArt then frame.overlayArt:SetAlpha(DB.opacity) end
            if frame.border then frame.border:SetAlpha(DB.opacity) end
        end
    end)
    y = y - 42

    section("Custom art")
    label("Preview shows the overlay that will be applied to the affected ability icon:", 4, y)
    y = y - 54
    local artIndex = 1
    local function addArtChoice(text, choice, previewPath, description, sprite, mediaItem)
        local x, yy = mediaGridPosition(artIndex)
        addMediaChoice(text, x, yy, function()
            DB.artChoice = choice
            for _, frame in pairs(buttonOverlays) do
                frame._appliedArtChoice = nil
            end
            RefreshButtons()
        end, previewPath, "artChoice", choice, sprite)
        if mediaItem then addGlobalCheckbox("art", mediaItem, x, yy) end
        artIndex = artIndex + 1
    end
    -- None intentionally has no artwork preview. Default previews the real
    -- action-button border overlay; custom entries preview their actual art.
    addArtChoice("None", "none", nil, "Affected ability icon only; no overlay")
    addArtChoice("Default", "default", "Interface\\Buttons\\UI-ActionButton-Border", "Animated default border overlay")
    for _, item in ipairs(customArtCatalog) do
        local previewPath = ART_ROOT .. item.file
        addArtChoice(item.name, "custom:" .. item.file, previewPath, item.description or item.name, item.sprite, item)
    end
    local artRows = math.ceil((artIndex - 1) / MEDIA_COLUMNS)
    y = y - artRows * MEDIA_CELL_HEIGHT - 12
    if #customArtCatalog == 0 then
        label("No custom art entries registered. See ADDON.CustomArtFiles / CustomMedia.", 8, y, "GameFontHighlightSmall")
        y = y - 22
    end

    section("Custom sounds")
    label("Choose the sound played when a proc becomes active:", 4, y)
    y = y - 54
    local soundIcon = "Interface\\Icons\\INV_Misc_Bell_01"
    local soundIndex = 1
    local function addSoundChoice(text, choice, description, playOnSelect, mediaItem)
        local x, yy = mediaGridPosition(soundIndex)
        addMediaChoice(text, x, yy, function()
            DB.soundChoice = choice
            if playOnSelect then PlayProcSound(0) end
        end, soundIcon, "soundChoice", choice)
        if mediaItem then addGlobalCheckbox("sound", mediaItem, x, yy) end
        soundIndex = soundIndex + 1
    end
    addSoundChoice("None", "none", "No sound")
    addSoundChoice("Default", "default", "Default raid-warning sound", true)
    for _, item in ipairs(customSoundCatalog) do
        addSoundChoice(item.name, "custom:" .. item.file, item.description or item.name, true, item)
    end
    y = y - math.ceil((soundIndex - 1) / MEDIA_COLUMNS) * MEDIA_CELL_HEIGHT - 12
    if #customSoundCatalog == 0 then
        label("No custom sound entries registered. See ADDON.CustomSoundFiles / CustomMedia.", 8, y, "GameFontHighlightSmall")
        y = y - 22
    end

    section("Minimap button")
    local minimapToggle = button(DB.minimap.hide and "Show minimap button" or "Hide minimap button", 4, y, 190, 25, function()
        DB.minimap.hide = not DB.minimap.hide
        if DBICON then
            if DB.minimap.hide then SafeCall(DBICON.Hide, DBICON, "Formalize PROClaim") else SafeCall(DBICON.Show, DBICON, "Formalize PROClaim") end
        elseif MINIMAP_BUTTON then
            MINIMAP_BUTTON:SetShown(not DB.minimap.hide)
        end
        f:RefreshControls()
    end)
    y = y - 34
    label("Minimap shape is read from GetMinimapShape() when available; the fallback button adjusts to round, square and corner/side shapes.", 4, y, "GameFontHighlightSmall")
    y = y - 32

    content:SetHeight(math.max(900, -y + 40))
    f.RefreshControls = function()
        overlaySize:SetValue(tonumber(DB.overlaySize) or 100)
        sizeText:SetText(tostring(math.floor(tonumber(DB.overlaySize) or 100)) .. "%")
        minimapToggle:SetText(DB.minimap.hide and "Show minimap button" or "Hide minimap button")
        for value, b in pairs(stepButtons) do
            b:SetAlpha(DB.nudge == value and 1 or 0.55)
        end
        opacity:SetValue((DB.opacity or 1)*100)
        opacityText:SetText(tostring(math.floor((DB.opacity or 1)*100+0.5)) .. "%")
        RefreshMediaChoiceSelection()
    end
    -- Rebuild the displayed marker from the current saved-variable values.
    -- No cached state: external changes and direct clicks are both reflected.
    f.RefreshMediaChoiceSelection = RefreshMediaChoiceSelection
    f:Hide()
    OPTIONS_FRAME = f
    return f
end

local function ToggleOptions()
    BuildMediaCatalogs()
    local f = CreateOptionsWindow()
    if f:IsShown() then f:Hide() else f:Show(); f:Raise(); f:RefreshControls() end
end

local function MinimapShape()
    local shape = type(GetMinimapShape) == "function" and SafeCall(GetMinimapShape) or "ROUND"
    if type(shape) ~= "string" then return "ROUND" end
    return shape
end

local MINIMAP_SHAPES = {
    ["ROUND"]={true,true,true,true}, ["SQUARE"]={false,false,false,false},
    ["CORNER-TOPLEFT"]={true,false,false,false}, ["CORNER-TOPRIGHT"]={false,false,true,false},
    ["CORNER-BOTTOMLEFT"]={false,true,false,false}, ["CORNER-BOTTOMRIGHT"]={false,false,false,true},
    ["SIDE-LEFT"]={true,true,false,false}, ["SIDE-RIGHT"]={false,false,true,true},
    ["SIDE-TOP"]={true,false,true,false}, ["SIDE-BOTTOM"]={false,true,false,true},
    ["TRICORNER-TOPLEFT"]={true,true,true,false}, ["TRICORNER-TOPRIGHT"]={true,false,true,true},
    ["TRICORNER-BOTTOMLEFT"]={true,true,false,true}, ["TRICORNER-BOTTOMRIGHT"]={false,true,true,true},
}

local function PositionMinimapButton(button)
    if not button or not Minimap then return end
    -- Minimap-button collectors may reparent this conventional named child
    -- into their own container. Once detached, leave its position entirely
    -- under the collecting addon's control instead of snapping it back.
    if button.GetParent and button:GetParent() ~= Minimap then return end
    local angle = math.rad(tonumber(DB.minimapPos) or 220)
    local x, y = math.cos(angle), math.sin(angle)
    local quadrant = 1
    if x < 0 then quadrant = quadrant + 1 end
    if y > 0 then quadrant = quadrant + 2 end
    local shape = MINIMAP_SHAPES[MinimapShape()] or MINIMAP_SHAPES.ROUND
    if shape[quadrant] then
        x, y = x * 80, y * 80
    else
        local radius = 103.13708498985
        x = math.max(-80, math.min(x * radius, 80))
        y = math.max(-80, math.min(y * radius, 80))
    end
    button:ClearAllPoints()
    button:SetPoint("CENTER", Minimap, "CENTER", x, y)
end

local function CreateFallbackMinimapButton()
    if MINIMAP_BUTTON or not Minimap then return end
    local b = CreateFrame("Button", "FormalizePROClaimMinimapButton", Minimap)
    b:SetSize(31,31); b:SetFrameStrata("MEDIUM"); b:SetFrameLevel(8)
    b:RegisterForClicks("anyUp"); b:RegisterForDrag("LeftButton")
    b:SetHighlightTexture("Interface\\Minimap\\UI-Minimap-ZoomButton-Highlight")
    local ring = b:CreateTexture(nil,"OVERLAY")
    ring:SetSize(53,53); ring:SetTexture("Interface\\Minimap\\MiniMap-TrackingBorder"); ring:SetPoint("TOPLEFT")
    local icon = b:CreateTexture(nil,"ARTWORK")
    icon:SetSize(20,20); icon:SetPoint("TOPLEFT",7,-5)
    icon:SetTexture(SpellTexture(401736) or "Interface\\Icons\\ability_mage_missilebarrage")
    icon:SetTexCoord(0.05,0.95,0.05,0.95)
    b.icon = icon
    b:SetScript("OnClick", function() ToggleOptions() end)
    b:SetScript("OnEnter", function(self)
        if GameTooltip then
            GameTooltip:SetOwner(self,"ANCHOR_LEFT")
            GameTooltip:SetText("PROClaim2")
            GameTooltip:AddLine("Click to open settings",1,1,1)
            GameTooltip:Show()
        end
    end)
    b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    b:SetScript("OnDragStart", function(self)
        self:SetScript("OnUpdate", function(button)
            local mx,my = Minimap:GetCenter()
            local px,py = GetCursorPosition()
            local scale = Minimap:GetEffectiveScale()
            px,py = px/scale,py/scale
            DB.minimapPos = math.deg(math.atan2(py-my,px-mx)) % 360
            DB.minimap.minimapPos = DB.minimapPos
            PositionMinimapButton(button)
        end)
    end)
    b:SetScript("OnDragStop", function(self) self:SetScript("OnUpdate",nil) end)
    MINIMAP_BUTTON = b
    PositionMinimapButton(b)
    b:SetShown(not DB.minimap.hide)
end

function ADDON.InitializeOptionsUI()
    BuildMediaCatalogs()
    RefreshButtons()
end

function ADDON.InitializeMinimapButton()
    if ADDON._minimapInitialized then return end
    ADDON._minimapInitialized = true
    local icon = SpellTexture(401736) or "Interface\\Icons\\ability_mage_missilebarrage"
    if LibStub then
        local ldbOK, ldb = pcall(function() return LibStub("LibDataBroker-1.1", true) end)
        if not ldbOK then ldb = nil end
        if ldb and type(ldb.NewDataObject) == "function" then
            LDB_OBJECT = SafeCall(ldb.NewDataObject, ldb, "Formalize PROClaim", {
                type="launcher", text="PROClaim2", icon=icon,
                OnClick=function() ToggleOptions() end,
                OnTooltipShow=function(tooltip)
                    tooltip:AddLine("PROClaim2")
                    tooltip:AddLine("Click to open settings",1,1,1)
                end,
            })
            ADDON.LDBObject = LDB_OBJECT
        end
        local iconOK, iconLib = pcall(function() return LibStub("LibDBIcon-1.0", true) end)
        DBICON = iconOK and iconLib or nil
        if DBICON and LDB_OBJECT and type(DBICON.Register) == "function" then
            local ok = pcall(DBICON.Register, DBICON, "Formalize PROClaim", LDB_OBJECT, DB.minimap)
            if ok then
                ADDON.DBIcon = DBICON
                if DB.minimap.hide then SafeCall(DBICON.Hide, DBICON, "Formalize PROClaim") end
            else
                DBICON = nil
            end
        end
    end
    -- Keep a conventional Minimap child when LibDBIcon is unavailable. LDB is
    -- also registered when present, allowing broker displays to collect it.
    if not (DBICON and LDB_OBJECT and ADDON.DBIcon) then CreateFallbackMinimapButton() end
end

local eventFrame = CreateFrame("Frame")
for _, event in ipairs({
    "PLAYER_LOGIN","PLAYER_ENTERING_WORLD","SPELLS_CHANGED",
    "SPELL_ACTIVATION_OVERLAY_SHOW","SPELL_ACTIVATION_OVERLAY_HIDE",
    "SPELL_ACTIVATION_OVERLAY_GLOW_SHOW","SPELL_ACTIVATION_OVERLAY_GLOW_HIDE",
    "ACTIONBAR_SLOT_CHANGED","ACTIONBAR_PAGE_CHANGED","ACTIONBAR_UPDATE_USABLE",
    "UPDATE_BONUS_ACTIONBAR","UPDATE_SHAPESHIFT_FORM","UNIT_AURA","PLAYER_TARGET_CHANGED",
    "PLAYER_REGEN_DISABLED","PLAYER_REGEN_ENABLED","SPELL_UPDATE_USABLE",
}) do pcall(eventFrame.RegisterEvent, eventFrame, event) end
if not pcall(eventFrame.RegisterUnitEvent, eventFrame, "UNIT_SPELLCAST_SUCCEEDED", "player") then
    pcall(eventFrame.RegisterEvent, eventFrame, "UNIT_SPELLCAST_SUCCEEDED")
end
if not pcall(eventFrame.RegisterUnitEvent, eventFrame, "UNIT_COMBAT", "player", "target") then
    pcall(eventFrame.RegisterEvent, eventFrame, "UNIT_COMBAT")
end

eventFrame:SetScript("OnEvent", function(_, event, arg1, arg2, arg3)
    if event == "PLAYER_LOGIN" or event == "PLAYER_ENTERING_WORLD" or event == "SPELLS_CHANGED" then
        Start()
    elseif event == "SPELL_ACTIVATION_OVERLAY_SHOW" or event == "SPELL_ACTIVATION_OVERLAY_GLOW_SHOW" then
        arg1 = Clean(arg1)
        if type(arg1)=="number" and not excludedProcIDs[arg1] then
            overlayState[arg1] = true
            local existingProc = procBySpell[arg1]
            if existingProc then expiredLatch[existingProc.key] = nil; if existingProc.duration then procExpiry[existingProc.key] = GetTime() + existingProc.duration end end
            if not procBySpell[arg1] and not procByCDM[arg1] then
                local key = "Overlay:" .. tostring(arg1)
                if not ADDON.procLookup[key] then
                    local proc = {key=key, name=SpellName(arg1) or ("Spell " .. arg1), spellID=arg1,
                        displaySpellID=arg1, spellIDs={arg1}, affectedSpellIDs={arg1}, auto=true}
                    RegisterProc(proc)
                end
            end
            RefreshAll()
        end
    elseif event == "SPELL_ACTIVATION_OVERLAY_HIDE" or event == "SPELL_ACTIVATION_OVERLAY_GLOW_HIDE" then
        arg1 = Clean(arg1)
        if type(arg1)=="number" then
            overlayState[arg1] = nil
            local hiddenProc = procBySpell[arg1]
            if hiddenProc then
                local stillSeen = false
                for _, otherID in ipairs(hiddenProc.spellIDs or {}) do if overlayState[otherID] then stillSeen = true end end
                if not stillSeen then procExpiry[hiddenProc.key] = nil end
            end
            RefreshAll()
        end
    elseif event == "UNIT_SPELLCAST_SUCCEEDED" then
        local unit, spellID = Clean(arg1), Clean(arg3)
        if unit == "player" then HandleCast(spellID) end
    elseif event == "UNIT_COMBAT" then
        HandleUnitCombat(Clean(arg1), Clean(arg2), Clean(arg3))
    elseif event == "PLAYER_REGEN_DISABLED" then
        -- Do not attempt to enumerate aura data while Forever marks it secret.
        AuraScan(); CooldownManagerScan(); RefreshAll()
    elseif event == "PLAYER_REGEN_ENABLED" or event == "UNIT_AURA" or event == "PLAYER_TARGET_CHANGED" then
        AuraScan(); CooldownManagerScan(); RefreshAll()
    else
        CooldownManagerScan(); RefreshAll()
    end
end)

eventFrame:SetScript("OnUpdate", function(_, dt)
    lastScan = lastScan + dt
    if lastScan < SCAN_INTERVAL then return end
    lastScan = 0
    CooldownManagerScan()
    if MINIMAP_BUTTON and MINIMAP_BUTTON:GetParent() == Minimap then
        PositionMinimapButton(MINIMAP_BUTTON)
    end
    AuraScan()
    -- Native overlays are also polled in case the client omitted an event.
    for id in pairs(procBySpell) do
        if IsSpellOverlayed(id) then overlayState[id] = true else overlayState[id] = nil end
    end
    RefreshAll()
end)

local function Command(message)
    message = (message or ""):lower():match("^%s*(.-)%s*$")
    if message == "toast" and S.Config then
        S.Config.Set("proclaim.toast", not ToastsOn())
        print("PROClaim2: toasts " .. (ToastsOn() and "on" or "off") .. ".")
        RefreshAll()
    elseif message == "test" then
        TestAllAbilities()
        print("PROClaim2: overlay test active for 8 seconds.")
    elseif message == "check" then
        print("PROClaim2: class=" .. tostring(playerClass) .. "; built-in proc definitions=" .. tostring((function() local n=0 for _ in pairs(ADDON.procLookup or {}) do n=n+1 end return n end)()))
        print("PROClaim2: native overlay detection=enabled; aura scan=out of combat; Cooldown Manager scan=Tracked Buffs/Tracked Bars only.")
        print("PROClaim2: known consumed-by spells clear their proc; duration fallback and CDM state polling clear expired procs.")
        print("PROClaim2: combat aura secrecy still limits procs without a native overlay or tracked Cooldown Manager icon.")
        print("PROClaim2: /proclaim opens settings; /proclaim test checks overlay visuals; /proclaim check reports detection coverage.")
    else
        ToggleOptions()
    end
end

-- Formalize: /formalize proclaim, and /proclaim when nothing else has it
ADDON.Command = Command
if not SlashCmdList.PROCLAIM2 then
    SLASH_PROCLAIM21 = "/proclaim"
    SlashCmdList.PROCLAIM2 = Command
end
if S.AddCommand then
    S.AddCommand({ "proclaim", "procs" }, "proc highlights: settings (test, check, toast)", Command)
end
ADDON.Start, ADDON.RefreshAll, ADDON.active, ADDON.overlayState = Start, RefreshAll, active, overlayState
ADDON.buttonOverlays = buttonOverlays
ADDON.ProcAffectsSpell = ProcAffectsSpell
