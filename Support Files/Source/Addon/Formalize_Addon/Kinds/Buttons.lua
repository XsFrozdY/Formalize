-- Formalize: layer kind "button": a clickable picture that opens a game or a Formalize window.
local S = Formalize
local W = S.Widgets
local Vector = W.Vector

---------------------------------------------------------------------------
-- button: a clickable picture. Game windows open through a secure "/click
-- <MicroButton>" when the client has that micro button (no taint), else through
-- the game's Toggle function. settings / close / open:<id> are plain Lua.
---------------------------------------------------------------------------
local function Call(...)
    for i = 1, select("#", ...) do
        local fn = select(i, ...)
        if type(fn) == "function" then
            if pcall(fn) then return true end
        end
    end
    return false
end

local ACTIONS = {
    character = { micro = { "CharacterMicroButton" }, fn = function() Call(function() ToggleCharacter("PaperDollFrame") end) end },
    spellbook = { micro = { "SpellbookMicroButton", "PlayerSpellsMicroButton" }, fn = function()
        Call(PlayerSpellsUtil and PlayerSpellsUtil.ToggleSpellBookFrame, function() ToggleSpellBook(BOOKTYPE_SPELL or "spell") end)
    end },
    talents = { micro = { "TalentMicroButton", "PlayerSpellsMicroButton" }, fn = function()
        Call(PlayerSpellsUtil and PlayerSpellsUtil.ToggleClassTalentOrSpecFrame, ToggleTalentFrame)
    end },
    questlog = { micro = { "QuestLogMicroButton" }, fn = function() Call(ToggleQuestLog) end },
    worldmap = { micro = { "WorldMapMicroButton" }, fn = function() Call(ToggleWorldMap) end },
    social = { micro = { "SocialsMicroButton", "FriendsMicroButton" }, fn = function() Call(ToggleFriendsFrame) end },
    guild = { micro = { "GuildMicroButton" }, fn = function() Call(ToggleGuildFrame) end },
    lfg = { micro = { "LFDMicroButton", "LFGMicroButton" }, fn = function() Call(PVEFrame_ToggleFrame, ToggleLFDParentFrame, ToggleLFGParentFrame) end },
    pvp = { micro = { "PVPMicroButton" }, fn = function() Call(TogglePVPUI, TogglePVPFrame) end },
    collections = { micro = { "CollectionsMicroButton" }, fn = function() Call(ToggleCollectionsJournal) end },
    achievements = { micro = { "AchievementMicroButton" }, fn = function() Call(ToggleAchievementFrame) end },
    calendar = { micro = { "GameTimeFrame" }, fn = function() Call(ToggleCalendar, Calendar_Toggle) end },
    bags = { fn = function() Call(ToggleAllBags) end },
    macros = { fn = function() Call(ShowMacroFrame) end },
    keybinds = { fn = function()
        Call(function()
            if Settings and Settings.OpenToCategory and Settings.KEYBINDINGS_CATEGORY_ID then
                Settings.OpenToCategory(Settings.KEYBINDINGS_CATEGORY_ID)
            else
                error("no settings")
            end
        end, function()
            if KeyBindingFrame_LoadUI then KeyBindingFrame_LoadUI() end
            ShowUIPanel(KeyBindingFrame)
        end)
    end },
    help = { micro = { "HelpMicroButton" }, fn = function() Call(ToggleHelpFrame) end },
    professions = { micro = { "ProfessionMicroButton" }, fn = function() Call(ToggleProfessionsBook) end },
    shop = { micro = { "StoreMicroButton" }, fn = function() Call(ToggleStoreUI) end },
    menu = { micro = { "MainMenuMicroButton" }, fn = function() Call(ToggleGameMenu) end },
}
W.ACTIONS = ACTIONS

-- The micro button a game-window action clicks, or nil.
function W.MicroFor(action)
    local a = ACTIONS[action]
    for _, n in ipairs(a and a.micro or {}) do
        local b = _G[n]
        if type(b) == "table" and b.Click then return n end
    end
    return nil
end

