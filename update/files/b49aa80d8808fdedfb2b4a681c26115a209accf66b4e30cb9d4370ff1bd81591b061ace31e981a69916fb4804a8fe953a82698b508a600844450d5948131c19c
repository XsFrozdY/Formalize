-- Formalize: Blizzard's own settings inside Formalize's (checklist 4.14, U1 15.2): the last section
-- of the UI tab. Pick one of the game's pages and its settings are listed as Formalize's own rows.
-- They are read from the game's settings list, so whatever this client has is here. The game's own
-- window still opens as always (and with the button).
--   A setting the game keeps as a console variable is changed there; any other through the game's
-- own setting. Nothing is changed in combat. What the game only offers with a control of its own
-- (key bindings, buttons that open something) stays in its window.
local S = Formalize
local B = {}
S.BlizzardSettings = B
local page = ""

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c = pcall(fn, ...)
    if ok then return a, b, c end
end
local function Method(o, name, ...) if type(o) == "table" and type(o[name]) == "function" then return Call(o[name], o, ...) end end

function B.Open()
    if InCombatLockdown() then S.Print("You can't open the game's settings in combat.") return end
    if type(Settings) == "table" and type(SettingsPanel) == "table" and SettingsPanel.Open then Call(SettingsPanel.Open, SettingsPanel)
    elseif type(InterfaceOptionsFrame_Show) == "function" then Call(InterfaceOptionsFrame_Show)
    elseif type(ToggleGameMenu) == "function" then Call(ToggleGameMenu) end
end

-- The game's pages: { { value, label, category } } (the pages of addons are left out).
function B.Pages()
    local out, seen = {}, {}
    local function add(cat, prefix)
        local name, id = Method(cat, "GetName"), Method(cat, "GetID")
        if type(name) ~= "string" or name == "" or id == nil or seen[id] then return end
        local set = Method(cat, "GetCategorySet")
        if type(Settings) == "table" and type(Settings.CategorySet) == "table" and set ~= nil and set == Settings.CategorySet.AddOns then return end
        seen[id] = true
        out[#out + 1] = { value = tostring(id), label = (prefix or "") .. name, category = cat }
        for _, sub in ipairs(Method(cat, "GetSubcategories") or {}) do add(sub, name .. ": ") end
    end
    for _, cat in ipairs(Method(SettingsPanel, "GetAllCategories") or {}) do
        if not Method(cat, "HasParentCategory") then add(cat) end
    end
    return out
end

local function Options(init, setting)
    local data = type(init.data) == "table" and init.data or {}
    local o = data.options or data.dropdownOptions or data.sliderOptions
    if type(o) == "function" then o = Call(o) end
    return o
end

-- One of the game's settings as a row, or nil when it needs the game's own control.
function B.Row(init)
    local setting = Method(init, "GetSetting") or (type(init.data) == "table" and init.data.setting)
    if type(setting) ~= "table" then return nil end
    local name = Method(setting, "GetName") or (type(init.data) == "table" and init.data.name)
    local variable = Method(setting, "GetVariable")
    local value = Method(setting, "GetValue")
    if type(name) ~= "string" or name == "" or value == nil or (S.Bindings and S.Bindings.IsSecret(value)) then return nil end
    local row = { label = name, get = function() return Method(setting, "GetValue") end }
    local options = Options(init, setting)
    if type(value) == "boolean" then row.kind = "bool"
    elseif type(options) == "table" and tonumber(options.minValue) and tonumber(options.maxValue) then
        row.kind, row.min, row.max = "number", options.minValue, options.maxValue
        local steps = tonumber(options.steps)
        row.step = steps and steps > 0 and (options.maxValue - options.minValue) / steps or 1
        row.percent = options.maxValue <= 1 and options.minValue >= 0 or nil
    elseif type(options) == "table" and #options > 0 then
        row.kind, row.choices = "choice", {}
        for _, q in ipairs(options) do
            if type(q) == "table" and q.value ~= nil then row.choices[#row.choices + 1] = { value = q.value, label = tostring(q.label or q.text or q.value) } end
        end
        if #row.choices == 0 then return nil end
    else return nil end
    row.set = function(v)
        if InCombatLockdown() then S.Print("You can't change the game's settings in combat.") return false end
        local console = type(variable) == "string" and Call(C_CVar and C_CVar.GetCVarInfo or GetCVarInfo, variable)
        if console ~= nil and (type(v) ~= "boolean" or console == "0" or console == "1") then
            local text = type(v) == "boolean" and (v and "1" or "0") or tostring(v)
            Call(C_CVar and C_CVar.SetCVar or SetCVar, variable, text)
            if Method(setting, "GetValue") == v then return true end
        end
        Method(setting, "SetValue", v)
        -- (only a change that waits to be confirmed has anything to commit: the game reports the others as an error)
        if setting.pendingValue ~= nil then Method(setting, "Commit") end
        return true
    end
    local default = Method(setting, "GetDefaultValue")
    if default ~= nil then
        row.changed = function() return Method(setting, "GetValue") ~= default end
        row.reset = function() row.set(default) end
    end
    return row
end

-- Rows for the UI tab (Homes.lua).
function B.Items()
    local out = { { kind = "heading", label = "Blizzard's own settings" },
        { kind = "action", label = "The game's own settings window", button = "Open", run = B.Open } }
    local pages = B.Pages()
    if #pages == 0 then return out end
    local list, found = { { value = "", label = "Pick a page" } }, nil
    for _, p in ipairs(pages) do
        list[#list + 1] = { value = p.value, label = p.label }
        if p.value == page then found = p end
    end
    out[#out + 1] = { kind = "choice", label = "Page shown here", choices = list, get = function() return found and page or "" end, set = function(v) page = v return true end }
    if not found then return out end
    local layout = Method(SettingsPanel, "GetLayout", found.category)
    local left, some = 0, false
    for _, init in ipairs(Method(layout, "GetInitializers") or {}) do
        local setting = Method(init, "GetSetting") or (type(init.data) == "table" and init.data.setting)
        if setting then
            local row = B.Row(init)
            if row then out[#out + 1] = row; some = true else left = left + 1 end
        elseif type(init.data) == "table" and type(init.data.name) == "string" and not init.data.buttonText then
            out[#out + 1] = { kind = "heading", label = found.label .. ": " .. init.data.name }
        else left = left + 1 end
    end
    if left > 0 or not some then
        out[#out + 1] = { kind = "action", label = some and (left .. " more only in the game's own window") or "This page is only in the game's own window", button = "Open", run = B.Open }
    end
    return out
end
