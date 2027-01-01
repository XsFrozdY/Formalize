-- Formalize: runs UI designs exported from Formalize Designer.
-- Core: global API, saved settings, which designs are active, conflicts
-- between designs, start-up, scaling and slash commands.
--
-- Two kinds of exports are loaded:
--   * designs (format 2): Interface\AddOns\Formalize\Designs\<Name>\layout.lua, loaded by
--     Designs\Designs.xml and registered with Formalize.RegisterDesign. Several can be active
--     at once; two active designs that provide the same thing (the player's health bar,
--     the target frame, the minimap...) conflict, and the player picks one.
--   * layouts (format 1): separate addon folders (Formalize_Layout_<Name>, Formalize_Presets)
--     registered with Formalize.RegisterLayout. Still loaded and shown as before.

local ADDON_NAME = ...
local ADDON_FOLDER = "Formalize_Addon"   -- this addon's folder in Interface\AddOns

Formalize = Formalize or {}
local S = Formalize

S.VERSION = "0.6.0"
S.FORMAT = 2                      -- newest export format this addon understands
S.DESIGN_W, S.DESIGN_H = 1920, 1080   -- the page size when a layout doesn't give one (design = { width, height })
S.roots = {}                      -- one "design screen" per page size ("2560x1080" -> frame), see S.RootFor
S.opened = {}                     -- parents outside the page that were opened this session (key -> true)
S.layouts = {}                    -- every registered layout and design, in load order
S.parents = {}                    -- parent frames on screen (for unlock / reset)
S.conflicts = {}                  -- conflicts between active designs (see ComputeConflicts)
S.built = false

local PREFIX = "|cff3a86d9Formalize|r: "

-- One line in the player's chat, written straight into the window: the game's print() goes through a handler that marks
-- the chat as touched by an addon, which can break a whisper window later. wait: a message nobody asked for right now
-- (a warning, a report) waits until the fight is over in dungeons, raids and battlegrounds, where the chat is guarded.
local heldLines = {}
local function Guarded()
    if not (InCombatLockdown and InCombatLockdown() == true) then return false end
    local inside, kind
    if IsInInstance then inside, kind = IsInInstance() end
    return inside == true and (kind == "raid" or kind == "party" or kind == "pvp" or kind == "arena")
end
function S.Line(text, wait)
    if wait and Guarded() then
        if #heldLines < 40 then heldLines[#heldLines + 1] = text end
        return
    end
    local f = DEFAULT_CHAT_FRAME
    if type(f) == "table" and type(f.AddMessage) == "function" then f:AddMessage(text) else print(text) end
end
function S.HeldLines()
    local list = heldLines
    heldLines = {}
    for _, text in ipairs(list) do S.Line(text) end
end

function S.Print(msg)
    S.Line(PREFIX .. tostring(msg))
end

-- Many of the game's older function names are only copies of newer ones, and a game setting turns the copies off. Under
-- the old name each of these is found either way. nil where the game has neither.
local NEWER = {
    GetActionTexture = { "C_ActionBar", "GetActionTexture" }, GetActionText = { "C_ActionBar", "GetActionText" },
    GetActionCount = { "C_ActionBar", "GetActionUseCount" }, IsAttackAction = { "C_ActionBar", "IsAttackAction" },
    IsCurrentAction = { "C_ActionBar", "IsCurrentAction" }, IsAutoRepeatAction = { "C_ActionBar", "IsAutoRepeatAction" },
    IsUsableAction = { "C_ActionBar", "IsUsableAction" }, IsConsumableAction = { "C_ActionBar", "IsConsumableAction" },
    IsStackableAction = { "C_ActionBar", "IsStackableAction" }, IsEquippedAction = { "C_ActionBar", "IsEquippedAction" },
    IsActionInRange = { "C_ActionBar", "IsActionInRange" }, GetActionBarPage = { "C_ActionBar", "GetActionBarPage" },
    GetOverrideBarIndex = { "C_ActionBar", "GetOverrideBarIndex" }, GetVehicleBarIndex = { "C_ActionBar", "GetVehicleBarIndex" },
    GetTempShapeshiftBarIndex = { "C_ActionBar", "GetTempShapeshiftBarIndex" },
    IsPlayerSpell = { "C_SpellBook", "IsSpellKnown" }, IsSpellKnown = { "C_SpellBook", "IsSpellInSpellBook" },
    DoReadyCheck = { "C_PartyInfo", "DoReadyCheck" }, GetInventorySlotInfo = { "C_PaperDollInfo", "GetInventorySlotInfo" },
    CombatLogGetCurrentEventInfo = { "C_CombatLog", "GetCurrentEventInfo" },
    ChatFrame_AddMessageEventFilter = { "ChatFrameUtil", "AddMessageEventFilter" },
    GetSpecialization = { "C_SpecializationInfo", "GetSpecialization" },
    GetSpecializationInfo = { "C_SpecializationInfo", "GetSpecializationInfo" },
    GetInspectSpecialization = { "C_SpecializationInfo", "GetInspectSpecialization" },
    GetActiveSpecGroup = { "C_SpecializationInfo", "GetActiveSpecGroup" },
    GetSpellSubtext = { "C_Spell", "GetSpellSubtext" }, PickupSpell = { "C_Spell", "PickupSpell" },
    GetCoinTextureString = { "C_CurrencyInfo", "GetCoinTextureString" }, GetItemInfo = { "C_Item", "GetItemInfo" },
    GetNumSkillLines = { "C_SkillInfo", "GetNumSkillLines" },
}
-- These answer differently under the new name (a table): turned back into the old answer.
local REWORK = {
    GetSpellInfo = function()
        local fn = C_Spell and C_Spell.GetSpellInfo
        return fn and function(id)
            local d = fn(id)
            if type(d) == "table" then return d.name, nil, d.iconID, d.castTime, d.minRange, d.maxRange, d.spellID end
        end
    end,
    GetSkillLineInfo = function()
        local fn = C_SkillInfo and C_SkillInfo.GetSkillLineInfo
        return fn and function(i)
            local d = fn(i)
            if type(d) == "table" then return d.name, d.isHeader, not d.isCollapsed, d.rank, d.tempPoints, d.modifier, d.maxRank, d.isAbandonable end
        end
    end,
    GetQuestTimers = function()   -- (the seconds left of each timed quest)
        local fn = C_QuestLog and C_QuestLog.GetQuestTimers
        return fn and function()
            local list = fn()
            local out = {}
            for i, t in ipairs(type(list) == "table" and list or {}) do out[i] = t.questTimer end
            return unpack(out)
        end
    end,
}
function S.Api(name)
    local own = _G[name]
    if type(own) == "function" then return own end
    if REWORK[name] then return REWORK[name]() or nil end
    local n = NEWER[name]
    local space = n and _G[n[1]]
    local fn = type(space) == "table" and space[n[2]]
    return type(fn) == "function" and fn or nil
end
-- Who a combat log line is about ("Mine", "Party", "Raid", "Outsider"), under the game's new or old name.
function S.CombatFlag(which)
    local e = type(Enum) == "table" and Enum.CombatLogObject
    return type(e) == "table" and e["Affiliation" .. which] or _G["COMBATLOG_OBJECT_AFFILIATION_" .. which:upper()]
end
-- The same as a table: S.Game.GetActionTexture is looked up when it is used.
S.Game = setmetatable({}, { __index = function(_, name) return S.Api(name) end })

-- The map you are on. The game is asked once per place, not on every look: asked over and over it can close the game in
-- some spots. nil while there is none (it is asked again then, at most once a second).
local place = { dirty = true }
local placeEv = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "ZONE_CHANGED_NEW_AREA", "ZONE_CHANGED", "ZONE_CHANGED_INDOORS", "PLAYER_MAP_CHANGED" }) do
    pcall(placeEv.RegisterEvent, placeEv, e)
end
placeEv:SetScript("OnEvent", function() place.dirty = true end)
function S.PlayerMap()
    if not (C_Map and C_Map.GetBestMapForUnit) then return nil end
    local now = GetTime and GetTime() or 0
    if place.dirty or (place.id == nil and now - (place.at or 0) >= 1) then
        local ok, id = pcall(C_Map.GetBestMapForUnit, "player")
        place.id, place.at, place.dirty = ok and id or nil, now, false
    end
    return place.id
end

-- WoW Forever: a modern client with the classic rules (levels, talent trees, ammunition).
function S.Forever()
    local toc = type(GetBuildInfo) == "function" and tonumber((select(4, GetBuildInfo()))) or 0
    return toc >= 16000 and toc < 20000
end
-- WoW Forever's three talent trees of your build in their order, or of another talent set (`config`):
-- { { name, spent }, ... }; nil while the game can't tell.
function S.TalentTrees(config)
    if not (S.Forever() and type(C_Traits) == "table") then return nil end
    local ok, out = pcall(function()
        config = config or (C_ClassTalents and C_ClassTalents.GetActiveConfigID())
        local info = config and C_Traits.GetConfigInfo(config)
        local tree = info and info.treeIDs and info.treeIDs[1]
        if not tree then return nil end
        local groups, list, ids, at = {}, {}, {}, {}
        for i, g in ipairs(C_Traits.GetGroupDisplayInfoByTreeID(tree) or {}) do groups[i] = g end
        table.sort(groups, function(a, b) return a.orderIndex < b.orderIndex end)
        for i, g in ipairs(groups) do
            list[i] = { name = g.displayName, spent = 0 }
            ids[i], at[g.groupID] = g.groupID, list[i]
        end
        if #list == 0 then return nil end
        for _, g in ipairs(C_Traits.GetGroupCurrencyInfo(config, ids) or {}) do
            local points = g.currencyInfos and g.currencyInfos[1]
            if points and at[g.traitNodeGroupID] then at[g.traitNodeGroupID].spent = tonumber(points.spent) or 0 end
        end
        return list
    end)
    return ok and out or nil
end

-- Says a line (say, party, raid, a channel, a whisper). false while the game blocks chat (some fights) or has no way to.
-- The game's chat box is never opened for it: a box opened by an addon loses what is typed into it during such fights.
function S.Say(text, where, target)
    local info = type(C_ChatInfo) == "table" and C_ChatInfo or {}
    local send = info.SendChatMessage or SendChatMessage
    if type(send) ~= "function" then return false end
    if type(info.InChatMessagingLockdown) == "function" then
        local ok, locked = pcall(info.InChatMessagingLockdown)
        if ok and locked == true then return false, "The game blocks addon chat during this fight." end
    end
    return (pcall(send, text, where, nil, target))
end

