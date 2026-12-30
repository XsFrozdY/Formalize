-- Formalize: profession cooldowns across characters (checklist 4.23). Native: works without any design.
-- When a cooldown craft is used (Transmutes, Mooncloth, Spellcloth, Titansteel ...), its real end
-- time is saved (time(), so it keeps running while offline) in the character's record
-- (FormalizeBagsDB.chars[key].profcd[name] = ends). At login the current character's are refreshed
-- from the game (spell cooldowns, and the recipe list when the profession window opens).
--   /formalize cooldowns   every character's cooldowns: "Alt: Transmute 3h 12m, Mooncloth ready"
-- At login a line says which of your characters' cooldowns are ready.
local S = Formalize
local P = {}
S.ProfCooldowns = P

-- Spells with a shared or own craft cooldown (id -> name the cooldown is kept under).
P.SPELLS = {
    [18560] = "Mooncloth", [26751] = "Primal Mooncloth", [31373] = "Spellcloth", [36686] = "Shadowcloth",
    [56001] = "Moonshroud", [56002] = "Ebonweave", [56003] = "Spellweave", [55208] = "Titansteel",
    [47280] = "Brilliant Glass", [62242] = "Icy Prism", [60893] = "Northrend Alchemy Research",
    [17187] = "Transmute", [11479] = "Transmute", [11480] = "Transmute", [17559] = "Transmute", [17560] = "Transmute",
    [17561] = "Transmute", [17562] = "Transmute", [17563] = "Transmute", [17564] = "Transmute", [17565] = "Transmute",
    [17566] = "Transmute", [25146] = "Transmute", [29688] = "Transmute", [32765] = "Transmute", [32766] = "Transmute",
    [28566] = "Transmute", [28567] = "Transmute", [28568] = "Transmute", [28569] = "Transmute", [28580] = "Transmute",
    [28581] = "Transmute", [28582] = "Transmute", [28583] = "Transmute", [28584] = "Transmute", [28585] = "Transmute",
    [53771] = "Transmute", [53773] = "Transmute", [53774] = "Transmute", [53775] = "Transmute", [53776] = "Transmute",
    [53777] = "Transmute", [53779] = "Transmute", [53780] = "Transmute", [53781] = "Transmute", [53782] = "Transmute",
    [53783] = "Transmute", [53784] = "Transmute", [54020] = "Transmute", [66658] = "Transmute",
}

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end
local function Now() return (time and time()) or 0 end
local function Data() return S.Bags and S.Bags.Data end
local function Mine()
    local d = Data()
    local c = d and d.CharData()
    if c then c.profcd = c.profcd or {} end
    return c
end

-- The name a cooldown is kept under ("Transmute: Arcanite" shares "Transmute").
function P.KeyFor(spellID, name)
    if spellID and P.SPELLS[spellID] then return P.SPELLS[spellID] end
    if type(name) == "string" and name:match("^Transmute") then return "Transmute" end
    return nil
end

-- Saves a cooldown that ends `left` seconds from now.
function P.Save(key, left)
    local c = Mine()
    if not c or not key then return end
    left = tonumber(left) or 0
    if left > 1 then c.profcd[key] = Now() + left
    elseif c.profcd[key] and c.profcd[key] <= Now() then c.profcd[key] = nil end
end

