-- Formalize: Formalize's own chat (layer kinds `chat` and `chatinput`; Widgets.lua dispatches here).
--
-- Blizzard's chat frames stay the game's chat engine (channels, chat filters of other addons,
-- message formatting, the secure edit box) but, while a design holds the chat, they are only
-- invisible data sources: alpha 0, click-through, never moved. Every message a Blizzard chat frame
-- shows is mirrored, after Blizzard's formatting and after every chat filter, by a hooksecurefunc
-- hook on its AddMessage into a plain ScrollingMessageFrame of Formalize's (no Blizzard art): one tab
-- per Blizzard chat window (General, Combat Log, windows and whisper windows opened later).
-- Tabs, wheel scrolling, scroll bar, jump to bottom, copy, links, fading, font size, timestamps
-- and the combat log filters ("My actions" / "What happened to me?") are Formalize's own, drawn
-- with the style kit.
-- Input: Blizzard's edit box keeps its function (slash commands, /cast and /target stay secure);
-- its art is at alpha 0, it sits in the design's `chatinput` box with the kit `editbox`, and the
-- arrow keys move the cursor / browse the history without Alt (SetAltArrowKeyMode(false)).
-- Turning the design off gives everything back.
--
-- Taint rules kept here: nothing is ever written into a Blizzard frame or table (all state is in
-- weak tables keyed by the Blizzard object); the only hook on a chat frame is the one on AddMessage,
-- whose body touches Formalize's own frames alone. Everything else the game does to its chat (clearing,
-- refiltering, recolouring, fading in, opening windows) is noticed from Formalize's own pass (C.Watch) and
-- events; calls on Blizzard frames are cosmetic (alpha, mouse, the edit box's place), never
-- on a protected frame in combat; Blizzard's dock, tab selection and chat settings are never
-- changed (Formalize's tabs are its own).
--
-- Settings: chat.fade (bool, def true), chat.fontsize (10-18, def 13; Alt + wheel changes it),
-- chat.timestamps (bool, def false; skipped while Blizzard's own chat timestamps are on),
-- chat.clock (12 or 24 hours, with or without seconds), chat.levels and chat.fullnames (bool,
-- def true): "[Channel] [Level] [Full name]: message". A level is known once the character was seen
-- as a unit, in the guild, as a friend or in /who; until then the line has none.
-- Web addresses are links: a click opens them in the copy window.

local S = Formalize
local C = { active = nil }
S.Chat = C
if S.Widgets then S.Widgets.Chat = C end

local FONT = "Fonts\\ARIALN.TTF"
local INSET = 6          -- the text starts 6 px from the box's left edge
local TAB_H = 20         -- tab strip
local SUB_H = 16         -- combat log filter strip
local SB_W = 6           -- scroll bar
local MAX_LINES = 1000   -- kept per tab
local TRIM = 100

local weak = { __mode = "k" }
local sources = setmetatable({}, weak)    -- Blizzard chat frame -> source record
local order = {}                           -- source records, in the order they were found
local hooked = setmetatable({}, weak)      -- Blizzard object -> { [method] = true }
local mouseSaved = setmetatable({}, weak)  -- Blizzard object -> { mouse, wheel } before it was muted
local ebSaved = setmetatable({}, weak)     -- Blizzard edit box -> how it was
local ebScripts = setmetatable({}, weak)   -- Blizzard edit box -> its scripts are hooked
local guard = false

local function St() return S.Style end

local function Setting(key, default)
    if S.Render and S.Render.Setting then return S.Render.Setting(key, default) end
    if S.Config and S.Config.Get then
        local ok, v = pcall(S.Config.Get, key)
        if ok and v ~= nil then return v end
    end
    return default
end

local function Secret(v)
    if S.Bindings and S.Bindings.IsSecret then return S.Bindings.IsSecret(v) == true end
    if type(issecretvalue) == "function" then
        local ok, s = pcall(issecretvalue, v)
        return ok and s == true
    end
    return false
end

local function Protected(o)
    if type(o) ~= "table" or not o.IsProtected then return false end
    local ok, p = pcall(o.IsProtected, o)
    return ok and p and true or false
end

-- May this Blizzard frame get non-cosmetic calls (mouse, points) right now?
local function CanTouch(o)
    return not (InCombatLockdown and InCombatLockdown() and Protected(o))
end

local function Call(o, method, ...)
    if type(o) ~= "table" or type(o[method]) ~= "function" then return nil end
    local ok, a, b, c, d, e, f = pcall(o[method], o, ...)
    if ok then return a, b, c, d, e, f end
    return nil
end

-- hooksecurefunc on a Blizzard object's method, once per object and method.
local function Hook(obj, method, fn)
    if type(obj) ~= "table" or not hooksecurefunc then return false end
    local h = hooked[obj]
    if not h then h = {}; hooked[obj] = h end
    if h[method] then return true end
    if type(obj[method]) ~= "function" then return false end
    local ok = pcall(hooksecurefunc, obj, method, fn)
    if ok then h[method] = true end
    return ok
end

---------------------------------------------------------------------------
-- Sources: Blizzard chat frames and their messages
---------------------------------------------------------------------------
local function NameOf(o)
    if type(o) ~= "table" or not o.GetName then return nil end
    local ok, n = pcall(o.GetName, o)
    return ok and type(n) == "string" and n or nil
end

local function IsCombatLog(cf)
    if cf == nil then return false end
    if rawget(_G, "COMBATLOG") == cf then return true end
    if type(_G.IsCombatLog) == "function" then
        local ok, v = pcall(_G.IsCombatLog, cf)
        if ok and v then return true end
    end
    return false
end

-- Can the frame's whole history be read (to copy it again after Blizzard clears / refilters)?
local function Readable(cf)
    if type(cf.GetNumMessages) ~= "function" or type(cf.GetMessageInfo) ~= "function" then return false end
    return tonumber(Call(cf, "GetNumMessages")) ~= nil
end

local driver = CreateFrame("Frame")
driver:Hide()
local pendingRefresh = false
C.driver = driver
local function Wake() driver:Show() end

local OnMessage, OnRecolor

-- Is this window open? The game copies the lines of another window into one it is just opening; a hook on its AddMessage
-- in that loop would break the copying (and the window), so a closed window is left alone until it is open.
local function IsOpen(cf)
    if cf == ChatFrame1 or cf == DEFAULT_CHAT_FRAME then return true end
    if cf.isTemporary then return cf.inUse == true end
    if type(FCF_IsChatWindowIndexActive) ~= "function" then return true end
    local id = tonumber(Call(cf, "GetID")) or 0
    if id < 1 then return false end
    local ok, on = pcall(FCF_IsChatWindowIndexActive, id)
    return not ok or (on and true or false)
end

-- How many lines the game's window holds now (nil when it doesn't say).
local function Count(cf)
    local n = Call(cf, "GetNumMessages")
    if Secret(n) then return nil end
    return tonumber(n)
end

-- Starts mirroring a Blizzard chat frame (once). Messages it already shows are copied.
local function Track(cf)
    if type(cf) ~= "table" or type(cf.AddMessage) ~= "function" then return nil end
    local src = sources[cf]
    if src then return src end
    if not IsOpen(cf) then return nil end
    local name = NameOf(cf)
    src = { frame = cf, lines = {}, name = name, index = name and tonumber(name:match("^ChatFrame(%d+)$")) }
    sources[cf] = src
    order[#order + 1] = src
    if not Hook(cf, "AddMessage", function(self, text, r, g, b, id) OnMessage(self, text, r, g, b, id) end) then
        -- (never seen: such a frame keeps Blizzard's look and gets no Formalize tab)
        src.failed = true
        S.Debug("Chat: can't mirror " .. tostring(name) .. "; it keeps Blizzard's look")
        return src
    end
    if Readable(cf) then src.dirty = true; Wake() end
    return src
end

-- Every Blizzard chat frame there is (permanent windows and the temporary whisper windows).
function C.Discover()
    for i = 1, (tonumber(NUM_CHAT_WINDOWS) or 10) do Track(_G["ChatFrame" .. i]) end
    if type(CHAT_FRAMES) == "table" then
        for _, n in ipairs(CHAT_FRAMES) do
            if type(n) == "string" then Track(_G[n]) elseif type(n) == "table" then Track(n) end
        end
    end
    if DEFAULT_CHAT_FRAME then Track(DEFAULT_CHAT_FRAME) end
end

-- Is this Blizzard chat window in use (so it gets a Formalize tab)?
local function InUse(src)
    if src.failed then return false end
    local cf = src.frame
    if cf == ChatFrame1 or (cf == DEFAULT_CHAT_FRAME and src.index == 1) then return true end
    if src.dismissed then return false end
    if cf.isDocked then return true end
    return Call(cf, "IsShown") == true
end

local function TabText(src)
    local cf = src.frame
    local t
    local tab = src.name and _G[src.name .. "Tab"]
    if type(tab) == "table" then
        t = Call(tab, "GetText")
        if Secret(t) then return t end   -- (a whisper window's name: shown, never read)
        if (type(t) ~= "string" or t == "") and St() then
            local fs = St().TextOf(tab)
            if fs then t = Call(fs, "GetText") end
            if Secret(t) then return t end
        end
    end
    if (type(t) ~= "string" or t == "") and src.index and type(GetChatWindowInfo) == "function" then
        local ok, n = pcall(GetChatWindowInfo, src.index)
        if ok and type(n) == "string" then t = n end
    end
    if (type(t) ~= "string" or t == "") and type(cf.name) == "string" then t = cf.name end
    if type(t) ~= "string" or t == "" then t = "Chat" .. (src.index and (" " .. src.index) or "") end
    return t
end

-- Blizzard's own chat timestamps are on (then Formalize adds none).
local function BlizzardStamps()
    return type(CHAT_TIMESTAMP_FORMAT) == "string" and CHAT_TIMESTAMP_FORMAT ~= ""
end

local function Hex(r, g, b)
    return string.format("%02x%02x%02x", math.floor((r or 1) * 255 + 0.5), math.floor((g or 1) * 255 + 0.5),
        math.floor((b or 1) * 255 + 0.5))
end

-- Levels by full name (the realm only when it isn't yours)
local levels = {}
C.levels = levels
local function NameKey(name)
    if type(name) ~= "string" or Secret(name) or name == "" then return nil end
    if type(Ambiguate) == "function" then
        local ok, n = pcall(Ambiguate, name, "none")
        if ok and type(n) == "string" then name = n end
    end
    return name:lower()
end
function C.Learn(name, level)
    if Secret(level) then return end
    level = tonumber(level)
    local key = NameKey(name)
    if key and level and level > 0 then levels[key] = level end
end
function C.LearnUnit(unit)
    pcall(function()
        if not UnitExists(unit) or not UnitIsPlayer(unit) then return end
        local name, realm = UnitName(unit)
        if Secret(name) or Secret(realm) then return end
        if type(realm) == "string" and realm ~= "" then name = name .. "-" .. realm end
        C.Learn(name, UnitLevel(unit))
    end)
end

local function Magic(s) return (s:gsub("[%^%$%(%)%%%.%[%]%*%+%-%?]", "%%%1")) end
-- a player link: the full name in it, and the level in front
local function DressName(head, target, inner)
    if Setting("chat.fullnames", true) ~= false then
        local full = target:match("^([^%-]+)")
        local seen = inner:gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", ""):gsub("[%[%]]", "")
        if full and seen ~= "" and #full > #seen and full:sub(1, #seen) == seen then
            inner = inner:gsub(Magic(seen), (full:gsub("%%", "%%%%")), 1)
        end
    end
    local lead = ""
    if Setting("chat.levels", true) ~= false then
        local lv = levels[NameKey(target) or ""]
        if lv then lead = "[" .. lv .. "] " end
    end
    return lead .. head .. inner .. "|h"
end
-- web addresses outside other links
local function DressUrls(text)
    local lower = text:lower()
    if not (lower:find("://", 1, true) or lower:find("www.", 1, true)) then return text end
    local function url(u)
        local tail = u:match("[%.,;:!%?%)%]]+$") or ""
        u = u:sub(1, #u - #tail)
        return "|cff66b8ff|Hformalizeurl:" .. u .. "|h" .. u .. "|h|r" .. tail
    end
    local out, at = {}, 1
    while at <= #text do
        local s, e = text:find("|H.-|h.-|h", at)
        local plain = text:sub(at, (s or #text + 1) - 1)
        plain = plain:gsub("%f[%w][Hh][Tt][Tt][Pp][Ss]?://[^%s|]+", url)
        if not plain:find("formalizeurl", 1, true) then plain = plain:gsub("%f[%w][Ww][Ww][Ww]%.[%w%-]+%.[^%s|]+", url) end
        out[#out + 1] = plain
        if not s then break end
        out[#out + 1] = text:sub(s, e)
        at = e + 1
    end
    return table.concat(out)
end
function C.Dress(text)
    if type(text) ~= "string" or Secret(text) then return text end
    local ok, t = pcall(function()
        return DressUrls((text:gsub("(|Hplayer:([^:|]+)[^|]*|h)(.-)|h", DressName)))
    end)
    return ok and t or text
end

C.TIMES = { { value = "24s", label = "24 hours, with seconds" }, { value = "24", label = "24 hours" },
    { value = "12s", label = "12 hours, with seconds" }, { value = "12", label = "12 hours" } }
local STAMP = { ["24s"] = "%H:%M:%S", ["24"] = "%H:%M", ["12s"] = "%I:%M:%S %p", ["12"] = "%I:%M %p" }

local function Format(ui, line)
    local text = C.Dress(line[1])
    if line[6] and Setting("chat.timestamps", false) == true and not BlizzardStamps() and not Secret(text)
        and type(text) == "string" then
        local ok, stamp = pcall(date, STAMP[Setting("chat.clock", "24s")] or STAMP["24s"], line[6])
        if ok and type(stamp) == "string" then
            local r, g, b = 0.58, 0.63, 0.69
            if St() then r, g, b = St().Color(ui and ui.kit, "muted") end
            text = "|cff" .. Hex(r, g, b) .. stamp .. "|r " .. text
        end
    end
    return text
end

local function Show(ui, src, line)
    local smf = ui.smfs[src]
    if not smf then return end
    local r, g, b = line[2], line[3], line[4]
    if type(r) == "nil" then r = 1 end
    if type(g) == "nil" then g = 1 end
    if type(b) == "nil" then b = 1 end
    pcall(smf.AddMessage, smf, Format(ui, line), r, g, b, line[5])
end

local function Rerender(src)
    local ui = C.active
    if not ui or not ui.smfs[src] then return end
    local smf = ui.smfs[src]
    pcall(smf.Clear, smf)
    for _, line in ipairs(src.lines) do Show(ui, src, line) end
end

local function Trim(lines)
    if #lines <= MAX_LINES + TRIM then return end
    local drop = #lines - MAX_LINES
    local n = #lines
    for i = 1, n - drop do lines[i] = lines[i + drop] end
    for i = n - drop + 1, n do lines[i] = nil end
end

local UpdateTab, LayoutTabs

-- A system message without a text (WoW Forever sends them) would only be an empty row.
local function Empty(text, id)
    if Secret(text) or Secret(id) or text ~= "" then return false end
    local sys = type(ChatTypeInfo) == "table" and ChatTypeInfo.SYSTEM
    return type(sys) == "table" and id ~= nil and id == sys.id
end

OnMessage = function(cf, text, r, g, b, id)
    local src = sources[cf]
    if not src or type(text) == "nil" then return end
    local n = Count(cf)
    if n and src.count and n < src.count then src.dirty = true; Wake() end   -- (emptied and filled again)
    src.count = n
    if Empty(text, id) then return end
    local line = { text, r, g, b, id, time and time() or nil }
    src.lines[#src.lines + 1] = line
    Trim(src.lines)
    local ui = C.active
    if not ui then return end
    Show(ui, src, line)
    if src.dismissed then
        src.dismissed = nil
        pendingRefresh = true; Wake()
    end
    if ui.selected ~= src and not IsCombatLog(cf) and not src.unread then
        src.unread = true
        if UpdateTab then pcall(UpdateTab, ui, src) end
    end
end

OnRecolor = function(cf, id, r, g, b)
    local src = sources[cf]
    if not src or type(id) == "nil" then return end
    for _, line in ipairs(src.lines) do
        if not Secret(line[5]) and line[5] == id then line[2], line[3], line[4] = r, g, b end
    end
    local ui = C.active
    local smf = ui and ui.smfs[src]
    if smf then src.rerender = true; Wake() end
end

-- Copies a Blizzard frame's whole history (keeping the times Formalize saw for known lines).
local function Resync(src)
    src.dirty = nil
    local cf = src.frame
    if not Readable(cf) then return end
    src.count = Count(cf)
    local n = tonumber(Call(cf, "GetNumMessages")) or 0
    local times = {}
    for _, l in ipairs(src.lines) do
        if l[6] and type(l[1]) == "string" and not Secret(l[1]) then times[l[1]] = l[6] end
    end
    local lines = {}
    for i = math.max(1, n - MAX_LINES + 1), n do
        local ok, text, r, g, b, id = pcall(cf.GetMessageInfo, cf, i)
        if ok and type(text) ~= "nil" and not Empty(text, id) then
            local t
            if type(text) == "string" and not Secret(text) then t = times[text] end
            lines[#lines + 1] = { text, r, g, b, id, t }
        end
    end
    local old = src.lines
    src.lines = lines
    -- Only what is new is added: showing every line again blinks (the game refilters often in
    -- combat). `skip` = how many of the old lines scrolled out of the game's history.
    local function same(a, b)
        if not a or not b or Secret(a[1]) or Secret(b[1]) then return false end
        return a[1] == b[1] and a[2] == b[2] and a[3] == b[3] and a[4] == b[4]
    end
    if #old > 0 and #lines > 0 then
        for skip = 0, math.min(#old - 1, TRIM) do
            if same(old[skip + 1], lines[1]) and #old - skip <= #lines then
                local all = true
                for i = skip + 1, #old do if not same(old[i], lines[i - skip]) then all = false break end end
                if all then
                    local ui = C.active
                    if ui then for i = #old - skip + 1, #lines do Show(ui, src, lines[i]) end end
                    return
                end
            end
        end
    end
    Rerender(src)
end

---------------------------------------------------------------------------
-- The Blizzard side: invisible, click-through, never moved
---------------------------------------------------------------------------
local EXTRA = { "GeneralDockManager", "ChatFrameMenuButton", "ChatFrameChannelButton", "ChatFrameToggleVoiceDeafenButton",
    "ChatFrameToggleVoiceMuteButton", "QuickJoinToastButton", "CombatLogQuickButtonFrame_Custom" }

local function EditBoxOf(cf)
    local eb = cf.editBox
    if type(eb) ~= "table" then
        local n = NameOf(cf)
        eb = n and _G[n .. "EditBox"]
    end
    return type(eb) == "table" and eb.GetObjectType and eb or nil
end

local function EditBoxes()
    local list, seen = {}, {}
    for _, src in ipairs(order) do
        local eb = EditBoxOf(src.frame)
        if eb and not seen[eb] then seen[eb] = true; list[#list + 1] = eb end
    end
    return list, seen
end

local function MuteOne(o, skip)
    if type(o) ~= "table" or not o.EnableMouse or skip[o] or (St() and St().IsOwn(o)) then return end
    if not CanTouch(o) then C.queued = true; return end
    if mouseSaved[o] == nil then
        local m = Call(o, "IsMouseEnabled")
        local w = Call(o, "IsMouseWheelEnabled")
        mouseSaved[o] = { m, w }
    end
    Call(o, "EnableMouse", false)
    if o.EnableMouseWheel then Call(o, "EnableMouseWheel", false) end
end

local function MuteTree(o, skip, depth)
    if type(o) ~= "table" or skip[o] then return end
    MuteOne(o, skip)
    if depth >= 6 or type(o.GetChildren) ~= "function" then return end
    local ok, kids = pcall(function() return { o:GetChildren() } end)
    if not ok then return end
    for _, k in ipairs(kids) do MuteTree(k, skip, depth + 1) end
end

-- Alpha 0 (kept at 0 when Blizzard fades it in again) and no mouse.
local function Invisible(o, skip)
    if type(o) ~= "table" or not o.SetAlpha then return end
    if St() then St().StripRegion(o, "chat") else Call(o, "SetAlpha", 0) end
    MuteTree(o, skip, 0)
end

-- Blizzard's edit box, in the chatinput box (or just under the chat box).
local function PinEditBox(ui, eb)
    if not CanTouch(eb) then C.queued = true; return end
    local was = guard
    guard = true
    pcall(function()
        eb:ClearAllPoints()
        if ui.input then
            eb:SetPoint("TOPLEFT", ui.input, "TOPLEFT", 0, 0)
            eb:SetPoint("BOTTOMRIGHT", ui.input, "BOTTOMRIGHT", 0, 0)
        else
            eb:SetPoint("TOPLEFT", ui.lf, "BOTTOMLEFT", 0, -2)
            eb:SetPoint("TOPRIGHT", ui.lf, "BOTTOMRIGHT", 0, -2)
        end
    end)
    guard = was
end

local PointSig
local function NoAlt(eb)
    if eb.SetAltArrowKeyMode then Call(eb, "SetAltArrowKeyMode", false) end
end

local function PlaceEditBox(ui, eb)
    local sv = ebSaved[eb]
    if not sv then
        sv = { points = {} }
        pcall(function()
            sv.parent = eb:GetParent()
            sv.strata = eb:GetFrameStrata()
            sv.level = eb:GetFrameLevel()
            for i = 1, (eb:GetNumPoints() or 0) do sv.points[i] = { eb:GetPoint(i) } end
        end)
        if eb.GetIgnoreParentAlpha then sv.ignore = Call(eb, "GetIgnoreParentAlpha") end
        if eb.GetAltArrowKeyMode then sv.alt = Call(eb, "GetAltArrowKeyMode") end
        ebSaved[eb] = sv
    end
    -- the chat frame (its parent) is at alpha 0: the edit box ignores that, or (old clients)
    -- moves into Formalize's box
    if eb.SetIgnoreParentAlpha then
        Call(eb, "SetIgnoreParentAlpha", true)
    elseif CanTouch(eb) and Call(eb, "GetParent") ~= ui.root then
        Call(eb, "SetParent", ui.root)
        sv.reparented = true
    end
    PinEditBox(ui, eb)
    local strata = Call(ui.lf, "GetFrameStrata")
    if strata then Call(eb, "SetFrameStrata", strata) end
    Call(eb, "SetFrameLevel", (Call(ui.lf, "GetFrameLevel") or 1) + 12)
    local Y = St()
    if Y then
        Y.StripBlizzard(eb, { widget = true, scope = "chat" })
        local n = NameOf(eb)
        for _, k in ipairs({ "Left", "Mid", "Middle", "Right", "FocusLeft", "FocusMid", "FocusRight", "focusLeft",
            "focusMid", "focusRight" }) do
            if type(eb[k]) == "table" then Y.StripRegion(eb[k], "chat") end
            if n and type(_G[n .. k]) == "table" then Y.StripRegion(_G[n .. k], "chat") end
        end
        -- kit editbox (the design's own input picture stays when the kit has none)
        if not ui.input or (ui.kit and ui.kit.parts and ui.kit.parts.editbox) then
            Y.Apply(eb, "editbox", ui.kit, { scope = "chat" })
        end
    end
    NoAlt(eb)
    sv.pinned = PointSig(eb)
    -- Blizzard re-anchors the edit box / re-arms Alt mode: put right by C.Watch, Formalize's own
    -- pass, never from code run inside Blizzard's chat-state execution. A hook or HookScript on the
    -- edit box would run there and taint what it writes afterwards (its chat type), which every
    -- later SendChatMessage reads: in a chat lockdown (encounters, PvP) such messages are dropped.
    -- (The method EllesmereUI measured; Formalize's own code.) The game's EventRegistry runs its
    -- callbacks through securecallfunction, so those are safe to listen to.
    if not ebScripts[eb] then
        ebScripts[eb] = true
        if type(EventRegistry) == "table" and type(EventRegistry.RegisterCallback) == "function" then
            for _, ev in ipairs({ "ChatFrame.OnEditBoxShow", "ChatFrame.OnEditBoxFocusGained" }) do
                pcall(EventRegistry.RegisterCallback, EventRegistry, ev, function() C.Soon() end, "Formalize_Chat_" .. ev)
            end
        end
    end
end

-- Where the edit box hangs, as text (to see that Blizzard moved it).
PointSig = function(eb)
    local out = {}
    pcall(function()
        for i = 1, (eb:GetNumPoints() or 0) do
            local pt, rel, rp, x, y = eb:GetPoint(i)
            out[#out + 1] = tostring(pt) .. tostring(rel) .. tostring(rp) .. tostring(x) .. tostring(y)
        end
    end)
    return table.concat(out, ";")
end

local function RestoreEditBoxes()
    for eb, sv in pairs(ebSaved) do
        ebSaved[eb] = nil
        if CanTouch(eb) then
            if sv.reparented and sv.parent then Call(eb, "SetParent", sv.parent) end
            pcall(function()
                eb:ClearAllPoints()
                for _, p in ipairs(sv.points) do eb:SetPoint(unpack(p)) end
            end)
            if sv.strata then Call(eb, "SetFrameStrata", sv.strata) end
            if sv.level then Call(eb, "SetFrameLevel", sv.level) end
        end
        if eb.SetIgnoreParentAlpha then Call(eb, "SetIgnoreParentAlpha", sv.ignore == true) end
        if eb.SetAltArrowKeyMode and sv.alt ~= nil then Call(eb, "SetAltArrowKeyMode", sv.alt and true or false) end
    end
end

local function BlizzardSide(ui)
    local ebs, skip = EditBoxes()
    for _, src in ipairs(order) do
        if not src.failed then
            Invisible(src.frame, skip)
            if src.name then Invisible(_G[src.name .. "Tab"], skip) end
        end
    end
    for _, n in ipairs(EXTRA) do Invisible(_G[n], skip) end
    for _, eb in ipairs(ebs) do PlaceEditBox(ui, eb) end
end

---------------------------------------------------------------------------
-- Formalize's chat: tabs, message frames, scroll bar, buttons
---------------------------------------------------------------------------
local function KitFont(ui)
    local path = St() and St().FontPath(ui.kit)
    if path then return path end
    if type(ChatFontNormal) == "table" and ChatFontNormal.GetFont then
        local f = Call(ChatFontNormal, "GetFont")
        if type(f) == "string" then return f end
    end
    return FONT
end

local function SetFont(fs, ui, size, flags, shadow)
    local ok, done = pcall(S.SetFont, fs, KitFont(ui), size, flags or "", shadow)
    if not ok or done == false then pcall(S.SetFont, fs, FONT, size, flags or "", shadow) end
end

local function Offset(smf)
    local v = tonumber(Call(smf, "GetScrollOffset"))
    if v == nil then v = tonumber(Call(smf, "GetCurrentScroll")) end
    return v or 0
end
local function MaxRange(smf) return tonumber(Call(smf, "GetMaxScrollRange")) or 0 end
local function AtBottom(smf)
    if smf.AtBottom then
        local ok, v = pcall(smf.AtBottom, smf)
        if ok and type(v) == "boolean" then return v end
    end
    return Offset(smf) <= 0
end

local function UpdateScroll(ui)
    local src = ui.selected
    local smf = src and ui.smfs[src]
    local max = smf and MaxRange(smf) or 0
    local track, thumb = ui.track, ui.thumb
    if max <= 0 or not smf then
        track:Hide()
    else
        track:Show()
        local h = track:GetHeight() or 0
        local th = math.max(12, h * 0.18)
        if h > 0 and th > h then th = h end
        local f = Offset(smf) / max
        if f < 0 then f = 0 elseif f > 1 then f = 1 end
        thumb:SetHeight(th)
        thumb:ClearAllPoints()
        thumb:SetPoint("BOTTOMLEFT", track, "BOTTOMLEFT", 0, math.max(0, (h - th) * f))
        thumb:SetPoint("BOTTOMRIGHT", track, "BOTTOMRIGHT", 0, math.max(0, (h - th) * f))
    end
    local up = smf ~= nil and not AtBottom(smf)
    if up ~= (ui.bottom:IsShown() and true or false) then ui.bottom:SetShown(up) end
end

local function ScrollTo(ui, frac)
    local src = ui.selected
    local smf = src and ui.smfs[src]
    if not smf then return end
    local max = MaxRange(smf)
    if max <= 0 then return end
    local off = math.floor(frac * max + 0.5)
    if smf.SetScrollOffset then Call(smf, "SetScrollOffset", off) end
    UpdateScroll(ui)
end

local function Wheel(ui, smf, delta)
    local shift = IsShiftKeyDown and IsShiftKeyDown()
    local ctrl = IsControlKeyDown and IsControlKeyDown()
    if IsAltKeyDown and IsAltKeyDown() and S.Config and S.Config.Set then   -- the text size
        local size = tonumber(Setting("chat.fontsize", 13)) or 13
        S.Config.Set("chat.fontsize", math.max(10, math.min(18, size + (delta > 0 and 1 or -1))))
        return
    end
    if delta > 0 then
        if shift then Call(smf, "ScrollToTop") elseif ctrl then Call(smf, "PageUp") else Call(smf, "ScrollUp") end
    else
        if shift then Call(smf, "ScrollToBottom") elseif ctrl then Call(smf, "PageDown") else Call(smf, "ScrollDown") end
    end
    Call(smf, "ResetAllFadeTimes")
    UpdateScroll(ui)
end

-- Links: shift-click puts item / spell / quest links into the edit box while you type; without an
-- open edit box it shows the item in the dressing room; a web address opens in the copy window;
-- everything else goes to
-- Blizzard's SetItemRef with ChatFrame1 as the chat frame (tooltips, whispers, player menus).
local NAME_LINKS = { player = true, BNplayer = true, playerCommunity = true, BNplayerCommunity = true, channel = true }
local lastLink, lastFrom, lastAt
local function Link(from, link, text, button)
    if type(link) ~= "string" or Secret(link) then return end
    local at = GetTime and GetTime() or 0
    if lastLink == link and lastAt == at and lastFrom ~= from then return end   -- (the text frame and the frame of its lines: one click)
    lastLink, lastFrom, lastAt = link, from, at
    local kind = link:match("^([^:]+)")
    local shift = (IsModifiedClick and IsModifiedClick("CHATLINK")) or (IsShiftKeyDown and IsShiftKeyDown())
    local insert = (type(ChatFrameUtil) == "table" and ChatFrameUtil.InsertLink) or ChatEdit_InsertLink
    if kind == "formalizeurl" then
        local url = link:sub(#kind + 2)
        if shift and type(insert) == "function" then
            local ok, done = pcall(insert, url)
            if ok and done then return end
        end
        C.CopyText(url, "Web address")
        return
    end
    if shift and not NAME_LINKS[kind] and type(insert) == "function" then
        local ok, done = pcall(insert, text)
        if ok and done then return end
    end
    if shift and kind == "item" and type(DressUpItemLink) == "function" then
        local ok, done = pcall(DressUpItemLink, text)
        if ok and done ~= false then return end
    end
    if type(SetItemRef) == "function" then
        pcall(SetItemRef, link, text, button, ChatFrame1 or DEFAULT_CHAT_FRAME)
        if kind:find("^censored") then C.AllAgain() end   -- (the game rewrites that line)
    end
end

local function MakeSMF(ui, src)
    local ok, smf = pcall(CreateFrame, "ScrollingMessageFrame", nil, ui.body)
    if not ok or type(smf) ~= "table" then return nil end
    SetFont(smf, ui, tonumber(Setting("chat.fontsize", 13)) or 13, "", true)
    Call(smf, "SetJustifyH", "LEFT")
    Call(smf, "SetMaxLines", MAX_LINES)
    Call(smf, "SetHyperlinksEnabled", true)
    Call(smf, "SetTimeVisible", 120)
    Call(smf, "SetFadeDuration", 3)
    Call(smf, "SetShadowOffset", 1, -1)
    Call(smf, "SetShadowColor", 0, 0, 0, 0.9)
    Call(smf, "SetFading", Setting("chat.fade", true) ~= false)
    smf:SetPoint("TOPLEFT", ui.body, "TOPLEFT", INSET, -2)
    smf:SetPoint("BOTTOMRIGHT", ui.body, "BOTTOMRIGHT", -(INSET + SB_W + 2), INSET)
    smf:EnableMouse(true)
    Call(smf, "EnableMouseWheel", true)
    smf:SetScript("OnMouseWheel", function(self, delta) Wheel(ui, self, delta) end)
    smf:SetScript("OnHyperlinkClick", Link)
    -- (a text frame made by an addon starts with scrolling refused, and the mouse reaches the frame of its lines instead)
    Call(smf, "SetScrollAllowed", true)
    local rows = smf.FontStringContainer
    if type(rows) == "table" and rows.SetScript then
        Call(rows, "SetHyperlinksEnabled", true)
        pcall(rows.SetScript, rows, "OnHyperlinkClick", Link)
        Call(rows, "EnableMouseWheel", true)
        pcall(rows.SetScript, rows, "OnMouseWheel", function(_, delta) Wheel(ui, smf, delta) end)
    end
    smf:Hide()
    ui.smfs[src] = smf
    for _, line in ipairs(src.lines) do Show(ui, src, line) end
    return smf
end

-- Looks of one tab (kit tab / tab.selected, kit text colours; unread tabs in the accent colour).
UpdateTab = function(ui, src)
    local tab = ui.tabs[src]
    if not tab then return end
    local sel = ui.selected == src
    local Y = St()
    if Y then
        Y.Apply(tab, "tab", ui.kit, { scope = "chat", hidden = sel })
        Y.Apply(tab, "tab.selected", ui.kit, { scope = "chat", hidden = not sel })
        local which = sel and "text" or (src.unread and "accent" or "muted")
        tab.text:SetTextColor(Y.Color(ui.kit, which))
    end
end

-- Only the game itself may change what its combat log listens to: asked by an addon it refuses ("forbidden"). So the
-- player's click goes to the game's own filter button, which lies unseen over our tab.
local quick = setmetatable({}, { __mode = "k" })   -- the game's button -> { parent, points, w, h, alpha }
local quickHooked = setmetatable({}, { __mode = "k" })
local function QuickButton(i, name)
    local byId
    for k = 1, 12 do
        local b = _G["CombatLogQuickButtonFrameButton" .. k]
        if type(b) ~= "table" then break end
        if Call(b, "GetText") == name then return b end
        if Call(b, "GetID") == i then byId = b end
    end
    return byId
end
local function LayQuick(ours, b)
    if ours.quick and ours.quick ~= b then C.QuickHome(ours.quick) end
    ours.quick = b
    if not b then return end
    if not quick[b] then
        local home = { parent = b:GetParent(), points = {}, w = b:GetWidth(), h = b:GetHeight(), alpha = b:GetAlpha() }
        for i = 1, b:GetNumPoints() do home.points[i] = { b:GetPoint(i) } end
        quick[b] = home
        if b.HookScript and not quickHooked[b] then
            quickHooked[b] = true
            b:HookScript("OnClick", function() C.AllAgain(); C.Soon() end)
            b:HookScript("OnEnter", function(self) local o = quick[self] and quick[self].on if o then Call(o, "LockHighlight") end end)
            b:HookScript("OnLeave", function(self) local o = quick[self] and quick[self].on if o then Call(o, "UnlockHighlight") end end)
        end
    end
    quick[b].on = ours
    b:SetParent(ours)
    b:ClearAllPoints()
    b:SetAllPoints(ours)
    b:SetFrameLevel(ours:GetFrameLevel() + 5)
    b:SetAlpha(0)
    b:Show()
end
function C.QuickHome(b)
    local home = quick[b]
    if not home then return end
    quick[b] = nil
    if home.on then home.on.quick = nil end
    b:SetParent(home.parent)
    b:ClearAllPoints()
    for _, p in ipairs(home.points) do b:SetPoint(unpack(p)) end
    b:SetSize(home.w, home.h)
    b:SetAlpha(home.alpha or 1)
end

local function SubTabs(ui)
    -- Blizzard_CombatLog's quick filters, as small kit tabs
    local list = {}
    local F = rawget(_G, "Blizzard_CombatLog_Filters")
    if type(F) == "table" and type(F.filters) == "table" then
        local any = false
        for _, flt in ipairs(F.filters) do if type(flt) == "table" and flt.onQuickBar then any = true end end
        for i, flt in ipairs(F.filters) do
            if type(flt) == "table" and type(flt.name) == "string" and (flt.onQuickBar or not any) then
                local b = QuickButton(i, flt.name)
                if b then list[#list + 1] = { name = flt.name, selected = F.currentFilter == i, button = b } end
            end
        end
    else
        for i = 1, 10 do
            local b = _G["CombatLogQuickButtonFrameButton" .. i]
            if type(b) ~= "table" then break end
            local t = Call(b, "GetText")
            if type(t) == "string" and t ~= "" and Call(b, "IsShown") ~= false then
                local checked = Call(b, "GetChecked")
                list[#list + 1] = { name = t, selected = checked == true or checked == 1, button = b }
            end
        end
    end
    return list
end

local function LayoutSub(ui)
    local list = (ui.selected and IsCombatLog(ui.selected.frame)) and SubTabs(ui) or {}
    ui.subList = list
    local x = 0
    for i, e in ipairs(list) do
        local b = ui.subs[i]
        if not b then
            b = CreateFrame("Button", nil, ui.subRow)
            b:RegisterForClicks("AnyUp")
            b.text = b:CreateFontString(nil, "OVERLAY")
            b.text:SetPoint("CENTER", b, "CENTER", 0, 0)
            local hl = b:CreateTexture(nil, "HIGHLIGHT")
            hl:SetAllPoints(b)
            hl:SetColorTexture(1, 1, 1, 0.08)
            ui.subs[i] = b
        end
        b.entry = e
        SetFont(b.text, ui, 10, "")
        b.text:SetText(e.name)
        local w = math.max(40, (tonumber(Call(b.text, "GetStringWidth")) or (#e.name * 5)) + 14)
        b:SetSize(w, SUB_H)
        b:ClearAllPoints()
        b:SetPoint("BOTTOMLEFT", ui.subRow, "BOTTOMLEFT", x, 0)
        x = x + w + 2
        local Y = St()
        if Y then
            Y.Apply(b, "tab", ui.kit, { scope = "chat", hidden = e.selected })
            Y.Apply(b, "tab.selected", ui.kit, { scope = "chat", hidden = not e.selected })
            b.text:SetTextColor(Y.Color(ui.kit, e.selected and "text" or "muted"))
        end
        b:Show()
        pcall(LayQuick, b, e.button)
    end
    for i = #list + 1, #ui.subs do
        ui.subs[i]:Hide()
        if ui.subs[i].quick then pcall(C.QuickHome, ui.subs[i].quick) end
    end
    return #list > 0
end

-- Places the tab strip, the combat log filters and the message area.
local function LayoutBody(ui)
    local lf = ui.lf
    local top = 0
    ui.tabRow:ClearAllPoints()
    if ui.tabLayer then
        ui.tabRow:SetAllPoints(ui.tabLayer)
    else
        ui.tabRow:SetPoint("TOPLEFT", lf, "TOPLEFT", 0, 0)
        ui.tabRow:SetPoint("TOPRIGHT", lf, "TOPRIGHT", 0, 0)
        ui.tabRow:SetHeight(TAB_H)
        top = TAB_H
    end
    local sub = LayoutSub(ui)
    ui.subRow:ClearAllPoints()
    ui.subRow:SetPoint("TOPLEFT", lf, "TOPLEFT", INSET, -(top + 2))
    ui.subRow:SetPoint("TOPRIGHT", lf, "TOPRIGHT", -INSET, -(top + 2))
    ui.subRow:SetHeight(SUB_H)
    ui.subRow:SetShown(sub)
    if sub then top = top + SUB_H + 2 end
    ui.body:ClearAllPoints()
    ui.body:SetPoint("TOPLEFT", lf, "TOPLEFT", 0, -(top + 2))
    ui.body:SetPoint("BOTTOMRIGHT", lf, "BOTTOMRIGHT", 0, 0)
end

-- Right-click on a tab.
function C.TabMenu(tab)
    if not (S.Controls and S.Controls.OpenMenu) then return end
    S.Controls.OpenMenu(tab, { { value = "settings", label = "Settings" } }, nil, function() S.Settings.OpenFor("chat") end,
        S.Style and S.Style.Active and S.Style.Active() or nil)
end

function C.Select(src)
    local ui = C.active
    if not ui or not src then return end
    ui.selected = src
    src.unread = nil
    for s, smf in pairs(ui.smfs) do smf:SetShown(s == src) end
    for s in pairs(ui.tabs) do UpdateTab(ui, s) end
    LayoutBody(ui)
    UpdateScroll(ui)
end

LayoutTabs = function(ui)
    local list = {}
    for _, src in ipairs(order) do
        if InUse(src) then list[#list + 1] = src end
    end
    -- the dock's order first (General, Combat Log, ...), then floating / whisper windows
    local rank = {}
    if type(FCFDock_GetChatFrames) == "function" and GENERAL_CHAT_DOCK then
        local ok, docked = pcall(FCFDock_GetChatFrames, GENERAL_CHAT_DOCK)
        if ok and type(docked) == "table" then
            for i, cf in ipairs(docked) do rank[cf] = i end
        end
    end
    local pos = {}
    for i, src in ipairs(list) do pos[src] = i end
    table.sort(list, function(a, b)
        local ra, rb = rank[a.frame] or (100 + pos[a]), rank[b.frame] or (100 + pos[b])
        return ra < rb
    end)
    ui.list = list
    local Y = St()
    local widths, total = {}, 0
    for i, src in ipairs(list) do
        local tab = ui.tabs[src]
        if not tab then
            tab = CreateFrame("Button", nil, ui.tabRow)
            tab:RegisterForClicks("AnyUp")
            tab.text = tab:CreateFontString(nil, "OVERLAY")
            tab.text:SetPoint("LEFT", tab, "LEFT", 6, 0)
            tab.text:SetPoint("RIGHT", tab, "RIGHT", -6, 0)
            Call(tab.text, "SetWordWrap", false)
            local hl = tab:CreateTexture(nil, "HIGHLIGHT")
            hl:SetAllPoints(tab)
            hl:SetColorTexture(1, 1, 1, 0.07)
            local s = src
            tab:SetScript("OnClick", function(_, button)
                if button == "RightButton" then
                    if s.frame.isTemporary and C.active and C.active.selected ~= s then
                        -- a whisper window's tab: put away (it comes back with the next message)
                        s.dismissed = true
                        C.Refresh()
                    else C.TabMenu(tab) end
                    return
                end
                C.Select(s)
            end)
            ui.tabs[src] = tab
        end
        if not ui.smfs[src] then MakeSMF(ui, src) end
        SetFont(tab.text, ui, 12, "")
        local label = TabText(src)
        tab.text:SetText(label)
        local w = Call(tab.text, "GetStringWidth")
        if Secret(label) or Secret(w) then w = 76 else w = (tonumber(w) or (#label * 6)) + 16 end
        if w < 36 then w = 36 end
        widths[i] = w
        total = total + w + 2
    end
    for src, tab in pairs(ui.tabs) do
        local shown = false
        for _, s in ipairs(list) do if s == src then shown = true end end
        tab:SetShown(shown)
        if not shown and ui.smfs[src] then ui.smfs[src]:Hide() end
    end
    -- room: the row minus the copy button; tabs shrink evenly when there are many
    local rowW = tonumber(Call(ui.tabRow, "GetWidth")) or 0
    if rowW <= 1 then rowW = tonumber(Call(ui.tabLayer or ui.lf, "GetWidth")) or 0 end
    local avail = rowW - 2 - (ui.copy:GetWidth() or 0) - 6
    -- the two extra buttons only where the tabs still have their full width beside them
    local extra = 0
    for _, b in ipairs(ui.more) do extra = extra + (b:GetWidth() or 0) + 2 end
    local room = avail - extra >= total
    for _, b in ipairs(ui.more) do b:SetShown(room) end
    if room then avail = avail - extra end
    local scale = (avail > 0 and total > avail) and avail / total or 1
    local x = 2
    for i, src in ipairs(list) do
        local tab = ui.tabs[src]
        local w = math.max(24, math.floor(widths[i] * scale))
        tab:SetSize(w, TAB_H - 2)
        tab:ClearAllPoints()
        tab:SetPoint("BOTTOMLEFT", ui.tabRow, "BOTTOMLEFT", x, 0)
        x = x + w + 2
    end
    -- keep the selection; else the first tab
    local keep = false
    for _, s in ipairs(list) do if s == ui.selected then keep = true end end
    if not keep then ui.selected = list[1] end
    if Y then
        for _, src in ipairs(list) do UpdateTab(ui, src) end
    end
end

---------------------------------------------------------------------------
-- Copy window: a selectable, read-only edit box with the tab's text
---------------------------------------------------------------------------
local function Plain(text)
    if type(text) ~= "string" or Secret(text) then return "[hidden]" end
    text = text:gsub("|c%x%x%x%x%x%x%x%x", ""):gsub("|r", "")
    text = text:gsub("|H.-|h(.-)|h", "%1"):gsub("|T.-|t", ""):gsub("|A.-|a", ""):gsub("|K.-|k", "?")
    return text
end

local copyWin
local function CopyWindow(kit)
    local Y = St()
    if not copyWin then
        local f = CreateFrame("Frame", nil, UIParent)
        f:SetSize(560, 380)
        f:SetPoint("CENTER", UIParent, "CENTER", 0, 40)
        f:SetFrameStrata("DIALOG")
        f:EnableMouse(true)
        Call(f, "SetMovable", true)
        Call(f, "SetClampedToScreen", true)
        Call(f, "RegisterForDrag", "LeftButton")
        f:SetScript("OnDragStart", function(self) Call(self, "StartMoving") end)
        f:SetScript("OnDragStop", function(self) Call(self, "StopMovingOrSizing") end)
        f.title = f:CreateFontString(nil, "OVERLAY")
        f.title:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -9)
        f.close = CreateFrame("Button", nil, f)
        f.close:SetSize(20, 20)
        f.close:SetPoint("TOPRIGHT", f, "TOPRIGHT", -6, -5)
        f.close:RegisterForClicks("AnyUp")
        f.close:SetScript("OnClick", function() f:Hide() end)
        local sf = CreateFrame("ScrollFrame", nil, f)
        sf:SetPoint("TOPLEFT", f, "TOPLEFT", 10, -32)
        sf:SetPoint("BOTTOMRIGHT", f, "BOTTOMRIGHT", -10, 10)
        local eb = CreateFrame("EditBox", nil, sf)
        Call(eb, "SetMultiLine", true)
        Call(eb, "SetAutoFocus", false)
        eb:SetWidth(530)
        eb:SetHeight(330)
        Call(eb, "SetTextInsets", 4, 4, 4, 4)
        Call(sf, "SetScrollChild", eb)
        sf:EnableMouseWheel(true)
        sf:SetScript("OnMouseWheel", function(self, delta)
            local cur = tonumber(Call(self, "GetVerticalScroll")) or 0
            local max = tonumber(Call(self, "GetVerticalScrollRange")) or 0
            f.toBottom = nil
            local v = cur - delta * 40
            if v < 0 then v = 0 elseif v > max then v = max end
            Call(self, "SetVerticalScroll", v)
        end)
        eb:SetScript("OnEscapePressed", function() f:Hide() end)
        -- it opens at the bottom: the text's height is only known a moment after it was set
        sf:SetScript("OnScrollRangeChanged", function(self, _, range)
            if f.toBottom then Call(self, "SetVerticalScroll", tonumber(range) or 0) end
        end)
        -- middle click: scrolls by itself, faster the further the mouse is from where it was pressed
        local function cursorY()
            local y = GetCursorPosition and select(2, GetCursorPosition()) or 0
            return y / (Call(f, "GetEffectiveScale") or 1)
        end
        local function press(_, button)
            f.toBottom = nil
            if button == "MiddleButton" and not f.auto then f.auto = cursorY() else f.auto = nil end
        end
        eb:SetScript("OnMouseDown", press)
        sf:EnableMouse(true)
        sf:SetScript("OnMouseDown", press)
        f:SetScript("OnHide", function() f.auto = nil end)
        f:SetScript("OnUpdate", function(_, dt)
            if not f.auto then return end
            local off = f.auto - cursorY()
            if math.abs(off) < 8 then return end
            local max = tonumber(Call(sf, "GetVerticalScrollRange")) or 0
            local v = (tonumber(Call(sf, "GetVerticalScroll")) or 0) + off * 6 * (dt or 0)
            Call(sf, "SetVerticalScroll", math.max(0, math.min(max, v)))
        end)
        eb:SetScript("OnTextChanged", function(self, user)
            if user then
                self:SetText(f.text or "")
                Call(self, "HighlightText")
            end
        end)
        f.scroll, f.edit = sf, eb
        f:Hide()
        copyWin = f
    end
    local f = copyWin
    if Y then
        Y.Apply(f, "panel", kit, { scope = "chat" })
        Y.Apply(f.scroll, "inset", kit, { scope = "chat", inset = -2 })
        Y.Apply(f.close, "close", kit, { scope = "chat" })
        Y.StyleText(f.title, kit, "text")
    end
    SetFont(f.title, { kit = kit }, 13, "")
    SetFont(f.edit, { kit = kit }, 12, "")
    if Y then Call(f.edit, "SetTextColor", Y.Color(kit, "text")) end
    return f
end

function C.Copy(src)
    local ui = C.active
    src = src or (ui and ui.selected)
    if not src then return end
    local out = {}
    for _, line in ipairs(src.lines) do out[#out + 1] = Plain(Format(ui, line)) end
    return C.CopyText(table.concat(out, "\n"), "Copy: " .. TabText(src))
end

-- Any text, selected and ready for Ctrl+C.
function C.CopyText(text, title)
    local ui = C.active
    local f = CopyWindow(ui and ui.kit)
    f.text = text
    f.toBottom, f.auto = true, nil
    f.title:SetText(title)
    f:Show()
    f.edit:SetText(f.text)
    Call(f.edit, "SetFocus")
    Call(f.edit, "HighlightText")
    Call(f.scroll, "SetVerticalScroll", tonumber(Call(f.scroll, "GetVerticalScrollRange")) or 0)
    return f
end

---------------------------------------------------------------------------
-- Building the chat into a layer
---------------------------------------------------------------------------
local function MakeUI(lf)
    local ui = lf.FormalizeChatUI
    if ui then return ui end
    ui = { lf = lf, smfs = {}, tabs = {}, subs = {} }
    local root = CreateFrame("Frame", nil, lf)
    root:SetAllPoints(lf)
    ui.root = root
    ui.tabRow = CreateFrame("Frame", nil, root)
    ui.subRow = CreateFrame("Frame", nil, root)
    ui.body = CreateFrame("Frame", nil, root)
    -- copy button (right end of the tab strip)
    local copy = CreateFrame("Button", nil, ui.tabRow)
    copy:SetSize(34, TAB_H - 4)
    copy:SetPoint("RIGHT", ui.tabRow, "RIGHT", -2, 1)
    copy:RegisterForClicks("AnyUp")
    copy.text = copy:CreateFontString(nil, "OVERLAY")
    copy.text:SetPoint("CENTER", copy, "CENTER", 0, 0)
    copy:SetScript("OnClick", function() C.Copy() end)
    copy:SetScript("OnEnter", function(self)
        if not GameTooltip then return end
        GameTooltip:SetOwner(self, "ANCHOR_TOP")
        GameTooltip:SetText("Copy this tab's text")
        GameTooltip:Show()
    end)
    copy:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    ui.copy = copy
    -- the game's own chat windows, one click away: channels, and the chat's settings
    ui.more = {}
    for i, q in ipairs({
        { "Channels", 54, "Join and leave channels", function() if type(ToggleChannelFrame) == "function" then pcall(ToggleChannelFrame) end end },
        { "Settings", 50, "The game's chat settings", function()
            if InCombatLockdown and InCombatLockdown() then return end
            if type(ChatConfigFrame) == "table" and type(ShowUIPanel) == "function" then pcall(ShowUIPanel, ChatConfigFrame) end
        end } }) do
        local b = CreateFrame("Button", nil, ui.tabRow)
        b:SetSize(q[2], TAB_H - 4)
        b:SetPoint("RIGHT", i == 1 and copy or ui.more[i - 1], "LEFT", -2, 0)
        b:RegisterForClicks("AnyUp")
        b.text = b:CreateFontString(nil, "OVERLAY")
        b.text:SetPoint("CENTER", b, "CENTER", 0, 0)
        b.label = q[1]
        b:SetScript("OnClick", q[4])
        b:SetScript("OnEnter", function(self)
            if not GameTooltip then return end
            GameTooltip:SetOwner(self, "ANCHOR_TOP")
            GameTooltip:SetText(q[3])
            GameTooltip:Show()
        end)
        b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
        ui.more[i] = b
    end
    -- scroll bar (kit scrollbar.track / scrollbar.thumb): click or drag to scroll
    local track = CreateFrame("Frame", nil, ui.body)
    track:SetWidth(SB_W)
    track:SetPoint("TOPRIGHT", ui.body, "TOPRIGHT", -INSET, -2)
    track:SetPoint("BOTTOMRIGHT", ui.body, "BOTTOMRIGHT", -INSET, INSET)
    track:EnableMouse(true)
    track:SetScript("OnMouseDown", function() ui.dragging = true end)
    track:SetScript("OnMouseUp", function() ui.dragging = false end)
    track:Hide()
    local thumb = CreateFrame("Frame", nil, track)
    thumb:SetWidth(SB_W)
    thumb:SetHeight(12)
    thumb:SetPoint("BOTTOM", track, "BOTTOM", 0, 0)
    ui.track, ui.thumb = track, thumb
    -- jump to the bottom (shown while the tab is scrolled up)
    local bottom = CreateFrame("Button", nil, ui.body)
    bottom:SetSize(18, 18)
    bottom:SetPoint("BOTTOMRIGHT", ui.body, "BOTTOMRIGHT", -(INSET + SB_W + 4), INSET)
    bottom:RegisterForClicks("AnyUp")
    bottom:SetScript("OnClick", function()
        local src = ui.selected
        local smf = src and ui.smfs[src]
        if smf then Call(smf, "ScrollToBottom") end
        UpdateScroll(ui)
    end)
    bottom:Hide()
    ui.bottom = bottom
    -- watcher: scroll bar, jump button, dragging
    local wait = 0
    root:SetScript("OnUpdate", function(_, dt)
        if C.active ~= ui then return end
        if ui.dragging then
            local cy = GetCursorPosition and select(2, GetCursorPosition())
            local bot, h = Call(track, "GetBottom"), track:GetHeight()
            local s = Call(track, "GetEffectiveScale") or 1
            if cy and bot and h and h > 0 then ScrollTo(ui, (cy / s - bot) / h) end
            if IsMouseButtonDown and not IsMouseButtonDown("LeftButton") then ui.dragging = false end
            return
        end
        wait = wait + (dt or 0)
        if wait < 0.15 then return end
        wait = 0
        pcall(UpdateScroll, ui)
    end)
    root:SetScript("OnSizeChanged", function() if C.active == ui then C.Soon() end end)
    lf.FormalizeChatUI = ui
    return ui
end

local function Decorate(ui)
    local Y = St()
    local lvl = (Call(ui.lf, "GetFrameLevel") or 1) + 4
    ui.root:SetFrameLevel(lvl)
    if not Y then return end
    Y.Apply(ui.copy, "button", ui.kit, { scope = "chat" })
    SetFont(ui.copy.text, ui, 10, "")
    ui.copy.text:SetText("Copy")
    ui.copy.text:SetTextColor(Y.Color(ui.kit, "muted"))
    for _, b in ipairs(ui.more) do
        Y.Apply(b, "button", ui.kit, { scope = "chat" })
        SetFont(b.text, ui, 10, "")
        b.text:SetText(b.label)
        b.text:SetTextColor(Y.Color(ui.kit, "muted"))
    end
    Y.Apply(ui.track, "scrollbar.track", ui.kit, { scope = "chat" })
    Y.Apply(ui.thumb, "scrollbar.thumb", ui.kit, { scope = "chat", levelOffset = 1 })
    Y.Apply(ui.bottom, "button", ui.kit, { scope = "chat", levelOffset = 0 })
    if not ui.bottom.glyph then
        local r, g, b = Y.Color(ui.kit, "accent")
        ui.bottom.glyph = Y.Glyph(ui.bottom, "down", r, g, b, 1, 0.55)
    end
end

-- chat.fontsize and chat.fade on Formalize's message frames.
function C.ApplyText()
    local ui = C.active
    if not ui then return end
    local size = tonumber(Setting("chat.fontsize", 13)) or 13
    local fade = Setting("chat.fade", true) ~= false
    for _, smf in pairs(ui.smfs) do
        SetFont(smf, ui, size, "", true)
        Call(smf, "SetFading", fade)
        if not fade then Call(smf, "ResetAllFadeTimes") end
    end
end

-- Every history is copied again (only what changed is drawn again).
function C.AllAgain()
    for _, src in ipairs(order) do if not src.failed then src.dirty = true end end
    Wake()
end

function C.RerenderAll()
    for _, src in ipairs(order) do Rerender(src) end
end

-- Everything again: new windows, Blizzard side, tabs, layout.
function C.Refresh()
    local ui = C.active
    if not ui then return end
    pendingRefresh = false
    C.queued = nil
    C.Discover()
    if ui.legacy then
        if C.LegacyApply then pcall(C.LegacyApply, ui) end
        return
    end
    local was = guard
    guard = true
    local ok, err = pcall(BlizzardSide, ui)
    if not ok then S.Debug("Chat: " .. tostring(err)) end
    guard = was
    ok, err = pcall(LayoutTabs, ui)
    if not ok then S.Debug("Chat tabs: " .. tostring(err)) end
    pcall(Decorate, ui)
    pcall(C.ApplyText)
    if ui.selected then C.Select(ui.selected) end
end

-- Blizzard re-lays its chat out after FCF_* calls and Edit Mode: once per frame, later.
function C.Soon()
    if not C.active then return end
    pendingRefresh = true
    Wake()
end

driver:SetScript("OnUpdate", function(self)
    local busy = false
    for _, src in ipairs(order) do
        if src.dirty then pcall(Resync, src); busy = true end
        if src.rerender then src.rerender = nil; pcall(Rerender, src) end
    end
    if pendingRefresh and C.active then pcall(C.Refresh) end
    pendingRefresh = false
    -- (a refresh may have found new windows: keep running while anything is left)
    for _, src in ipairs(order) do
        if src.dirty or src.rerender then busy = true end
    end
    if not busy then self:Hide() end
end)

-- Blizzard's chat layout (docking, windows opened or closed, names, font sizes, the combat log's
-- quick buttons, Edit Mode) is WATCHED from Formalize's own pass, a few times a second while a
-- design holds the chat; no FCF_* function is hooked. A hook body runs inside Blizzard's dock
-- passes and taints the rest of them (the method EllesmereUI measured; Formalize's own code).
local lastSig
local function ChatSig()
    local out = {}
    local n = tonumber(NUM_CHAT_WINDOWS) or 10
    for i = 1, n do
        local cf = _G["ChatFrame" .. i]
        if cf then
            local shown = cf.IsShown and cf:IsShown()
            local name, size, _, _, _, _, docked = "", 0, nil, nil, nil, nil, nil
            if GetChatWindowInfo then
                local ok, a, b, c, d, e, f, g = pcall(GetChatWindowInfo, i)
                if ok then name, size, docked = Secret(a) and "?" or a, b, g end
            end
            out[#out + 1] = tostring(shown) .. tostring(name) .. tostring(size) .. tostring(docked)
        end
    end
    out[#out + 1] = tostring(type(CHAT_FRAMES) == "table" and #CHAT_FRAMES or 0)
    local dock = GENERAL_CHAT_DOCK
    if type(dock) == "table" and dock.selected then out[#out + 1] = tostring(dock.selected) end
    out[#out + 1] = tostring(type(EditModeManagerFrame) == "table" and EditModeManagerFrame.IsShown and EditModeManagerFrame:IsShown())
    local qb = _G.CombatLogQuickButtonFrame_Custom
    if type(qb) == "table" and qb.GetNumChildren then out[#out + 1] = tostring(qb:GetNumChildren()) end
    return table.concat(out, "|")
end

function C.Watch()
    if not C.active then lastSig = nil; return end
    local sig = ChatSig()
    if sig ~= lastSig then
        local first = lastSig == nil
        lastSig = sig
        if not first then C.Discover(); C.Soon() end
    end
    -- what the game faded in again; histories it cleared or filled again
    if St() and not C.active.legacy then St().Again("chat") end
    for _, src in ipairs(order) do
        if not src.failed and not src.dirty then
            local n = Count(src.frame)
            if n and n ~= src.count then src.dirty = true; Wake() end
        end
    end
    -- the edit box: back in its place, arrow keys without Alt
    for eb, sv in pairs(ebSaved) do
        if eb.GetAltArrowKeyMode and Call(eb, "GetAltArrowKeyMode") then NoAlt(eb) end
        if sv.pinned and PointSig(eb) ~= sv.pinned and C.active then
            PinEditBox(C.active, eb)
            sv.pinned = PointSig(eb)
        end
    end
end

local watcher = CreateFrame("Frame")
local watchAcc = 0
watcher:SetScript("OnUpdate", function(_, elapsed)
    watchAcc = watchAcc + (elapsed or 0)
    if watchAcc < 0.25 then return end
    watchAcc = 0
    if C.active then pcall(C.Watch) end
end)

local function HookBlizzard()
    -- (nothing of Blizzard's chat layout is hooked: C.Watch)
end

local events = CreateFrame("Frame")
for _, e in ipairs({ "UPDATE_CHAT_WINDOWS", "UPDATE_FLOATING_CHAT_WINDOWS", "PLAYER_ENTERING_WORLD",
    "EDIT_MODE_LAYOUTS_UPDATED", "ADDON_LOADED", "PLAYER_REGEN_ENABLED", "UPDATE_CHAT_COLOR", "PLAYER_REPORT_SUBMITTED",
    "CAUTIONARY_CHAT_MESSAGE", "CHAT_MSG_WHISPER", "CHAT_MSG_WHISPER_INFORM", "CHAT_MSG_BN_WHISPER",
    "CHAT_MSG_BN_WHISPER_INFORM" }) do
    pcall(events.RegisterEvent, events, e)
end
-- A whisper may have opened a window of its own: looked at once the game is done with it.
local function NewWindows()
    local n = #order
    C.Discover()
    if #order ~= n then C.Soon() end
end
-- The colour of a kind of message was changed.
function C.Recolor(kind, r, g, b)
    if type(kind) ~= "string" or type(ChatTypeInfo) ~= "table" then return end
    kind = kind:upper()
    for _, k in ipairs(kind == "WHISPER" and { "WHISPER", "REPLY" } or { kind }) do
        local info = ChatTypeInfo[k]
        if type(info) == "table" and info.id then
            for _, src in ipairs(order) do OnRecolor(src.frame, info.id, r, g, b) end
        end
    end
end
events:SetScript("OnEvent", function(_, event, arg, r, g, b)
    if not C.active then return end
    if event == "ADDON_LOADED" then
        if arg == "Blizzard_CombatLog" then HookBlizzard(); C.Soon() end
        return
    end
    if event == "PLAYER_REGEN_ENABLED" and not C.queued then return end
    if event == "UPDATE_CHAT_COLOR" then pcall(C.Recolor, arg, r, g, b) return end
    if event == "PLAYER_REPORT_SUBMITTED" or event == "CAUTIONARY_CHAT_MESSAGE" then S.After(0, C.AllAgain) return end
    if event:find("WHISPER", 1, true) then S.After(0, function() if C.active then pcall(NewWindows) end end) return end
    C.Soon()
end)

---------------------------------------------------------------------------
-- Fallback (no hooksecurefunc / no ScrollingMessageFrame on this client): the 0.5 restyle,
-- Blizzard's chat frame shown inside the box without its art.
---------------------------------------------------------------------------
local legacy = setmetatable({}, weak)   -- frame -> saved points
function C.CanMirror()
    if not hooksecurefunc then return false end
    local ok, f = pcall(CreateFrame, "ScrollingMessageFrame")
    if ok and type(f) == "table" then pcall(f.Hide, f) end
    return ok and type(f) == "table"
end

local function LegacyApply(ui)
    C.Discover()
    local Y = St()
    local cf = ChatFrame1 or DEFAULT_CHAT_FRAME
    if not cf or not CanTouch(cf) then C.queued = true; return end
    local function save(f)
        if legacy[f] then return end
        local pts = {}
        for i = 1, (Call(f, "GetNumPoints") or 0) do pts[i] = { f:GetPoint(i) } end
        legacy[f] = pts
    end
    save(cf)
    guard = true
    pcall(function()
        cf:ClearAllPoints()
        cf:SetPoint("TOPLEFT", ui.lf, "TOPLEFT", INSET, -(TAB_H + INSET))
        cf:SetPoint("BOTTOMRIGHT", ui.lf, "BOTTOMRIGHT", -INSET, INSET)
        local dock = GeneralDockManager
        if dock then
            save(dock)
            dock:ClearAllPoints()
            dock:SetPoint("BOTTOMLEFT", cf, "TOPLEFT", 0, 2)
            dock:SetPoint("BOTTOMRIGHT", cf, "TOPRIGHT", 0, 2)
        end
    end)
    guard = false
    local ebs, skip = EditBoxes()
    for _, src in ipairs(order) do
        local f = src.frame
        if Y then Y.StripBlizzard(f, { scope = "chat" }) end
        for _, k in ipairs({ "buttonFrame", "ScrollBar", "ScrollToBottomButton", "ResizeButton" }) do
            if type(f[k]) == "table" then Invisible(f[k], skip) end
        end
        local tab = src.name and _G[src.name .. "Tab"]
        if Y and type(tab) == "table" then Y.SkinTab(tab, ui.kit, { scope = "chat" }) end
    end
    for _, eb in ipairs(ebs) do PlaceEditBox(ui, eb) end
end

C.LegacyApply = LegacyApply

local function LegacyRestore()
    guard = true
    for f, pts in pairs(legacy) do
        legacy[f] = nil
        pcall(function()
            f:ClearAllPoints()
            for _, p in ipairs(pts) do f:SetPoint(unpack(p)) end
        end)
    end
    guard = false
end

---------------------------------------------------------------------------
-- Turning on / off
---------------------------------------------------------------------------
function C.Place(lf)
    if lf.FormalizeDisabled then return end
    local kit
    if St() then
        local f = lf:GetParent()
        kit = (f and f.FormalizeLayout and St().Get(f.FormalizeLayout)) or St().Active()
    end
    if C.active and C.active.lf ~= lf then C.Restore(C.active.lf) end
    if St() then St().Resume("chat") end
    local ui = MakeUI(lf)
    ui.kit = kit
    ui.input = lf.FormalizeChatInput
    ui.tabLayer = lf.FormalizeChatTab
    local fresh = C.active ~= ui
    C.active = ui
    HookBlizzard()
    if ui.legacy == nil then ui.legacy = not C.CanMirror() end
    if ui.legacy then
        ui.root:Hide()
        LegacyApply(ui)
        return
    end
    ui.root:Show()
    C.Refresh()
    if fresh then C.RerenderAll() end
end

function C.Restore(lf)
    local ui = C.active
    if not ui or (lf and ui.lf ~= lf) then return end
    C.active = nil
    ui.dragging = false
    ui.root:Hide()
    for _, b in ipairs(ui.subs or {}) do if b.quick then pcall(C.QuickHome, b.quick) end end
    if copyWin then copyWin:Hide() end
    for o, s in pairs(mouseSaved) do
        mouseSaved[o] = nil
        if CanTouch(o) then
            if s[1] ~= nil then Call(o, "EnableMouse", s[1] and true or false) end
            if s[2] ~= nil then Call(o, "EnableMouseWheel", s[2] and true or false) end
        end
    end
    RestoreEditBoxes()
    LegacyRestore()
    if St() then St().Release("chat") end
end

-- The chat layer (called by Widgets.BuildChat after it drew the layer's picture).
function C.Build(lf, layout, l, preview)
    if preview then return end
    lf.FormalizeChat = true
    lf.FormalizeActivate = function(on)
        if on then
            -- the input box (and an old-style separate tab strip layer) of the same parent / design
            local f = lf:GetParent()
            lf.FormalizeChatTab, lf.FormalizeChatInput = nil, nil
            for _, other in ipairs(f and f.FormalizeLayerFrames or {}) do
                local d = other.FormalizeLayerDef
                if other ~= lf and d then
                    local k = tostring(d.kind or ""):lower()
                    if k == "chatinput" and not other.FormalizeDisabled then lf.FormalizeChatInput = other
                    elseif k ~= "chat" and tostring(d.name or d.id or ""):lower():find("tab", 1, true) then
                        lf.FormalizeChatTab = lf.FormalizeChatTab or other
                    end
                end
            end
            if not lf.FormalizeChatInput and f and f.FormalizeLayout then
                for _, pf in ipairs(f.FormalizeLayout.frames or {}) do
                    for _, other in ipairs(pf.FormalizeLayerFrames or {}) do
                        if other.FormalizeLayerDef and tostring(other.FormalizeLayerDef.kind or ""):lower() == "chatinput"
                            and not other.FormalizeDisabled and pf.FormalizeOn then
                            lf.FormalizeChatInput = lf.FormalizeChatInput or other
                        end
                    end
                end
            end
            C.Place(lf)
        else
            C.Restore(lf)
        end
    end
end

function C.BuildInput(lf)
    lf.FormalizeChatInputBox = true
end

---------------------------------------------------------------------------
-- Settings
---------------------------------------------------------------------------
local function Define(key, spec)
    if S.Config and S.Config.Define then
        local ok, err = pcall(S.Config.Define, key, spec)
        if not ok then S.Debug("Setting " .. key .. ": " .. tostring(err)) end
    elseif S.Render and S.Render.DefineSetting then
        S.Render.DefineSetting(key, spec)
    end
end
local function OnSetting(key, fn)
    if S.Render and S.Render.OnSetting then S.Render.OnSetting(key, fn)
    elseif S.Config and S.Config.OnChange then pcall(S.Config.OnChange, key, fn) end
end

Define("chat.fade", { kind = "bool", default = true, label = "Fade old messages", section = "chat", combat = true })
Define("chat.fontsize", { kind = "number", default = 13, min = 10, max = 18, step = 1, label = "Font size",
    section = "chat", combat = true })
Define("chat.timestamps", { kind = "bool", default = false, label = "Show timestamps", section = "chat", combat = true })
Define("chat.clock", { kind = "choice", default = "24s", label = "Time shown as", section = "chat", combat = true, choices = C.TIMES,
    shown = function() return Setting("chat.timestamps", false) == true end })
Define("chat.levels", { kind = "bool", default = true, label = "Levels in front of names", section = "chat", combat = true })
Define("chat.fullnames", { kind = "bool", default = true, label = "Full names", section = "chat", combat = true })
for _, key in ipairs({ "chat.clock", "chat.levels", "chat.fullnames" }) do
    OnSetting(key, function() if C.active then pcall(C.RerenderAll) end end)
end
OnSetting("chat.fade", function() if C.active then pcall(C.ApplyText) end end)
OnSetting("chat.fontsize", function() if C.active then pcall(C.ApplyText); C.Soon() end end)
OnSetting("chat.timestamps", function() if C.active then pcall(C.RerenderAll) end end)

---------------------------------------------------------------------------
-- Levels: from every unit, guild member, friend and /who row the game shows you
---------------------------------------------------------------------------
local seen = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "PLAYER_LEVEL_UP", "PLAYER_TARGET_CHANGED", "UPDATE_MOUSEOVER_UNIT", "GROUP_ROSTER_UPDATE",
    "GUILD_ROSTER_UPDATE", "FRIENDLIST_UPDATE", "WHO_LIST_UPDATE" }) do pcall(seen.RegisterEvent, seen, e) end
function C.OnSeen(event)
    if event == "PLAYER_TARGET_CHANGED" then C.LearnUnit("target")
    elseif event == "UPDATE_MOUSEOVER_UNIT" then C.LearnUnit("mouseover")
    elseif event == "GROUP_ROSTER_UPDATE" then
        for i = 1, 4 do C.LearnUnit("party" .. i) end
        for i = 1, 40 do C.LearnUnit("raid" .. i) end
    elseif event == "GUILD_ROSTER_UPDATE" and type(GetGuildRosterInfo) == "function" then
        for i = 1, math.min(1000, tonumber(GetNumGuildMembers and GetNumGuildMembers()) or 0) do
            local ok, name, _, _, level = pcall(GetGuildRosterInfo, i)
            if ok then C.Learn(name, level) end
        end
    elseif event == "FRIENDLIST_UPDATE" and type(C_FriendList) == "table" and C_FriendList.GetFriendInfoByIndex then
        for i = 1, tonumber(C_FriendList.GetNumFriends and C_FriendList.GetNumFriends()) or 0 do
            local ok, f = pcall(C_FriendList.GetFriendInfoByIndex, i)
            if ok and type(f) == "table" then C.Learn(f.name, f.level) end
        end
    elseif event == "WHO_LIST_UPDATE" and type(C_FriendList) == "table" and C_FriendList.GetWhoInfo then
        for i = 1, tonumber(C_FriendList.GetNumWhoResults and C_FriendList.GetNumWhoResults()) or 0 do
            local ok, w = pcall(C_FriendList.GetWhoInfo, i)
            if ok and type(w) == "table" then C.Learn(w.fullName, w.level) end
        end
    else C.LearnUnit("player") end
end
seen:SetScript("OnEvent", function(_, event) pcall(C.OnSeen, event) end)

-- Arrow keys without Alt in the game's own edit boxes too, with or without a design. (A widget
-- setting only; nothing of the game's chat code is hooked for it.)
Define("chat.noalt", { kind = "bool", default = true, label = "Arrow keys work without Alt", section = "chat", combat = true })
function C.ApplyAlt()
    if C.active then return end   -- a design's chat does it itself
    local alt = Setting("chat.noalt", true) == false
    for _, eb in ipairs(EditBoxes()) do Call(eb, "SetAltArrowKeyMode", alt) end
end
OnSetting("chat.noalt", C.ApplyAlt)
local altEvents = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "UPDATE_CHAT_WINDOWS", "UPDATE_FLOATING_CHAT_WINDOWS" }) do pcall(altEvents.RegisterEvent, altEvents, e) end
altEvents:SetScript("OnEvent", function() pcall(C.ApplyAlt) end)
