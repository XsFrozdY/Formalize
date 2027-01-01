-- Formalize: Key Action (checklist 4.6 / 4.14, U1 4.5): what makes an action bar act. Always in the
-- settings, with or without a design.
--   actionbars.activation    down | up | both   a key acts on press, on release, or on both
--   actionbars.clickaction   down | up | both   the same for a mouse click, on its own
-- The two never touch each other. A button can't tell a key from the mouse, so the keys have buttons of their own:
-- invisible, secure, with the same action, following the same pages. ActionBars.lua makes the bars.
-- Exceptions to "both": what a second time would undo or waste (forms, stances, stealth, Pick Pocket, and everything that
-- opens a window or is switched on and off: professions, mounts, pets, macros that press a button) acts once.
-- Dragging never uses what is on a button: with the pick-up key held a click does nothing but pick up, and with any other
-- key held, or on unlocked bars, it waits for the release (which doesn't come when it became a drag).
-- Without a design the game's own buttons follow its own option (press or release). The game has
-- no "both", so for that their keys are given such buttons as well.
local S = Formalize
local A, C = S.ActionBars, S.Config
local K = {}
S.KeyAction = K
local WAYS = { { value = "down", label = "On press" }, { value = "up", label = "On release" }, { value = "both", label = "On both" } }
C.Define("actionbars.clickaction", { kind = "choice", default = "up", choices = WAYS, label = "Key Action: a mouse click on an action bar acts", section = "actionbars" })
function K.ClickMode()
    if not C.IsSet("actionbars.clickaction") and C.IsSet("actionbars.mouseclick") then   -- (older saves: on or off)
        local with = C.Get("actionbars.mouseclick")
        C.Reset({ "actionbars.mouseclick" })
        if with == true then C.Set("actionbars.clickaction", A.Activation()) end
    end
    local m = C.Get("actionbars.clickaction")
    return (m == "down" or m == "both") and m or "up"
end

local function Call(fn, ...) if type(fn) == "function" then local ok, a, b, c, d = pcall(fn, ...) if ok then return a, b, c, d end end end

-- Spells that must act once.
local function SpellName(id)
    return Call(C_Spell and C_Spell.GetSpellName, id) or (Call(GetSpellInfo, id))
end
function K.OnceSpells()
    local once = { [921] = true }
    local n = SpellName(921)
    if type(n) == "string" then once[n] = true end
    for i = 1, tonumber(Call(GetNumShapeshiftForms) or 0) or 0 do
        local _, _, _, id = Call(GetShapeshiftFormInfo, i)
        if id then
            once[id] = true
            local name = SpellName(id)
            if type(name) == "string" then once[name] = true end
        end
    end
    return once
end
-- The spells that open a window: the professions (and smelting), by name.
function K.WindowSpells()
    local out = {}
    local list = type(GetProfessions) == "function" and { pcall(GetProfessions) } or {}
    for i = 2, 7 do
        local name = list[i] and Call(GetProfessionInfo, list[i])
        if type(name) == "string" then out[name] = true end
    end
    local n = SpellName(2656)
    if type(n) == "string" then out[n] = true end
    return out
end
-- What is on a slot: "window" (a second time closes it again), "once" (a second time undoes or wastes it), or nil.
function K.Kind(kind, slot, once, windows)
    if kind == "spell" then return "once" end      -- (the stance bar)
    if kind ~= "action" or not slot then return nil end
    local t, id, sub = Call(GetActionInfo, slot)
    if type(t) ~= "string" or (issecretvalue and (issecretvalue(t) or issecretvalue(id))) then return nil end
    if t == "macro" then
        local body = Call(GetMacroBody, (Call(S.Game and S.Game.GetActionText or GetActionText, slot)))
        if type(body) == "string" and not (issecretvalue and issecretvalue(body)) then
            body = body:lower()
            if body:find("/click") or body:find("/run") or body:find("/script") then return "window" end
        end
        local spell = sub == "spell" and id or Call(GetMacroSpell, id)
        if spell then t, id = "spell", spell elseif sub == "item" then t = "item" end
    end
    if t == "item" then return nil end
    if t ~= "spell" then return (t == "macro" or t == "flyout") and "window" or "once" end
    if not id then return nil end
    if once[id] then return "once" end
    local name = SpellName(id)
    if type(name) ~= "string" then return nil end
    return windows[name] and "window" or once[name] and "once" or nil
end
function K.Once(kind, slot, once, windows) return K.Kind(kind, slot, once, windows or K.WindowSpells()) ~= nil end

local COPY = { "type", "action", "useparent-actionpage", "actionpage", "spell" }
local count = 0
local function KeyButton(parent, shown)
    count = count + 1
    local ok, k = pcall(CreateFrame, "Button", "FormalizeKeyButton" .. count, parent, "SecureActionButtonTemplate")
    if not ok or not k then return nil end
    k:SetSize(1, 1)
    k:SetPoint("TOPLEFT", parent, "TOPLEFT", 0, 0)
    k:SetAlpha(0)
    k:EnableMouse(false)
    if shown and k.HookScript then
        k.FormalizeFor = shown
        k:HookScript("PreClick", function(self, button, down) pcall(A.Pressed, shown) K.PreClick(self, button, down) end)
        k:HookScript("PostClick", function(self, button, down) K.PostClick(self, button, down) end)
    end
    return k
end

-- A click on its way to a button (out of combat, the only time its set-up may change; nothing can be dragged in one either).
local AGAIN = 1   -- seconds before something that opened a window may close it
local opened = {}   -- what it was (the slot) -> when it was last used
local function SetMode(b, mode)
    b.FormalizeModeNow = mode
    A.SetupClicks(b, b.FormalizeClickKind, mode)
end
function K.PreClick(b, _, down)
    if InCombatLockdown() or not b.FormalizeMode then return end
    local key = b.FormalizeFor ~= nil
    if down or not A.ModernClicks() then
        if b.FormalizeModeNow ~= b.FormalizeMode then SetMode(b, b.FormalizeMode) end
        b.FormalizePick = nil
        if not key and not Call(GetCursorInfo) then
            b.FormalizePick = Call(IsModifiedClick, "PICKUPACTION") and true or nil
            if b.FormalizeMode ~= "up" and (b.FormalizePick or Call(IsModifierKeyDown) or not A.Locked()) then SetMode(b, "up") end
        end
        -- a window opened from here stays a moment before the same button closes it
        b.FormalizeWait = nil
        if b.FormalizeOpens then
            local slot, now = (b.FormalizeFor or b).FormalizeSlotNow or b, GetTime()
            if now - (opened[slot] or -AGAIN) < AGAIN then b.FormalizeWait = true elseif not b.FormalizePick then opened[slot] = now end
        end
    end
    if b.FormalizePick or b.FormalizeWait then
        b.FormalizeType = b:GetAttribute("type")
        b:SetAttribute("type", nil)
        b:SetAttribute("typerelease", nil)
    end
end
function K.PostClick(b)
    if b.FormalizeType == nil then return end
    if InCombatLockdown() then K.pending = true return end
    b:SetAttribute("type", b.FormalizeType)
    b.FormalizeType = nil
    SetMode(b, b.FormalizeModeNow or b.FormalizeMode)
end

-- Sets up the buttons of one bar in use, and the keys' own ones.
function K.Apply(lf)
    if InCombatLockdown() then K.pending = true return false end
    local mode, clicks = A.Activation(), K.ClickMode()
    local once, windows = K.OnceSpells(), K.WindowSpells()
    local hdr = lf.FormalizeBarHeader
    lf.FormalizeKeyButtons = lf.FormalizeKeyButtons or {}
    for i, b in ipairs(lf.FormalizeActionButtons or {}) do
        local kind = b.FormalizeClickKind
        if kind then
            local what = K.Kind(kind, b.FormalizeSlotNow or (kind == "action" and A.Slot(lf.FormalizeBar, hdr, i)), once, windows)
            if b.FormalizeType then b:SetAttribute("type", b.FormalizeType); b.FormalizeType = nil end
            local k = lf.FormalizeKeyButtons[i] or KeyButton(hdr, b)
            lf.FormalizeKeyButtons[i] = k
            if k then
                k.FormalizeType = nil
                if b.GetID then k:SetID(b:GetID() or 0) end
                for _, name in ipairs(COPY) do k:SetAttribute(name, b:GetAttribute(name)) end
                if b:GetAttribute("useparent-actionpage") and hdr.SetFrameRef then hdr:SetFrameRef("k" .. i, k) end
                k.FormalizeClickKind, k.FormalizeMode, k.FormalizeOpens = kind, what and mode == "both" and "down" or mode, what == "window"
                SetMode(k, k.FormalizeMode)
            end
            b.FormalizeMode, b.FormalizeOpens = what and clicks == "both" and "down" or clicks, what == "window"
            SetMode(b, b.FormalizeMode)
        end
    end
    return true
end

-- The bar's keys go to the keys' own buttons. (A bar without any keys has its clicks set up all the same.)
local bind = A.Bind
function A.Bind(lf, on)
    bind(lf, on)
    if InCombatLockdown() then return end
    lf.FormalizeInUse = (on and not lf.FormalizeUnchosen) and true or nil
    if lf.FormalizeInUse and K.Apply(lf) and lf.FormalizeBound and SetOverrideBindingClick and ClearOverrideBindings then
        ClearOverrideBindings(lf)
        for i, k in ipairs(lf.FormalizeKeyButtons) do
            for _, key in ipairs(A.BindKeysFor(lf.FormalizeBar, i)) do SetOverrideBindingClick(lf, false, key, k:GetName(), "LeftButton") end
        end
    end
end

------------------------------------------------ the game's own bars, "both"
local host
function K.Native()
    if InCombatLockdown() then K.pending = true return end
    local on = A.Activation() == "both"
    if not on and not host then return end
    if not host then
        local ok, h = pcall(CreateFrame, "Frame", "FormalizeKeyHost", UIParent, "SecureHandlerStateTemplate")
        if not ok or not h then return end
        host = h
        K.host, host.keys = h, {}
        h:SetSize(1, 1)
        h:SetPoint("TOPLEFT")
        for bar = 1, 8 do
            host.keys[bar] = {}
            for i = 1, 12 do
                local k = KeyButton(h)
                if k then
                    k:SetAttribute("type", "action")
                    if A.BARS[bar].paged then
                        k:SetAttribute("action", i)
                        if h.SetFrameRef then h:SetFrameRef("k" .. i, k) end
                    else k:SetAttribute("action", A.BARS[bar].first + i - 1) end
                    host.keys[bar][i] = k
                end
            end
        end
        h:SetAttribute("_onstate-page", [[
            local page = tonumber(newstate) or 1
            self:SetAttribute("actionpage", page)
            for i = 1, 12 do
                local k = self:GetFrameRef("k" .. i)
                if k then k:SetAttribute("action", (page - 1) * 12 + i) end
            end
        ]])
        A.FollowPage(h)
    end
    if not (SetOverrideBindingClick and ClearOverrideBindings) then return end
    ClearOverrideBindings(host)
    host.bound = 0
    if not on then return end
    local taken, once, windows = {}, K.OnceSpells(), K.WindowSpells()
    for _, lf in ipairs(A.bars) do if lf.FormalizeBound then taken[lf.FormalizeBar] = true end end
    for bar = 1, 8 do
        for i, k in ipairs(not taken[bar] and host.keys[bar] or {}) do
            A.SetupClicks(k, "action", K.Once("action", tonumber(k:GetAttribute("action")), once, windows) and "down" or "both")
            for _, key in ipairs(A.BindKeysFor(bar, i)) do
                SetOverrideBindingClick(host, false, key, k:GetName(), "LeftButton")
                host.bound = host.bound + 1
            end
        end
    end
end

function K.Refresh(what)
    if InCombatLockdown() then K.pending = true return end
    K.pending = false
    for _, lf in ipairs(A.bars) do
        if lf.FormalizeInUse then if what == "slots" then K.Apply(lf) else A.Bind(lf, true) end end
    end
    K.Native()
end

function A.ApplyActivation(mode)
    A.ApplyCVar(mode)
    K.Refresh()
end
C.OnChange("actionbars.clickaction", function() K.Refresh() end)

-- What is on a button, the forms you have, or a key changed: looked at again, once, a moment later.
local ev, wait, keys = CreateFrame("Frame"), nil, false
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "PLAYER_REGEN_ENABLED", "ACTIONBAR_SLOT_CHANGED", "UPDATE_SHAPESHIFT_FORMS", "UPDATE_BINDINGS" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    if e == "PLAYER_REGEN_ENABLED" and not K.pending then return end
    if e ~= "ACTIONBAR_SLOT_CHANGED" then keys = true end
    wait = 0.3
end)
ev:SetScript("OnUpdate", function(_, elapsed)
    if not wait then return end
    wait = wait - (elapsed or 0)
    if wait <= 0 then wait = nil; K.Refresh(not keys and "slots" or nil); keys = false end
end)