local warned = {}
function S.Warn(key, msg)
    if warned[key] then return end
    warned[key] = true
    S.Line(PREFIX .. "|cffffb000" .. tostring(msg) .. "|r", true)
end

function S.Debug(msg)
    if FormalizeDB and FormalizeDB.debug then
        S.Line(PREFIX .. "|cff8b9aa6" .. tostring(msg) .. "|r")
    end
end


---------------------------------------------------------------------------
-- Reports (checklist 0.7), in the same format as the Designer's:
--   [3] Error in Send while running Upload at 04:16, 14 Jun 2026   (3-8G5hA73f)
--   Lines: Send 47, Upload 25
--   File: .../Render.lua
--   Design element: Blade UI > Player Unit Frame > Health Bar (Cp000002)
-- Function IDs come from FnIds.lua (made at build time); the chain is read from the call
-- stack only after something failed, so nothing extra runs while everything works.
---------------------------------------------------------------------------
S.SUGGEST_URL = "https://github.com/XsFrozdY/Formalize/issues"
local MONTHS = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" }

function S.TimeStamp()
    local d = date and date("*t")
    if type(d) ~= "table" then return "?" end
    return ("%02d:%02d, %d %s %d"):format(d.hour, d.min, d.day, MONTHS[d.month] or "?", d.year)
end

local function FnAt(file, line)
    local t = Formalize_FnIds and Formalize_FnIds[file]
    if not t then return nil end
    local best   -- the innermost named function holding the line
    for i = 1, #t, 4 do
        if t[i] > line then break end
        if line <= t[i + 1] then best = i end
    end
    if best then return t[best + 2], t[best + 3] end
end

