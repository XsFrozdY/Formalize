-- Formalize: Key Action (checklist 4.6 / 4.14, U1 4.5): what makes an action bar act. Always in the
-- settings, with or without a design.
--   actionbars.activation   down | up | both   a key acts on press, on release, or on both
--   actionbars.mouseclick   on = mouse clicks follow that too, off = a click acts on release only
-- Exceptions to "both": forms, stances, stealth and Pick Pocket act on press only (a second time
-- would undo or waste them).
-- A button can't tell a key from the mouse, so when they differ the keys get a button of their own:
-- invisible, secure, with the same action, following the same pages. ActionBars.lua makes the bars.
-- Without a design the game's own buttons follow its own option (press or release). The game has
-- no "both", so for that their keys are given such buttons as well.
local S = Formalize
local A, C = S.ActionBars, S.Config
local K = {}
S.KeyAction = K
C.Define("actionbars.mouseclick", { kind = "bool", default = true, label = "Include mouse clicks (off: a click acts on release)", section = "actionbars" })

local function Call(fn, ...) if type(fn) == "function" then local ok, a, b, c, d = pcall(fn, ...) if ok then return a, b, c, d end end end

function K.Separate() return A.Activation() ~= "up" and C.Get("actionbars.mouseclick") == false end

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
function K.Once(kind, slot, once)
    if kind == "spell" then return true end      -- (the stance bar)
    if kind ~= "action" or not slot then return false end
    local t, id = Call(GetActionInfo, slot)
    if t == "macro" then id = Call(GetMacroSpell, id); t = id and "spell" or t end
    if t ~= "spell" or not id then return false end
    if once[id] then return true end
    local name = SpellName(id)
    return type(name) == "string" and once[name] == true
end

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
    if shown and k.HookScript then k:HookScript("PreClick", function() pcall(A.Pressed, shown) end) end
    return k
end

-- Sets up the buttons of one bar in use, and the keys' own ones when they need them.
function K.Apply(lf)
    if InCombatLockdown() then K.pending = true return false end
    local mode, apart, once = A.Activation(), K.Separate(), nil
    local hdr = lf.FormalizeBarHeader
    lf.FormalizeKeyButtons = lf.FormalizeKeyButtons or {}
    for i, b in ipairs(lf.FormalizeActionButtons or {}) do
        local kind = b.FormalizeClickKind
        if kind then
            local m = mode
            if mode == "both" then
                once = once or K.OnceSpells()
                if K.Once(kind, b.FormalizeSlotNow or (kind == "action" and A.Slot(lf.FormalizeBar, hdr, i)), once) then m = "down" end
            end
            if apart then
                local k = lf.FormalizeKeyButtons[i] or KeyButton(hdr, b)
                lf.FormalizeKeyButtons[i] = k
                if k then
                    if b.GetID then k:SetID(b:GetID() or 0) end
                    for _, name in ipairs(COPY) do k:SetAttribute(name, b:GetAttribute(name)) end
                    if b:GetAttribute("useparent-actionpage") and hdr.SetFrameRef then hdr:SetFrameRef("k" .. i, k) end
                    A.SetupClicks(k, kind, m)
                end
                A.SetupClicks(b, kind, k and "up" or m)
            else A.SetupClicks(b, kind, m) end
        end
    end
    return apart
end

-- The keys go to the bar's own buttons, or to the keys' own ones.
local bind = A.Bind
function A.Bind(lf, on)
    bind(lf, on)
    if InCombatLockdown() or not lf.FormalizeBound then return end
    if K.Apply(lf) and SetOverrideBindingClick and ClearOverrideBindings then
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
        if RegisterStateDriver then pcall(RegisterStateDriver, h, "page", A.PageDriver()) end
    end
    if not (SetOverrideBindingClick and ClearOverrideBindings) then return end
    ClearOverrideBindings(host)
    host.bound = 0
    if not on then return end
    local taken, once = {}, K.OnceSpells()
    for _, lf in ipairs(A.bars) do if lf.FormalizeBound then taken[lf.FormalizeBar] = true end end
    for bar = 1, 8 do
        for i, k in ipairs(not taken[bar] and host.keys[bar] or {}) do
            A.SetupClicks(k, "action", K.Once("action", tonumber(k:GetAttribute("action")), once) and "down" or "both")
            for _, key in ipairs(A.BindKeysFor(bar, i)) do
                SetOverrideBindingClick(host, false, key, k:GetName(), "LeftButton")
                host.bound = host.bound + 1
            end
        end
    end
end

function K.Refresh()
    if InCombatLockdown() then K.pending = true return end
    K.pending = false
    for _, lf in ipairs(A.bars) do if lf.FormalizeBound then A.Bind(lf, true) end end
    K.Native()
end

function A.ApplyActivation(mode)
    A.ApplyCVar(mode)
    K.Refresh()
end
C.OnChange("actionbars.mouseclick", function() K.Refresh() end)

-- What is on a button, the forms you have, or a key changed: looked at again, once, a moment later.
local ev, wait = CreateFrame("Frame"), nil
for _, e in ipairs({ "PLAYER_ENTERING_WORLD", "PLAYER_REGEN_ENABLED", "ACTIONBAR_SLOT_CHANGED", "UPDATE_SHAPESHIFT_FORMS", "UPDATE_BINDINGS" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    local plain = A.Activation() ~= "both" and not K.Separate()
    if plain and not K.pending then return end
    if e == "PLAYER_REGEN_ENABLED" and not K.pending then return end
    wait = 0.3
end)
ev:SetScript("OnUpdate", function(_, elapsed)
    if not wait then return end
    wait = wait - (elapsed or 0)
    if wait <= 0 then wait = nil; K.Refresh() end
end)
