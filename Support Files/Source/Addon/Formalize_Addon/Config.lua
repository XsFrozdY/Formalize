-- Formalize: the settings registry (S.Config).
--
-- Every file defines the settings it owns at load time and reacts to changes:
--   S.Config.Define("chat.fade", { default = true, kind = "bool", label = "Fade old messages", section = "chat" })
--   S.Config.OnChange("chat.fade", function(value, key) ... end)      -- "*" = any key
--   S.Config.Get("chat.fade")  /  S.Config.Set("chat.fade", false)
-- kind = "bool" | "number" (min, max, step) | "choice" (choices = { { value =, label = }, ... }) | "string".
-- combat = true lets a setting change in combat; every other setting waits for the player to leave combat.
--
-- Values are saved in FormalizeDB.config: profiles[<profile name>] = { key = value }, and
-- chars["<name> - <realm>"] = the profile that character uses (by default its own, named after it),
-- so every character has its own settings unless it picks another profile.
-- Keys nobody defined (a design may bind a control to a key of a newer Formalize) are kept as plain values.

local S = Formalize
local C = {}
S.Config = C

local defs = {}        -- key -> definition
local order = {}       -- keys in definition order
local listeners = {}   -- key -> { fn, ... }
local early = {}       -- values set before the saved variables were loaded
-- What the designs in use say (checklist 0.8): their starting value for a setting, and the
-- settings they fixed ("Locked by the designer": the player can't change them).
local designValues = {}   -- key -> the design's starting value
local locks = {}          -- key -> the design that fixed it
local Fire                -- (below)

---------------------------------------------------------------------------
-- Storage
---------------------------------------------------------------------------
local function CharKey()
    local name = UnitName and UnitName("player")
    if type(name) ~= "string" or name == "" or name == UNKNOWNOBJECT then return nil end
    local realm = GetRealmName and GetRealmName() or nil
    if type(realm) ~= "string" or realm == "" then return name end
    return name .. " - " .. realm
end
C.CharKey = CharKey

local function Root()
    if type(FormalizeDB) ~= "table" then return nil end
    local r = FormalizeDB.config
    if type(r) ~= "table" then
        r = {}
        FormalizeDB.config = r
    end
    if type(r.profiles) ~= "table" then r.profiles = {} end
    if type(r.chars) ~= "table" then r.chars = {} end
    return r
end

-- The name of the profile this character uses (nil before the saved variables are loaded).
function C.ProfileName()
    local r, ck = Root(), CharKey()
    if not r or not ck then return nil end
    local p = r.chars[ck]
    if type(p) ~= "string" or p == "" then
        -- (the game doesn't always tell the realm, or a surname in its place: still the same character with its settings)
        local name = UnitName("player")
        p = r.chars[name]
        if ck == name then
            local one, more
            for k, v in pairs(r.chars) do
                if type(k) == "string" and k:sub(1, #name + 3) == name .. " - " then more, one = one ~= nil, one or v end
            end
            if one and not more then p = one end
        end
        if type(p) == "string" and p ~= "" and type(r.profiles[p]) == "table" then
            r.chars[ck] = p
            return p
        end
        p = ck
        r.chars[ck] = p
    end
    return p
end

-- The table of stored values of this character's profile. Settings are asked for many times in every frame, so the
-- last answer is kept, and used as long as it is still the same character, profile and table.
local kept = {}
local function Values()
    local db = FormalizeDB
    local r = kept.values and type(db) == "table" and db.config
    if r and r == kept.root and type(r.chars) == "table" and r.chars[kept.char] == kept.profile and type(r.profiles) == "table"
        and r.profiles[kept.profile] == kept.values and next(early) == nil
        and UnitName and UnitName("player") == kept.name and (GetRealmName and GetRealmName() or nil) == kept.realm then return kept.values end
    kept.values = nil
    local r, pn = Root(), C.ProfileName()
    if not r or not pn then return early end
    local v = r.profiles[pn]
    if type(v) ~= "table" then
        v = {}
        r.profiles[pn] = v
    end
    if next(early) then
        for k, x in pairs(early) do if v[k] == nil then v[k] = x end end
        early = {}
    end
    kept.root, kept.char, kept.profile, kept.values = r, CharKey(), pn, v
    kept.name, kept.realm = UnitName and UnitName("player"), GetRealmName and GetRealmName() or nil
    return v
end

---------------------------------------------------------------------------
-- Definitions and values
---------------------------------------------------------------------------
local KINDS = { bool = true, number = true, choice = true, string = true }

function C.Define(key, spec)
    if type(key) ~= "string" or key == "" then error("Usage: Formalize.Config.Define(key, spec)", 2) end
    spec = type(spec) == "table" and spec or {}
    local d = {}
    for k, v in pairs(spec) do d[k] = v end
    d.key = key
    if not KINDS[d.kind] then
        local t = type(d.default)
        if t == "boolean" then d.kind = "bool"
        elseif t == "number" then d.kind = "number"
        elseif type(d.choices) == "table" then d.kind = "choice"
        else d.kind = "string" end
    end
    if d.kind == "choice" then
        local list = {}
        for _, c in ipairs(type(d.choices) == "table" and d.choices or {}) do
            if type(c) == "table" and c.value ~= nil then
                list[#list + 1] = { value = c.value, label = tostring(c.label or c.value) }
            elseif type(c) ~= "table" and c ~= nil then
                list[#list + 1] = { value = c, label = tostring(c) }
            end
        end
        d.choices = list
        if d.default == nil and list[1] then d.default = list[1].value end
    elseif d.kind == "number" then
        d.min, d.max, d.step = tonumber(d.min), tonumber(d.max), tonumber(d.step)
        d.default = tonumber(d.default) or d.min or 0
    elseif d.kind == "bool" then
        d.default = d.default == true
    end
    d.label = d.label or key
    if not defs[key] then order[#order + 1] = key end
    defs[key] = d
    return d
end

function C.Def(key) return defs[key] end

-- Every defined key (optionally only one section), in definition order.
function C.Keys(section)
    local out = {}
    for _, k in ipairs(order) do
        if section == nil or defs[k].section == section then out[#out + 1] = k end
    end
    return out
end

-- value -> ok, the value as the setting stores it
local function Normalize(d, v)
    if d.kind == "bool" then
        if v == true or v == 1 or v == "1" or v == "true" or v == "on" then return true, true end
        if v == false or v == 0 or v == "0" or v == "false" or v == "off" or v == nil then return true, false end
        return false
    elseif d.kind == "number" then
        local n = tonumber(v)
        if not n or n ~= n then return false end
        if d.step and d.step > 0 then
            local base = d.min or 0
            n = base + math.floor((n - base) / d.step + 0.5) * d.step
            n = tonumber(string.format("%.4f", n)) or n
        end
        if d.min and n < d.min then n = d.min end
        if d.max and n > d.max then n = d.max end
        return true, n
    elseif d.kind == "choice" then
        for _, c in ipairs(d.choices) do
            if c.value == v or tostring(c.value) == tostring(v) then return true, c.value end
        end
        return false
    end
    if v == nil then return false end
    return true, tostring(v)
end
C.Normalize = Normalize

-- The starting value: the design's (when one set it), else the setting's own default.
function C.DesignDefault(key)
    local d = defs[key]
    local v = designValues[key]
    if v ~= nil then
        if not d then return v end
        local ok, nv = Normalize(d, v)
        if ok then return nv end
    end
    return d and d.default
end

-- The design that fixed this setting, or nil.
function C.Locked(key) return locks[key] end

-- Did the player change it from its starting value (so "Reset" has something to do)?
function C.Changed(key)
    if locks[key] then return false end
    local v = Values()[key]
    if v == nil then return false end
    return C.Get(key) ~= C.DesignDefault(key)
end

-- The designs in use set their starting values and locks (Defaults.lua collects them).
function C.SetDesignValues(values, fixed)
    local before = {}
    for _, k in ipairs(order) do before[k] = C.Get(k) end
    for k in pairs(designValues) do if before[k] == nil then before[k] = C.Get(k) end end
    for k in pairs(locks) do if before[k] == nil then before[k] = C.Get(k) end end
    designValues = type(values) == "table" and values or {}
    locks = type(fixed) == "table" and fixed or {}
    local keys = {}
    for k in pairs(before) do keys[#keys + 1] = k end
    for k in pairs(designValues) do if before[k] == nil then keys[#keys + 1] = k end end
    for _, k in ipairs(keys) do
        local now = C.Get(k)
        if now ~= before[k] then Fire(k, now) end
    end
end

function C.Get(key)
    local d = defs[key]
    if locks[key] then return C.DesignDefault(key) end
    local v = Values()[key]
    if v ~= nil then
        if not d then return v end
        local ok, nv = Normalize(d, v)
        if ok then return nv end
    end
    return C.DesignDefault(key)
end

-- Has a value been chosen for this key (saved), rather than the default?
function C.IsSet(key)
    return Values()[key] ~= nil
end

-- Every value the player chose (a copy), for the Designer's "Import from game".
function C.Chosen()
    local out = {}
    for k, v in pairs(Values()) do out[k] = v end
    return out
end

Fire = function(key, value)
    for _, fn in ipairs(listeners[key] or {}) do
        local ok, err = pcall(fn, value, key)
        if not ok then S.Debug("Setting " .. key .. ": " .. tostring(err)) end
    end
    for _, fn in ipairs(listeners["*"] or {}) do
        local ok, err = pcall(fn, value, key)
        if not ok then S.Debug("Setting " .. key .. ": " .. tostring(err)) end
    end
end

local pending, pendingQueued = {}, false   -- changes made in combat, set when it ends
-- Is the setting pending (changed in combat, waiting)?
function C.Pending(key) return pending[key] ~= nil end

local function CombatBlocked(d)
    if InCombatLockdown and InCombatLockdown() and not (d and d.combat) then
        S.Print("That setting can't be changed in combat.")
        return true
    end
    return false
end

-- Sets a value (validated). Returns true when it was accepted.
function C.Set(key, value)
    if type(key) ~= "string" or key == "" then return false end
    local d = defs[key]
    local nv = value
    if d then
        local ok, v = Normalize(d, value)
        if not ok then return false end
        nv = v
    end
    if locks[key] then
        S.Print("That setting is locked by the designer of " .. tostring(locks[key]) .. ".")
        return false
    end
    if InCombatLockdown and InCombatLockdown() and not (d and d.combat) then
        -- not marked safe for combat: it waits for the end of combat, then is set (the last wins)
        pending[key] = { nv }
        if not pendingQueued then
            pendingQueued = true
            S.AfterCombat(function()
                pendingQueued = false
                local list = pending
                pending = {}
                for k, v in pairs(list) do C.Set(k, v[1]) end
            end)
        end
        S.Print("That setting changes when combat ends.")
        return true, "after combat"
    end
    local old = C.Get(key)
    Values()[key] = nv
    if old ~= nv then Fire(key, C.Get(key)) end
    return true
end

-- Back to the default (keys = list, or nil for every key of this profile).
function C.Reset(keys)
    local vals = Values()
    if keys == nil then
        keys = {}
        for k in pairs(vals) do keys[#keys + 1] = k end
    end
    for _, key in ipairs(keys) do
        if not CombatBlocked(defs[key]) and vals[key] ~= nil then
            local old = C.Get(key)
            vals[key] = nil
            local new = C.Get(key)
            if old ~= new then Fire(key, new) end
        end
    end
end

function C.OnChange(key, fn)
    if type(fn) ~= "function" then return end
    key = key or "*"
    listeners[key] = listeners[key] or {}
    table.insert(listeners[key], fn)
end

-- Text for a value: the choice's label, "On"/"Off", or the number.
function C.Label(key, value)
    local d = defs[key]
    if value == nil then value = C.Get(key) end
    if not d then
        if type(value) == "boolean" then return value and "On" or "Off" end
        return value == nil and "" or tostring(value)
    end
    if d.kind == "bool" then return value and "On" or "Off" end
    if d.kind == "choice" then
        for _, c in ipairs(d.choices) do
            if c.value == value or tostring(c.value) == tostring(value) then return c.label end
        end
        return tostring(value or "")
    end
    if d.kind == "number" then
        local n = tonumber(value) or 0
        if d.format == "percent" then return string.format("%d%%", math.floor(n * 100 + 0.5)) end
        if type(d.format) == "function" then
            local ok, s = pcall(d.format, n)
            if ok and s then return tostring(s) end
        end
        if n == math.floor(n) then return tostring(math.floor(n)) end
        local s = string.format("%.2f", n):gsub("0+$", ""):gsub("%.$", "")
        return s
    end
    return tostring(value or "")
end

-- Every choice of a key: { { value =, label = }, ... } (a copy).
function C.Choices(key)
    local d = defs[key]
    local out = {}
    if d and d.kind == "choice" then
        for i, c in ipairs(d.choices) do out[i] = { value = c.value, label = c.label } end
    elseif d and d.kind == "bool" then
        out = { { value = true, label = "On" }, { value = false, label = "Off" } }
    end
    return out
end

---------------------------------------------------------------------------
-- Snapshots (the Cancel button) and profiles
---------------------------------------------------------------------------
function C.Snapshot()
    local copy = {}
    for k, v in pairs(Values()) do copy[k] = v end
    return copy
end

-- Puts every value back as it was in the snapshot.
function C.Restore(snap)
    if type(snap) ~= "table" then return end
    if InCombatLockdown and InCombatLockdown() then
        S.Print("Settings can't be changed in combat.")
        return
    end
    local vals = Values()
    local keys = {}
    for k in pairs(vals) do keys[k] = true end
    for k in pairs(snap) do keys[k] = true end
    for k in pairs(keys) do
        if vals[k] ~= snap[k] then
            local old = C.Get(k)
            vals[k] = snap[k]
            local new = C.Get(k)
            if old ~= new then Fire(k, new) end
        end
    end
end

function C.Profiles()
    local r = Root()
    local out = {}
    if not r then return out end
    for name in pairs(r.profiles) do out[#out + 1] = name end
    table.sort(out)
    return out
end

-- This character uses profile `name` from now on (a new profile starts as a copy of the current one).
function C.UseProfile(name)
    name = tostring(name or "")
    if name == "" then return false end
    if InCombatLockdown and InCombatLockdown() then
        S.Print("You can't change profiles in combat.")
        return false
    end
    local r, ck = Root(), CharKey()
    if not r or not ck then return false end
    local before = {}
    local seen = {}
    for _, k in ipairs(order) do before[k] = C.Get(k); seen[k] = true end
    for k in pairs(Values()) do if not seen[k] then before[k] = C.Get(k); seen[k] = true end end
    if type(r.profiles[name]) ~= "table" then r.profiles[name] = C.Snapshot() end
    r.chars[ck] = name
    for k in pairs(r.profiles[name]) do seen[k] = true end
    for k in pairs(seen) do
        local now = C.Get(k)
        if now ~= before[k] then Fire(k, now) end
    end
    S.Print("Now using the settings profile '" .. name .. "'.")
    return true
end

---------------------------------------------------------------------------
-- The settings this file's owner (general, action bars, raid frames) defines
---------------------------------------------------------------------------
C.Define("general.scale", { kind = "number", default = 1, min = 0.5, max = 1.5, step = 0.05, format = "percent",
    label = "Scale", section = "general" })
C.Define("general.opacity", { kind = "number", default = 1, min = 0.2, max = 1, step = 0.05, format = "percent",
    label = "Opacity", section = "general" })
C.Define("actionbars.activation", { kind = "choice", default = "down", label = "Key Action: a key on an action bar acts", section = "actionbars",
    choices = { { value = "down", label = "On press" }, { value = "up", label = "On release" },
        { value = "both", label = "On both" } } })
C.Define("actionbars.showgrid", { kind = "bool", default = false, label = "Show empty buttons", section = "actionbars",
    combat = true })
C.Define("actionbars.hotkeys", { kind = "bool", default = true, label = "Show key bindings", section = "actionbars",
    combat = true })
C.Define("actionbars.macronames", { kind = "bool", default = false, label = "Show macro names", section = "actionbars",
    combat = true })
C.Define("actionbars.pressed", { kind = "choice", default = "dark", label = "Pressed feedback", section = "actionbars", combat = true,
    choices = { { value = "dark", label = "25 % darker" }, { value = "dim", label = "Dim" }, { value = "flash", label = "Flash" },
        { value = "none", label = "None" } } })
C.Define("raid.when", { kind = "choice", default = "raid", label = "Raid frames shown", section = "raid",
    choices = { { value = "raid", label = "Only in a raid" }, { value = "always", label = "In a party and in a raid" } } })

C.OnChange("general.scale", function()
    if S.UpdateRootScale then S.UpdateRootScale() end
end)
C.OnChange("general.opacity", function()
    if S.UpdateRootScale then S.UpdateRootScale() end
end)

-- Older saves kept the size of the whole UI in FormalizeDB.globalScale.
local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_LOGIN")
ev:SetScript("OnEvent", function()
    if type(FormalizeDB) ~= "table" then return end
    local old = tonumber(FormalizeDB.globalScale)
    if old and not C.IsSet("general.scale") then
        local vals = Values()
        local ok, v = Normalize(defs["general.scale"], old)
        if ok then vals["general.scale"] = v end
        if S.UpdateRootScale then S.UpdateRootScale() end
    end
end)
