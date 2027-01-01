-- Formalize: layer kind "micromenu": Formalize's own micro menu buttons.
local S = Formalize
local W = S.Widgets
local ACTIONS, Vector = W.ACTIONS, W.Vector

---------------------------------------------------------------------------
-- micromenu (Formalize 0.5.0): Formalize's own buttons (kit `slot` + `slot.border`, the game's icons),
-- packed side by side in 1 or 2 rows (micromenu.rows; columns when the box is taller than wide). Forever's
-- Legacy window has its button. The game menu has none (Esc opens it; its button did nothing), Housing
-- and the Adventure Guide neither; Shop only with micromenu.shop.
-- A window whose micro button exists opens through a secure "/click <MicroButton>" (no taint,
-- works in combat); otherwise through the game's Toggle function. Blizzard's micro bar and its
-- buttons stay hidden (they keep working for /click).
---------------------------------------------------------------------------
local MICRO = {
    { key = "character", label = "Character", portrait = true, micro = { "CharacterMicroButton" },
        avail = function() return ToggleCharacter end },
    { key = "spellbook", label = "Spellbook", icon = "Interface\\Icons\\INV_Misc_Book_09",
        micro = { "SpellbookMicroButton", "PlayerSpellsMicroButton" },
        avail = function() return (PlayerSpellsUtil and PlayerSpellsUtil.ToggleSpellBookFrame) or ToggleSpellBook end },
    { key = "talents", label = "Talents", icon = "Interface\\Icons\\Ability_Marksmanship", micro = { "TalentMicroButton" },
        avail = function() return (PlayerSpellsUtil and PlayerSpellsUtil.ToggleClassTalentOrSpecFrame) or ToggleTalentFrame end },
    { key = "professions", label = "Professions", icon = "Interface\\Icons\\Trade_BlackSmithing",
        micro = { "ProfessionMicroButton" }, avail = function() return ToggleProfessionsBook end },
    { key = "questlog", label = "Quest Log", icon = "Interface\\Icons\\INV_Misc_Book_08", micro = { "QuestLogMicroButton" },
        avail = function() return ToggleQuestLog end },
    { key = "social", label = "Social", icon = "Interface\\Icons\\INV_Misc_GroupNeedMore",
        micro = { "SocialsMicroButton", "FriendsMicroButton" }, avail = function() return ToggleFriendsFrame end },
    { key = "guild", label = "Guild", icon = "Interface\\Icons\\INV_Shirt_GuildTabard_01", micro = { "GuildMicroButton" },
        avail = function() return ToggleGuildFrame end },
    { key = "lfg", label = "Group Finder", icon = "Interface\\Icons\\INV_Misc_GroupLooking",
        micro = { "LFDMicroButton", "LFGMicroButton" },
        avail = function() return PVEFrame_ToggleFrame or ToggleLFDParentFrame or ToggleLFGParentFrame end },
    { key = "pvp", label = "Player vs. Player", faction = true, micro = { "PVPMicroButton" },
        avail = function() return TogglePVPUI or TogglePVPFrame end },
    { key = "collections", label = "Collections", icon = "Interface\\Icons\\Ability_Mount_RidingHorse",
        micro = { "CollectionsMicroButton" }, avail = function() return ToggleCollectionsJournal end },
    { key = "legacy", label = "Legacy", icon = "Interface\\Icons\\INV_Misc_Trophy_Gold", micro = { "LegacyMicroButton", "AchievementMicroButton" },
        avail = function() return ToggleLegacyFrame or ToggleAchievementFrame end },
    { key = "help", label = "Help", icon = "Interface\\Icons\\INV_Misc_QuestionMark", micro = { "HelpMicroButton" },
        avail = function() return ToggleHelpFrame end },
    { key = "shop", label = "Shop", icon = "Interface\\Icons\\INV_Misc_Coin_01", micro = { "StoreMicroButton" },
        setting = "micromenu.shop", avail = function() return ToggleStoreUI end },
}
W.MICRO = MICRO
-- Blizzard micro buttons (hidden while Formalize's micro menu is in use)
local MICRO_HIDE = { "MicroMenuContainer", "MicroMenu", "CharacterMicroButton", "ProfessionMicroButton",
    "PlayerSpellsMicroButton", "SpellbookMicroButton", "TalentMicroButton", "AchievementMicroButton", "QuestLogMicroButton",
    "HousingMicroButton", "GuildMicroButton", "SocialsMicroButton", "LFDMicroButton", "LFGMicroButton", "PVPMicroButton",
    "CollectionsMicroButton", "EJMicroButton", "WorldMapMicroButton", "StoreMicroButton", "MainMenuMicroButton",
    "HelpMicroButton" }

W.microStates = {}

local function MicroButtonOf(e)
    for _, n in ipairs(e.micro or {}) do
        local b = _G[n]
        if type(b) == "table" and b.Click then return n, b end
    end
    return nil
end

local function MicroIcon(e)
    if e.faction then
        local f = UnitFactionGroup and UnitFactionGroup("player")
        return f == "Horde" and "Interface\\Icons\\INV_BannerPVP_01" or "Interface\\Icons\\INV_BannerPVP_02"
    end
    return e.icon
end

local function MicroShown(e)
    if e.setting then
        return S.Render and S.Render.Setting and S.Render.Setting(e.setting, false) == true or false
    end
    return true
end

-- Places the visible buttons side by side, no gaps for hidden ones (not in combat: secure buttons).
function W.LayoutMicroMenu(st)
    if InCombatLockdown() then st.pending = true return end
    st.pending = false
    local lf = st.lf
    local list = {}
    for _, it in ipairs(st.items) do
        if MicroShown(it.e) and st.on then list[#list + 1] = it else it.b:Hide() end
    end
    local n = #list
    if n == 0 then return end
    local w, h = lf:GetWidth() or 0, lf:GetHeight() or 0
    local vertical = h > w
    local long, short = vertical and h or w, vertical and w or h
    local gap = math.max(1, math.floor(short * 0.06 + 0.5))
    local lines = S.Render and S.Render.Setting and tonumber(S.Render.Setting("micromenu.rows", 1)) == 2 and n > 1 and 2 or 1
    local per = math.ceil(n / lines)
    local size = math.min((short - gap * (lines - 1)) / lines, (long - gap * (per - 1)) / per)
    size = math.max(4, math.floor(size))
    local deep = lines * size + (lines - 1) * gap
    for i, it in ipairs(list) do
        local b = it.b
        b:ClearAllPoints()
        b:SetSize(size, size)
        local line = math.floor((i - 1) / per)
        local here = math.min(per, n - line * per)
        local along = (long - here * size - (here - 1) * gap) / 2 + ((i - 1) % per) * (size + gap)
        local across = (short - deep) / 2 + line * (size + gap)
        if vertical then b:SetPoint("TOPLEFT", lf, "TOPLEFT", across, -along)
        else b:SetPoint("TOPLEFT", lf, "TOPLEFT", along, -across) end
        -- the icon scaled into the kit slot's inner rectangle (S.Style.SlotIconRect)
        if S.Style and S.Style.PlaceSlotIcon then
            S.Style.PlaceSlotIcon(it.icon, b, W.MicroKit(st))
        else
            local inset = math.max(1, math.floor(size * 0.12 + 0.5))
            it.icon:ClearAllPoints()
            it.icon:SetPoint("TOPLEFT", b, "TOPLEFT", inset, -inset)
            it.icon:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -inset, inset)
        end
        b:Show()
    end
end

function W.MicroKit(st)
    local Y = S.Style
    return Y and (Y.Get(st.layout) or Y.Active()) or nil
end

-- Icons, portrait, kit art and the dimmed look of a disabled Blizzard micro button. The kit
-- `slot` and `slot.border` (an outline) both lie UNDER the icon: nothing covers it.
function W.RefreshMicroMenu(st)
    local Y = S.Style
    local kit = W.MicroKit(st)
    for _, it in ipairs(st.items) do
        if it.e.portrait and SetPortraitTexture then
            if not pcall(SetPortraitTexture, it.icon, "player") then it.icon:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark") end
        elseif Y and Y.Icon then
            Y.Icon(it.icon, it.e.faction and "pvp" or it.e.key, MicroIcon(it.e))   -- Media\Icons\<key>.svg
        else
            it.icon:SetTexture(MicroIcon(it.e))
        end
        if Y then
            Y.Apply(it.b, "slot", kit, { levelOffset = -2 })
            if kit and kit.parts and kit.parts["slot.border"] then
                Y.Apply(it.b, "slot.border", kit, { levelOffset = -1 })
            end
            if Y.PlaceSlotIcon then Y.PlaceSlotIcon(it.icon, it.b, kit) end
        end
        local _, mb = MicroButtonOf(it.e)
        local en = true
        if mb and mb.IsEnabled then
            local ok, v = pcall(mb.IsEnabled, mb)
            en = not ok or v ~= false
        end
        if it.icon.SetDesaturated then pcall(it.icon.SetDesaturated, it.icon, not en) end
        if Y and Y.IconAlpha then Y.IconAlpha(it.icon, en and 1 or 0.5) else it.icon:SetAlpha(en and 1 or 0.5) end
    end
end

function W.BuildMicroMenu(lf, layout, l, preview)
    Vector(lf, layout, l)
    local st = { lf = lf, layout = layout, items = {}, on = preview == true }
    for _, e in ipairs(MICRO) do
        local micro = MicroButtonOf(e)
        if micro or e.avail() then
            local b
            if micro and not preview then
                local ok, made = pcall(CreateFrame, "Button", nil, lf, "SecureActionButtonTemplate")
                if ok and made then
                    b = made
                    b:SetAttribute("type", "macro")
                    b:SetAttribute("macrotext", "/click " .. micro)
                    if not (S.ActionBars and S.ActionBars.SetupClicks and S.ActionBars.SetupClicks(b, "mouse")) then
                        b:RegisterForClicks("AnyUp")
                    end
                end
            end
            if not b then
                b = CreateFrame("Button", nil, lf)
                b:RegisterForClicks("AnyUp")
                local act = ACTIONS[e.key]
                b:SetScript("OnClick", function()
                    if preview then return end
                    if act and act.fn then act.fn() end
                end)
            end
            b:SetFrameLevel(lf:GetFrameLevel() + 4)
            b:SetSize(16, 16)
            local icon = b:CreateTexture(nil, "ARTWORK")
            if icon.SetTexCoord then icon:SetTexCoord(0.08, 0.92, 0.08, 0.92) end
            local hl = b:CreateTexture(nil, "HIGHLIGHT")
            hl:SetAllPoints(b)
            hl:SetColorTexture(1, 1, 1, 0.15)
            local dark = b:CreateTexture(nil, "OVERLAY")
            dark:SetAllPoints(b)
            dark:SetColorTexture(0, 0, 0, 0.3)
            dark:Hide()
            b:HookScript("OnMouseDown", function() dark:Show() end)
            b:HookScript("OnMouseUp", function() dark:Hide() end)
            b:HookScript("OnEnter", function(self)
                if not GameTooltip then return end
                S.TooltipPos.Own(GameTooltip, self, "ANCHOR_TOP")
                GameTooltip:SetText(e.label)
                GameTooltip:Show()
            end)
            b:HookScript("OnLeave", function() dark:Hide(); if GameTooltip then GameTooltip:Hide() end end)
            b:Hide()
            st.items[#st.items + 1] = { e = e, b = b, icon = icon, micro = micro }
        end
    end
    lf.FormalizeMicro = st
    W.microStates[#W.microStates + 1] = st
    W.RefreshMicroMenu(st)
    if preview then W.LayoutMicroMenu(st) return end
    lf.FormalizeActivate = function(on)
        st.on = on and true or false
        if on then
            W.RefreshMicroMenu(st)
            if S.Render and S.Render.HideBlizzard then pcall(S.Render.HideBlizzard, MICRO_HIDE) end
        end
        W.LayoutMicroMenu(st)
    end
end

local microEvents = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_REGEN_ENABLED", "PLAYER_ENTERING_WORLD", "UNIT_PORTRAIT_UPDATE", "PLAYER_LEVEL_UP" }) do
    pcall(microEvents.RegisterEvent, microEvents, e)
end
microEvents:SetScript("OnEvent", function(_, event, unit)
    if event == "UNIT_PORTRAIT_UPDATE" and unit ~= "player" then return end
    for _, st in ipairs(W.microStates) do
        if st.on then
            pcall(W.RefreshMicroMenu, st)
            if event == "PLAYER_REGEN_ENABLED" and st.pending then pcall(W.LayoutMicroMenu, st) end
        end
    end
end)
if hooksecurefunc and type(UpdateMicroButtons) == "function" then
    hooksecurefunc("UpdateMicroButtons", function()
        for _, st in ipairs(W.microStates) do if st.on then pcall(W.RefreshMicroMenu, st) end end
    end)
end
