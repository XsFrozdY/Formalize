-- Formalize: ignored quests (checklist 4.9 "Ignore quests", U1 9.6). Native: works without any design.
-- From a quest's right-click menu a quest is ignored globally (every character, existing and
-- future) or on this character only. An ignored quest:
--   * is left out of Formalize's quest lists,
--   * is declined when the game offers it (the quest window), and skipped by auto accept,
--   * gets a row in the settings (section Quests: "Ignore <title>"); unticking it stops ignoring.
-- Kept in FormalizeDB.questIgnore = { global = { [key] = title }, chars = { ["Name - Realm"] = {...} } },
-- key = "id:<questID>" when the game gives the ID, else "t:<title>".
local S = Formalize
local I = {}
S.QuestIgnore = I
local C = S.Config

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b = pcall(fn, ...)
    if ok then return a, b end
end
local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end

function I.CharKey()
    local name, realm = Call(UnitName, "player"), Call(GetRealmName)
    return tostring(name or "?") .. " - " .. tostring(realm or "?")
end

local function Store()
    if type(FormalizeDB) ~= "table" then return nil end
    local q = FormalizeDB.questIgnore
    if type(q) ~= "table" then q = { global = {}, chars = {} }; FormalizeDB.questIgnore = q end
    q.global = q.global or {}
    q.chars = q.chars or {}
    return q
end
local function Mine(create)
    local q = Store()
    if not q then return nil end
    local k = I.CharKey()
    if create and not q.chars[k] then q.chars[k] = {} end
    return q.chars[k]
end

function I.Key(id, title)
    id = tonumber(id)
    if id and id > 0 then return "id:" .. id end
    if type(title) == "string" and title ~= "" then return "t:" .. title end
end

-- The setting row for one ignored quest (scope "global" or "char").
local function SettingKey(scope, key) return "quests.ignore." .. scope .. "." .. key end
local function DefineRow(scope, key, title)
    if not C then return end
    local sk = SettingKey(scope, key)
    local first = C.Def(sk) == nil
    C.Define(sk, { kind = "bool", default = true, section = "quests", combat = true,
        label = "Ignore \"" .. tostring(title) .. "\"" .. (scope == "global" and " (all characters)" or " (this character)") })
    if first then
        C.OnChange(sk, function(on)
            if on == false then I.Unignore(scope, key) else I.Restore(scope, key, title) end
        end)
    end
end

-- Is this quest ignored (globally or on this character)? By ID or title.
function I.IsIgnored(idOrTitle, title)
    local q = Store()
    if not q then return false end
    local mine = Mine(false) or {}
    local keys = {}
    if type(idOrTitle) == "number" or tonumber(idOrTitle) then keys[#keys + 1] = I.Key(idOrTitle) end
    local t = type(idOrTitle) == "string" and not tonumber(idOrTitle) and idOrTitle or title
    if type(t) == "string" and not IsSecret(t) then
        keys[#keys + 1] = "t:" .. t
        -- an entry kept by ID also matches its title
        for k, v in pairs(q.global) do if v == t then return true end end
        for k, v in pairs(mine) do if v == t then return true end end
    end
    for _, k in ipairs(keys) do if q.global[k] or mine[k] then return true end end
    return false
end

function I.Ignore(scope, id, title)
    local key = I.Key(id, title)
    if not key then return false end
    local list = scope == "global" and (Store() or {}).global or Mine(true)
    if not list then return false end
    list[key] = title or key
    DefineRow(scope, key, title or key)
    if C then C.Set(SettingKey(scope, key), true) end
    S.Print("Ignoring \"" .. tostring(title or key) .. "\"" .. (scope == "global" and " on every character." or " on this character."))
    I.Changed()
    return true
end

function I.Unignore(scope, key)
    local q = Store()
    if not q then return end
    local list = scope == "global" and q.global or Mine(false)
    if list and list[key] then
        local title = list[key]
        list[key] = nil
        S.Print("No longer ignoring \"" .. tostring(title) .. "\".")
        I.lastRemoved = { scope = scope, key = key, title = title }
        I.Changed()
    end
end

function I.Restore(scope, key, title)
    local q = Store()
    if not q then return end
    local list = scope == "global" and q.global or Mine(true)
    if list and not list[key] then list[key] = title or key; I.Changed() end
end

-- Quest lists rebuild; the settings window shows the new rows.
function I.Changed()
    local W = S.Widgets
    for _, st in ipairs(W and W.questLists or {}) do if st.rebuild then pcall(st.rebuild) end end
    if S.Settings and S.Settings.Refresh then pcall(S.Settings.Refresh) end
end

-- Rows for every ignored quest, once the saved settings are read.
function I.DefineAll()
    local q = Store()
    if not q then return end
    for k, t in pairs(q.global) do DefineRow("global", k, t) end
    for k, t in pairs(Mine(false) or {}) do DefineRow("char", k, t) end
end

local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_LOGIN")
ev:RegisterEvent("QUEST_DETAIL")
ev:SetScript("OnEvent", function(_, event)
    if event == "PLAYER_LOGIN" then pcall(I.DefineAll)
    elseif event == "QUEST_DETAIL" then
        local id, title = Call(GetQuestID), Call(GetTitleText)
        if I.IsIgnored(id, title) then
            Call(DeclineQuest)
            I.declined = (I.declined or 0) + 1
        end
    end
end)
