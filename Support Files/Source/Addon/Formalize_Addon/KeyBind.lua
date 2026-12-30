-- Formalize: hover-to-bind keybinding mode and the Key Bindings window (checklist 4.24, 4.25).
-- Native: works without any design.
--   Hover-to-bind (/formalize bind, or the window's button): hover an action button (Formalize's
--   own bars or the game's) and press a key, a mouse button (middle, 4, 5) or the wheel, with or
--   without Shift / Ctrl / Alt. Right-click clears the hovered button's keys. Escape ends it.
--   The keys are saved to the game's bindings (account or character, whichever set is in use).
--   Out of combat only: binding keys isn't allowed in combat.
--   The window lists every bar's buttons with their keys; a row's "Bind" waits for the next key.
-- Every button binds through the game's own commands (ACTIONBUTTON1, MULTIACTIONBAR1BUTTON3, ...)
-- so the keys also work with the game's bars and stay when Formalize is turned off.
local S = Formalize
local K = {}
S.KeyBind = K

K.extra = {}   -- other bindable buttons (b.FormalizeClickBind = "CLICK Name:LeftButton")
local MODS = { LSHIFT = true, RSHIFT = true, LCTRL = true, RCTRL = true, LALT = true, RALT = true, LMETA = true, RMETA = true, UNKNOWN = true }
local MOUSE = { MiddleButton = "BUTTON3", Button4 = "BUTTON4", Button5 = "BUTTON5" }

-- The game's bar buttons and their commands (name prefix, command prefix)
local GAME_BARS = {
    { "ActionButton", "ACTIONBUTTON" }, { "MultiBarBottomLeftButton", "MULTIACTIONBAR1BUTTON" },
    { "MultiBarBottomRightButton", "MULTIACTIONBAR2BUTTON" }, { "MultiBarRightButton", "MULTIACTIONBAR3BUTTON" },
    { "MultiBarLeftButton", "MULTIACTIONBAR4BUTTON" }, { "MultiBar5Button", "MULTIACTIONBAR5BUTTON" },
    { "MultiBar6Button", "MULTIACTIONBAR6BUTTON" }, { "MultiBar7Button", "MULTIACTIONBAR7BUTTON" },
    { "PetActionButton", "BONUSACTIONBUTTON" }, { "StanceButton", "SHAPESHIFTBUTTON" },
}
local BAR_NAMES = { [1] = "Action bar 1", [2] = "Bottom left bar", [3] = "Bottom right bar", [4] = "Right bar 1", [5] = "Right bar 2",
    [6] = "Bar 6", [7] = "Bar 7", [8] = "Bar 8", pet = "Pet bar", stance = "Stance bar" }

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b = pcall(fn, ...)
    if ok then return a, b end
end

-- The binding command of a button, or nil.
function K.CommandOf(b)
    if type(b) ~= "table" then return nil end
    -- Formalize's own named buttons (the container opener): bound as a click
    if b.FormalizeClickBind then return b.FormalizeClickBind end
    if b.FormalizeIndex then
        local lf = b.FormalizeBarLayer or (b.GetParent and b:GetParent() and b:GetParent():GetParent())
        local bar = lf and lf.FormalizeBar
        local def = bar and S.ActionBars and S.ActionBars.BARS[bar]
        if def then
            local cmd = def.commands[1]
            -- the pet bar's command is called BONUSACTIONBUTTON on some clients
            if def.pet and #def.commands > 1 and GetBindingKey and not Call(GetBindingKey, cmd .. 1) and Call(GetBindingKey, def.commands[2] .. 1) then cmd = def.commands[2] end
            return cmd .. b.FormalizeIndex
        end
    end
    local name = b.GetName and b:GetName()
    if type(name) == "string" then
        for _, g in ipairs(GAME_BARS) do
            local n = name:match("^" .. g[1] .. "(%d+)$")
            if n then
                if g[2] == "BONUSACTIONBUTTON" and _G.GetBindingAction and Call(GetBindingKey, "PETACTIONBUTTON1") then return "PETACTIONBUTTON" .. n end
                return g[2] .. n
            end
        end
    end
    return nil
end

-- Every button that can be bound: Formalize's bars first, then the game's.
function K.Buttons()
    local out = {}
    for _, buttons in pairs(S.ActionBars and S.ActionBars.layers or {}) do
        for _, b in ipairs(buttons) do out[#out + 1] = b end
    end
    for _, g in ipairs(GAME_BARS) do
        for i = 1, 12 do
            local b = _G[g[1] .. i]
            if b then out[#out + 1] = b end
        end
    end
    for _, b in ipairs(K.extra) do out[#out + 1] = b end
    return out
end

-- The button under the mouse (a shown one), or nil.
function K.Hovered()
    for _, b in ipairs(K.Buttons()) do
        local shown = not b.IsVisible or b:IsVisible()
        if shown and b.IsMouseOver then
            local ok, over = pcall(b.IsMouseOver, b)
            if ok and over then return b end
        end
    end
end

-- "SHIFT-F", "CTRL-BUTTON4", "ALT-MOUSEWHEELUP" from a key and the modifiers held now.
function K.KeyName(key)
    if type(key) ~= "string" or MODS[key] then return nil end
    key = MOUSE[key] or key
    local mods = ""
    if IsAltKeyDown and IsAltKeyDown() then mods = mods .. "ALT-" end
    if IsControlKeyDown and IsControlKeyDown() then mods = mods .. "CTRL-" end
    if IsShiftKeyDown and IsShiftKeyDown() then mods = mods .. "SHIFT-" end
    return mods .. key:upper()
end

function K.Keys(cmd)
    if not cmd or not GetBindingKey then return {} end
    return { GetBindingKey(cmd) }
end

local function Save()
    if SaveBindings then
        local set = (GetCurrentBindingSet and GetCurrentBindingSet()) or 1
        pcall(SaveBindings, set)
    end
    if S.ActionBars and S.ActionBars.RefreshHotKeys then pcall(S.ActionBars.RefreshHotKeys) end
    if K.window and K.window:IsShown() then K.Draw() end
end

-- Binds key to cmd (its old command loses it; K.last.from names it). Returns true, or false and why.
function K.Bind(cmd, key)
    if InCombatLockdown and InCombatLockdown() then return false, "You can't change key bindings in combat." end
    if not cmd or not key then return false, "Nothing to bind." end
    if not SetBinding then return false, "This client can't change key bindings." end
    local had, from = pcall(GetBindingAction or function() end, key)
    if not had or from == "" or from == cmd then from = nil end
    local ok, done = pcall(SetBinding, key, cmd)
    if not ok or done == false then return false, "The game refused that key." end
    Save()
    K.last = { cmd = cmd, key = key, from = from }
    return true
end

function K.Clear(cmd)
    if InCombatLockdown and InCombatLockdown() then return false, "You can't change key bindings in combat." end
    for _, key in ipairs(K.Keys(cmd)) do pcall(SetBinding, key) end
    Save()
    return true
end

-------------------------------------------------------------------- hover-to-bind mode
local mode = CreateFrame("Frame", "FormalizeKeyBindMode", UIParent)
mode:SetAllPoints(UIParent)
mode:SetFrameStrata("FULLSCREEN_DIALOG")
mode:EnableMouse(false)
mode:Hide()
mode.tip = mode:CreateFontString(nil, "OVERLAY", "GameFontHighlightLarge")
mode.tip:SetPoint("TOP", UIParent, "TOP", 0, -80)
mode.mark = CreateFrame("Frame", nil, mode)
do
    local t = mode.mark:CreateTexture(nil, "OVERLAY")
    t:SetAllPoints(mode.mark)
    t:SetColorTexture(0.3, 0.8, 1, 0.35)
    mode.mark.tex = t
    mode.mark.keys = mode.mark:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    mode.mark.keys:SetPoint("BOTTOM", mode.mark, "TOP", 0, 2)
end
mode.mark:Hide()
K.mode = mode

local function Tip(text) mode.tip:SetText(text) end

-- The key went to the hovered button (or to the row the window is waiting on).
function K.Press(key)
    if key == "ESCAPE" then K.Stop() return "stopped" end
    local name = K.KeyName(key)
    if not name then return nil end
    local cmd = K.waiting or K.CommandOf(K.Hovered())
    if not cmd then return nil end
    local ok, why = K.Bind(cmd, name)
    if ok then
        local from = K.last and K.last.from
        if from then
            S.Print(("%s bound to %s. It was taken from %s."):format(name, cmd, _G["BINDING_NAME_" .. from] or from))
        else
            S.Print(("%s bound to %s."):format(name, cmd))
        end
        if K.waiting then K.waiting = nil; if not K.hoverMode then K.Stop() end end
    else
        S.Print(why)
    end
    return ok and name or nil
end

function K.Start(waitingFor)
    if InCombatLockdown and InCombatLockdown() then S.Print("You can't change key bindings in combat.") return false end
    K.waiting = waitingFor
    K.hoverMode = not waitingFor
    mode:Show()
    mode:EnableKeyboard(true)
    if mode.SetPropagateKeyboardInput then pcall(mode.SetPropagateKeyboardInput, mode, false) end
    Tip(waitingFor and ("Press a key for " .. waitingFor .. "  (Escape: cancel)")
        or "Hover a button and press a key.  Right-click: clear its keys.  Escape: done.")
    return true
end

function K.Stop()
    K.waiting, K.hoverMode = nil, nil
    if not (InCombatLockdown and InCombatLockdown()) then mode:EnableKeyboard(false) end   -- (refused in a fight; hidden takes no keys)
    mode.mark:Hide()
    mode:Hide()
end

mode:SetScript("OnKeyDown", function(_, key) K.Press(key) end)
-- a fight begins: the keys go back to the game at once, before the lockdown refuses it
mode:RegisterEvent("PLAYER_REGEN_DISABLED")
mode:SetScript("OnEvent", function()
    if K.waiting or K.hoverMode then K.Stop(); S.Print("Key binding ended: combat.") end
end)
-- mouse buttons and the wheel over a button: a catcher sits on the hovered button only, so the
-- rest of the screen still takes clicks
local catcher = CreateFrame("Button", nil, mode)
catcher:SetFrameStrata("TOOLTIP")
if catcher.RegisterForClicks then catcher:RegisterForClicks("AnyUp") end
catcher:EnableMouseWheel(true)
catcher:SetScript("OnClick", function(_, button)
    if button == "RightButton" then
        local cmd = K.CommandOf(K.Hovered())
        if cmd then K.Clear(cmd); S.Print(cmd .. ": keys cleared.") end
    elseif button ~= "LeftButton" then
        K.Press(button)
    end
end)
catcher:SetScript("OnMouseWheel", function(_, d) K.Press(d > 0 and "MOUSEWHEELUP" or "MOUSEWHEELDOWN") end)
catcher:Hide()
K.catcher = catcher

local acc = 0
mode:SetScript("OnUpdate", function(_, dt)
    acc = acc + (dt or 0)
    if acc < 0.05 then return end
    acc = 0
    if not K.hoverMode then return end
    local b = K.Hovered()
    local cmd = K.CommandOf(b)
    if cmd then
        mode.mark:ClearAllPoints()
        mode.mark:SetAllPoints(b)
        local keys = K.Keys(cmd)
        mode.mark.keys:SetText(#keys > 0 and table.concat(keys, ", ") or "no key")
        mode.mark:Show()
        catcher:ClearAllPoints()
        catcher:SetAllPoints(b)
        catcher:Show()
    else
        mode.mark:Hide()
        catcher:Hide()
    end
end)

-------------------------------------------------------------------- the window
local ROW, W, H = 22, 460, 520

-- Rows: { label, cmd, keys } for every bar the client has.
function K.Rows()
    local rows = {}
    local bars = { 1, 2, 3, 4, 5, 6, 7, 8, "pet", "stance" }
    for _, bar in ipairs(bars) do
        local def = S.ActionBars and S.ActionBars.BARS[bar]
        if def then
            local n = def.max or 12
            -- bars 6-8 only on clients that have them
            if type(bar) == "number" and bar >= 6 and not _G["MultiBar" .. (bar - 1) .. "Button1"] then n = 0 end
            for i = 1, n do
                local cmd = def.commands[1] .. i
                rows[#rows + 1] = { label = BAR_NAMES[bar] .. ", button " .. i, cmd = cmd, keys = K.Keys(cmd) }
            end
        end
    end
    return rows
end

function K.Draw()
    local f = K.window
    if not f then return end
    local rows = K.Rows()
    f.rowsData = rows
    local first = f.offset or 0
    for i, r in ipairs(f.rows) do
        local d = rows[first + i]
        if d then
            r.label:SetText(d.label)
            r.keys:SetText(#d.keys > 0 and table.concat(d.keys, ", ") or "|cff777777none|r")
            r.cmd = d.cmd
            r:Show()
        else
            r:Hide()
        end
    end
end

function K.Open()
    if not K.window then
        local UI = S.Designs and S.Designs.UI
        if not UI then return end
        local f = UI.Window("FormalizeKeyBindings", W, H, "Key Bindings")
        f.offset = 0
        f.hover = UI.Button(f, "Hover-to-bind", 130, 24, function() f:Hide(); K.Start() end)
        f.hover:SetPoint("BOTTOMLEFT", f, "BOTTOMLEFT", 12, 12)
        f.rows = {}
        local visible = math.floor((H - 34 - 52) / ROW)
        for i = 1, visible do
            local r = CreateFrame("Frame", nil, f)
            r:SetSize(W - 24, ROW)
            r:SetPoint("TOPLEFT", f, "TOPLEFT", 12, -40 - (i - 1) * ROW)
            r.label = UI.Text(r, 12)
            r.label:SetPoint("LEFT", r, "LEFT", 0, 0)
            r.keys = UI.Text(r, 12)
            r.keys:SetPoint("RIGHT", r, "RIGHT", -64, 0)
            r.bind = UI.Button(r, "Bind", 56, ROW - 4, function() if r.cmd then K.Start(r.cmd) end end)
            r.bind:SetPoint("RIGHT", r, "RIGHT", 0, 0)
            f.rows[i] = r
        end
        f:EnableMouseWheel(true)
        f:SetScript("OnMouseWheel", function(_, d)
            local max = math.max(0, #(f.rowsData or {}) - #f.rows)
            f.offset = math.max(0, math.min(max, (f.offset or 0) - d * 3))
            K.Draw()
        end)
        if f.Skin then pcall(f.Skin, f, S.Style and S.Style.Active and S.Style.Active() or nil) end
        K.window = f
    end
    K.Draw()
    K.window:Show()
    return K.window
end

if S.AddCommand then
    S.AddCommand({ "bind", "keybind" }, "hover a button and press a key to bind it", function() K.Start() end)
    S.AddCommand({ "keys", "bindings" }, "the Key Bindings window", function() K.Open() end)
end