-- The addon functions in a stack or error text, innermost first: { file, line, id, fn }.
function S.ChainFrom(text)
    local chain = {}
    for file, line in tostring(text or ""):gmatch("([%w_]+%.lua)[\"%]]*:(%d+):") do
        line = tonumber(line)
        local id, fn = FnAt(file, line)
        if id then
            local last = chain[#chain]
            if not (last and last.file == file and last.line == line) then
                chain[#chain + 1] = { file = file, line = line, id = id, fn = fn }
            end
        end
    end
    return chain
end

-- Runs fn again (only after it failed) to see the whole chain where it fails.
function S.Capture(fn, ...)
    local args, n = { ... }, select("#", ...)
    local stack
    local ok, err = xpcall(function() return fn(unpack(args, 1, n)) end, function(e)
        stack = (debugstack and debugstack(2, 30, 0)) or (debug and debug.traceback and debug.traceback(tostring(e), 2)) or ""
        return e
    end)
    if ok then return nil end
    local chain = {}
    for _, c in ipairs(S.ChainFrom(tostring(err) .. "\n" .. tostring(stack))) do
        if c.fn ~= "S.Capture" then chain[#chain + 1] = c end   -- (not this function itself)
    end
    return chain
end

-- kind: "Error", "Missing" or "Timing". element = { path = "A > B > C", id = "Cp000002" }.
function S.FormatReport(kind, message, chain, element, ms)
    chain = chain or {}
    local inner, outer = chain[1], chain[2]
    local code = "3-" .. (inner and inner.id or "00000000")
    if kind == "Timing" then
        return ("[3] %s at %s: %.1f ms   (%s)"):format(inner and inner.fn or "?", S.TimeStamp(), ms or 0, code)
    end
    local head
    if inner and outer then
        head = ("[3] %s in %s while running %s at %s   (%s)"):format(kind, inner.fn, outer.fn, S.TimeStamp(), code)
    else
        head = ("[3] %s in %s at %s   (%s)"):format(kind, inner and inner.fn or "Formalize", S.TimeStamp(), code)
    end
    local lines = { head }
    if message and message ~= "" then lines[#lines + 1] = message end
    if inner then
        local t = {}
        for _, c in ipairs(chain) do t[#t + 1] = c.fn .. " " .. c.line end
        lines[#lines + 1] = "Lines: " .. table.concat(t, ", ")
        lines[#lines + 1] = "File: .../" .. inner.file
    end
    if element and element.path then
        lines[#lines + 1] = "Design element: " .. element.path .. (element.id and (" (" .. element.id .. ")") or "")
    end
    if kind == "Missing" then lines[#lines + 1] = "Suggest adding it: " .. S.SUGGEST_URL end
    return table.concat(lines, "\n")
end

-- Saved with the settings (newest last, at most 50), for the bug list and "Import from game".
function S.SaveReport(text)
    S.reports = S.reports or {}
    S.reports[#S.reports + 1] = text
    if FormalizeDB then
        FormalizeDB.reports = FormalizeDB.reports or {}
        local r = FormalizeDB.reports
        r[#r + 1] = text
        while #r > 50 do table.remove(r, 1) end
    end
end

-- Profiling (/formalize profile, off by default): updates that take 1 ms or more are saved
-- as Timing reports, in the same format: "[3] B.Update at 04:16, 14 Jun 2026: 3.2 ms (3-...)".
function S.Timing(fnName, ms, owner)
    if not ms or ms < 1 then return end
    local id
    local t = Formalize_FnIds and Formalize_FnIds["Bindings.lua"]
    for i = 1, t and #t or 0, 4 do if t[i + 3] == fnName then id = t[i + 2] break end end
    local text = S.FormatReport("Timing", nil, { { fn = fnName, id = id or "00000000", line = 0, file = "Bindings.lua" } }, nil, ms)
    if owner and owner.l then
        text = text .. "\nDesign element: " .. tostring(owner.layout and owner.layout.name) .. " > " .. tostring(owner.p and (owner.p.name or owner.p.id))
            .. " > " .. tostring(owner.l.name or owner.l.id) .. (owner.l.fzid and (" (" .. owner.l.fzid .. ")") or "")
    end
    S.SaveReport(text)
end

-- Something a design names that doesn't exist (a text id, setting, frame type...).
function S.ReportMissing(what, element)
    local key = "missing:" .. tostring(what)
    if warned[key] then return end
    warned[key] = true
    local text = S.FormatReport("Missing", tostring(what) .. " doesn't exist.", S.ChainFrom(debugstack and debugstack(2, 12, 0) or ""), element)
    S.SaveReport(text)
    S.Line(PREFIX .. "|cffffb000" .. text:gsub("\n", "\n   ") .. "|r", true)
end

---------------------------------------------------------------------------
-- Faults: an element (Window, Widget, Component, custom code, plugin) that fails is switched
-- off on its own and reported once with its ID; the rest keeps running. A Widget that replaces
-- Blizzard frames and loses a working part is switched off as a whole, so Blizzard's own frames
-- come back until it is fixed. /formalize retry <ID> tries it again without a /reload. Work
-- that touches protected frames waits until combat ends (S.AfterCombat).
---------------------------------------------------------------------------
S.faults, S.faultOrder = {}, {}
local afterCombat = {}

function S.AfterCombat(fn)
    if not (InCombatLockdown and InCombatLockdown()) then
        local ok, err = pcall(fn)
        if not ok then S.Debug("After-combat work failed: " .. tostring(err)) end
        return true
    end
    afterCombat[#afterCombat + 1] = fn
    return false
end

function S.RunAfterCombat()
    S.HeldLines()
    local list = afterCombat
    afterCombat = {}
    for _, fn in ipairs(list) do
        local ok, err = pcall(fn)
        if not ok then S.Debug("After-combat work failed: " .. tostring(err)) end
    end
end

-- id: the Designer's ID (fzid) when there is one. what: "Component 'Health Bar' in 'Player'".
-- retry: a function that builds or runs it again (errors when it still fails); nil = needs /reload.
function S.Fault(id, what, err, retry, chain, element)
    id = tostring(id or what or "?")
    local f = S.faults[id]
    if not f then
        f = { id = id, count = 0 }
        S.faults[id] = f
        S.faultOrder[#S.faultOrder + 1] = id
    end
    f.what, f.err, f.retry = what or id, tostring(err), retry or f.retry
    f.count = f.count + 1
    if not f.off then
        f.off = true
        f.report = S.FormatReport("Error", f.what .. " failed and was switched off: " .. f.err,
            chain or S.ChainFrom(f.err), element or { path = f.what, id = id })
        S.SaveReport(f.report)
        S.Line(PREFIX .. "|cffffb000" .. f.report:gsub("\n", "\n   ") .. "|r", true)
        S.Line("   The rest keeps working. |cff3a86d9/formalize retry " .. id .. "|r tries it again.", true)
    end
    return f
end

local function FindFault(id)
    if S.faults[id] then return S.faults[id] end
    local low = id:lower()
    for k, f in pairs(S.faults) do
        if k:lower() == low or (f.what and f.what:lower():find(low, 1, true)) then return f end
    end
end

function S.Retry(id)
    id = id and id:match("^%s*(.-)%s*$") or ""
    if id == "" then
        local any = false
        for _, k in ipairs(S.faultOrder) do
            local f = S.faults[k]
            if f and f.off then
                any = true
                S.Line("   [" .. k .. "] " .. f.what .. ": " .. f.err)
            end
        end
        S.Print(any and "Type /formalize retry <ID> (or /formalize retry all)." or "Nothing is switched off.")
        return
    end
    local list = {}
    if id:lower() == "all" then
        for _, k in ipairs(S.faultOrder) do if S.faults[k] and S.faults[k].off then list[#list + 1] = S.faults[k] end end
    else
        local f = FindFault(id)
        if not f then S.Print("Nothing is switched off with the ID " .. id .. ".") return end
        list[1] = f
    end
    for _, f in ipairs(list) do
        if not f.retry then
            S.Print(f.what .. " [" .. f.id .. "] needs a /reload to try again.")
        else
            local queued = not S.AfterCombat(function()
                local ok, err = pcall(f.retry)
                if ok then
                    f.off = false
                    S.Print(f.what .. " [" .. f.id .. "] works again.")
                else
                    f.err = tostring(err)
                    S.Print(f.what .. " [" .. f.id .. "] still fails: " .. f.err)
                end
            end)
            if queued then S.Print(f.what .. " [" .. f.id .. "] is tried again when combat ends.") end
        end
    end
end

-- Runs fn after `delay` seconds (or right away if the client has no timer API).
function S.After(delay, fn)
    if C_Timer and C_Timer.After then
        C_Timer.After(delay, fn)
    else
        fn()
    end
end

---------------------------------------------------------------------------
-- Public API
--   Formalize.RegisterLayout((...), { format = 1, parents = { ... } })   -- layout addon folders
--   Formalize.RegisterDesign("<Name>", { format = 2, parents = { ... } }) -- Designs\<Name>\layout.lua
---------------------------------------------------------------------------
function S.RegisterLayout(folder, layout)
    if type(folder) ~= "string" or type(layout) ~= "table" then
        error("Usage: Formalize.RegisterLayout(addonFolderName, layoutTable)", 2)
    end
    local fmt = tonumber(layout.format) or 0
    if fmt < 1 or fmt > S.FORMAT then
        S.Warn("fmt:" .. folder, folder .. " uses export format " .. tostring(layout.format)
            .. ", but this version of Formalize understands format 1 to " .. S.FORMAT .. ". Please update Formalize.")
        return
    end
    layout.folder = folder
    layout.kind = layout.kind or "layout"
    -- One addon folder may hold several layouts (presets); each needs its own id.
    layout.key = layout.id and (folder .. ":" .. tostring(layout.id)) or folder
    layout.name = layout.name or layout.id or folder
    for _, other in ipairs(S.layouts) do
        if other.key == layout.key then
            S.Warn("dup:" .. layout.key, folder .. " registers two layouts with the same id. Give each one its own id.")
            return
        end
    end
    S.layouts[#S.layouts + 1] = layout
    if S.UiTab then S.UiTab.Prepare(layout) end   -- its own settings ("[Name] UI" tab)
    if S.built then S.OnLateLayout(layout) end
end

function S.RegisterDesign(name, layout)
    if type(name) ~= "string" or name == "" or type(layout) ~= "table" then
        error("Usage: Formalize.RegisterDesign(designName, designTable)", 2)
    end
    layout.kind = "design"
    layout.designName = name
    layout.name = layout.name or name
    layout.id = name
    S.RegisterLayout(ADDON_FOLDER, layout)
end

---------------------------------------------------------------------------
-- Which designs are active
---------------------------------------------------------------------------
local orderCounter = 0

function S.IsActive(layout)
    return FormalizeDB.activeSet ~= nil and FormalizeDB.activeSet[layout.key] == true
end

local function MarkActive(layout, on)
    if on then
        FormalizeDB.activeSet[layout.key] = true
        orderCounter = orderCounter + 1
        FormalizeDB.activeOrder[layout.key] = FormalizeDB.activeOrder[layout.key] or ((time and time() or 0) + orderCounter / 1000)
    else
        FormalizeDB.activeSet[layout.key] = nil
        FormalizeDB.activeOrder[layout.key] = nil
    end
end

local function ActiveCount()
    local n = 0
    for _, l in ipairs(S.layouts) do
        if S.IsActive(l) then n = n + 1 end
    end
    return n
end

-- The default when nothing is chosen yet: the most recently exported design, or the first layout.
local function DefaultLayout()
    local best
    for _, l in ipairs(S.layouts) do
        if l.kind == "design" and (not best or (tonumber(l.exportedAt) or 0) > (tonumber(best.exportedAt) or 0)) then
            best = l
        end
    end
    return best or S.layouts[1]
end

-- Turns one design on or off, right away (not in combat).
function S.SetActive(layout, on)
    if InCombatLockdown() then
        S.Print("You can't change designs in combat.")
        return false
    end
    MarkActive(layout, on)
    return S.ApplyActive()
end

-- /formalize layouts, /formalize list: use only this one (saved as the "one whole UI" choice).
function S.Activate(layout)
    if InCombatLockdown() then return false end
    if S.SetChoice then return S.SetChoice({ mode = "ui", ui = layout.key }) end
    for _, l in ipairs(S.layouts) do MarkActive(l, false) end
    MarkActive(layout, true)
    return S.ApplyActive()
end

function S.SwitchLayout(layout)
    if S.IsActive(layout) and ActiveCount() == 1 then
        S.Print("'" .. layout.name .. "' is already in use.")
        return
    end
    if InCombatLockdown() then
        S.Print("You can't switch layouts in combat.")
        return
    end
    if S.Activate(layout) then
        S.Print("Now using only '" .. layout.name .. "'. Type /formalize designs to use several at once.")
    else
        S.Print("Could not switch right now. Try again out of combat.")
    end
end

-- A layout registered after start-up (a load-on-demand addon): use it if nothing is shown.
function S.OnLateLayout(layout)
    if ActiveCount() == 0 and not InCombatLockdown() then
        MarkActive(layout, true)
        S.ApplyActive()
    end
end

---------------------------------------------------------------------------
-- Choosing designs (Formalize 0.6.0): per UI or per widget, saved per character.
--
-- Every parent has one or more MAIN slots (S.MainSlots): what it is, from its type ("Buff Bar"
-- -> "buffs", "Player Frame" -> "frame.player", one "actionbar.<bar>" per action bar layer,
-- window skins by their Blizzard frame, "custom:<design>/<id>" for anything else, which never
-- conflicts). The choice (FormalizeDB.choices[<character>]) is
--   { mode = "ui", ui = <layout key> }                    one whole design, every other one off
--   { mode = "widget", slots = { [slot] = <layout key> | "none" } }   per slot
-- plus known = { [layout key] = true } (the designs the player has seen in the chooser: a new
-- one opens it again). Parents of a design in use whose slot went to another design (or "none")
-- are fully unloaded: hidden, key bindings and widget updates off, Blizzard frames given back.
---------------------------------------------------------------------------
local TYPE_SLOT = {
    ["player frame"] = "frame.player", ["target frame"] = "frame.target", ["target of target frame"] = "frame.targettarget",
    ["focus frame"] = "frame.focus", ["focus target frame"] = "frame.focustarget", ["pet frame"] = "frame.pet",
    ["party frames"] = "group.party", ["raid frames"] = "group.raid", ["boss frames"] = "group.boss",
    ["arena frames"] = "group.arena", ["buff bar"] = "buffs", ["debuff bar"] = "debuffs",
    ["quest tracker"] = "questtracker", ["damage meter"] = "meter", ["healing meter"] = "meter",
    ["threat meter"] = "threat", ["chat widget"] = "chat", ["mini map"] = "minimap", ["micro menu"] = "micromenu",
    ["bag bar"] = "bags", ["pet bar"] = "actionbar.pet", ["stance bar"] = "actionbar.stance",
    ["settings window"] = "settings", ["bag window"] = "onebag", ["xp bar"] = "xpbar", ["reputation bar"] = "repbar",
}
local KIND_SLOT = { questlist = "questtracker", meter = "meter", chat = "chat", micromenu = "micromenu", bags = "bags",
    minimap = "minimap", map = "minimap", bagitems = "onebag" }
S.TYPE_SLOT = TYPE_SLOT

local function ParentId(p) return tostring(p.id or p.name or "?") end

-- The main slots of a parent (list, the first is the parent's own; cached on the parent table).
function S.MainSlots(layout, p)
    if type(p.FormalizeMain) == "table" then return p.FormalizeMain end
    local list, seen = {}, {}
    local function add(s) if s and not seen[s] then seen[s] = true; list[#list + 1] = s end end
    local t = tostring(p.type or ""):lower()
    local layers = type(p.layers) == "table" and p.layers or {}
    if type(p.skin) == "table" then
        local names = S.Skins and S.Skins.Names and S.Skins.Names(p) or {}
        add("skin." .. tostring(names[1] or (t ~= "" and t) or ParentId(p)))
    elseif p.settings then
        add("settings")
    else
        if TYPE_SLOT[t] then
            add(TYPE_SLOT[t])
        elseif t == "cast bar" then
            add("castbar." .. tostring(type(p.unit) == "string" and p.unit:lower() or "player"))
        elseif t ~= "action bars" then
            local g = type(p.group) == "string" and p.group:lower() or nil
            local u = type(p.unit) == "string" and p.unit:lower() or nil
            if g and g ~= "" then add("group." .. g)
            elseif u and u ~= "" then add("frame." .. u) end
        end
        local index = 0
        for _, l in ipairs(layers) do
            local k = tostring(l.kind or ""):lower()
            if k == "actionbar" then
                index = index + 1
                local bar = S.ActionBars and S.ActionBars.ResolveBar(l, index) or index
                add("actionbar." .. tostring(bar))
            end
        end
        if #list == 0 then
            for _, l in ipairs(layers) do
                local k = tostring(l.kind or ""):lower()
                if k == "aura" and S.Widgets and S.Widgets.AuraFilter then
                    local ok, f = pcall(S.Widgets.AuraFilter, l, p.type)
                    add((ok and f == "HARMFUL") and "debuffs" or "buffs")
                elseif KIND_SLOT[k] then
                    add(KIND_SLOT[k])
                end
                if #list > 0 then break end
            end
        end
        if #list == 0 then add("custom:" .. tostring(layout.key) .. "/" .. ParentId(p)) end
    end
    p.FormalizeMain = list
    return list
end

-- Is this parent only action bars (its slots are all "actionbar.*")?
local function OnlyBars(slots)
    for _, s in ipairs(slots) do
        if not s:find("^actionbar%.") then return false end
    end
    return #slots > 0
end

function S.CharKey()
    local n = UnitName and UnitName("player") or nil
    local r = GetRealmName and GetRealmName() or nil
    n = type(n) == "string" and n or "?"
    if type(r) == "string" and r ~= "" then n = n .. "-" .. r end
    return n
end

function S.Choice()
    if type(FormalizeDB) ~= "table" or type(FormalizeDB.choices) ~= "table" then return nil end
    local c = FormalizeDB.choices[S.CharKey()]
    if type(c) ~= "table" then return nil end
    return c
end

function S.LayoutByKey(key)
    for _, l in ipairs(S.layouts) do
        if l.key == key then return l end
    end
    return nil
end

-- Is anything offered by more than one design (a slot with several providers)?
function S.Contested()
    local list = {}
    for _, r in ipairs(S.ChoiceRows()) do if #r.providers > 1 then list[#list + 1] = r end end
    return list
end

-- Does the chooser need to be shown? Only when something is offered by several designs and the
-- player hasn't picked for it yet (no choice, or a new design offers it too). A thing only one
-- design offers is used straight away, without asking (S.AutoChoice).
function S.NeedsChoice()
    if #S.layouts < 2 then return false end
    local contested = S.Contested()
    if #contested == 0 then return false end
    local c = S.Choice()
    if not c then return true end
    local known = type(c.known) == "table" and c.known or {}
    for _, r in ipairs(contested) do
        if c.mode == "widget" and type(c.slots) == "table" and c.slots[r.slot] == nil then return true end
        for _, e in ipairs(r.providers) do
            if not known[e.layout.key] then return true end
        end
    end
    return false
end

-- A per-widget choice from an ordered list of designs: each thing comes from the first design in
-- the list that offers it ("none" when none does). Used for several whole UIs at once and for a
-- creator's designs.
function S.ChoiceFor(keys)
    local rank = {}
    for i, k in ipairs(keys or {}) do if rank[k] == nil then rank[k] = i end end
    local c = { mode = "widget", slots = {} }
    for _, r in ipairs(S.ChoiceRows()) do
        local best, bi
        for _, e in ipairs(r.providers) do
            local i = rank[e.layout.key]
            if i and (not bi or i < bi) then best, bi = e.layout.key, i end
        end
        c.slots[r.slot] = best or "none"
    end
    return c
end

-- The creators of the installed designs (the export's `author`; "Unknown creator" without one),
-- each with their designs, newest export first: { { name =, keys = { ... } }, ... } by name.
function S.Creators()
    local by, list = {}, {}
    for _, l in ipairs(S.layouts) do
        local a = type(l.author) == "string" and l.author ~= "" and l.author or "Unknown creator"
        local e = by[a]
        if not e then e = { name = a, keys = {}, layouts = {} }; by[a] = e; list[#list + 1] = e end
        e.layouts[#e.layouts + 1] = l
    end
    for _, e in ipairs(list) do
        table.sort(e.layouts, function(x, y) return (tonumber(x.exportedAt) or 0) > (tonumber(y.exportedAt) or 0) end)
        for _, l in ipairs(e.layouts) do e.keys[#e.keys + 1] = l.key end
        e.layouts = nil
    end
    table.sort(list, function(x, y) return x.name < y.name end)
    return list
end

-- Everything from one creator that's installed, in one click.
function S.UseCreator(name)
    for _, e in ipairs(S.Creators()) do
        if e.name == name then return S.SetChoice(S.ChoiceFor(e.keys)) end
    end
    return false
end

-- Several designs and nothing offered twice, or an older per-widget choice and a new design that
-- offers only new things: every slot only one design offers is used straight away. Returns true
-- when it chose (and saved) something.
function S.AutoChoice()
    if #S.layouts < 2 then return false end
    local c = S.Choice()
    if c and c.mode ~= "widget" then
        -- one whole UI: a new design that clashes with nothing is added beside it
        local known = type(c.known) == "table" and c.known or {}
        local fresh = false
        for _, l in ipairs(S.layouts) do if not known[l.key] then fresh = true end end
        if not fresh or S.NeedsChoice() then return false end
        local keys = { c.ui }
        for _, l in ipairs(S.layouts) do if l.key ~= c.ui then keys[#keys + 1] = l.key end end
        c = S.ChoiceFor(keys)
    elseif not c then
        if S.NeedsChoice() then
            -- something is offered twice: fill what isn't, the chooser asks for the rest
            c = { mode = "widget", slots = {} }
            for _, r in ipairs(S.ChoiceRows()) do
                if #r.providers == 1 then c.slots[r.slot] = r.providers[1].layout.key end
            end
            c.known = {}
            FormalizeDB.choices = FormalizeDB.choices or {}
            FormalizeDB.choices[S.CharKey()] = c
            return true
        end
        local keys = {}
        for _, l in ipairs(S.layouts) do keys[#keys + 1] = l.key end
        c = S.ChoiceFor(keys)
    else
        local changed = false
        c.slots = type(c.slots) == "table" and c.slots or {}
        for _, r in ipairs(S.ChoiceRows()) do
            if c.slots[r.slot] == nil and #r.providers == 1 then c.slots[r.slot] = r.providers[1].layout.key; changed = true end
        end
        -- (a new design that also offers something already offered stays "unknown": the chooser asks)
        return changed
    end
    c.known = {}
    for _, l in ipairs(S.layouts) do c.known[l.key] = true end
    FormalizeDB.choices = FormalizeDB.choices or {}
    FormalizeDB.choices[S.CharKey()] = c
    return true
end

-- In per-widget mode: is this parent picked? (A slot nobody picked yet: yes, if its design is in use.)
function S.ParentChosen(layout, p, c)
    c = c or S.Choice()
    if not c or c.mode ~= "widget" or type(c.slots) ~= "table" then return true end
    local slots = S.MainSlots(layout, p)
    local check = OnlyBars(slots) and slots or { slots[1] }
    for _, s in ipairs(check) do
        local v = c.slots[s]
        if v == nil or v == layout.key then return true end
    end
    return false
end

-- In per-widget mode: is this action bar (layer) picked from this design?
function S.BarChosen(layout, bar)
    local c = S.Choice()
    if not c or c.mode ~= "widget" or type(c.slots) ~= "table" then return true end
    local v = c.slots["actionbar." .. tostring(bar)]
    return v == nil or v == layout.key
end

-- The packs of a design (export `packs`; without them one "UI" pack with every parent).
function S.PacksOf(layout)
    local list = {}
    if type(layout.packs) == "table" then
        for _, pk in ipairs(layout.packs) do
            if type(pk) == "table" and type(pk.parents) == "table" then list[#list + 1] = pk end
        end
    end
    if #list == 0 then
        local ids = {}
        for _, p in ipairs(type(layout.parents) == "table" and layout.parents or {}) do ids[#ids + 1] = ParentId(p) end
        list[1] = { id = "ui", name = layout.name, kind = "UI", parents = ids }
    end
    return list
end

-- Every slot any design provides: { slot =, label =, rank =, providers = { { layout =, p = }, ... } }, sorted.
local SLOT_RANK = { frame = 1, group = 2, castbar = 3, actionbar = 4, buffs = 5, debuffs = 5, questtracker = 6,
    meter = 6, threat = 6, chat = 6, minimap = 6, micromenu = 6, bags = 6, xpbar = 6, repbar = 6, settings = 7,
    onebag = 7, skin = 8, custom = 9 }
function S.ChoiceRows()
    local rows, byslot = {}, {}
    for _, layout in ipairs(S.layouts) do
        for _, p in ipairs(type(layout.parents) == "table" and layout.parents or {}) do
            for _, s in ipairs(S.MainSlots(layout, p)) do
                local r = byslot[s]
                if not r then
                    local head = s:match("^([%a]+)") or s
                    r = { slot = s, rank = SLOT_RANK[head] or 6, providers = {} }
                    if head == "custom" or head == "skin" then
                        r.label = tostring(p.name or p.type or p.id) .. (head == "custom" and (" (" .. layout.name .. ")") or "")
                    else
                        r.label = S.SlotLabel(s)
                    end
                    byslot[s] = r
                    rows[#rows + 1] = r
                end
                local dup = false
                for _, e in ipairs(r.providers) do if e.layout == layout then dup = true end end
                if not dup then r.providers[#r.providers + 1] = { layout = layout, p = p } end
            end
        end
    end
    table.sort(rows, function(a, b)
        if a.rank ~= b.rank then return a.rank < b.rank end
        return a.label < b.label
    end)
    return rows
end

-- Saves a choice for this character and uses it now (out of combat; else when combat ends).
function S.SetChoice(c)
    if type(c) ~= "table" then return false end
    FormalizeDB.choices = FormalizeDB.choices or {}
    c.known = {}
    for _, l in ipairs(S.layouts) do c.known[l.key] = true end
    if c.mode ~= "widget" then c.mode = "ui"; c.slots = nil end
    if c.mode == "widget" then c.slots = type(c.slots) == "table" and c.slots or {} end
    FormalizeDB.choices[S.CharKey()] = c
    S.UseChoice(c)
    return S.ApplyActive(true)
end

-- Marks the designs a choice uses as active (nothing else), without rebuilding.
function S.UseChoice(c)
    c = c or S.Choice()
    if not c then return end
    local want = {}
    if c.mode == "widget" and type(c.slots) == "table" then
        for _, key in pairs(c.slots) do
            if key ~= "none" and S.LayoutByKey(key) then want[key] = true end
        end
        -- slots nobody picked yet keep the designs that already provide them (none, if none)
    else
        local l = S.LayoutByKey(c.ui) or DefaultLayout()
        if l then want[l.key] = true end
    end
    for _, l in ipairs(S.layouts) do
        local on = want[l.key] == true
        if on ~= S.IsActive(l) then MarkActive(l, on) end
    end
end

---------------------------------------------------------------------------
-- Conflicts: two active designs that provide the same slot.
-- A slot is something only one frame should do: "frame.player" (a player unit
-- frame), "uf.player.health" (a bar tracking the player's health), "group.party",
-- "actionbar", "minimap", "settings". The exporter lists them per parent
-- (`slots`); for format 1 layouts they are worked out here.
---------------------------------------------------------------------------
local SLOT_UNITS = {
    player = "Player", target = "Target", targettarget = "Target of Target", focus = "Focus",
    focustarget = "Focus Target", pet = "Pet",
}
local SLOT_STATS = {
    health = "Health", power = "Resource", cast = "Cast Bar", threat = "Threat", xp = "XP",
    ["xp.rested"] = "Rested XP", reputation = "Reputation",
}

function S.SlotLabel(slot)
    local u = slot:match("^frame%.(.+)$")
    if u then return (SLOT_UNITS[u] or u) .. " frame" end
    local g = slot:match("^group%.(.+)$")
    if g then return g:sub(1, 1):upper() .. g:sub(2) .. " frames" end
    local unit, stat = slot:match("^uf%.([^%.]+)%.(.+)$")
    if unit then
        local un = SLOT_UNITS[unit] or (unit:sub(1, 1):upper() .. unit:sub(2))
        return un .. " " .. (SLOT_STATS[stat] or stat) .. " bar"
    end
    if slot == "actionbar" then return "Action bars" end
    local bar = slot:match("^actionbar%.(.+)$")
    if bar == "pet" then return "Pet bar" end
    if bar == "stance" then return "Stance bar" end
    if bar then return "Action bar " .. bar end
    if slot == "minimap" then return "Minimap" end
    if slot == "settings" then return "Settings window" end
    if slot == "chat" then return "Chat" end
    if slot == "micromenu" then return "Micro menu" end
    if slot == "bags" then return "Bag buttons" end
    local named = { buffs = "Buffs", debuffs = "Debuffs", questtracker = "Quest tracker", meter = "Damage meter",
        threat = "Threat meter", onebag = "Bag window", xpbar = "XP bar", repbar = "Reputation bar" }
    if named[slot] then return named[slot] end
    local cast = slot:match("^castbar%.(.+)$")
    if cast then return (SLOT_UNITS[cast] or cast) .. " cast bar" end
    local custom = slot:match("^custom:.-/([^/]+)$")
    if custom then return "Custom: " .. custom end
    local skin = slot:match("^skin%.(.+)$")
    if skin then return "Window skin (" .. skin .. ")" end
    return slot
end

function S.SlotsOf(p)
    if p.FormalizeSlots then return p.FormalizeSlots end
    local set = {}
    if type(p.slots) == "table" then
        for _, s in ipairs(p.slots) do set[s] = true end
        -- "actionbar" is split per Blizzard bar: two designs with bar 1 conflict, bar 1 and bar 2 don't
        if set.actionbar and S.ActionBars then
            set.actionbar = nil
            local index = 0
            for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
                if tostring(l.kind or ""):lower() == "actionbar" then
                    index = index + 1
                    set["actionbar." .. tostring(S.ActionBars.ResolveBar(l, index))] = true
                end
            end
            if index == 0 then set.actionbar = true end
        end
    else
        local unit = type(p.unit) == "string" and p.unit:lower() or nil
        if unit then set["frame." .. unit] = true end
        for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
            if l.kind == "bar" and type(l.bind) == "string" then
                local u, stat = l.bind:lower():match("^([^%.]+)%.([^%.]+)")
                if u == "unit" then u = unit end
                if u and stat then set["uf." .. u .. "." .. stat] = true end
            elseif l.kind == "bar" and type(l.source) == "string" then
                set[l.source] = true
            end
        end
    end
    p.FormalizeSlots = set
    return set
end

function S.ComputeConflicts()
    local owners = {}   -- slot -> list of { layout, p }
    local choice = S.Choice()
    local perWidget = choice and choice.mode == "widget" and type(choice.slots) == "table"
    for _, layout in ipairs(S.layouts) do
        if type(layout.parents) == "table" then
            for _, p in ipairs(layout.parents) do p.FormalizeSuppressed = nil; p.FormalizeUnchosen = nil end
        end
        if S.IsActive(layout) and type(layout.parents) == "table" then
            for _, p in ipairs(layout.parents) do
                -- a parent that is turned off (disabled in the designer) provides nothing
                local off = p.disabled and S.IsParentOff(layout.key .. "/" .. tostring(p.id or p.name), p)
                local slots
                if perWidget then
                    -- per widget: only the slots picked from this design (or not picked yet) count
                    slots = {}
                    if S.ParentChosen(layout, p, choice) then
                        for _, s in ipairs(S.MainSlots(layout, p)) do
                            local v = choice.slots[s]
                            if v == nil or v == layout.key then slots[s] = true end
                        end
                    else
                        p.FormalizeSuppressed, p.FormalizeUnchosen = true, true
                    end
                else
                    slots = {}
                    for s in pairs(S.SlotsOf(p)) do slots[s] = true end
                    for _, s in ipairs(S.MainSlots(layout, p)) do slots[s] = true end
                end
                for slot in pairs(off and {} or slots) do
                    owners[slot] = owners[slot] or {}
                    table.insert(owners[slot], { layout = layout, p = p })
                end
            end
        end
    end
    local byPair, list = {}, {}
    for slot, entries in pairs(owners) do
        for i = 1, #entries do
            for j = i + 1, #entries do
                local a, b = entries[i], entries[j]
                if a.layout ~= b.layout then
                    if a.layout.key > b.layout.key then a, b = b, a end
                    local key = a.layout.key .. "/" .. tostring(a.p.id or a.p.name) .. "|"
                        .. b.layout.key .. "/" .. tostring(b.p.id or b.p.name)
                    local c = byPair[key]
                    if not c then
                        c = { a = a, b = b, slots = {}, key = key }
                        byPair[key] = c
                        list[#list + 1] = c
                    end
                    table.insert(c.slots, slot)
                end
            end
        end
    end
    table.sort(list, function(x, y) return x.key < y.key end)
    local unresolved = 0
    for _, c in ipairs(list) do
        table.sort(c.slots)
        local winner
        for _, slot in ipairs(c.slots) do
            local w = FormalizeDB.winner[slot]
            if w == c.a.layout.key then winner = c.a elseif w == c.b.layout.key then winner = c.b end
        end
        -- a parent that hides others like it wins against one that doesn't (no window needed)
        if not winner then
            local ha, hb = c.a.p.hideOthers == true, c.b.p.hideOthers == true
            if ha ~= hb then winner = ha and c.a or c.b end
        end
        c.resolved = winner ~= nil
        if not winner then
            unresolved = unresolved + 1
            -- Until the player chooses, the design that was turned on first wins.
            local oa = FormalizeDB.activeOrder[c.a.layout.key] or math.huge
            local ob = FormalizeDB.activeOrder[c.b.layout.key] or math.huge
            winner = (oa <= ob) and c.a or c.b
        end
        c.winner = winner
        local loser = winner == c.a and c.b or c.a
        loser.p.FormalizeSuppressed = true
    end
    S.conflicts = list
    S.unresolved = unresolved
    return list
end

-- The player picked `entry` (c.a or c.b) for conflict c.
function S.ChooseWinner(c, entry)
    for _, slot in ipairs(c.slots) do FormalizeDB.winner[slot] = entry.layout.key end
    return S.ApplyActive(true)
end

---------------------------------------------------------------------------
-- Per-frame settings (Settings window): hidden and scale
---------------------------------------------------------------------------
-- Is a parent turned off: hidden in the settings window, or disabled in the designer
-- (exported with disabled = true) or left out of the layout in use, and not turned on in the settings window since.
function S.IsParentOff(key, def)
    if FormalizeDB.parentHidden[key] then return true end
    if type(def) == "table" and (def.disabled or (S.UiTab and S.UiTab.Off(def))) and not (FormalizeDB.parentShown and FormalizeDB.parentShown[key]) then return true end
    return false
end

-- Turns a parent on or off (saved per character).
function S.SetParentShown(key, def, on)
    FormalizeDB.parentShown = FormalizeDB.parentShown or {}
    if on then
        FormalizeDB.parentHidden[key] = nil
        if type(def) == "table" and (def.disabled or (S.UiTab and S.UiTab.Off(def))) then FormalizeDB.parentShown[key] = true end
    else
        FormalizeDB.parentHidden[key] = true
        FormalizeDB.parentShown[key] = nil
    end
end

-- The parent table for a frame key ("<layout key>/<parent id>"), or nil.
function S.DefByKey(key)
    for _, layout in ipairs(S.layouts) do
        for _, f in ipairs(layout.frames or {}) do
            if f.FormalizeKey == key then return f.FormalizeDef end
        end
    end
    return nil
end

function S.FrameHidden(f)
    -- A parent drawn outside the page is hidden until something opens it (S.SetOpened).
    -- (A window skin shows with its Blizzard window instead.)
    if f.FormalizeDef and f.FormalizeDef.offscreen and not f.FormalizeSkin and not f.FormalizeSettings and not S.opened[f.FormalizeKey] then
        return true
    end
    if S.IsParentOff(f.FormalizeKey, f.FormalizeDef) then return true end
    if S.UiTab and S.UiTab.BarOff(f.FormalizeDef) then return true end   -- more action bars than the UI shows
    for _, sec in ipairs(f.FormalizeSections or {}) do
        if FormalizeDB.sectionHidden[sec] then return true end
    end
    return false
end

function S.FrameScale(f)
    local s = tonumber(FormalizeDB.parentScale[f.FormalizeKey]) or 1
    for _, sec in ipairs(f.FormalizeSections or {}) do
        s = s * (tonumber(FormalizeDB.sectionScale[sec]) or 1)
    end
    if S.UiTab then   -- its size in the layout in use, and the UI's own "size of the unit frames"
        local _, _, ps = S.UiTab.Place(f.FormalizeDef)
        s = s * ps * S.UiTab.UnitScale(f.FormalizeDef)
    end
    -- the size of the whole UI (U1 3.6): every frame grows and shrinks around its own anchor
    -- (R.HomeXY), so the UI doesn't shrink towards the middle of the screen
    s = s * S.GlobalScale()
    if s < 0.25 then s = 0.25 elseif s > 4 then s = 4 end
    return s
end

-- Opens or closes a parent that lies outside the page ("hidden until opened"). It
-- opens centred on the screen and closes again at the next login.
function S.SetOpened(key, on)
    if InCombatLockdown() then
        S.Print("You can't open or close frames in combat.")
        return false
    end
    S.opened[key] = on and true or nil
    if on then S.SetParentShown(key, S.DefByKey(key), true) end
    return S.ApplyActive(true)
end

function S.IsOpened(key)
    return S.opened[key] == true
end

---------------------------------------------------------------------------
-- Root frames: the design's page (design.width x design.height, 1920x1080 when
-- a layout doesn't say) as a "design screen", scaled to fit the game window
-- with its proportions kept. Designs with different page sizes get one root each.
---------------------------------------------------------------------------
function S.PageSize(layout)
    local d = type(layout) == "table" and type(layout.design) == "table" and layout.design or {}
    local w, h = tonumber(d.width), tonumber(d.height)
    if not w or w < 16 then w = S.DESIGN_W end
    if not h or h < 16 then h = S.DESIGN_H end
    return w, h
end

-- The size and opacity of the whole UI: settings general.scale / general.opacity (Config.lua),
-- or the older saved globalScale.
local function SettingNumber(key, fallback)
    if S.Config and S.Config.Get then
        local ok, v = pcall(S.Config.Get, key)
        if ok and tonumber(v) then return tonumber(v) end
    end
    return fallback
end
function S.GlobalScale()
    return SettingNumber("general.scale", tonumber(FormalizeDB and FormalizeDB.globalScale) or 1)
end
function S.GlobalAlpha()
    return SettingNumber("general.opacity", 1)
end

local function ScaleRoot(root, w, h, extra)
    -- the page only fits the screen; the size of the whole UI is applied per frame (S.FrameScale)
    root:SetScale(math.min(w / root.FormalizeW, h / root.FormalizeH))
    root:SetAlpha(S.GlobalAlpha())
end

function S.UpdateRootScale()
    if not S.root then return end
    if InCombatLockdown() then
        -- The roots hold secure unit buttons, so they can't be rescaled in combat.
        S.pendingScale = true
        return
    end
    local w, h = UIParent:GetWidth(), UIParent:GetHeight()
    if not w or w <= 0 or not h or h <= 0 then return end
    local extra = S.GlobalScale()
    for _, root in pairs(S.roots) do ScaleRoot(root, w, h, extra) end
    -- every frame takes the new size around its anchor
    if S.Render and S.Render.Position then
        for _, layout in ipairs(S.layouts or {}) do
            for _, f in ipairs(layout.frames or {}) do pcall(S.Render.Position, f) end
        end
    end
end

-- The root frame for a layout's page size (made the first time it is needed).
function S.RootFor(layout)
    local pw, ph = S.PageSize(layout)
    local key = pw .. "x" .. ph
    local root = S.roots[key]
    if root then return root end
    root = CreateFrame("Frame", nil, UIParent)
    root:SetSize(pw, ph)
    root:SetPoint("CENTER")
    root.FormalizeW, root.FormalizeH = pw, ph
    S.roots[key] = root
    local w, h = UIParent:GetWidth(), UIParent:GetHeight()
    if w and w > 0 and h and h > 0 and not InCombatLockdown() then
        ScaleRoot(root, w, h, S.GlobalScale())
    end
    return root
end

function S.BuildLayout(layout)
    -- (marked while building: a fault inside asks for a rebuild, which must not build it twice)
    if layout.built or layout.building then return end
    layout.building = true
    local ok, err = pcall(S.Render.Layout, layout)
    layout.building = nil
    if not ok then
        S.Warn("layout:" .. layout.folder, "Could not build '" .. layout.name .. "': " .. tostring(err))
    end
    layout.built = true
end

-- The parent frame (with FormalizeKey) a widget's frame lives in, or nil.
local function OwnerOf(fr)
    local n = 0
    while type(fr) == "table" and n < 30 do
        if rawget(fr, "FormalizeKey") ~= nil then return fr end
        local ok, p = pcall(fr.GetParent, fr)
        if not ok then return nil end
        fr, n = p, n + 1
    end
    return nil
end

-- Widgets (S.Bindings) of parents not in use stop updating: a design that is off, a parent
-- another design provides, or one turned off in the settings. (Only widgets this turned off
-- are turned on again: Controls.lua turns some off for good.)
function S.UnloadWidgets()
    if not (S.Bindings and type(S.Bindings.all) == "table") then return end
    for _, w in ipairs(S.Bindings.all) do
        if w.FormalizeOwner == nil then w.FormalizeOwner = OwnerOf(w.frame) or false end
        local f = w.FormalizeOwner
        if f then
            local def, layout = f.FormalizeDef, f.FormalizeLayout
            local off = (layout and not S.IsActive(layout)) or (def and (def.FormalizeSuppressed or def.FormalizeFaulted))
                or S.IsParentOff(f.FormalizeKey, def)
            if off and not w.disabled then
                w.disabled, w.FormalizeCoreOff = true, true
            elseif not off and w.FormalizeCoreOff then
                w.disabled, w.FormalizeCoreOff = nil, nil
            end
        end
    end
end

-- Builds, shows and hides frames so the screen matches the active set.
-- Not possible in combat, because unit frames are secure frames.
local function ApplyActiveOnce(quietConflicts)
    if not S.built then return false end
    if InCombatLockdown() then
        S.pendingApply = true
        return false
    end
    S.pendingApply = false
    if S.unlocked then S.Render.SetUnlocked(false, true) end
    -- Blizzard frames: only those no parent in use hides any more are given back (at the end)
    local partial = S.Render.BeginHide and S.Render.EndHide
    if partial then S.Render.BeginHide() else S.Render.RestoreBlizzard() end
    S.ComputeConflicts()
    S.parents = {}
    -- turn off first, then on: a parent of another design that takes over the same Blizzard
    -- frames (minimap, micro buttons, chat) gets them last
    for _, layout in ipairs(S.layouts) do
        if not S.IsActive(layout) and layout.built then S.Render.HideLayout(layout) end
    end
    for _, layout in ipairs(S.layouts) do
        if S.IsActive(layout) then
            S.BuildLayout(layout)
            S.Render.ShowLayout(layout)
            for _, f in ipairs(layout.frames or {}) do
                if f.FormalizeOn and not f.FormalizeSettings and not f.FormalizeSkin and not f.FormalizePartyCell then
                    S.parents[#S.parents + 1] = f
                end
            end
            S.Render.HideReplaced(layout)
        end
    end
    if partial then S.Render.EndHide() end
    S.UnloadWidgets()
    pcall(S.Bindings.RefreshAll)
    if S.ActionBars and S.ActionBars.ApplyCollapse then pcall(S.ActionBars.ApplyCollapse) end
    if S.Settings and S.Settings.Refresh then pcall(S.Settings.Refresh) end
    if S.Designs and S.Designs.Refresh then pcall(S.Designs.Refresh) end
    if S.unresolved and S.unresolved > 0 and not quietConflicts and S.Designs and not S.NeedsChoice() then
        S.After(1, function()
            if not InCombatLockdown() then pcall(S.Designs.ShowConflicts) end
        end)
    end
    return true
end

-- Turns the designs in use on and the rest off. Asked again while it runs (a failing element
-- switching its Widget off does that), it runs once more afterwards instead of inside itself.
function S.ApplyActive(quietConflicts)
    if S.applying then
        S.applyAgain = true
        return true
    end
    S.applying = true
    local ok, result, passes = true, false, 0
    repeat
        S.applyAgain = false
        passes = passes + 1
        ok, result = pcall(ApplyActiveOnce, quietConflicts)
    until not ok or not S.applyAgain or passes >= 3
    S.applying = false
    if not ok then error(result, 0) end
    return result
end

-- What was moved, resized, hidden or recoloured in the game belongs to the export it was done on. A new export has other
-- places and other parts, so what is left of the old one would be laid over it: it is put aside when the design was exported
-- again (one step back is kept: /formalize restore). Settings, gold, quests and everything else of the player's stays.
S.OF_EXPORT = { "parts", "offsets", "parentScale", "parentHidden", "parentShown", "adjust", "sectionScale", "sectionHidden", "fade" }
local function Of(key, layout)   -- "Formalize_Addon:Halo/player_frame@3" belongs to "Formalize_Addon:Halo"
    return type(key) == "string" and (key == layout or key:sub(1, #layout + 1) == layout .. "/" or key:sub(1, #layout + 1) == layout .. "@")
end
function S.FreshExports()
    local db = FormalizeDB
    if type(db) ~= "table" then return 0 end
    db.exports = type(db.exports) == "table" and db.exports or {}
    local cleared = 0
    for _, l in ipairs(S.layouts) do
        local now = l.exportedAt and (tostring(l.exportedAt) .. " " .. tostring(l.exported or "")) or nil
        if now and l.key and db.exports[l.key] ~= now then
            db.exports[l.key] = now
            local old, any = {}, false
            for _, name in ipairs(S.OF_EXPORT) do
                local t = db[name]
                if type(t) == "table" then
                    for k, v in pairs(t) do
                        if Of(k, l.key) then
                            old[name] = old[name] or {}
                            old[name][k] = v
                            any = true
                        end
                    end
                    for k in pairs(old[name] or {}) do t[k] = nil; cleared = cleared + 1 end
                end
            end
            if any then
                db.before = type(db.before) == "table" and db.before or {}
                db.before[l.key] = old
                S.After(3, function() S.Print(("%s was exported again: changes made in the game on the older export were put aside. /formalize restore brings them back."):format(tostring(l.name))) end)
            end
            db.client = nil   -- (what this client can draw is found out anew)
        end
    end
    return cleared
end
function S.RestoreBefore()
    local db, n = FormalizeDB, 0
    for key, old in pairs(type(db) == "table" and type(db.before) == "table" and db.before or {}) do
        for name, t in pairs(old) do
            db[name] = type(db[name]) == "table" and db[name] or {}
            for k, v in pairs(t) do db[name][k] = v; n = n + 1 end
        end
        db.before[key] = nil
    end
    S.Print(n > 0 and "Your earlier changes are back. Type /reload to see them." or "There is nothing to bring back.")
    return n
end

function S.TryBuild()
    if InCombatLockdown() then
        S.pendingBuild = true
        S.Print("You are in combat. Your design will appear when combat ends.")
        return
    end
    S.pendingBuild = false

    if not S.built then
        local ok, err = pcall(S.FreshExports)
        if not ok then S.Debug("Saved changes: " .. tostring(err)) end
    end
    if not S.root then
        S.root = CreateFrame("Frame", "FormalizeRoot", UIParent)
        S.root:SetSize(S.DESIGN_W, S.DESIGN_H)
        S.root:SetPoint("CENTER")
        S.root.FormalizeW, S.root.FormalizeH = S.DESIGN_W, S.DESIGN_H
        S.roots[S.DESIGN_W .. "x" .. S.DESIGN_H] = S.root
    end
    S.UpdateRootScale()
    S.built = true

    if #S.layouts == 0 then
        S.Print("No design found. Export one from Formalize Designer (it goes to Interface\\AddOns\\Formalize_Addon).")
        return
    end

    -- Saved choice: which designs are active. Older saves had one "active" layout.
    local firstTime = false
    if FormalizeDB.activeSet == nil then
        FormalizeDB.activeSet = {}
        if FormalizeDB.active then
            for _, l in ipairs(S.layouts) do
                if l.key == FormalizeDB.active then MarkActive(l, true) end
            end
        end
        firstTime = true
    end
    FormalizeDB.seen = FormalizeDB.seen or {}
    FormalizeDB.choices = FormalizeDB.choices or {}
    S.AutoChoice()   -- what only one design offers is used straight away
    if S.Choice() then
        -- the player's choice (a design that appeared since stays off until chosen)
        S.UseChoice()
    elseif #S.layouts == 1 then
        if ActiveCount() == 0 then MarkActive(S.layouts[1], true) end
    elseif ActiveCount() ~= 1 then
        -- several designs and no choice yet: one whole UI (the newest export) until the player
        -- chooses, never two at once (0.5 turned every new design on, so they overlapped)
        local d = DefaultLayout()
        for _, l in ipairs(S.layouts) do
            if S.IsActive(l) and l ~= d then MarkActive(l, false) end
        end
        if d and not S.IsActive(d) then MarkActive(d, true) end
    end
    if ActiveCount() == 0 then
        local d = DefaultLayout()
        if d then MarkActive(d, true) end
    end
    for _, l in ipairs(S.layouts) do FormalizeDB.seen[l.key] = true end

    S.ApplyActive(true)
    pcall(S.Bindings.DetectPercentScale)
    if S.NeedsChoice() then S.PromptChoice() end
end

-- Opens the design chooser (now, or when combat ends).
function S.PromptChoice()
    if InCombatLockdown() then S.pendingChooser = true return end
    S.pendingChooser = false
    S.After(1, function()
        if InCombatLockdown() then S.pendingChooser = true return end
        if not (S.Designs and S.Designs.ShowChooser and pcall(S.Designs.ShowChooser, true)) then
            S.Print("Several designs are installed. Type /formalize designs to choose which to use.")
        end
    end)
end

---------------------------------------------------------------------------
-- Events
---------------------------------------------------------------------------
local events = CreateFrame("Frame")
events:RegisterEvent("ADDON_LOADED")
events:RegisterEvent("PLAYER_LOGIN")
events:RegisterEvent("PLAYER_REGEN_ENABLED")
events:RegisterEvent("UI_SCALE_CHANGED")
events:RegisterEvent("DISPLAY_SIZE_CHANGED")
events:RegisterEvent("PLAYER_ENTERING_WORLD")
pcall(events.RegisterEvent, events, "EDIT_MODE_LAYOUTS_UPDATED")
pcall(events.RegisterEvent, events, "ADDON_ACTION_BLOCKED")
pcall(events.RegisterEvent, events, "ADDON_ACTION_FORBIDDEN")

---------------------------------------------------------------------------
-- Blocked actions (/formalize taint): the game reports a protected call it refused with
-- ADDON_ACTION_BLOCKED (only in combat) or ADDON_ACTION_FORBIDDEN (never allowed to addons: the
-- "Formalize has been blocked from an action only available to the Blizzard UI" window), naming the
-- addon whose code tainted the call and the function. The last ones are kept (also across a
-- /reload, in FormalizeDB.taintLog) so the player can report them.
---------------------------------------------------------------------------
S.taintLog = {}

-- The combat log (COMBAT_LOG_EVENT_UNFILTERED), asked for in one place. Clients with their own
-- meter (C_DamageMeter) refuse it to addons, and asking there is a blocked action, so it is never
-- asked for on them, nor again on a client that refused it once (FormalizeDB.cleuRefused = build).
-- Frames that ask before the saved settings are read wait for them. S.CombatLog(frame) returns
-- true when the frame was registered (or will be), false when the client won't give it.
local cleuWaiting = {}
local function Build() return GetBuildInfo and select(4, GetBuildInfo()) or 0 end
function S.CombatLogAllowed()
    if C_DamageMeter ~= nil then return false end
    if type(FormalizeDB) == "table" and FormalizeDB.cleuRefused == Build() then return false end
    return true
end
local function TryCleu(frame)
    if not S.CombatLogAllowed() then return false end
    S.tryingCleu = true
    local ok = pcall(frame.RegisterEvent, frame, "COMBAT_LOG_EVENT_UNFILTERED") == true
    S.tryingCleu = nil
    return ok and S.CombatLogAllowed()
end
function S.CombatLog(frame)
    if not S.CombatLogAllowed() then return false end
    if type(FormalizeDB) ~= "table" then cleuWaiting[#cleuWaiting + 1] = frame; return true end
    return TryCleu(frame)
end
function S.CombatLogFlush()
    local list = cleuWaiting
    cleuWaiting = {}
    for _, f in ipairs(list) do TryCleu(f) end
end

function S.OnActionBlocked(event, addon, fn)
    if addon ~= ADDON_NAME then return end
    -- any part of Formalize asking for the combat log on a client that refuses it
    local st = debugstack and select(2, pcall(debugstack, 2, 12, 0))
    local fromCleu = type(st) == "string" and (st:find("TryCleu", 1, true) or (st:find("Meter.lua", 1, true) and st:find("Need", 1, true)))
    -- (the event may come at once or a moment later: the stack names the asking code then)
    if (S.tryingCleu or (S.Meter and S.Meter.tryingCleu) or fromCleu) and type(FormalizeDB) == "table" then
        FormalizeDB.cleuRefused = Build()
        S.tryingCleu = nil
        if S.Meter then S.Meter.cleu = false end
        return
    end
    local e = { event = event, fn = tostring(fn or "?"), combat = InCombatLockdown() and true or false,
        at = date and date("%H:%M:%S") or "", version = S.VERSION }
    if debugstack then
        local ok, st = pcall(debugstack, 2, 8, 0)
        if ok and type(st) == "string" then e.stack = st end
    end
    table.insert(S.taintLog, e)
    while #S.taintLog > 20 do table.remove(S.taintLog, 1) end
    if type(FormalizeDB) == "table" then
        FormalizeDB.taintLog = FormalizeDB.taintLog or {}
        table.insert(FormalizeDB.taintLog, e)
        while #FormalizeDB.taintLog > 10 do table.remove(FormalizeDB.taintLog, 1) end
    end
    S.Warn("taint:" .. e.fn, "The game blocked " .. e.fn .. " (" .. (event == "ADDON_ACTION_FORBIDDEN" and "forbidden"
        or "in combat") .. "). Type /formalize taint for details and please report it.")
end

function S.PrintTaint(arg)
    local log = S.taintLog
    if #log == 0 and type(FormalizeDB) == "table" and type(FormalizeDB.taintLog) == "table" then log = FormalizeDB.taintLog end
    if arg == "clear" then
        S.taintLog = {}
        if type(FormalizeDB) == "table" then FormalizeDB.taintLog = {} end
        S.Print("Blocked-action log cleared.")
        return
    end
    if #log == 0 then
        S.Print("The game has not blocked anything Formalize did.")
        return
    end
    local e = log[#log]
    S.Print("Last blocked action: |cffffb000" .. e.fn .. "|r (" .. tostring(e.event) .. ", "
        .. (e.combat and "in combat" or "out of combat") .. ", " .. tostring(e.at) .. ", Formalize " .. tostring(e.version) .. ")")
    if #log > 1 then
        local seen, names = {}, {}
        for i = #log - 1, 1, -1 do
            local n = log[i].fn
            if not seen[n] then seen[n] = true; names[#names + 1] = n end
        end
        S.Line("   Earlier: " .. table.concat(names, ", "))
    end
    if e.stack and arg == "stack" then S.Line(e.stack) elseif e.stack then S.Line("   Type /formalize taint stack for the call stack.") end
end

-- Blizzard may move or show frames a design replaces after login (Edit Mode layouts,
-- the classic action bar code): look again a little later.
local function ReHideSoon()
    if not S.built then return end
    for _, delay in ipairs({ 0.2, 1.5, 4 }) do
        S.After(delay, function() if S.Render and S.Render.ReHide then pcall(S.Render.ReHide) end end)
    end
end

events:SetScript("OnEvent", function(_, event, arg1, arg2)
    if event == "ADDON_ACTION_BLOCKED" or event == "ADDON_ACTION_FORBIDDEN" then
        pcall(S.OnActionBlocked, event, arg1, arg2)
    elseif event == "ADDON_LOADED" then
        if arg1 == ADDON_NAME then
            FormalizeDB = FormalizeDB or {}
            FormalizeDB.offsets = FormalizeDB.offsets or {}
            FormalizeDB.activeOrder = FormalizeDB.activeOrder or {}
            FormalizeDB.winner = FormalizeDB.winner or {}
            FormalizeDB.parentHidden = FormalizeDB.parentHidden or {}
            FormalizeDB.parentShown = FormalizeDB.parentShown or {}
            FormalizeDB.parentScale = FormalizeDB.parentScale or {}
            FormalizeDB.sectionHidden = FormalizeDB.sectionHidden or {}
            FormalizeDB.sectionScale = FormalizeDB.sectionScale or {}
            if FormalizeDB.hideBlizzard == nil then FormalizeDB.hideBlizzard = true end
            pcall(S.CombatLogFlush)
        end
    elseif event == "PLAYER_LOGIN" then
        S.TryBuild()
    elseif event == "PLAYER_ENTERING_WORLD" or event == "EDIT_MODE_LAYOUTS_UPDATED" then
        ReHideSoon()
        -- Every saved setting once more when the world stands: what the game made or changed after the first time gets them too.
        if event == "PLAYER_ENTERING_WORLD" and not S.settledIn then
            S.settledIn = true
            S.After(2, function() S.AfterCombat(function() if S.built then S.ApplyActive(true) end end) end)
        end
    elseif event == "PLAYER_REGEN_ENABLED" then
        S.RunAfterCombat()
        if S.pendingBuild then S.TryBuild() end
        if S.pendingApply then S.ApplyActive() end
        if S.Render and S.Render.ReHide then pcall(S.Render.ReHide) end
        if S.pendingChooser then S.PromptChoice() end
        if S.pendingScale then
            S.pendingScale = false
            S.UpdateRootScale()
        end
    else -- UI_SCALE_CHANGED, DISPLAY_SIZE_CHANGED
        S.UpdateRootScale()
    end
end)

---------------------------------------------------------------------------
-- Slash commands: /formalize
---------------------------------------------------------------------------
local HELP = {
    "|cff3a86d9/formalize designs|r - choose the design to use: one whole UI, or per widget",
    "|cff3a86d9/formalize restore|r - bring back what you changed in the game before the last export",
    "|cff3a86d9/formalize conflicts|r - compare designs that both provide the same frame or bar",
    "|cff3a86d9/formalize settings|r - open or close the settings window",
    "|cff3a86d9/formalize ui|r, |cff3a86d9widgets|r or |cff3a86d9components|r - the settings of the design in use: all of it, one widget, or one part",
    "|cff3a86d9/formalize layout <name>|r - switch the UI's layout (Blizzard, Stacked Narrow, Stacked Wide...)",
    "|cff3a86d9/formalize layouts|r - use only one design or layout (a window)",
    "|cff3a86d9/formalize list|r - list designs and layouts in chat; /formalize list <number or name> uses only that one",
    "|cff3a86d9/formalize unlock|r - move frames with the mouse",
    "|cff3a86d9/formalize lock|r - stop moving frames",
    "|cff3a86d9/formalize reset|r - put every frame back where it was designed",
    "|cff3a86d9/formalize blizzard|r - show or hide the default Blizzard frames your designs replace",
    "|cff3a86d9/formalize bags|r - open or close the bag window",
    "|cff3a86d9/formalize profile|r - save the time of slow updates as reports (off by default)",
    "|cff3a86d9/formalize retry <ID>|r - try a switched-off element again (no ID: list them; all: every one)",
    "|cff3a86d9/formalize bugs|r - the Forever Bugs window: every addon's errors, Formalize's reports and blocked actions, with Copy",
    "|cff3a86d9/formalize taint|r - show the last action the game blocked for Formalize (/formalize taint clear)",
    "|cff3a86d9/formalize debug|r - turn extra messages on or off",
    "|cff3a86d9/way X Y|r - place a map pin (also /waypoint and /point)",
}

-- Other files add their own commands: S.AddCommand({ "session" }, "/formalize session - ...", fn(rest)).
S.extraCommands = {}
function S.AddCommand(names, help, fn)
    for _, n in ipairs(names) do S.extraCommands[n] = fn end
    if help then HELP[#HELP + 1] = help end
end

SLASH_FORMALIZE1 = "/formalize"
SLASH_FORMALIZE2 = "/fmlz"
SLASH_FORMALIZE3 = "/flz"
SlashCmdList.FORMALIZE = function(msg)
    msg = msg or ""
    local cmd = msg:lower():match("^%s*(%S*)")
    if cmd == "unlock" then
        S.Render.SetUnlocked(true)
    elseif cmd == "lock" then
        S.Render.SetUnlocked(false)
    elseif cmd == "reset" then
        if InCombatLockdown() then S.Print("You can't do that in combat.") return end
        wipe(FormalizeDB.offsets)
        for _, layout in ipairs(S.layouts) do
            for _, f in ipairs(layout.frames or {}) do S.Render.Position(f) end
        end
        S.Print("All frames are back in their designed places.")
    elseif cmd == "designs" or cmd == "design" then
        if #S.layouts == 0 then S.Print("No designs loaded.") return end
        local ok, err = false, "no chooser"
        if S.Designs and S.Designs.ShowChooser then ok, err = pcall(S.Designs.ShowChooser) end
        if not ok then
            S.Debug("Chooser: " .. tostring(err))
            SlashCmdList.FORMALIZE("list")
        end
    elseif cmd == "bugs" or cmd == "bug" or cmd == "errors" or cmd == "reports" then
        if S.Bugs then S.Bugs.Toggle(cmd == "reports" and "reports" or nil) end
    elseif cmd == "taint" or cmd == "blocked" then
        S.PrintTaint((msg:match("^%s*%S+%s+(%S+)") or ""):lower())
    elseif cmd == "conflicts" or cmd == "conflict" then
        if not S.built then return end
        S.ComputeConflicts()
        if #S.conflicts == 0 then S.Print("The designs in use don't conflict.") return end
        if not (S.Designs and pcall(S.Designs.ShowConflicts, true)) then S.Print("Could not open the window.") end
    elseif cmd == "settings" or cmd == "options" or cmd == "config" then
        if not (S.Settings and S.Settings.Toggle) then return end
        local ok, err = pcall(S.Settings.Toggle)
        if not ok then S.Print("Could not open the settings window: " .. tostring(err)) end
    elseif cmd == "layout" and S.UiTab and #S.UiTab.InUse() > 0 then
        S.UiTab.Switch(msg:match("^%s*%S+%s+(.-)%s*$") or "")   -- /flz layout Stacked Wide
    elseif cmd == "ui" or cmd == "widgets" or cmd == "components" then
        S.Settings.OpenTab(cmd)
    elseif cmd == "layouts" or cmd == "layout" then
        if #S.layouts == 0 then S.Print("No layouts loaded.") return end
        if not (S.Picker and pcall(S.Picker.Show)) then SlashCmdList.FORMALIZE("list") end
    elseif cmd == "list" or cmd == "preset" or cmd == "presets" then
        if #S.layouts == 0 then S.Print("No designs loaded.") return end
        local arg = (msg:match("^%s*%S+%s+(.-)%s*$") or ""):lower()
        if arg == "" then
            S.Print("Designs and layouts:")
            for i, layout in ipairs(S.layouts) do
                local mark = S.IsActive(layout) and " |cff3a86d9<- in use|r" or ""
                S.Line("   " .. i .. ". " .. layout.name .. "  |cff8b9aa6(" .. layout.folder .. ")|r" .. mark)
            end
            S.Line("   Type |cff3a86d9/formalize list 2|r to use only that one, or |cff3a86d9/formalize designs|r to choose several.")
            return
        end
        local pick = S.layouts[tonumber(arg) or 0]
        if not pick then
            for _, layout in ipairs(S.layouts) do
                if layout.name:lower() == arg or tostring(layout.id or ""):lower() == arg then pick = layout end
            end
        end
        if not pick then S.Print("Nothing called '" .. arg .. "'. Type /formalize list to see them all.") return end
        S.SwitchLayout(pick)
    elseif cmd == "blizzard" then
        if InCombatLockdown() then S.Print("You can't do that in combat.") return end
        FormalizeDB.hideBlizzard = not FormalizeDB.hideBlizzard
        S.ApplyActive(true)
        S.Print("The Blizzard frames your designs replace are now "
            .. (FormalizeDB.hideBlizzard and "hidden." or "shown."))
    elseif cmd == "play" then
        -- /flz play <name>: plays every timeline set to "On a command" with that name
        local name = (msg:match("^%s*%S+%s+(%S+)") or ""):lower()
        if name == "" or not (S.Anim and S.Anim.Fire) then
            S.Line("|cff66ccffFormalize|r: /flz play <name> plays the animations set to that command.")
        else
            S.Anim.Fire("command:" .. name)
        end
    elseif cmd == "toggle" then
        -- /flz toggle <name>: turns every timeline and Effect set to "During Toggle" with that name on or off
        local name = (msg:match("^%s*%S+%s+(%S+)") or ""):lower()
        if name == "" or not (S.Anim and S.Anim.Toggle) then
            S.Print("/flz toggle <name> turns the animations with that name on and off.")
        else
            S.Print("'" .. name .. "' is now " .. (S.Anim.Toggle(name) and "on." or "off."))
        end
    elseif cmd == "bags" or cmd == "bag" then
        if S.Bags and S.Bags.IsOn and S.Bags.IsOn() then S.Bags.Toggle()
        elseif ToggleAllBags then ToggleAllBags() end
    elseif cmd == "profile" or cmd == "profiling" then
        S.profiling = not S.profiling
        if FormalizeDB then FormalizeDB.profiling = S.profiling end
        S.Print("Profiling " .. (S.profiling and "on: updates that take 1 ms or more are saved as reports." or "off."))
    elseif cmd == "retry" then
        S.Retry(msg:match("^%s*%S+%s+(.+)$") or "")
    elseif cmd == "restore" then
        S.RestoreBefore()
    elseif cmd == "debug" then
        FormalizeDB.debug = not FormalizeDB.debug
        S.Print("Debug messages " .. (FormalizeDB.debug and "on." or "off."))
    elseif S.extraCommands[cmd] then
        S.extraCommands[cmd](msg:match("^%s*%S+%s+(.+)$") or "")
    else
        S.Print("version " .. S.VERSION .. ". Commands:")
        for _, line in ipairs(HELP) do S.Line("   " .. line) end
    end
end

---------------------------------------------------------------------------
-- Fonts. One font file rarely holds every alphabet, so a player's name in Russian, Korean or Chinese
-- letters would show as boxes. A text therefore gets a font FAMILY: the chosen font for Latin letters,
-- the client's own faces for the others, all at one size and outline. The game picks by the text itself,
-- so this also works for texts the game keeps secret. A plain SetFont pins the file for good: every text
-- of ours goes through S.SetFont. Returns false when the font can't be loaded (the caller falls back).
---------------------------------------------------------------------------
local ALPHABETS = { "roman", "russian", "korean", "simplifiedchinese", "traditionalchinese" }
local STOCK = { russian = "Fonts\\FRIZQT___CYR.TTF", korean = "Fonts\\2002.TTF",
    simplifiedchinese = "Fonts\\ARKai_T.TTF", traditionalchinese = "Fonts\\blei00d.TTF" }
local families, familySet, familyCount, stockRead, fontProbe = {}, setmetatable({}, { __mode = "k" }), 0, false, nil

local function FontLoads(path)
    if not fontProbe then
        local holder = CreateFrame("Frame")
        holder:Hide()
        fontProbe = holder:CreateFontString()
    end
    local ok, done = pcall(fontProbe.SetFont, fontProbe, path, 12, "")
    return ok and done ~= false
end

-- The client's own face of each alphabet, read from its own family once.
local function ReadStock()
    stockRead = true
    local own = GameFontNormal
    if type(own) ~= "table" or type(own.GetFontObjectForAlphabet) ~= "function" then return end
    for alphabet in pairs(STOCK) do
        local ok, member = pcall(own.GetFontObjectForAlphabet, own, alphabet)
        if ok and type(member) == "table" then
            local got, file = pcall(member.GetFont, member)
            if got and type(file) == "string" and file ~= "" then STOCK[alphabet] = file end
        end
    end
end

local function Family(path, size, flags, shadow)
    local key = path:lower() .. "|" .. size .. "|" .. flags .. (shadow and "|s" or "")
    local fam = families[key]
    if fam ~= nil then return fam end
    if not FontLoads(path) then return nil end   -- (not kept: a fresh start may read it a moment later)
    if not stockRead then ReadStock() end
    local members = {}
    for i, alphabet in ipairs(ALPHABETS) do
        members[i] = { alphabet = alphabet, file = STOCK[alphabet] or path, height = size, flags = flags }
    end
    familyCount = familyCount + 1
    local ok, made = pcall(CreateFontFamily, "FormalizeFontFamily" .. familyCount, members)
    if not ok or type(made) ~= "table" then families[key] = false return false end
    if shadow then   -- (a shadow only shows when it comes with the font)
        pcall(function()
            made:SetShadowColor(0, 0, 0, 0.9) made:SetShadowOffset(1, -1)
            for _, alphabet in ipairs(ALPHABETS) do
                local m = made:GetFontObjectForAlphabet(alphabet)
                if m then m:SetShadowColor(0, 0, 0, 0.9) m:SetShadowOffset(1, -1) end
            end
        end)
    end
    families[key], familySet[made] = made, true
    return made
end

function S.SetFont(fs, path, size, flags, shadow)
    flags = flags or ""
    if type(CreateFontFamily) ~= "function" or type(path) ~= "string" or type(size) ~= "number" or size <= 0
        or type(fs.SetFontObject) ~= "function" or type(fs.GetFontObject) ~= "function" then
        return fs:SetFont(path, size, flags)
    end
    local fam = Family(path, math.max(0.25, math.floor(size * 4 + 0.5) / 4), flags, shadow)
    if fam == nil then return false end
    if fam == false then return fs:SetFont(path, size, flags) end
    local cur = fs:GetFontObject()
    if cur == fam then return true end
    if cur and familySet[cur] then fs:SetFontObject(fam) return true end
    -- the first time, the text keeps its place and colour (which may be secret: only their type is looked at)
    local jh, jv, r, g, b, a
    if fs.GetJustifyH then jh = fs:GetJustifyH() end
    if fs.GetJustifyV then jv = fs:GetJustifyV() end
    if fs.GetTextColor then r, g, b, a = fs:GetTextColor() end
    fs:SetFontObject(fam)
    if type(jh) == "string" then fs:SetJustifyH(jh) end
    if type(jv) == "string" then fs:SetJustifyV(jv) end
    if type(r) == "number" then fs:SetTextColor(r, g, b, a) end
    return true
end