-- Runs a plain-Lua action for the button in parent frame f.
function W.RunAction(action, f)
    action = tostring(action or "")
    local low = action:lower()
    if f and f.FormalizeOwner then f = f.FormalizeOwner end   -- (a button inside a scroll area, Controls.lua)
    if low == "settings" then
        if S.Settings and S.Settings.Toggle then pcall(S.Settings.Toggle) end
    elseif low == "close" then
        if not f then return end
        if f.FormalizeSettings then
            f:Hide()
        elseif f.FormalizeSkin and f.FormalizeSkinTarget then
            local t = f.FormalizeSkinTarget
            -- (a protected window can't be hidden by addon code in combat: ADDON_ACTION_BLOCKED)
            if InCombatLockdown() and t.IsProtected and t:IsProtected() then return end
            if not pcall(HideUIPanel, t) then pcall(t.Hide, t) end
        elseif f.FormalizeDef and f.FormalizeDef.offscreen then
            S.SetOpened(f.FormalizeKey, false)
        elseif not (InCombatLockdown() and f.IsProtected and f:IsProtected()) then
            f:Hide()
        end
    elseif low:sub(1, 5) == "open:" then
        local id = action:sub(6)
        local layout = f and f.FormalizeLayout
        if not layout then return end
        local key = layout.key .. "/" .. id
        S.SetOpened(key, not S.IsOpened(key))
    else
        -- reset / ok / cancel / profile:<name> (designed settings windows, Controls.lua)
        if S.Controls and S.Controls.RunAction and S.Controls.RunAction(action, f) then return end
        local a = ACTIONS[low]
        if a and a.fn then a.fn() end
    end
end

-- l.clicks: clicked along a line only. A frame is clicked inside an upright box and nothing else, and addons may
-- not move or switch a secure one in combat, so the line is many small buttons that stand still and act as one.
-- l.blank: only the click, nothing to see: no picture, no light under the mouse, no name beside it.
function W.BuildButton(lf, layout, l, preview)
    local art = not l.blank and Vector(lf, layout, l) or nil
    if preview then return end
    local action = tostring(l.action or "")
    local low = action:lower()
    local micro = ACTIONS[low] and W.MicroFor(low) or nil
    local boxes = type(l.clicks) == "table" and l.clicks or nil
    local all, lights, darks = {}, {}, {}
    local function show(list, on) for _, t in ipairs(list) do t:SetShown(on) end end
    local function make(level)
        local b, secure
        if micro then
            local ok, made = pcall(CreateFrame, "Button", nil, lf, "SecureActionButtonTemplate")
            if ok and made then
                b, secure = made, true
                b:SetAttribute("type", "macro")
                b:SetAttribute("macrotext", "/click " .. micro)
            end
        end
        if not b then
            b = CreateFrame("Button", nil, lf)
            b:SetScript("OnClick", function() W.RunAction(action, lf:GetParent()) end)
        end
        b:SetFrameLevel(level)
        if secure and S.ActionBars and S.ActionBars.SetupClicks then
            S.ActionBars.SetupClicks(b, "mouse")   -- secure: once, on release (see ActionBars.SetupClicks)
        elseif b.RegisterForClicks then
            b:RegisterForClicks("AnyUp")
        end
        all[#all + 1] = b
        if l.blank then return b end
        local hl = b:CreateTexture(nil, boxes and "ARTWORK" or "HIGHLIGHT")
        hl:SetAllPoints(b)
        hl:SetColorTexture(1, 1, 1, 0.14)
        if hl.SetBlendMode then pcall(hl.SetBlendMode, hl, "ADD") end
        if boxes then hl:Hide(); lights[#lights + 1] = hl end   -- (the whole line lights up, not one piece of it)
        local dark = b:CreateTexture(nil, "OVERLAY")
        dark:SetAllPoints(b)
        dark:SetColorTexture(0, 0, 0, 0.3)
        dark:Hide()
        darks[#darks + 1] = dark
        b:HookScript("OnMouseDown", function() show(darks, true) end)
        b:HookScript("OnMouseUp", function() show(darks, false) end)
        b:HookScript("OnEnter", function(self)
            show(lights, true)
            if not GameTooltip then return end
            GameTooltip:SetOwner(boxes and lf or self, "ANCHOR_TOP")
            GameTooltip:SetText(tostring(l.name or l.id or action))
            GameTooltip:Show()
        end)
        b:HookScript("OnLeave", function() show(lights, false); show(darks, false); if GameTooltip then GameTooltip:Hide() end end)
        return b
    end
    local level = lf:GetFrameLevel() + 4
    if boxes then
        for _ = 1, math.floor(#boxes / 4) do make(level) end
        local w0, h0 = l.w or 0, l.h or 0
        local function place()
            if micro and InCombatLockdown() then return end   -- (a window can't be resized in combat either)
            local w, h = lf:GetSize()
            local sx, sy = w0 > 0 and (w or 0) > 0 and w / w0 or 1, h0 > 0 and (h or 0) > 0 and h / h0 or 1
            for i, b in ipairs(all) do
                local at = i * 4 - 3
                b:ClearAllPoints()
                b:SetPoint("TOPLEFT", lf, "TOPLEFT", boxes[at] * sx, -boxes[at + 1] * sy)
                b:SetSize(boxes[at + 2] * sx, boxes[at + 3] * sy)
            end
        end
        place()
        lf:HookScript("OnSizeChanged", place)
    else
        make(level):SetAllPoints(lf)
    end
    lf.FormalizeButton, lf.FormalizeButtons, lf.FormalizeButtonAction, lf.FormalizeButtonMicro = all[1], all, action, micro
    return art
end

-- (used by the files beside this one)
W.ACTIONS = ACTIONS