-- The seconds left on a spell's cooldown, from the game.
function P.SpellLeft(spellID)
    local start, duration
    if C_Spell and C_Spell.GetSpellCooldown then
        local info = Call(C_Spell.GetSpellCooldown, spellID)
        if type(info) == "table" then start, duration = info.startTime, info.duration end
    else
        start, duration = Call(GetSpellCooldown, spellID)
    end
    start, duration = tonumber(start), tonumber(duration)
    if not start or not duration or duration <= 1.5 then return 0 end   -- (the global cooldown isn't one)
    return math.max(0, start + duration - ((GetTime and GetTime()) or 0))
end

function P.OnCast(spellID)
    local key = P.KeyFor(spellID)
    if not key then return end
    -- the cooldown starts a moment after the cast: read it on the next frame
    local function read() P.Save(key, P.SpellLeft(spellID)) end
    if S.After then S.After(0.5, read) else read() end
end

-- At login: every known cooldown spell's time left.
function P.Refresh()
    local seen = {}
    for id, key in pairs(P.SPELLS) do
        if not seen[key] and (Call(S.Api("IsPlayerSpell"), id) or Call(S.Api("IsSpellKnown"), id)) then
            local left = P.SpellLeft(id)
            if left > 0 then seen[key] = true end
            P.Save(key, left)
        end
    end
end

-- The profession window: recipes that report a cooldown.
function P.ScanRecipes()
    if C_TradeSkillUI and C_TradeSkillUI.GetAllRecipeIDs and C_TradeSkillUI.GetRecipeCooldown then
        for _, id in ipairs(Call(C_TradeSkillUI.GetAllRecipeIDs) or {}) do
            local left = Call(C_TradeSkillUI.GetRecipeCooldown, id)
            local info = Call(C_TradeSkillUI.GetRecipeInfo, id)
            local key = P.KeyFor(id, info and info.name)
            if key and tonumber(left) then P.Save(key, left) end
        end
    elseif GetNumTradeSkills and GetTradeSkillCooldown then
        for i = 1, (tonumber(Call(GetNumTradeSkills)) or 0) do
            local name, kind = Call(GetTradeSkillInfo, i)
            if kind ~= "header" then
                local left = Call(GetTradeSkillCooldown, i)
                local key = P.KeyFor(nil, name) or (tonumber(left) and left > 0 and name or nil)
                if key then P.Save(key, left or 0) end
            end
        end
    end
end

local function Clock(s)
    s = math.floor(s)
    if s >= 86400 then return ("%dd %dh"):format(math.floor(s / 86400), math.floor(s % 86400 / 3600)) end
    if s >= 3600 then return ("%dh %dm"):format(math.floor(s / 3600), math.floor(s % 3600 / 60)) end
    return ("%dm"):format(math.max(1, math.floor(s / 60)))
end

-- { { name, text = "Transmute 3h 12m, Mooncloth ready", ready = n } } for characters with any.
function P.Lines()
    local d = Data()
    if not d then return {} end
    local out, now = {}, Now()
    for _, ch in ipairs(d.Characters()) do
        local c = d.DB().chars[ch.key] or {}
        local parts, ready = {}, 0
        local keys = {}
        for k in pairs(c.profcd or {}) do keys[#keys + 1] = k end
        table.sort(keys)
        for _, k in ipairs(keys) do
            local left = c.profcd[k] - now
            if left > 0 then parts[#parts + 1] = k .. " " .. Clock(left)
            else parts[#parts + 1] = k .. " ready"; ready = ready + 1 end
        end
        if #parts > 0 then out[#out + 1] = { name = ch.name, key = ch.key, text = table.concat(parts, ", "), ready = ready } end
    end
    return out
end

function P.ReadyNotice()
    local names = {}
    for _, l in ipairs(P.Lines()) do if l.ready > 0 then names[#names + 1] = l.name end end
    if #names > 0 then S.Print("Profession cooldowns ready on: " .. table.concat(names, ", ") .. " (/formalize cooldowns)") end
    return names
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_LOGIN", "UNIT_SPELLCAST_SUCCEEDED", "TRADE_SKILL_SHOW", "TRADE_SKILL_UPDATE", "TRADE_SKILL_LIST_UPDATE" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e, unit, a, b)
    if e == "PLAYER_LOGIN" then
        local function go() pcall(P.Refresh); pcall(P.ReadyNotice) end
        if S.After then S.After(3, go) else go() end
    elseif e == "UNIT_SPELLCAST_SUCCEEDED" then
        if unit == "player" then pcall(P.OnCast, tonumber(b) or tonumber(a)) end   -- (classic passes the id third, modern too)
    else
        pcall(P.ScanRecipes)
    end
end)

if S.AddCommand then
    S.AddCommand({ "cooldowns", "cds" }, "every character's profession cooldowns", function()
        local lines = P.Lines()
        if #lines == 0 then S.Print("No profession cooldowns recorded yet.") end
        for _, l in ipairs(lines) do S.Print(l.name .. ": " .. l.text) end
    end)
end
